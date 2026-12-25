# include/ch-stream — stream 视图层（ADR-100）

独立、协议无关的 stream 组件库（namespace `ch::ch_stream_component`）：
`ChStreamMux<N, T>`（`chlib::stream_mux` 的薄 Component 包装）+ `ChStreamMuxPorts<N, T>`（平铺端口结构体）。

- 设计权威：`docs/adr/ADR-100-ch-stream-component-library.md`（Accepted 2026-12-25）
- 实施形态：`openspec/changes/stream-component-library-2026-12/design.md`（Task 1 探针结论 = 形态 B）
- 常驻护栏：`scripts/verify_ch_stream_no_forbidden_dep.sh`（denylist + 反向同守 + `.d` 闭包 + 行为调用白名单 + `--self-test`）
- 判据用例：`tests/test_ch_stream_mux.cpp`（双后端 · 手推期望）+ `tests/compile_fail/ch_stream_*`（3 负例 + 正例对照）

## 边界（ADR-100 D5 · 两张表）

**表 1 · 本库的正向允许 / 禁止**（denylist-primary）：

| 类别 | 路径 |
|---|---|
| 允许（子目录） | `include/core/**` · `include/ast/**` · `include/lnode/**` · `include/bundle/**` · `include/chlib/**` · `include/utils/**` |
| 允许（顶层基础设施头） | `include/ch.hpp` · `include/component.h` |
| **本库禁止** | `include/axi4/**` · `include/interconnect/**`（含 `interconnect.h`）· `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**` |

**表 2 · 其他库对本库的反向禁止**（覆盖表 1 允许集的每一个成员 + 其余库）：

| 库 | 禁止 include `ch-stream/**` |
|---|---|
| `include/chlib/**` | ✅ 禁（L0 不得反向依赖新库 · ADR-092 D1） |
| `include/core/**` · `include/bundle/**` · `include/utils/**` | ✅ 禁 |
| `include/ast/**` · `include/lnode/**` | ✅ 禁 |
| `include/ch-cache/**` · `include/ch-cpu/**` · `include/ch-dev/**` | ✅ 禁 |
| `include/axi4/**` · `include/interconnect/**` · `include/cpu/**` | ✅ 禁 |

## 零算法纪律（ADR-100 D2）

- **行为 / 握手 / 时序的唯一持有者 = `chlib::stream_mux`**（`include/chlib/stream.h:1093`）。
- **调用面白名单**（机判 · 护栏 C4）：剥注释后本库对 `chlib` 的**行为调用符号只允许** `stream_mux`；
  **显式禁止** `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` / `mux<`。
- 其余代码仅限端口构造与接线（`as_master()` / `<<=` 接线 / `create_ports()`）。
- **不得**擅自加 select 锁存（普通 select 的 stall 期稳定性是**调用方义务**）。

## 几何表（ADR-100 D3）

| `N` | `select` 宽度 | 越界编码 |
|---|---|---|
| 2 | 1 | 无（编码空间全合法） |
| 3 | 2 | **有**（`select == 3`）⇒ `out_valid == 0` 且全部 `in[i]_ready == 0` |
| 4 | 2 | 无 |
| 8 | 3 | 无 |

- 支持集 = **{2,3,4,8}**；`N ∉ {2,3,4,8}` ⇒ 编译期拒收（token `ch_stream_component_n_violation`）。
- `T` 支持包络 = `ch_uint<W>`（`W <= 64`）/ `ch_bool`；`T = bundle` 与 `W > 64` 不支持
  ⇒ 编译期拒收（token `ch_stream_component_payload_violation`）。

## 端口方向表（ADR-100 D4）

| 端口 | 方向 | 说明 |
|---|---|---|
| `in{i}_payload` | `ch_in<T>` | 第 i 路 payload（`i ∈ [0,N)`） |
| `in{i}_valid` | `ch_in<ch_bool>` | 第 i 路 valid |
| `in{i}_ready` | `ch_out<ch_bool>` | 第 i 路 ready（`= (select == i) & out_ready`） |
| `select` | `ch_in<ch_uint<compute_idx_width(N)>>` | 路选择 |
| `out_payload` | `ch_out<T>` | 输出 payload（`= in[select].payload`） |
| `out_valid` | `ch_out<ch_bool>` | 输出 valid（`= in[select].valid`；越界 ⇒ 0） |
| `out_ready` | `ch_in<ch_bool>` | 下游 ready |

- **C++ 访问路径 = `io().ports.<member>`**（平铺具名 · 端口名与成员名同名同形）。
- **无 `rst_n`**（纯组合 · `chlib::stream_mux` 无 `ch_reg`）。

## 命名判据

- 端口名 = 成员名（`in0_payload` … `in{N-1}_ready` · `select` · `out_payload` / `out_valid` / `out_ready`）。
- 产物端口表 MUST 无 `unnamed_input_N` / `unnamed_output_N`（判据 = `tests/test_ch_stream_mux.cpp` 的端口面用例）。

## 与既有三库的边界（ADR-100 D6）

| 库 | 领域 | 接口形态 |
|---|---|---|
| `ch-cache` / `ch-cpu` / `ch-dev` | canonical MemMapped 上的领域 IP | `canonical::MemMapped*Ports` |
| **`ch-stream`（本库）** | 原始 ready/valid stream 的通用 Component 视图层 | 端口结构体 + `ch_stream<T>` 语义 |
| `interconnect` | canonical 事务模型 / 静态交换 / 协议适配 | `canonical::*` + `proto/*/Ports` |

## 文件

| 文件 | 职责 |
|---|---|
| `ch_stream_mux.h` | `ChStreamMuxPorts<N,T>`（N ∈ {2,3,4,8} 模板特化 · 显式平铺成员）+ `ChStreamMux<N,T>`（`ch::Component` 子类 · 几何/`T` 守卫 · `describe()` 委托 `chlib::stream_mux`） |
| `../ch-stream.h` | 仓外聚合入口（顶层公共头 · 已登记公开 API 活账「登记清单」） |

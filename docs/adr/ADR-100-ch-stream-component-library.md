# ADR-100 —— `include/ch-stream` Component 形态 stream 组件库（薄包装 · 公开几何先锁 · 探针后选表示机制）

- **Status**: **Accepted**（2026-12-25 **用户签批** · 双审闭合 · oracle 2 轮 + critic 3 轮）· oracle 第 1 轮 **REJECT**（4 组 finding：① D3 的 A/B 非同一公开契约 + `if constexpr` 不能条件声明类成员 + 越界 AC 不可执行 ② D2 把依赖隔离误当行为委托证明 + D5 正反清单混写 ③ V5 无条件背压保持超出普通 `stream_mux` 语义 ④ D7/V8 漏顶层公共头登记义务 + 计数不符）→ 整篇重写 → oracle **增量复审 6/7 闭合**（余 2 处收口级：V8 少算 1 个编译负例 ⇒ `CTEST_TOTAL` 应 +5；D5 表 2 漏 `utils` + 「补集」表述与 V1 不一致）→ 已修 · critic 第 1 轮 **REJECT**（2 BLOCKER + 2 SHOULD_FIX + 1 NIT：① 允许闭包与 `ch.hpp` 真实闭包矛盾 ② A/B 的「逐字相同 C++ 访问 API」与机制不可同时满足）→ 5 处修补 → critic 第 2 轮复审 **5 项全闭合**（余 1 处措辞对齐）→ 已修 → critic 第 3 轮（**用户批准的预算例外**）**APPROVE_WITH_CONDITIONS · mergeable: yes**（无 BLOCKER；SHOULD_FIX 1 条已吸收：表 2 补 `ast`/`lnode` 反向行；NIT：行数计数）· **评审预算已用尽**
  → 再送 critic ⇒ **审未完不得写成已决**）
- **Date**: 2026-12-25
- **超长自检**: 本 ADR **284 行**（> 250 自检线）⇒ ⇒ 判定为**决策文档**（**非**设计规格）⇒ ⇒ **不拆分**（拆分会切断「决策 / 矩阵 / 判据」的同处可审性）⇒ ⇒ 推导、逐项证据与实施清单在 `.rddf/improvements/stream-component-library-2026-12.md` 与 `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`（§正文三层分离）⇒ ⇒ critic 第 2 轮已明确「行数**不**单列为 BLOCKER」。
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 D1（L0 = 既有 `ch_stream<T>` 及组合子 · **不改语义**）· ADR-091 D3.7（普通 `ch_uint` select 的
  `stream_mux` 行为**回归不变** · safe-select 是**另设**形态）· ADR-099 D4/D7（`include/ch-dev` 的「允许 include /
  禁止 include 边界表 + 专属护栏」= **新库边界范式先例**）· ADR-075 E1（端口 MUST 具名）· ADR-072 D1（产品端口面 = 根组件
  自有 `__io`）· ADR-054（ready 链形态 E）· 主题文档 `docs/architecture/generic-interconnect-architecture.md`
- **关联 change**: `openspec/changes/archive/2026-12-26-stream-component-library-2026-12/`（已归档）
- **AC 映射**: V1→A1 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A8 · V8→A9（V2=探针先行 → `design.md §1` 探针结论，无独立 AC；A2/A7/A10 为 change 侧增补，无 V 对应）
- **审稿指针**: `.rddf/reviews/ADR-100-ch-stream-component-library.md`
- **与既有 ADR 关系**: **不改** ADR-092 D1（L0 语义 · 只在其上新增**视图层**）· **不改** ADR-091（含 D3.7 的普通 select
  行为不变）· **不改** ADR-099（`ch-dev` 边界）· **不改** ADR-072 / ADR-075 / ADR-054 · 与 ADR-094（互连层协议适配器）
  **零交集**（本库**不依赖** `include/interconnect/**`）

---

## 1. 背景与问题

### 1.1 诉求（用户 2026-12-25）

仓外 C++ 用户要**用 C++ 组装自己的 HDL 设计** ⇒ 需要能复用「具名 `__io` 的 Component 形态 stream 组件」。

### 1.2 现状（实测 2026-12-25）

| 形态 | 位置 | 几何 | 消费者 |
|---|---|---|---|
| **functional 组合子** | `include/chlib/stream.h`（`chlib::stream_mux<N,T>` 等 20+ 个） | 泛型（`N` / `T` 模板参） | 库侧 + `examples/stream/*_top.h` + `include/axi4/axi_lite_crossbar.h`（31 处） |
| **Component 包装** | `examples/stream/*_top.h`（5 个：mux 4→1 / demux 1→4 / fork 1→3 / arbiter 4→1 / safe-select 3→1） | **固定**（8 bit payload · 路数写死） | 仅各自的 `tb_*.cpp`（库侧消费者 = 0） |

⇒ ⇒ **空档 = 仓外拿不到「可参数化的 Component 形态」**：要么拷 `examples/stream/stream_mux_top.h` 源码（⇒ 同一语义两个
物理载体 ⇒ 下游各自漂移；先例：`include/axi4/axi4_lite_example_top.h` 曾因此被登记进公开 API 活账的「已移除/改名」节），
要么退回 `chlib` functional 组合子（⇒ 自己重做端口接线 + **ready 方向** ⇒ 正是 ADR-091 D3.7 刚修过的那类坑：
`mux` 上游侧扇出 vs `demux`/`fork` 消费端 ⇒ 上游 vs `arbiter` 含 `any_valid` 门控 vs `safe_select` 的 `sel_ready`
**不含** `sel.valid` 门控）。

### 1.3 问题的精确定位

**不是**「RTL 产品面缺口」（`examples/stream` 5/5 已进产品面，见 `examples/stream/AGENTS.md`）；
**是**「**仓外 C++ 组装**缺一个受支持的库头形式」⇒ ⇒ 范围 = **一个**新库 + **一个** pilot 组件。

### 1.4 ⚠️ 前提订正（本轮 oracle 抓出）

**「`chlib` 目前是纯 functional 库」是错的** —— `include/chlib/` **已有** Component 形态成员：
`include/chlib/pipeline.h:60`（`PipelineStage`）、`:142`（`PipelineStageDual`）、`:297`（`PipelineChain`）、
`include/chlib/onehot.h:53`（`onehot_dec_module`）、`include/chlib/forwarding.h`（`ForwardingUnit`）⇒ ⇒
**本 ADR 的正当理由不是「`chlib` 缺 Component」**，而是：**建立边界一致、协议无关的 stream 视图层产品族**（与
`include/ch-cache` / `include/ch-cpu` / `include/ch-dev` 同族范式：边界表 + 专属护栏 + 仓外可消费），并让**stream 视图**
与其余 `ch::ch_*` 库一样有**受支持的公开入口**。

---

## 2. 决策

### 2.1 **D1** —— 新建独立库 `include/ch-stream/`（ns `ch::ch_stream_component`）；**pilot 仅 1 个组件**

- 目录 `include/ch-stream/` · 命名空间 `ch::ch_stream_component` · 公开类型 `ChStreamMux<N, T>` /
  `ChStreamMuxPorts<N, T>` · **仓外聚合入口** `include/ch-stream.h`（顶层公共头 ⇒ 须登记进公开 API 活账「登记清单」）。
- **pilot = `ChStreamMux<N, T>`** ⇒ 其余 4 个几何（demux / fork / arbiter / safe-select）**不在本决策范围**。
- **不新建** `tests/chlib/test_*.cpp`：`byte_lane` 那种**协议无关工具**的 PHASE GATES 豁免**不适用于本库** —— 本库是
  **chlib 组件** ⇒ ⇒ MUST 按 `include/chlib/AGENTS.md:138` 走「`chlib.h` 聚合头更新 + 测试文件」路径（但本库的
  聚合头是 `include/ch-stream.h`、测试落 `tests/test_ch_stream*.cpp`，见 §5）。

### 2.2 **D2** —— **薄适配器**：**调用面白名单**是零算法的主约束（**不是**依赖集合）

> ⚠️ **订正（本轮 oracle 抓出）**：原表述「拿不到 `interconnect/proto` ⇒ **结构上**无法实现路由/仲裁」**不成立** ——
> `chlib::stream_mux` 的算法本身只依赖 `core` / `chlib`（`include/chlib/stream.h:1101-1154`：pack / `mux<N>` / 归约 /
> ready 扇出）⇒ ⇒ **直接把算法抄进 wrapper 照样能通过依赖护栏** ⇒ ⇒ 依赖集合**只**证明分层与依赖方向，**不**证明零算法。

⇒ ⇒ **零算法由三层证据共同承担**：

| 层 | 手段 | 证明什么 |
|---|---|---|
| ① **依赖护栏** | `scripts/verify_ch_stream_no_forbidden_dep.sh`（禁依赖 + 反向同守 + `.d` 闭包 + `--self-test`） | 分层与依赖方向（**不**证明行为委托） |
| ② **调用面白名单** | pilot 的**行为入口只允许 `chlib::stream_mux`**（`include/chlib/stream.h:1093`）；其余代码**仅限**端口构造与接线（`as_master()` / `<<=` 接线 / `create_ports()`）⇒ ⇒ 任何 `mux<>` / 比较 / 归约 / ready 扇出的**直接调用**都属越界 | **行为委托**（零算法的**主**约束） |
| ③ **评审 + 手推 golden + 针对性变异** | 与 `chlib::stream_mux` 的逐拍等价判据（手推期望 · 非抄仿真输出）+ 「把 wrapper 改成复制实现」的**针对性变异**必红 | 无行为漂移（兜底） |

⇒ ⇒ 即便未来 `chlib` 获得 crossbar 等能力，**也由 ② 白名单约束**，而不是假装目录依赖能证明零算法。

### 2.3 **D3** —— **先锁公开几何**（支持集 `{2,3,4,8}`），**再由探针只选表示机制**

> ⚠️ **订正（本轮 oracle 抓出）**：原表述让 A（泛型 `N>=2`）与 B（`N ∈ {2,4,8}`）作为「同一公开契约的两种实现」⇒
> **二者公开契约不同**（`N` 支持集不同 ⇒ `N>=2` 守卫含义不同）⇒ ⇒ 且 `if constexpr` **不能用于条件声明类成员**
> （B 若落地应是**模板特化**）。

⇒ ⇒ **决策 = 两层分离**：

- **公开契约（ADR 锁定）**：pilot 的路数支持集 = **{2, 3, 4, 8}**（**含一个非 2 次幂** `N=3` ⇒ 越界编码**可测**）
  ⇒ `N` 之外的值属**编译期拒收**（守卫 token，见 D4）⇒ ⇒ **端口名与 C++ 访问 API 均锁为「平铺具名」**
  （端口名 `in{i}_payload` …；C++ 成员**同名**：`io().<inst>.in0_payload` … `io().<inst>.select` ·
  `io().<inst>.out_payload`）⇒ ⇒ 与表示机制**无关**。
- **表示机制（探针后定）**：**形态 A**（**能生成同名平铺成员**的参数化结构 —— 探针验证其端口注册与名前缀可行性）
  **或** **形态 B**（`N ∈ {2,3,4,8}` 的**模板特化** + **显式平铺成员**）⇒ ⇒ 两者 MUST 提供**逐字相同**的 C++ 访问 API
  （**平铺**）⇒ ⇒ ⛔ **禁止**任何**会改变访问形态**的索引暴露（如 `io().<inst>.in[i].payload`）⇒ ⇒
  **探针（change 的第 1 个 task）只决定实现形态，不改变公开契约** ⇒ ⇒ 若 A 失败 ⇒ 回退 B（**B 天生平铺** ⇒ API 不变）
  **且公开支持集不变**（**不是**「回退并缩小 `N`」⇒ 那属公开 API 变更，**必须**回写并复审本 ADR）。
- ⚠️ **零先例登记**：`__io` 内**数组成员的端口注册语义**（成员名注入 / 构造顺序 / 拷贝语义）**仓内零先例** ——
  先例 `axi4::FullMasterPorts`（`include/axi4/stream_interconnect.h:30-73`）与
  `canonical::MemMappedMasterPorts`（`include/interconnect/canonical/mem_mapped.h:172-226`）**只参数化位宽**、成员是
  **固定字段集合**（30 / 32 根直接 `ch_in`/`ch_out`）⇒ ⇒ **不得**把「结构体支持路数参数化」当作已证机制。

### 2.4 **D4** —— 端口面契约（公开承诺）

- 端口名 = **前缀 + 成员名**：`in{i}_payload` / `in{i}_valid` / `in{i}_ready`（`i ∈ [0,N)`）· `select` ·
  `out_payload` / `out_valid` / `out_ready` ⇒ 全部**具名**（ADR-075 E1）。
- **C++ 访问路径 = `io().<inst>.<member>`，且 `<member>` 为**平铺具名**成员**（`in0_payload` … `in{N-1}_ready` ·
  `select` ; `out_payload` / `out_valid` / `out_ready`）⇒ ⇒ **端口名与 C++ 成员名同名同形** ⇒ ⇒
  ⛔ **不是** `io().<inst>.in[i].payload`（索引形态 ⇒ 需额外映射表 ⇒ 增加认知负担，且与
  `examples/stream/stream_mux_top.h:38-59` 的既有**平铺**先例不一致 ⇒ 仓外从示例迁移到库时**写法要改**）
  ⇒ ⇒ `cpp_member` 口径见 `docs/developer_guide/patterns/PORT-NAMING-GUIDE.md` §2；先例
  `include/ch-dev/ch_mem_mapped_ram_slave.h:88,129`。
- **`select`** = `ch_in<ch_uint<compute_idx_width(N)>>`（`include/lnode/literal_ext.h:19-26`：`N=2→1` · `N=3,4→2` ·
  `N=5..8→3`）⇒ ⇒ 它是**必带端口**（`chlib::stream_mux` 的第二入参即 `select`，
  `include/chlib/stream.h:1093-1096`）。
- **越界语义**：`select ∉ [0,N)` ⇒ **`out_valid == 0`** **且** **全部 `in[i]_ready == 0`** ⇒ 依据
  `include/chlib/stream.h:1112-1120`（valid）+ `:1149-1154`（ready）⇒ ⇒ 这是**既有 `chlib` 语义**，本库**原样转出**。
  ⚠️ **仅非 2 次幂存在越界编码**（`N=3` ⇒ `select` 2 位 ⇒ 编码 `3` 越界；`N=2/4/8` 的编码空间**全合法**）⇒ ⇒
  越界判据**必须**取 `N=3`。
- **⚠️ 普通 select 的调用方义务（本库是**非** safe-select Mux）**：ADR-091 D3.7 明文「既有普通 `ch_uint` select 的
  `stream_mux` / `stream_demux` API 与行为**回归不变**」⇒ ⇒ 普通 select 在 stall 期**改变会改路由**（组合语义）⇒ ⇒
  **调用方 MUST** 在 `out_valid && !out_ready` 期间保持 `select` 与**被选中上游**的 `valid` / `payload` 稳定 ⇒ ⇒ 本库
  **不得**擅自加 select 锁存（「修」它是**新增行为**，违反 D2 的零算法 ⇒ safe-select 形态属**另案**）。
- **几何守卫**：本库自带 `static_assert(N >= 2, "ch_stream_component_n_violation: N MUST be >= 2")` **且**
  `static_assert(N == 2 || N == 3 || N == 4 || N == 8, "ch_stream_component_n_violation: N MUST be one of {2,3,4,8}")`
  ⇒ ⚠️ `chlib::stream_mux` **本身无**该断言（只有 `stream_mux_with_select` 有，`include/chlib/stream.h:1275`）⇒ ⇒
  守卫**由本库提供**。⚠️ **为何保留两条**（后者已包含前者）：① `N >= 2` 给出**更早、更通用**的失败信息（未来若放宽
  支持集，集合断言仍留在）；② 防「未来放宽 `{2,3,4,8}` 时**漏改**其中一条」⇒ ⇒ 两条**刻意冗余**。
- **`T` 支持包络（本 pilot 的设计范围，非 `chlib` 的能力边界）**：`ch_uint<N>` / `ch_bool`
  （`stream_payload_traits<T,false>` 走 `ch_width_v<T>`）⇒ ⇒ **本 pilot 未设计** ① `T = bundle` 的**端口展开形态**
  （bundle 成员不会注册为组件 IO ⇒ 顶层端口面会静默失效；仓内 CONVENTIONS 亦明文「顶层不用 bundle struct」）② `T` 位宽
  **> 64**（⚠️ 这是**顶层 Verilator 端口**的 ≤64 位限制，**不是**内部流的普遍限制 —— ADR-092:91-92 明确内部规范流可
  超过 64 位）⇒ ⇒ 两者以**显式 trait + `static_assert` token** 拒收（**不**依赖模板实例化的偶然报错）。
- **无 `rst_n`**：纯组合（`chlib::stream_mux` 无 `ch_reg`）⇒ ⇒ `scripts/verify_rst_n_wiring.sh` 的
  `COMPONENTS_W_RST_N` 与 `.rddf/checks/input-port-required-registry.md` **均不改**。

### 2.5 **D5** —— 依赖边界（**两张表**）

**表 1 · 本库的正向允许 / 禁止**（**denylist-primary** ⇒ 允许集只作**归类**，**不**作闭包穷举）：

| 类别 | 路径 |
|---|---|
| **允许（子目录）** | `include/core/**` · **`include/ast/**`** · **`include/lnode/**`** · `include/bundle/**` · `include/chlib/**` · `include/utils/**` |
| **允许（顶层基础设施头）** | `include/ch.hpp` · `include/component.h`（+ `ch.hpp` 传递所需的**顶层 infra 头**：`device.h` · `module.h` · `traits.h` · `lnode.h` · `logger.h` · `io.h` · `reg.h` · `mem.h` · `operators.h`） |
| **本库禁止** | `include/axi4/**` · `include/interconnect/**`（含 `interconnect.h` 与 `interconnect/proto/**`）· `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**` |

> ⚠️ **为何是 denylist-primary**：基础设施头的**传递闭包会随仓内演进**（实测 `include/ch.hpp:5-20` 现拉入
> `ast/ast_nodes.h` + 9 个顶层 infra 头 ⇒ 而 D4 另需 `include/lnode/literal_ext.h`）⇒ ⇒ 用「闭包**仅含**白名单」
> 的穷举式表述**按字面不可验收**（`ch.hpp` 合法，但其真实闭包同时「不合法」）⇒ ⇒ **判据落在禁止项**（与
> `scripts/verify_ch_dev_no_forbidden_dep.sh` C1 的「禁止特定坏路径」先例同形）⇒ ⇒ 允许集仅用于**归类与登记**。

**表 2 · 其他库对本库的反向禁止**（覆盖**表 1 允许集的每一个成员** + 其余库 ⇒ 与 V1 的反向判据**逐字一致**）：

| 库 | 禁止 include `ch-stream/**` |
|---|---|
| `include/chlib/**` | ✅ 禁（**L0 不得反向依赖新库** · ADR-092 D1） |
| `include/core/**` · `include/bundle/**` · **`include/utils/**`** | ✅ 禁 |
| `include/ast/**` · `include/lnode/**` | ✅ 禁 |
| `include/ch-cache/**` · `include/ch-cpu/**` · `include/ch-dev/**` | ✅ 禁 |
| `include/axi4/**` · `include/interconnect/**` · `include/cpu/**` | ✅ 禁 |

⇒ ⇒ 表 2 的**判定口径 = 表 1 允许集的每个成员 + 其余库，逐个「不得 include `ch-stream/**`」** ⇒ ⇒ 与 V1 的反向
判据（覆盖**全部**允许集成员）**逐字一致**（不写「补集」—— 补集含**未来新增**的库，判据会随目录漂移）。

⇒ ⇒ 专属护栏 `scripts/verify_ch_stream_no_forbidden_dep.sh`（表 1 + 表 2 + `.d` 闭包 + `--self-test`）⇒ 登记 `ci.yml` +
`.rddf/checks/guard-reachability.md` + 根 `AGENTS.md` 护栏索引（照 `ch-cache` / `ch-cpu` / `ch-dev` 三库先例）⇒ ⇒ 边界**从散文
变成机判**（但**只**证分层与依赖方向 ⇒ 零算法另由 D2 的 ②③ 承担）。

### 2.6 **D6** —— 与既有三库的边界（不重叠）

| 库 | 领域 | 接口形态 |
|---|---|---|
| `ch-cache` / `ch-cpu` / `ch-dev` | canonical MemMapped 上的**领域 IP** | `canonical::MemMapped*Ports` |
| **`ch-stream`（本库）** | 原始 ready/valid stream 的**通用 Component 视图层** | 端口结构体 + `ch_stream<T>` 语义 |
| `interconnect` | canonical 事务模型 / 静态交换 / 协议适配 | `canonical::*` + `proto/*/Ports` |

⇒ ⇒ 三者**不重叠**；本库**不依赖** `interconnect`（⇒ 与 ADR-094 零交集）。⚠️ 本库与 `chlib` 内**既有** Component
成员（`PipelineStage` / `onehot_dec_module` / `ForwardingUnit`）**并存**：那些是 `chlib` 的**内部**组件，本库是
**stream 视图层的公开产品族** ⇒ ⇒ 边界靠「本库只做 stream 视图 + 零算法委托」区分。

### 2.7 **D7** —— 公开面登记与仓外可消费

- **顶层公共头 `include/ch-stream.h` MUST 登记**进 `.rddf/checks/public-api-surface.md` 的「登记清单」（该活账明确扫描
  **顶层 `include/*.h`**）⇒ ⇒ 新公开类型（`ChStreamMux` / `ChStreamMuxPorts`）同时登记「新增公开符号」+ `docs/CHANGELOG.md`。
- **example-only 豁免**：按「**实际被判违规的新头逐条登记**」⇒ ⇒ 按 D1 的聚合头形态，**leaf 会被 aggregator 以
  `include/**` 身份消费** ⇒ ⇒ 通常**只需登记 aggregator 一条** ⇒ ⚠️ **把 leaf 也登记反而会触发 R5**（登记项须仍然违规）
  ⇒ ⇒ 实施时**以护栏实际判定为准**（先跑 `verify_example_only_headers.sh` 看哪些被判违规，再登记那些）。
  ⚠️ **豁免不构成移除 / 退役许可**：它只是「库侧消费者 = 0」的**消费者证据记账**；仓内 Zero-Debt 明文「零仓内消费者的
  公开符号**不算** dead code」（根 `AGENTS.md:366`）⇒ ⇒ 不得据此删除任何公开符号。
- **仓外可消费**（本库存在的**全部理由**）⇒ ⇒ 须验证：安装后**仅**用安装树 include（`-I<prefix>/include/cpp-hdl`）
  编译并**运行**一个 consumer TU 成功（见 §5 V7）。

---

## 3. 选项对比表

| 选项 | 结论 | 理由 |
|---|---|---|
| **① 新建独立库 `include/ch-stream/` + 薄包装（调用面白名单）+ 公开几何先锁 + 探针后选表示机制 + pilot 1 个组件** | ✅ **采纳** | 与 `ch-cache`/`ch-cpu`/`ch-dev` 同族范式（边界表 + 专属护栏）⇒ 边界可机判；零算法由**调用面白名单**（主）+ 手推 golden（兜底）承担；**公开契约先锁**⇒ 探针失败不牵动 API |
| ② 放进 `include/chlib/`（新增 Component 形态子集） | ❌ | `chlib` 已是 **L0 公开构造 API**（ADR-092 D1）⇒ 混入独立的 stream 视图层产品族 ⇒ 定位混淆 + 「第二语义层」风险。⚠️ **注**：`chlib` **已有** Component 成员（`PipelineStage` / `onehot_dec_module` / `ForwardingUnit`）⇒ ⇒ ② 的否决**不**基于「chlib 是纯 functional」，而基于**产品族边界**（stream 视图层与 `chlib` 内部组件分工） |
| ③ 不建库，仓外拷 `examples/stream/*_top.h` | ❌ | 回到 oracle 判定的核心关切（**不受支持的库头形式**）；仓内先例 `include/axi4/axi4_lite_example_top.h` → `examples/axi4/` 正是因此进了活账「已移除/改名」节 |
| ④ 把 `examples/stream/*_top.h` 整体下沉进 `include/` | ❌ | 库侧消费者 = 0 ⇒ 撞 `verify_example_only_headers.sh`；且**固定几何** ⇒ 无法参数化 ⇒ 达不到目标 |
| ⑤ 一次性铺全 5 个几何 | ❌ | 端口形态与几何参数化方式只有真实消费者用过一轮才敢定 ⇒ 铺全量 = 把未验证形态放大 5 倍 |
| ⑥ 让 `chlib` 的 functional 组合子一并「Component 化」并让 functional 退成内部 | ❌ | 损害 `chlib` 的通用组合能力（库侧仍有消费者：`include/axi4/axi_lite_crossbar.h` 31 处 ·
`include/interconnect/core/packet_channel_core.h:37`）⇒ ⇒ **否** |

---

## 4. 后果 / 代价

- **正面**: ① 仓外首次拿到**受支持的、可参数化的** Component 形态 stream 组件 ⇒ 「同一语义两个物理载体」在仓外这一侧
  收口；② `chlib` 保持**唯一**行为语义持有者 ⇒ ADR-091 刚收口的接口面**零风险**；③ **依赖方向**由专属护栏**机判**
  （denylist + **行为调用白名单**）⇒ 边界可机判；**零算法**另由**白名单机判**（V1）+ **手推 golden 与针对性变异**（兜底）
  承担 ⇒ 与 `ch-dev` 同等治理强度；④ 「公开几何先锁 + 探针后选表示」把**未验证机制**从设计前提降级为**可失败实验**，
  且**不牵动公开 API** ⇒ ⇒ 机制风险不落在 ADR 承诺里。

- **负面**: ① 库侧消费者 = 0 ⇒ 本库**自身**进 `example-only-headers.tsv` 豁免表 ⇒ ⇒ 该护栏对它**无判别力** ⇒ 靠 §5
  V1/V3 的产物端口表 + 依赖护栏兜底；② 与 `examples/stream/*_top.h` 存在**形态并置**（库侧通用外壳 vs 示例侧具体交付）
  ⇒ ⇒ MUST 有文档明示「后者不是前者的替代」；③ 公开支持集固定为 `{2,3,4,8}` ⇒ 「任意路数」诉求**暂不支持** ⇒ ⇒ 超出
  该集合属**公开 API 变更**（须回写本 ADR 并复审）；④ 端口形态 A/B 的**分歧成本**前移到实施期（探针失败 ⇒ 回退 B ⇒
  形态不同但**契约不变**）；⑤ 新库 = 新公开面 ⇒ 公开面承诺一旦给出即**难撤回** ⇒ ⇒ 故 pilot 先行。
- **风险**: ① 形态 A 探针**失败** ⇒ 回退 B（契约不变 ⇒ 风险可控）；② 薄包装被写成第二份 mux 实现 ⇒ D2 的 **②调用面白名单**
  （主）+ ③手推 golden 与针对性变异（兜底）双层拦截；③ `__io` 内结构体**默认构造**不成立 ⇒ `new (io_storage_) io_type;`
  编译不过（缓解：MUST NSDMI）；④ `verify_port_naming.sh` 对**模板化结构体 / 数组成员结构性失明**
  （`scripts/lib/port_naming.py:206-209,259-270` 只抓**直接** `ch_in/ch_out ident` 成员）⇒ ⇒ 具名端口判据 = **产物端口表**，
  不是该静态护栏；⑤ 仓外路径只有 `-I<prefix>/include/cpp-hdl`（无 `install(EXPORT …)` / `cpphdlConfig.cmake`）⇒ ⇒ 仓外可消费
  **须实测**（V7）；⑥ 调用方误以为普通 select 在 stall 期稳定 ⇒ ⇒ **调用方义务 MUST 写进公开文档 + 判别用例**（V5）。

---

## 5. Verification（前瞻可勾选验收判据）

> **AC 映射**：`openspec/changes/archive/2026-12-26-stream-component-library-2026-12/`（已归档）⇒ V1→A1 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A8 · V8→A9（V2=探针先行 → `design.md §1` 探针结论，无独立 AC；A2/A7/A10 为 change 侧增补）。

- [x] **V1 库 / 边界 / 调用面白名单（可机判）**：`include/ch-stream/` 存在（`ch_stream_mux.h` + `AGENTS.md` 含**两张**依赖表 +
      命名判据）；**剥注释后 include 闭包不得含** 表 1 禁止项（`axi4/` · `interconnect/`（含 `interconnect.h`）· `cpu/` ·
      `ch-cpu/` · `ch-cache/**` · `ch-dev/`）⇒ ⇒ 允许集以 **D5 表 1** 为准（**不**逐字穷举闭包 —— 基础设施头的**传递闭包
      随仓内演进**：实测 `include/ch.hpp:5-20` 拉入 `ast/ast_nodes.h` + 9 个顶层 infra 头 ⇒ 用「仅含白名单」的表述
      **按字面不可验收**）⇒ ⇒ 判据落在**禁止项**（同 `scripts/verify_ch_dev_no_forbidden_dep.sh` C1 形态）；
      **反向**：**D5 表 2 所列库**均不得 include `ch-stream/`（= 表 1 允许集成员 + 其余库；**含 `chlib/**`**）
      登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` 护栏索引；
      ⚠ **行为调用白名单的机判口径**：剥注释后，本库对 `chlib` 的**行为调用符号只允许** `stream_mux` ⇒ ⇒ **显式禁止**
      `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` / `mux<` 等**直接算法符号**与就地归约
      ⇒ ⇒ `--self-test` 的 fixture MUST 塞入 `stream_demux` + 手写 ready 归约 ⇒ 脚本**必红**；仅 `stream_mux` + 端口接线 ⇒
      **绿**（⇒ ⇒ 白名单是**机判**项，非仅评审项）。
- [x] **V2 探针先行**：change 的**第 1 个 task** 是可失败探针（`tests/fixtures/ch_stream_ports/`）⇒ 产出「形态 A 是否
      可行」的**结论**（**逐根端口名** + **C++ 访问写法**（必须是**平铺** `in0_payload` 形态）+ 有无 `unnamed_*`）⇒ 结论**回写**
      本 ADR 与 change design ⇒ 探针失败 ⇒ 回退形态 B（**模板特化 + 显式平铺成员** ⇒ **API 不变**）且**公开支持集
      `{2,3,4,8}` 不变** ⇒ ⇒ **不得**以「回退」为名缩小公开 API ⇒ ⇒ ⚠ **探针是「一次性 task 证据」**（**不注册**为 ctest
      target ⇒ ⇒ **不计入** `CTEST_TOTAL`，见 V8）。 ⇒ 2026-12-28 dated 回写：探针结论（**形态 A 不可行 ⇒ 采用形态 B**）已回写本 ADR（见 `## dated addendum（2026-12-28 · V2 回写 + V7 载体）`）；探针源已退役登记（一次性 task 证据，不在仓内）
- [x] **V3 端口面（产物面 + C++ 访问形态）**：RTL 产物顶层端口表 == 具名期望集（`in0_payload` … `in{N-1}_ready` + `select` +
      `out_payload` / `out_valid` / `out_ready`）⇒ **无** `unnamed_input_N` / `unnamed_output_N`；**且** C++ 访问形态
      == **平铺具名**（`io().<inst>.in0_payload` … `io().<inst>.select` · `io().<inst>.out_payload`）⇒ ⇒ **不是**
      `io().<inst>.in[i].payload`（⇒ ⇒ 端口名与 C++ 成员名**同名同形**，无映射表）。
      ⚠️ 产物端口名按仓内口径 = `top_<成员名>` ⇒ 期望集按**去前缀的根端口名**判定。
      ⚠️ `verify_port_naming.sh` **不覆盖**本库形态 ⇒ 本条是唯一护栏（不得假定静态护栏会拦）。
- [x] **V4 行为等价 + 越界（含 `N=3`）+ 访问形态**：与 `chlib::stream_mux` 在同一组**手推**期望下**逐拍**一致（mux ready 方向 =
      上游侧扇出 `in[i].ready = (select==i) & out_ready`）；**`select ∉ [0,N)` ⇒ `out_valid == 0` 且全部
      `in[i]_ready == 0`**，且越界用例**必须取 `N=3`**（`N=2/4/8` 的编码空间全合法 ⇒ 无越界编码）⇒ 双后端均绿；
      C++ 访问形态 == **平铺**（与 V3 / D4 同判据）；**禁**抄仿真输出作为期望（两后端同源 ⇒ 对同构缺陷结构性失明）。
- [x] **V5 普通 select 的稳定性义务 + 判别用例**：本 pilot 是**非** safe-select Mux ⇒ ⇒ 公开文档 MUST 写明「调用方 MUST 在
      `out_valid && !out_ready` 期间保持 `select` 与**被选中上游**的 `valid` / `payload` 稳定」⇒ ⇒ **判别用例**：stall 期
      改变 `select` ⇒ 输出**按组合语义改选**（⇒ ⇒ 防实现者偷偷加 select 锁存 ⇒ 该用例若观察不到改选 ⇒ 判红）；另在
      「**前提成立**」（调用方保持稳定）时断言 payload/valid 保持。
- [x] **V6 边界与守卫**：`N=2`（`select` 1 位）/ **`N=3`（2 位 · 越界编码）**/ `N=4`（2 位）/ `N=8`（3 位）各 1 个
      `DUAL_BACKEND_TEST_PAIR`；**3 种失败配置 = 3 个独立负例 TU**（`N=1` / `N=5` / `T=int`）⇒ `N=1` 与 `N=5` ⇒ 失败 token =
      `ch_stream_component_n_violation`；`T=int` ⇒ 失败来自**显式 trait / `static_assert`**（非模板实例化的偶然报错）；
      配正例对照 TU 绿；**`T = bundle` 与 `T` 位宽 > 64 列为本 pilot 不支持**（作 Out-of-Scope 声明，**不**暗示 `chlib` 不支持）。
- [x] **V7 仓外可消费（真实嵌套装配）**：`cmake --install build --prefix <prefix>` 后 ⇒ (a) `<prefix>/include/cpp-hdl/ch-stream.h`
      **与** `ch-stream/ch_stream_mux.h` 存在；(b) 以**仅** `-I<prefix>/include/cpp-hdl` 编译并**运行**一个 consumer TU
      （`#include "ch-stream.h"` + 在**父 `Component::describe()` 内**用 `ch::ch_module<ChStreamMux<4, ch_uint<8>>>`
      接线 + 一次 RTL emit / 链接 / 运行）成功；(c) 安装树含其闭包头（`ch.hpp` / `component.h` / `chlib/stream.h` …）
      ⇒ ⇒ 仅语法编译**不足以**覆盖本库最主要的「嵌套装配」诉求。
      ⇒ 2026-12-28：长期载体 = `tests/fixtures/ch_stream_ports/consumer_tu.cpp` + `scripts/verify_downstream_consumer.sh` R7（仅单一 `-I` + 链接 + 运行 ⇒ `RESULT: PASS`；见 `## dated addendum（2026-12-28 · V2 回写 + V7 载体）`）。
- [x] **V8 登记面 / 计数 / 护栏**：`include/ch-stream.h` 登记进公开 API 活账「登记清单」（顶层 `include/*.h` 扫描面）+
      新公开类型登记「新增公开符号」+ `docs/CHANGELOG.md` 一条；example-only **按实际被判违规的新头逐条登记**（⚠ **不**登记被 aggregator 消费的 leaf ⇒ 否则触发 R5）；
      **计数按注册机制推导**：每个编译负例 = **独立** CTest（仓内机制
      `tests/chlib/compile_fail/expect_compile_failure.cmake` 每次只接 **1 个 `SRC` + 1 个 `TOKEN`** ⇒ 3 种失败
      配置 ⇒ **3 个**负例 CTest）⇒ = 主测试 **1** + 编译负例 **3**（`N=1` / `N=5` / `T=int`）+ 正例对照 **1** ⇒
      `CTEST_TOTAL` **+5**（⚠ **探针不注册**为 ctest target ⇒ **不计入**；若实施方改为注册 ⇒ 须在此处**同步 +1** 并
      给出 target 名）· `VERILATOR_E2E_TOTAL` lib **+1** ·
      护栏全绿：`verify_example_only_headers.sh` · `verify_header_self_contained.sh` · `verify_header_odr.sh` ·
      `verify_test_counts.sh` · `verify_hierarchical_p8.sh`（R4② 顶层头登记核对）· `verify_rst_n_wiring.sh`
      （组件清单**未改**）· `verify_public_api_visibility.sh`。

---

## dated addendum（2026-12-28 · V2 回写 + V7 载体 · architect）

> **来源**：`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7.4 P-2（V2 探针结论未回写）· §8.2（安装树长期载体）。
> **性质**：**状态标注 / 结论回写**（不改 D1–D7 决策内容，不改 V3–V8 判据本体）。

### V2 探针结论回写（形态 A 不可行 ⇒ 采用形态 B）

- **结论**：**形态 A（`__io` 内 `std::array<StreamPorts<T>, N>`）不可行 ⇒ 采用形态 B（模板特化 + 显式平铺成员）**。
- **实测**：`__io` 内 `std::array<StreamPorts<T>, N>` 的成员端口名全部是 `top.unnamed_input` /
  `top.unnamed_output`（`ch_logic_in` / `ch_logic_out` 的默认构造名）⇒ 无 `in0_payload` … `in1_ready`
  这类平铺具名端口 ⇒ 断言 `has_name(names, "top_in0_payload")` FAIL。
- **原因**：端口名来自 `ch_logic_in/out(name)` 构造实参；`std::array` 默认构造元素 ⇒ 无法注入逐索引前缀名。
- **回退形态 B（公开契约不变）**：`ChStreamMuxPorts<N, T>` 对 `N ∈ {2,3,4,8}` 做模板特化 + 显式平铺成员；
  公开支持集 `{2,3,4,8}` 与平铺访问面（`io().ports.in0_payload` …）**不变**。
- **结论来源（change 证据）**：`openspec/changes/archive/2026-12-26-stream-component-library-2026-12/design.md` §1（Task 1 探针）。
- **探针源退役登记**：探针源 `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h` 为**一次性 task 证据**
  （**不注册**为 ctest target ⇒ 不计入 `CTEST_TOTAL`，见 V8）⇒ 已不在仓内（git 历史亦无该路径记录）⇒
  **不可复现**；本段即结论的权威回写载体。判别用例在 `tests/test_ch_stream_mux.cpp` 的 `[ch-stream][ports]`（端口面 / 行为判据）。

### V7 安装树载体（consumer TU 长期化）

- `tests/fixtures/ch_stream_ports/consumer_tu.cpp`（V7 的 consumer TU）现由 `scripts/verify_downstream_consumer.sh`
  的 **R7** 调用：`cmake --install` 到临时 prefix 后，**仅** `-I<prefix>/include/cpp-hdl` 编译 + 链接 `libcpphdl.a`
  （+ `LLVM-<major>`）+ 运行 ⇒ 断言 `RESULT: PASS`；`--self-test` M3a 投毒（删安装树 `ch-stream.h`）⇒ R7 必红。
- 手工复现命令见该 fixture 文件头（`c++ -std=c++23 -O2 -I<prefix>/include/cpp-hdl consumer_tu.cpp -L<prefix>/lib -lcpphdl -lLLVM-<major> -o consumer_tu`）。

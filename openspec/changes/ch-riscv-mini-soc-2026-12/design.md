# Design —— `ch-riscv-mini-soc-2026-12`

> **设计权威**：`docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md`（Accepted · 2026-12-23）
> D1/D2/D3/D5/D6/D7/V1/V3/V4/V5/V6/V7（mini 相关部分）+ `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`
> D2/D3/D6/D7（保护面 / 复位前提）。
> **来源**：`.rddf/improvements/ch-riscv-mini-soc-2026-12.md`（approved · 2026-12-23 按 ADR-099 rev.3 回写）。
> **本文只写实现契约**（端口面 / 连接 / 派生逻辑 / 判据落点）；决策与理由留在 ADR，验收判据留在 proposal。

---

## 1. 交付物与依赖方向

| # | 产物 | 落点 | 性质 |
|---|---|---|---|
| D1 | 共享 SoC core | `examples/ch-riscv-soc-common/ch_riscv_soc_core.h` | **全仓唯一一份** SoC 组装定义 |
| D2 | ip_block helper | `examples/ch-riscv-soc-common/ch_riscv_soc_ip_block.h` | 内部 helper（**不是**产品 ⇒ 不进 ADR-077 D4′ 枚举） |
| D3 | cache 接缝（mini 变体） | `examples/ch-riscv-soc-common/ch_soc_direct_path.h` | 字段逐字直通组件（`ChSocDirectPath`） |
| D4 | 协议薄 wrapper ×2 | `examples/ch-riscv-soc-common/ch_riscv_soc_axi4_lite_wrapper.h`<br>`examples/ch-riscv-soc-common/ch_riscv_soc_apb_wrapper.h` | 只含 adapter + 错误门 + 顶层协议引脚 |
| D5 | 协议 wrapper 组件判据 | `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` | Catch2 · 注册 CTest · **双后端**（`verilator_e2e`） |
| D6 | mini SoC 顶层 | `examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h` | 根 `ChRiscvMiniSocTop`（**无 main**） |
| D7 | mini SoC 激励驱动 | `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` | **含 main**（`CH_TRACKED_EXAMPLE_TARGETS`） |
| D8 | 结构护栏（唯一 owner） | `scripts/verify_ch_riscv_soc_structure.sh` | 主 + `--self-test`（正反例投毒） |

**依赖方向**（单向，无环）：

```
ch-cpu（核 + bridge） ──┐
                        ├──► examples/ch-riscv-soc-common/**（组装层）──► examples/ch-riscv-mini-soc/**
ch-dev（s0/s1 片上从端）─┤
interconnect（core+adapter）┘
```

- 组装层 MUST NOT 反向污染库层：`include/{ch-cpu,ch-dev,interconnect,ch-cache}/**` **零改动**。
- `examples/ch-riscv-soc-common/` **不建 `src/` 子目录**（避 `verify_no_duplicate_rv32i_headers.sh` C1b）。
- 两个示例以**相对 include** 引入共享 core（先例 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`）。

---

## 2. 端口组方向约定（读图前提）

canonical / 协议端口组是**镜像视图**：端口组按**对端角色**命名，方向按**持有者视角**。

| 端口组 | 持有者在本链路中的角色 | 请求面 | 应答面 |
|---|---|---|---|
| `canonical::MemMappedMasterPorts` | **从端** | `rd_req_*` = `ch_in`（收） | `rd_beat_*` = `ch_out`（发） |
| `canonical::MemMappedSlavePorts` | **主端** | `rd_req_*` = `ch_out`（发） | `rd_beat_*` = `ch_in`（收） |
| `Axi4LiteSlavePorts` / `ApbSlavePorts` | AXI/APB **主端** | 请求 = `ch_out` | 应答 = `ch_in` |

依据：ADR-099 `:100`（方向命名易反接，代码事实）+ `include/interconnect/canonical/mem_mapped.h:173-206 / 229-262`
+ `include/interconnect/proto/axi4_lite/axi4_lite_ports.h`（`Axi4LiteSlavePorts.awvalid` = `ch_out`）。

**接缝端口面（ADR-099 D3 钉死 · 与 `ChStream*Cache` 逐字同型）**：

```
up   = canonical::MemMappedMasterPorts<AW,IDW,DW,SW>   // 收请求 / 发响应
down = canonical::MemMappedSlavePorts<AW,IDW,DW,SW>   // 发请求 / 收响应
rst_n = ch_in<ch_bool>                                // 根级
```

⇒ `ChSocDirectPath` 的 `__io` MUST 与 `include/ch-cache/ch_stream_d_cache.h:94-100` **逐字同型**
（`rst_n` + `up_` + `down_` 三项，顺序与前缀一致）。

---

## 3. 拓扑与连接

### 3.1 组装路径（ADR-099 D1「`core → bridge → (cache) → fabric → 从口`」）

```
ChCpuCoreT<Rv32iIsa, 32, 1, 32, 4>                     核
  ├─ i_a/i_r ─────────► ChCpuMemBridge<32,1,32,4,false>（I 腿 · 只读 · 无 DW 口）
  │                        └─ fabric_ ─► ILegSeam(ChSocDirectPath) ─► MemMappedCore.m[0]
  └─ d_a/d_dw/d_r ─────► ChCpuMemBridge<32,1,32,4,true> （D 腿 · 可写）
                           └─ fabric_ ─► DLegSeam(ChSocDirectPath) ─► MemMappedCore.m[1]

MemMappedCore<M=2, S=3, AW=32, IDW=1, DW=32, SW=4, WinMap>
  s[0] ─► ChMemMappedRamSlave<32,1,32,4, 32768, 0x8000'0000, 0x0002'0000>   （片上 RAM）
  s[1] ─► ChMemMappedRegBlock<32,1,32,4, ChDevBasicRegSpec<0x1000'0000, 0x1000>>
  s[2] ─► 共享 core 的 canonical 主端侧接口 ─► 协议薄 wrapper ─► 顶层协议引脚
```

### 3.2 逐链路连接表

| # | 链路 | 驱动方 | 接收方 | 端口组 |
|---|---|---|---|---|
| L1 | 核 I 腿请求 | `core.i_a` | `i_bridge.a_in` | CPU profile（`StreamInPorts<PA>`） |
| L2 | 核 I 腿应答 | `i_bridge.r_out` | `core.i_r` | CPU profile（`StreamOutPorts<PR>`） |
| L3 | 核 D 腿请求 | `core.d_a` | `d_bridge.a_in` | CPU profile |
| L4 | 核 D 腿数据 | `core.d_dw` | `d_bridge.dw.dw_in` | CPU profile（**仅 D 腿有 DW 口**） |
| L5 | 核 D 腿应答 | `d_bridge.r_out` | `core.d_r` | CPU profile |
| L6 | I 腿 → 接缝 | `i_bridge.fabric_` | `ILegSeam.up` | `MemMappedSlavePorts` → `MemMappedMasterPorts` |
| L7 | I 接缝 → fabric | `ILegSeam.down` | `MemMappedCore.m[0]` | `MemMappedSlavePorts` → MSig |
| L8 | D 腿 → 接缝 | `d_bridge.fabric_` | `DLegSeam.up` | 同 L6 |
| L9 | D 接缝 → fabric | `DLegSeam.down` | `MemMappedCore.m[1]` | 同 L7 |
| L10 | fabric → s0 | `MemMappedCore.s[0]` | `ram.up` | SSig → `MemMappedMasterPorts` |
| L11 | fabric → s1 | `MemMappedCore.s[1]` | `regblk.up` | 同 L10 |
| L12 | fabric → s2 | `MemMappedCore.s[2]` | wrapper 的 canonical 侧 | `MemMappedSlavePorts` → `MemMappedMasterPorts` |
| L13 | s2 → 外部设备 | wrapper（AXI/APB master） | 外部从端 | `Axi4LiteSlavePorts` / `ApbSlavePorts`（请求 `ch_out`） |
| L14 | 装载 | 根 `prog_*` | `ram.direct_we/addr/data` | 根级 in（绝对字节地址） |
| L15 | tohost 观测 | `ram.wr_obs_*` | 装配层 → 根 `obs_tohost_*` | 根级 out（单拍脉冲） |
| L16 | 复位 | 根 `rst_n` | 核 / 两桥 / 两接缝 / fabric / s0 / s1 / wrapper / **外部从端** | 根级 `ch_in<ch_bool>`（系统级） |

### 3.3 窗口表与地址几何

| 从口 | base | size | 下游 | 容量约束 |
|---|---|---|---|---|
| s0 | `0x8000_0000` | `0x0002_0000`（128 KiB） | 片上 RAM 从端 | `Words * (DW/8) == WindowSize` ⇒ `Words = 32768` |
| s1 | `0x1000_0000` | `0x0000_1000`（4 KiB） | 片上 MMIO 寄存器块 | `ChRegSpec` 窗口 + 4B 对齐偏移 |
| s2 | `0x4000_0000` | `0x1000_0000`（256 MiB） | 对外扩展窗口 | 对外窗口（SoC 作主端） |

- 三个窗口 MUST 两两不重叠；`WindowTable` 的窗口数 MUST == 从口数（`N == S == 3`）⇒ 编译期 `static_assert`。
- s0 覆盖取指 `0x8000_0000` 与 D/`tohost` `0x8001_0000`；镜像装载落 s0。
- canonical 事务面：单拍全宽（`size = log2(SW) = 2` · `len = 0` · `burst = INCR` · `last = 1`）· `IDW = 1`。

---

## 4. 端口面

### 4.1 共享 SoC core（D2）

```
ChRiscvSocCore<ILegSeam, DLegSeam>          // ILegSeam / DLegSeam = 接缝组件类型
__io(
    ch_in<ch_bool> rst_n{"rst_n"};                                   // 根级
    // 装载口（绝对字节地址 · 4B 对齐 · 仅全字写 · 仅 rst_n==0 有效）
    ch_in<ch_bool> prog_we{"prog_we"};
    ch_in<ch_uint<32>> prog_addr{"prog_addr"};
    ch_in<ch_uint<32>> prog_data{"prog_data"};
    // 对外扩展窗口的 canonical 主端侧接口（发请求 / 收响应）
    canonical::MemMappedSlavePorts<32, 1, 32, 4> s2{"s2_"};
    // 根自有观测聚合（SoC 自有量 · 非核内信号直通）
    ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
    ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
    ch_out<ch_bool> obs_data_err{"obs_data_err"};
    ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
    ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
    ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
    ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
)
```

**边界纪律**：共享 core MUST NOT 出现任何 L2 adapter 类型名；MUST NOT include `include/ch-cache/**`
（mini 档无 cache）；MUST NOT 知道协议字段。

### 4.2 cache 接缝（mini 变体，D3）

```
ChSocDirectPath<AW, IDW, DW, SW>
__io(
    ch_in<ch_bool> rst_n{"rst_n"};
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};     // 收请求 / 发响应
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> down{"down_"};  // 发请求 / 收响应
)
```

行为：**字段逐字直通**（含 `valid` / `ready` / 全部 payload）⇒ **不改写任何 canonical 字段**；
`rst_n` 只做**组合透传**（不产生状态）⇒ 与 `ChStream*Cache` 的端口面逐字同型 ⇒ full 档换实参即可。

### 4.3 协议薄 wrapper（D4）

```
ChRiscvSocAxi4LiteWrapper                      // ChRiscvSocApbWrapper 同形
__io(
    ch_in<ch_bool> rst_n{"rst_n"};                                   // 根级
    canonical::MemMappedMasterPorts<32, 1, 32, 4> core_side{"core_"};  // 请求入 / 应答出
    Axi4LiteSlavePorts<32, 32, 4> axi{"axi_"};                        // 协议引脚：请求出 / 应答入
)
```

内部接线（AXI4-Lite；APB 同形，换 `ApbAdapter` + `ApbSlavePorts`）：

```
LAdapter::slave_in(io().axi, sraw);              // 外部应答 → canonical 应答
sgate.prepare(score, sraw);                      // MemMappedSlaveErrGate：拦 len!=0 / size 不匹配
// canonical 请求面 ← io().core_side（请求入）
sgate.wire(score, bad_rd, bad_wr);
sgate.post(score, sout, bad_rd, bad_wr);         // 出 canonical 应答（非法 ⇒ SlaveErr）
LAdapter::slave_out(io().axi, sout);             // canonical 请求 → 协议请求（外发）
// io().core_side 应答面 ← sout
```

- `MemMappedSlaveErrGate` MUST 位于「canonical 从端输入 ↔ 协议适配器」之间 ⇒ **只作用于 s2**，
  MUST NOT 触及 s0 / s1。
- per-protocol `IDW` MUST 与 adapter canonical 类型一致（AXI4-Lite / APB ⇒ `IDW = 1`）⇒
  装配处 `static_assert`（固定诊断 token）。
- wrapper MUST NOT 实例化核 / fabric / cache（经共享 core 间接持有允许）。

### 4.4 SoC 根（D6）

```
ChRiscvMiniSocTop
__io(
    ch_in<ch_bool> rst_n{"rst_n"};              // 根级系统复位（含 s2 外部从端）
    ch_in<ch_bool> prog_we{"prog_we"};          // 装载口 3 根
    ch_in<ch_uint<32>> prog_addr{"prog_addr"};
    ch_in<ch_uint<32>> prog_data{"prog_data"};
    // 根自有观测 7 根（SoC 自有量）
    ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
    ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
    ch_out<ch_bool> obs_data_err{"obs_data_err"};
    ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
    ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
    ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
    ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
    // 对外扩展窗口协议引脚（SoC 作 AXI4-Lite 主端 ⇒ 请求 ch_out）
    Axi4LiteSlavePorts<32, 32, 4> axi{"axi_"};
)
```

⇒ **HDL `__io` = 32 根**（`rst_n` 1 + `prog_*` 3 + 观测 7 + AXI 21）；
⇒ **产品端口面 = 34 根** = 框架 2（`default_clock` / `default_reset`，codegen 框架层）+ 上述 32
（ADR-099 D1）。

---

## 5. 装配层派生逻辑（4 条 · 根自有量的来源）

### 5.1 装载门控（`prog_*` → `ram.direct_*`）

```
direct_we   = prog_we & !rst_n            // 唯一新增门控：仅复位低有效期间生效
direct_addr = prog_addr                   // 绝对字节地址
direct_data = prog_data
```

- **未对齐 / 不落 s0 窗口** ⇒ 由 `ChMemMappedRamSlave` 的 direct 写口判据兜底（不写、不报错、不产生副作用）。
- `rst_n == 1` 时 `prog_we` **无效果**（门控在装配层 ⇒ 天然排除「装载与 fabric 并发访问同一 RAM」）。
- **direct 写不产生 `wr_obs_*`** ⇒ 装载不会误触发 tohost。

### 5.2 tohost 判定（装配层 · `ram.wr_obs_*` → 根 `obs_tohost_*`）

```
hit = wr_obs_valid & (wr_obs_addr == 0x8001_0000)
obs_tohost_valid = hit                        // 单拍脉冲（非粘滞）
obs_tohost_addr  = wr_obs_addr               // 命中拍透出
obs_tohost_data  = wr_obs_data               // 该次写数据整字
```

- **读不触发**（`wr_obs_*` 只描述总线写）· **未对齐不触发**（设备侧拒收即无提交）· **部分写触发**。
- 负向对照：把 tohost 期望值改成 3 ⇒ 判据 MUST 转红。

### 5.3 退休计数（核 `obs_instret` → 根 `obs_retire_count`）

```
delta = obs_instret_now - prev_instret        // 拍间差分（SoC 自持 prev_instret）
obs_retire_count <= obs_retire_count + delta   // 累加（单调不减）
prev_instret     <= obs_instret_now
```

⇒ **不新增核输出**、不改 ADR-096/097 契约面；`rst_n == 0` 时 `prev_instret` 与计数值清零。

### 5.4 粘滞错误态（核 / 桥错误信号 → 根 `obs_*_err`）

| 根口 | 源 | 置位 | 清除 |
|---|---|---|---|
| `obs_fetch_err` | 核 `fetch_err` | 该源本拍报错 | **仅** `rst_n` |
| `obs_data_err` | 核 `data_err` | 该源本拍报错 | **仅** `rst_n` |
| `obs_opcode_err` | 核 `opcode_err` **OR** 两腿 bridge 的 `opcode_err` | 该源本拍报错 | **仅** `rst_n` |

⇒ SoC 自有粘滞态（**非**核内信号组合直通）⇒ 合 ADR-077 D1「≥2 个随激励变化的根自有观测量」。

---

## 6. 判据矩阵（AC ↔ 落点）

| AC | 判据落点 | 形态 |
|---|---|---|
| A1 | `scripts/verify_ch_riscv_soc_structure.sh`（主 + `--self-test`） | 结构护栏（6 条断言 + 投毒） |
| A2 | `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` | Catch2 · **双后端**（`verilator_e2e`）· 单读写 smoke + `SB`/`SH` 读回 + 邻字节保持 + ID 回绕 |
| A3 | `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` | 官方 riscv-tests 固定 12 子集（片上 RAM 路径）+ 手推微程序 + 负向对照（tohost=3）· 输出 `RESULT: checks=N fails=0` |
| A4 | 同 A3（复位场景用例） | 在途事务被复位放弃后首笔事务正确 · 外部从端复位后不补送旧响应 · `rst_n=0` 期间观测口稳定 |
| A5 | 同 A1（护栏 ⑥ + 命名扫描） | 路径只有 `core → bridge → fabric`；无 InstructionBuffer / StoreBuffer / 直通壳名号 |
| A6 | 登记面（`examples/CMakeLists.txt` · `.non-product-lines` · `.rddf/checks/**` · 根 `AGENTS.md` 锚点） | 守恒型护栏全绿 |
| A7 | `test_ch_riscv_soc_protocols.cpp` 的双后端 parity + 计数锚点同步 | `verilator_e2e` 标签 + 锚点实增 |
| A8 | 全量护栏批 + 保护面零 diff | `git diff --name-only` 对 ADR-098 D6 清单核对 |

**官方镜像固定子集（12）**：`rv32ui-p-simple` / `add` / `beq` / `jal` / `lb` / `lh` / `lw` / `sb` / `sh` /
`sw` / `ld_st` / `st_ld`（复用 `examples/riscv-mini/tests/riscv-tests/images/`）。

---

## 7. 结构护栏（`scripts/verify_ch_riscv_soc_structure.sh` · 唯一 owner）

| # | 断言 | 投毒（自证判别力） |
|---|---|---|
| ① | ch-riscv 目录集内 `MemMappedCore<` **命中总数 == 1** 且实参为 `<2,3,...>` | 复制一份 fabric 实例化 ⇒ 必红 |
| ② | 协议薄 wrapper 内无核 / fabric / cache 的**直接实例化** | 在 wrapper 里加一行 `ch_module<...>` ⇒ 必红 |
| ③ | 共享 core 内不出现任何 L2 adapter 类型名 | 在共享 core 里写 `Axi4LiteAdapter` ⇒ 必红 |
| ④ | 共享 core 头不 include `include/ch-cache/**` | 加一行 include ⇒ 必红 |
| ⑤ | 两个产品顶层头的共享 core 实例化段差异只落在三项白名单内，且三窗口 base/size **逐字相同** | 在 full 顶层加一个白名单外实参 / 改一个窗口大小 ⇒ 必红 |
| ⑥ | `examples/ch-riscv-soc-common/` 无 `src/` | 建 `src/` ⇒ 必红 |

- 扫描 MUST **剥注释与字符串**（避免注释里的类型名造成假阳性 / 假阴性）。
- 护栏 MUST 登记 `ci.yml`（主 + `--self-test`）· `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md §护栏索引`。

---

## 8. 护栏 / 登记对应

| 义务 | 载体 |
|---|---|
| 结构判据（6 条） | `scripts/verify_ch_riscv_soc_structure.sh`（**新建** · 唯一 owner） |
| emit smoke | **扩展**既有 `scripts/verify_examples_ch_cpu_emit.sh`（唯一 owner · 登记 TB 列表 + `--self-test`）—— **不新造第二脚本** |
| ch-cpu 零依赖 | 扩展 `scripts/verify_ch_cpu_no_cpu_dep.sh` 的扫描面至 `examples/ch-riscv-soc-common/**` + `examples/ch-riscv-mini-soc/**` + 新 `.d` 目标（含 `--self-test`） |
| 示例登记 | `examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS` + 新 target）· `examples/.non-product-lines`（两行）· `.rddf/checks/examples-rtl-sim-targets.tsv`（`kind=soc` 桶 +1 行 ⇒ `REGISTERED_SOC` 2 → 4）· `.rddf/checks/examples-rtl-sim-exclusions.tsv`（**不进**）· `.rddf/checks/runtime-budget-registry.tsv`（镜像子集实测行） |
| ADR-077 D4′ | SoC 级根枚举同步增 `ChRiscvMiniSocTop`（与覆盖表**逐字一致** ⇒ 同一断言内比对） |
| 计数锚点 | 根 `AGENTS.md`：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `examples 的 main() 程序` |
| 端口/命名 | `verify_port_naming.sh` · `verify_component_naming.sh` · `verify_rst_n_wiring.sh`（SoC 顶层行）· `verify_input_port_required_registry.sh`（SoC 顶层 + 带 `rst_n` 的 wrapper 行） |
| 文档链接 | `verify_docs_links.sh` |

---

## 9. 已知边界与风险

| # | 边界 / 风险 | 处置 |
|---|---|---|
| 1 | SoC 端到端**首期单后端**（解释器） | 继承 ADR-096 D5 L5 ⇒ 显式登记残余风险（A7） |
| 2 | 合计单 outstanding ⇒ I 读 / D 写在设备处串行化 | 性能非目标（ADR-099 §4 已声明） |
| 3 | 共享 core 的 `__io` 暴露 canonical 端口组 ⇒ 顶层连线 ~40 字段 | 沿用仓内先例（`examples/riscv-soc/src/rv32i_soc_top.h:180-195`） |
| 4 | 「两后端一致」**不能**当正确性证据 | 期望值 MUST 手推（禁抄仿真输出） |
| 5 | 官方镜像子集期望值需手推 | 复用既有 `images/`，断言按 ISA 语义手推 |
| 6 | `IDW = 1` 协议（AXI4-Lite / APB）无 ID 路径 | bridge 侧 tag 回填 + 回绕用例（A2） |
| 7 | direct 写 × 总线写并发 | 装配层 MUST 保证不重叠（§5.1 门控） |
| 8 | 新增 `main()` 程序影响计数锚点 | 同批同步根 `AGENTS.md` + `verify_agents_size.sh` |
| 9 | 保护面零改动 | `include/{ch-cpu,ch-dev,interconnect,ch-cache,cpu,axi4,chlib,core,bundle,utils}/**` · `src/**` · 既有 examples |

**非承诺**：多 outstanding / burst / 预取 / 写回 / 中断 / MRET / CLINT / 窄读 / 一致性 / DMA 主端 /
CPU-only 复位 / 按协议分叉的官方镜像端到端 / 其余 8 个组件级协议变体（归 `ch-riscv-soc-multiprotocol-2026-12`）/
full 档与 cache 接缝实参（归 `ch-riscv-full-soc-2026-12`）。

---

## 10. 实施批次（→ `.rddf/plans/ch-riscv-mini-soc-2026-12.md`）

| 批 | 内容 | AC |
|---|---|---|
| B1 | 骨架 + `ChSocDirectPath` + 窗口表 + 共享 core + ip_block（**纯组件层**） | A1(部分) · A5 |
| B2 | 协议薄 wrapper ×2 + 组件级双后端判据 | A2 · A7(部分) |
| B3 | SoC 顶层 + TB + 官方镜像子集 + 观测/装载/tohost 判据 | A3 · A4 |
| B4 | 结构护栏（新建 + `--self-test`）+ 扫描面扩展 | A1 · A8(部分) |
| B5 | 登记面 + 计数锚点 + ADR dated 修订 + 全量护栏批 | A6 · A8 |

**ADR dated 修订（本 change 认领 · Amends ②③④⑤ + ADR-077 D4′）**：ADR-098 的 D2 组装顺序 / D3 拓扑句 /
D6 保护面 / V4 观察口 / V5 端到端面 —— 均为**已签批 ADR 的 dated 修订**（非保护面源码改动）；
含实质变更者 MUST NOT 标「无决策变更」。**Amends ① 与 ⑦ 归 `ch-riscv-soc-product-shape-2026-12`**（已归档）。

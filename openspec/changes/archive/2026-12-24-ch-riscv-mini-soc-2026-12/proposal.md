# ch-riscv-mini-soc-2026-12

**ac_sharing**: full
**source_improvement**: ch-riscv-mini-soc-2026-12
**siblings**: []

## Why

- ch-cpu 核目前只有 `examples/ch-riscv-mini`（core + `ChCpuAdapter` → 平铺 A/DW/R 端口 → TB slave），
  没有接入 `include/interconnect` 的 L1/L2 与任何真实协议适配器。
- ADR-098 D3 要求先以 mini（无 cache）打通「核 + bridge + MemMappedCore + L2 adapter → 真实协议引脚」；
  共享 SoC core 落点 `examples/ch-riscv-soc-common/` 让 full 档复用同一定义，不复制 SoC/核。
- AXI4-Lite（无 ID 路径）与 APB（共享总线两相）是最能暴露桥/适配器集成缺陷的两个参考协议。

- **ADR-099 D1（权威 · 取代 ADR-098 D3 的拓扑与落点描述）**：`ch-riscv-mini-soc`（最小档）= **闭合单芯片 + 1 个对外扩展窗口**：`ChCpuCoreT` + 每腿 `ChCpuMemBridge` + **cache 接缝（每腿一个组件实例 · mini = `ChSocDirectPath` 直通）** + `MemMappedCore<M=2, S=3>` + **s0 片上 RAM 从端（`ChMemMappedRamSlave`）+ s1 片上 MMIO 寄存器块（`ChMemMappedRegBlock`）** + **s2 对外扩展窗口（协议薄 wrapper + L2 adapter + 顶层 `XxxSlavePorts`）**；**无 cache**；与 full 档共享**同一** SoC core 定义。
- **ADR-099 展开规格（回写面 · 5 项 · 硬条目，不得只引用编号）**：
  1. **产品面协议仅 AXI4-Lite**；9 协议 = **1 产品面（AXI4-Lite）+ 8 组件级变体（APB / AXI4-Full / WB×2 / AHB-Lite / Avalon-MM / TL-UL / TL-UH）**，且**组件级变体只作用于 s2**。
  2. **AHB-Lite 能力门只作用于 s2**（在 AHB-Lite 变体的协议薄 wrapper 内、canonical 从端输入与 `AhbLiteAdapter` 之间）⇒ **不得触及 s0 / s1 的片上设备**。
  3. **系统级复位含 s2 的外部从端**（ADR-098 D7 继承）：SoC 顶层 `rst_n` = 系统级同步复位 ⇒ SoC 内全部组件**与 s2 的外部从端共享同一 `rst_n`**；复位时全部端点放弃在途事务；**外部从端不得在复位后补送旧响应**；**CPU-only 复位不在契约内**。
  4. **根自有观测口语义**：`obs_retire_count` = 核 `obs_instret` 的**拍间差分**累计；3 个 `obs_*_err` = **粘滞**（清除**仅由 `rst_n`**）；`obs_tohost_valid` = **单拍脉冲**（非粘滞）。
  5. **`prog_*` 细则**：绝对字节地址 · MUST 4B 对齐 · 仅全字写（无 `wstrb`）· **仅 `rst_n == 0` 有效** · 未对齐 / 不落 s0 / `rst_n == 1` ⇒ **无效果**（不写、不报错、不产生副作用、不产生 tohost 事件）⇒ ⇒ 天然排除「装载与 fabric 并发访问同一 RAM」。
- **拓扑（本 change · ADR-099 D1）**：`WindowTable` 要求窗口数 == 从口数（S）⇒ **本 change 固定 `S=3`**：

  | 从口 | 窗口（base / size） | 下游 |
  |---|---|---|
  | **s0** | `0x8000_0000` / `0x0002_0000` | **片上 RAM 从端**（`ChMemMappedRamSlave` · 库归 `ch-riscv-soc-product-shape-2026-12`） |
  | **s1** | `0x1000_0000` / `0x0000_1000` | **片上 MMIO 寄存器块**（`ChMemMappedRegBlock`） |
  | **s2** | `0x4000_0000` / `0x1000_0000` | **对外扩展窗口** → 协议薄 wrapper 的 L2 adapter + 顶层 `XxxSlavePorts`（SoC 作主端） |

  ⇒ **L2 adapter 只在协议薄 wrapper**（共享 core **只暴露 s2 的 canonical 主端侧接口** ⇒ 「唯一共享 core」范围可判）；**每从口各自拥有自己的下游**（s0/s1 = 内部设备 · s2 = 对外协议引脚）。
- **共享 SoC core 落点（钉死）**：唯一的共享 SoC core 头放 **`examples/ch-riscv-soc-common/`**
  （非产品线目录，登记 `examples/.non-product-lines`；**不建 `src/` 子目录**以避开
  `verify_no_duplicate_rv32i_headers.sh` C1b）；它是唯一同时认识 ch-cpu/ch-cache/interconnect 的组装层；
  两示例以相对 include（先例 `examples/riscv-full-soc/src/rv32i_full_soc_top.h` include
  `../../riscv-soc/src/soc_trace_counter.h`）或 CMake include 路径引入；**不建 `include/` 新库目录**
  （避免落进 `verify_example_only_headers.sh` 的公开面语义）。mini/full 两示例各自只含协议薄 wrapper
  （同参实例化 adapter + 顶层端口）+ TB，不复制 SoC core。
- **参数面（per-protocol）**：共享 SoC core（`ch-cpu` 核 + 同参 bridge/`MemMappedCore`）以
  `ChCpuCoreT<Rv32iIsa, AW, IDW, DW, SW>` 与同参组件实例化；薄 wrapper 内 adapter 亦按同一组
  `AW/IDW/DW/SW` 实例化；`IDW` 取所接协议 canonical IDW（AXI4-Lite/APB/WB×2/AHB-Lite/Avalon=1；
  AXI4-Full/TL-UL/TL-UH=4）；装配处 `static_assert` 类型一致；`AW=32, DW=32, SW=4`；`IDW=1` 变体须补
  tag 回绕（正常事务 2 值循环）用例；首期协议全为单拍全宽（`size=log2(SW)`、`len=0`、`burst=INCR`）。
- **顶层端口**：SoC 对外协议引脚 = `XxxSlavePorts`（宿主驱动外部从端：`awvalid` 等 `ch_out`），经对应
  L2 adapter 的 `slave_in`/`slave_out` + `MemMappedSlaveErrGate` 接 `MemMappedCore` 的 **s2 从口**；顶层端口平铺
  （ADR-042 D5）、`rst_n` 根级；共享 SoC core 只暴露 canonical MemMapped 边界（**不含任何协议分支/协议字段**）。
  多协议 = 共享 SoC core + 每协议薄 wrapper（只实例化对应协议 adapter + 顶层端口）。
- **首期协议交付面（ADR-099 D1 + D6 · 取代「AXI4-Lite/APB 双参考协议端到端」）**：**产品面协议固定为 AXI4-Lite**（无 ID 路径 · canonical IDW=1）⇒ 本 change 交付 **AXI4-Lite** 薄 wrapper（产品级）+ **APB** 薄 wrapper（**组件级变体**）；**官方 riscv-tests 端到端改跑「片上 RAM 路径」（协议无关）** ⇒ AXI4-Lite / APB **不再承载官方镜像端到端**；其余 7 协议薄 wrapper 归 `ch-riscv-soc-multiprotocol-2026-12`（**8 个组件级变体** · 官方镜像端到端为显式登记延后项）。
- **D7 系统复位契约**：SoC 顶层 `rst_n` = 系统级同步复位；SoC 内组件与**外部协议从端**共享同一 `rst_n`
  （示例 TB 的从端模型与 SoC 共接并被复位）；复位时全部端点放弃在途事务，外部从端不得复位后补送旧响应；
  SoC 级 **CPU-only 复位**（fabric/外部从端不复位保留在途）不在契约内。
- **D4 首期无额外缓冲**：组装路径固定 `core → bridge → fabric`；不新增 InstructionBuffer / StoreBuffer /
  直通 shim。
- **D6 保护面**：不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
  `include/core/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、ADR-092..097 正文。
- **根自有观测口（ADR-099 D5 · 取代 ADR-098 D3 的 `obs_pc`/`obs_instret` 直通）**：**不得**把核的 `dbg_*`/`obs_*` 上抬为根端口（ADR-077 D1）⇒ 顶层根自有观测口 = `obs_retire_count`（**SoC 层计数** = 核 `obs_instret` 的**拍间差分**累计 · 单调不减）+ `obs_fetch_err` / `obs_data_err` / `obs_opcode_err`（**SoC 自有粘滞错误态**：置位 = 对应源本拍报错；**清除仅由 `rst_n`**）+ `obs_tohost_valid` / `obs_tohost_addr` / `obs_tohost_data`（**单拍脉冲** · 非粘滞）⇒ 满足 ADR-077 D1 的「≥2 个随激励变化的根自有观测量」。
- **tohost 观测口径（ADR-099 D5）**：命中 = **写**且地址 == `0x8001_0000`（绝对字节地址 · 字对齐）⇒ 数据取该次写的 `wr_obs_data`（整字）⇒ **读不触发**；**部分写触发**；**未对齐不触发**；判定落在**装配层**（消费 s0 RAM slave 的 `wr_obs_*`）⇒ **不再由「外部 RAM 从端」观测**；负向对照（如 tohost=3）须有判别用例。
- **结构判据（因既有 `verify_interconnect_protocol_isolation.sh` 不扫 examples）**：全仓仅一个共享 SoC core
  定义（mini/full 仅由模板参数/配置区分 cache 有无）；每个协议薄 wrapper 内不得实例化 `ChCpuCore` /
  `MemMappedCore` / cache，只含对应协议 adapter + 顶层端口；须新增/扩展护栏或测试（覆盖 examples）并带
  正反例投毒。
- **设计前置（已钉死，builder 不再重开）**：
  - **cache 接缝（ADR-099 D3 · 取代「`CachePolicy` 策略对象」）**：接缝 = **每腿一个组件实例的模板参数**（共享 core 取 `ILegSeam` / `DLegSeam` 两个类型参数）⇒ mini = `ChSocDirectPath`（**字段逐字直通**组件 · **不得**命名为 `shim`/`passthrough_stub`）；full = `ChStreamICache`（`ReadOnly=true`）/ `ChStreamDCache`。⇒ 两个变体**必须暴露同一组 canonical 端口**（上游 `MemMappedMasterPorts` / 下游 `MemMappedSlavePorts` / 根级 `rst_n`）⇒ 满足 ADR-098 D3「全仓仅一个共享 SoC core 定义」。
  - **测试/护栏落点**：结构判据 = **唯一脚本** `scripts/verify_ch_riscv_soc_structure.sh`（本 change 新建；full/
    多协议扩展规则，不另造脚本；剥注释/字符串 + 正反例投毒；登记 `ci.yml` 主 + `--self-test` / `guard-reachability.md` /
    根 `AGENTS.md` 索引）；协议 wrapper 组件 Catch2 = `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`
    （examples 侧可 include examples 头；注册 CTest + 同步 `EXAMPLES_TEST_SOURCES` / `CTEST_TOTAL` 锚点）；
    SoC 端到端 = `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` 为 main 程序（`CH_TRACKED_EXAMPLE_TARGETS`，
    不进 CTest）；emit 护栏 = 扩展既有 `scripts/verify_examples_ch_cpu_emit.sh`（唯一 owner；登记 TB 列表 + `--self-test`）。
  - **窗口 / 镜像 / 装载几何（ADR-099 D1 + D5）**：s0 = `WindowDesc{0x8000_0000, 0x0002_0000}`（128KB，覆盖 I `0x8000_0000` 与 D/tohost `0x8001_0000`）· s1 = `{0x1000_0000, 0x0000_1000}` · s2 = `{0x4000_0000, 0x1000_0000}`；**镜像装载 = SoC 根端口 `prog_we` / `prog_addr` / `prog_data`**（**绝对字节地址** · MUST 4B 对齐 · **仅全字写**（无 `prog_wstrb`）· **仅 `rst_n == 0` 期间有效**；未对齐 / 不落 s0 / `rst_n == 1` ⇒ **一律无效果**）⇒ **TB 不再自建 RAM 从端模型**（RAM 在片内）；`tohost` 观测 = s0 RAM slave 的 `wr_obs_*` 在装配层判定（见上）。
  - **参考协议自身判据（ADR-099 D6）**：AXI4-Lite（**产品面**）与 APB（**组件级变体**）两个 wrapper 除**组件级**单读写 smoke 外，另必测 `SB`/`SH` 读回 + 邻字节保持 ⇒ 但**官方镜像端到端跑片上 RAM 路径**（协议无关）⇒ 端到端**不再按协议分叉**。
  - **官方镜像子集（固定枚举 12 个）**：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`
    （复用 `examples/riscv-mini/tests/riscv-tests/images/`，运行预算实测写入 `runtime-budget-registry.tsv`）。
  - **护栏/登记扩展**：`verify_ch_cpu_no_cpu_dep.sh` C1/C2 扫描面扩至 `examples/ch-riscv-soc-common/**` +
    `examples/ch-riscv-mini-soc/**` 及新 `.d` 目标（含 `--self-test` 投毒）；`.non-product-lines` 增
    `examples/ch-riscv-soc-common` / `examples/ch-riscv-mini-soc` 两行；`input-port-required-registry.md` 增 SoC 顶层
    （及带 `rst_n` wrapper）行 + 驱动用例指针（`sim.set_input_value` 驱动 `rst_n`；测试注释不写带 `rst_n` 类名）；
    `verify_product_lines.sh` / `verify_example_test_wiring.sh` / `verify_examples_rtl_sim_coverage.sh` /
    `verify_runtime_budget_registry.sh` / `verify_port_naming.sh` / `verify_component_naming.sh` 纳入 A8。

## What Changes

**In Scope**:

- `examples/ch-riscv-soc-common/**`：共享 SoC core（模板化，本 change 交付无 cache 配置；为 full 档预留
    同一定义扩展点但不 include `ch-cache`）· AXI4-Lite / APB 两个协议薄 wrapper · 结构判据（护栏/测试）；
- `examples/ch-riscv-mini-soc/**`：设计头（无 main）+ `tb_ch_riscv_mini_soc.cpp`（main；手推期望断言、
    `RESULT: checks=N fails=0`、`--emit-rtl --out <dir>` 复用 `rtl_emit/cli.h`）+ `CMakeLists.txt`；
- `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`（协议 wrapper 组件 Catch2，注册 CTest）+
    `examples/ch-riscv-soc-common/CMakeLists.txt`（或挂 `examples/CMakeLists.txt` 合适处）；
- 示例登记：`examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS`）· `examples/.non-product-lines`
    （增 `examples/ch-riscv-soc-common` 与 `examples/ch-riscv-mini-soc` 两行）· `.rddf/checks/examples-rtl-sim-exclusions.tsv` ·
    emit smoke 护栏（扩展既有 `scripts/verify_examples_ch_cpu_emit.sh`，唯一 owner，带 `--self-test`）·
    `.rddf/checks/runtime-budget-registry.tsv`（官方镜像子集 guard-example 实测行）· 根 `AGENTS.md` 计数锚点
    （`examples 的 main() 程序` 等）与 `verify_agents_size.sh`（≤72 KiB）；
- 结构判据护栏：**唯一脚本** `scripts/verify_ch_riscv_soc_structure.sh`（覆盖 examples 的「仅一个共享 SoC core 定义 /
    wrapper 不含 core·fabric·cache 实例化 / L1/Core 无协议分支」；剥注释/字符串 + 正反例投毒；登记 `ci.yml`
    主 + `--self-test` + `guard-reachability.md` + 根 `AGENTS.md` 索引）；
- `verify_ch_cpu_no_cpu_dep.sh` 扫描面/`.d` 扩展（含 `--self-test`）；`include/AGENTS.md` 目录说明（新增
    `examples/` 目录不涉及；若 change 新增 include 目录说明则同步）· `.rddf/checks/address-map-sites.tsv`（若新增地址常量）；
- 文档/登记：`verify_no_duplicate_rv32i_headers.sh` 的 examples 目录形态（无 `src/` 优先；若确需 `src/`
    按 ADR-096 D3 先例同 change 登记处置）。

**Out of Scope**:

- `ChStreamICache`/`ChStreamDCache` 与 full SoC（`ch-cache-stream-native-2026-12` / `ch-riscv-full-soc-2026-12`）·
    其余 8 个组件级协议变体（`ch-riscv-soc-multiprotocol-2026-12`）·
    AHB-Lite 能力门（归 multiprotocol · 且**只作用于 s2**）· InstructionBuffer / StoreBuffer · 预取/burst ·
    TL-C / CHI / AXI4-Stream · 中断/MRET/CLINT · `include/interconnect/**` 等保护面改动 · ADR-092..097 正文修改 ·
    既有 `examples/ch-riscv-mini` 改动；
- **片上从端设备库本身**（`ChMemMappedRamSlave` / `ChMemMappedRegBlock` / `include/ch-dev/**`）⇒ 归
    **`ch-riscv-soc-product-shape-2026-12`**（**硬前置**）⇒ 本 change 只**消费**该库；
- **官方镜像的「按协议分叉的端到端」**（AXI4-Lite / APB 各跑一次官方镜像）⇒ ADR-099 D6 已改写为
    **端到端跑片上 RAM 路径（协议无关）** ⇒ 协议的**官方镜像端到端**是**显式延后项**。

## Capabilities

- **新增**：`ch-riscv-soc-mini` —— 共享 SoC core + mini SoC 组合契约（**S=3 闭合形态**（s0 片上 RAM / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口）· 共享 core 落点与唯一性结构判据 · **cache 接缝为每腿组件实例** · 协议薄 wrapper 形状（**产品面 AXI4-Lite**）· 顶层 `XxxSlavePorts` 平铺 · **根自有观测口（`obs_retire_count` + 粘滞错误口 + tohost 事件口）** · **`prog_*` 装载路径** · D7 系统复位契约（含 s2 外部从端）· 无额外缓冲）。经 change spec delta（ADDED）新增。
- **复用/不改**：`ch-cpu-isa-contract` / `ch-cpu-stream-native`（核）· `generic-interconnect-contract`（L1/L2）·

## Impact

- **改动面**：`examples/ch-riscv-soc-common/**`（新）· `examples/ch-riscv-mini-soc/**`（新）·
  `examples/CMakeLists.txt` · `examples/.non-product-lines` · `.rddf/checks/examples-rtl-sim-exclusions.tsv` ·
  `.rddf/checks/runtime-budget-registry.tsv` · 结构判据护栏/测试（新或扩展 + `ci.yml` / `guard-reachability.md`）·
  根 `AGENTS.md` 计数锚点/AUTO 块 · change 文档。
- **保护面零改动**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/ch-cpu/**`、
  `include/ch-cache/**`、`include/{chlib,core,bundle,utils}/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、
  ADR-092..097 正文。
- **风险**：① 共享 core 落点/跨示例 include 若违背护栏 ⇒ 先行验证 C1b 与示例登记；② 结构判据「护栏不扫 examples」
  若不加测试即假绿 ⇒ 必须覆盖 examples + 投毒；③ 官方 riscv-tests 子集选型/期望需手推；④ 无 ID 协议 id=0
  路径缺陷需 AXI4-Lite 端到端兜底；⑤ SoC 单后端残余风险需显式登记；⑥ 新增 `main()` 程序影响计数锚点 ⇒
  同步更新。
- **依赖**：上游硬依赖 = `ch-cpu-mem-bridge-2026-12`；ADR-098（Accepted）D3/D6/D7 为设计权威；
  下游 = `ch-riscv-full-soc-2026-12` 与 `ch-riscv-soc-multiprotocol-2026-12` 依赖本 change 的共享 core/wrapper 框架。

## 用户可见变更

- **新增示例产品单元 `examples/ch-riscv-mini-soc/`**：`ChRiscvMiniSocTop`（闭合单芯片 + 1 个对外扩展窗口）
  + 驱动 `tb_ch_riscv_mini_soc.cpp`（main 程序）+ 独立 TB `tb_ch_riscv_mini_soc.sv`。
- **新增共享 SoC 组装层 `examples/ch-riscv-soc-common/`**：唯一一份共享 SoC core（`ch_riscv_soc_core.h` +
  `ch_riscv_soc_ip_block.h` · `ChCpuCoreT` + 每腿 `ChCpuMemBridge` + 每腿 cache 接缝组件 + `MemMappedCore<M=2,S=3>` +
  三窗口 `WindowTable` + s0 片上 RAM / s1 片上 MMIO）· 协议薄 wrapper（AXI4-Lite 产品面 / APB 组件级变体）·
  直通接缝组件 `ch_soc_direct_path.h`。
- **新增 capability（主 spec）**：`openspec/specs/ch-riscv-soc-mini/spec.md`（change delta ADDED）。
- **无既有行为变化**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/{chlib,core,bundle,utils}/**`、
  `include/{ch-cpu,ch-cache,ch-dev}/**`、`src/**` 与既有 examples（含 `examples/ch-riscv-mini`）零 diff。
- **测试 / 护栏 / 登记面**：新增 CTest `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`；
  新增结构护栏 `scripts/verify_ch_riscv_soc_structure.sh`（登记 `ci.yml` / `.rddf/checks/guard-reachability.md` /
  根 `AGENTS.md §护栏索引`）；扩展 `scripts/verify_ch_cpu_no_cpu_dep.sh` 与 `scripts/verify_examples_ch_cpu_emit.sh`；
  `.rddf/checks/examples-rtl-sim-targets.tsv`（`kind=soc` 增 `ChRiscvMiniSocTop`）· `.rddf/checks/soc-rtl-expectations.md` ·
  `.rddf/checks/product-lines.md` · `.rddf/checks/runtime-budget-registry.tsv` · `.rddf/checks/input-port-required-registry.md` ·
  `examples/.non-product-lines` · 根 `AGENTS.md` 计数锚点同步；ADR-077 D4′ / ADR-098 dated 段落地。

## Acceptance

> 单一权威 = **ADR-099 D1/D2/D3/D5/D6/D7 + V1/V3/V4/V5/V6/V7（mini 相关部分）** + ADR-098 D6/D7（保护面 / 复位前提，仍有效）+ 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 共享 SoC core 落点与结构判据（ADR-099 D2 + V1）**：`examples/ch-riscv-soc-common/` 存在**唯一一份**共享 SoC core 定义（`ch_riscv_soc_core.h`）+ 内部 helper 头（`ch_riscv_soc_ip_block.h`）⇒ 共享 core 含 `ChCpuCoreT`、每腿 `ChCpuMemBridge`、**cache 接缝（每腿一个组件实例）**、`MemMappedCore<M=2,S=3>`、`WindowTable` 静态校验（三窗口）、**s0 片上 RAM 从端实例 + s1 片上 MMIO 寄存器块实例**、**s2 的 canonical 主端侧接口**、根自有观测聚合；mini 示例仅含薄 wrapper/TB 不复制 core；结构判据（`scripts/verify_ch_riscv_soc_structure.sh`，主 + `--self-test` 正反例投毒）断言 **ADR-099 V1 的 6 条**：① **反向条款**（ch-riscv 目录集内 `MemMappedCore<` **命中总数 == 1** 且唯一处实参为 `<2,3,...>`）② 协议薄 wrapper 内**无** `ChCpuCore`/`MemMappedCore`/cache 的**直接实例化**（经共享 core 间接持有允许）③ **共享 core 内不出现任何 L2 adapter 类型名** ④ 共享 core 头**不** include `include/ch-cache/**` ⑤ **两个产品顶层头**中共享 core 实例化段的差异只落在「接缝类型实参 + 窗口几何实参 + 片上从端类型实参」三项白名单内（**逐项 diff 归类**；⚠️ **白名单只放宽「差异的允许范围」，不放宽「值的唯一性」** ⇒ 三窗口 base/size 在两产品间**必须逐字相同**，窗口几何实参出现差异**即为违规**）⑥ `examples/ch-riscv-soc-common/` **无 `src/`**；`examples/ch-riscv-soc-common` 与 `examples/ch-riscv-mini-soc` 登记 `.non-product-lines`。
- [ ] **A2 协议薄 wrapper（AXI4-Lite + APB）**：两个 wrapper 均在 common 内，顶层协议引脚 `XxxSlavePorts`
  （宿主驱动外部从端）+ adapter `slave_in`/`slave_out` + `MemMappedSlaveErrGate`；顶层端口平铺、`rst_n` 根级；
  per-protocol `IDW` 与 adapter canonical 类型 `static_assert` 一致（IDW=1 变体 tag 回绕用例）；`AW/DW/SW` 固定；
  L1/Core 零协议字段/分支；**各自装配/emit/单读写 smoke + `SB`/`SH` 读回 + 邻字节保持判据**（测试落
  `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`，注册 CTest；或同文件按 change design 固定名）。
- [ ] **A3 mini SoC 端到端（ADR-099 D5 + D6 · 走片上 RAM 路径）**：`examples/ch-riscv-mini-soc/` 设计头 + `tb_ch_riscv_mini_soc.cpp` 可构建运行；**镜像装载 = SoC 根端口 `prog_we`/`prog_addr`/`prog_data`**（**绝对字节地址** · MUST 4B 对齐 · **仅全字写** · **仅 `rst_n == 0` 期间有效**；未对齐 / 不落 s0 / `rst_n == 1` ⇒ **无效果且无副作用**）⇒ **TB 不自建 RAM 从端模型**；**官方 riscv-tests 子集（固定 12 个：`rv32ui-p-simple/add/beq/jal/lb/lh/lw/sb/sh/sw/ld_st/st_ld`）跑「片上 RAM 路径」（协议无关）** + 手推微程序（复用既有 images；期望手推、禁抄仿真输出；负向对照 tohost=3）；**根自有观测口可观测**：`obs_retire_count`（= 核 `obs_instret` 拍间差分累计 · 单调不减）+ `obs_fetch_err`/`obs_data_err`/`obs_opcode_err`（**粘滞** · 仅 `rst_n` 清除）+ `obs_tohost_valid`/`obs_tohost_addr`/`obs_tohost_data`（`0x8001_0000` 的**总线写**触发 · 单拍脉冲；**读不触发 / 未对齐不触发 / 部分写触发**）；输出 `RESULT: checks=N fails=0`（N>0）。
- [ ] **A4 D7 系统复位契约（ADR-098 D7 + ADR-099 D6 · 含 s2 外部从端）**：**s2 的外部从端与 SoC 共接 `rst_n`**；途中在途事务被复位放弃后首笔事务正确（无旧响应误配）；**外部从端复位后不得补送旧响应**（负例）；`rst_n=0` 期间根自有观测口/valid 行为稳定（`obs_*_err` 粘滞位被清零）；不承诺 CPU-only 复位（文档与测试一致）。
- [ ] **A5 无额外缓冲**：路径只有 `core → bridge → fabric`；无 InstructionBuffer/StoreBuffer/直通 shim；
  无旧 `ICachePrefetch`/`DCacheWriteBuffer` 名号冒充。
- [ ] **A6 示例登记与守恒（ADR-099 D7 ②③⑤⑬⑭⑯）**：**覆盖表 `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `kind=soc` 桶增 `ChRiscvMiniSocTop` 一行（每产品恰好一行）⇒ `REGISTERED_SOC` 2 → 4**〔**2026-12-24 订正**：「2 → 4」与本条「每产品恰好一行」自相矛盾（本 change 仅新增 `ChRiscvMiniSocTop` 一行）⇒ 实施按正文口径 = `REGISTERED_SOC` **2 → 3**，与 ADR-077 D4′ dated 段及覆盖表逐字一致 ⇒ verdict 见 `.rddf/reviews/ch-riscv-mini-soc-2026-12-verify.md`（AC-6 partial 就此闭合）〕 ⇒ ⇒ **不进** `examples-rtl-sim-exclusions.tsv`（落选表）⇒ 守恒 `tracked == 覆盖 ∪ 落选` 仍绿（`scripts/verify_examples_rtl_sim_coverage.sh`）；**ADR-077 D4′ 的 SoC 级根枚举同步增 `ChRiscvMiniSocTop`**（与覆盖表**逐字一致** ⇒ 同一断言内比对）；**`ChRiscvMiniSocTop` 进 `CH_TRACKED_EXAMPLE_TARGETS`**（该列表驱动 `all-examples` 与运行护栏 ⇒ **不可**依赖 emit 脚本的「二进制缺失即警告后 exit 0」兜底）；`.non-product-lines`（`examples/ch-riscv-soc-common` 与 `examples/ch-riscv-mini-soc` 两行）/ 扩展后的 emit smoke 护栏（唯一 owner = `scripts/verify_examples_ch_cpu_emit.sh`）/ `runtime-budget-registry.tsv`（官方镜像子集实测 guard-example 行）/ 根 `AGENTS.md` `examples 的 main() 程序` 计数与 AUTO 块 / `verify_agents_size.sh` 同步且绿；`EXAMPLES_TEST_SOURCES` 锚点同步（新增 `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`）；`examples/ch-riscv-mini` 零回归；`verify_no_duplicate_rv32i_headers.sh` 通过（无 `src/`）。
- [ ] **A7 双后端/残余风险**：协议 wrapper 组件测试（`test_ch_riscv_soc_protocols.cpp`）双后端 parity
  （interpreter + verilator，`verilator_e2e` 标签）；SoC 端到端首期单后端（继承 ADR-096 D5 L5）并在 change
  显式登记残余风险；测试计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` /
  `EXAMPLES_TEST_SOURCES`）按实增同步。
- [ ] **A8 文档/护栏/保护面**：`include/AGENTS.md` 目录说明按需同步（仅当本 change 改 `include/` 目录说明；本 change 不改
  `include/` 目录结构 ⇒ 该项以「无 diff」为准）；新结构护栏
  `scripts/verify_ch_riscv_soc_structure.sh`（主 + `--self-test`，正反例投毒）登记 `ci.yml` / `guard-reachability.md` /
  根 `AGENTS.md` 索引；`verify_ch_cpu_no_cpu_dep.sh` 扫描面扩展（含 `--self-test`）；`verify_product_lines.sh` /
  `verify_example_test_wiring.sh` / `verify_examples_rtl_sim_coverage.sh` / `verify_runtime_budget_registry.sh` /
  `verify_examples_ch_cpu_emit.sh` / `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_test_counts.sh` /
  `verify_docs_links.sh` / `verify_input_port_required_registry.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh`
  全绿；保护面（**源码/既有文档路径**，ADR-098 D6 清单）零 diff（`examples/CMakeLists.txt`、`.non-product-lines`、
  `.rddf/checks/*`、`include/AGENTS.md`、根 `AGENTS.md` 锚点属允许的登记/文档面）；**本 change 落地 ADR-098 的
  Amends ②③④⑤ 与 ADR-077 D4′ 的 dated 段落**（含实质变更者**不得**标「无决策变更」；**Amends ① 与 ⑦ 归
  `ch-riscv-soc-product-shape-2026-12`** ⇒ 不在本 change 范围）；ADR-092..097 正文零 diff；
  全量构建 0 error（并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）。


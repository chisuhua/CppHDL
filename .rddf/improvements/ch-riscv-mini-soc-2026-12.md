---
name: ch-riscv-mini-soc-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D3/D6/D7/V4；用户 2026-12-21 批准 ADR-098 并指示 planner
  据 ADR 立项 （拆分为 ch-cache / bridge / mini-soc / full-soc / 多协议 wrapper）
phase: phase-6
category: cpu
type: feature
状态: approved（planner 2026-12-21 批准 · metis 第 1 轮已处置 · 待 builder P0）
状态依据: planner 2026-12-21 起草并批准（ADR-098 Accepted 后立项；metis 第 1 轮批量（2026-12-21，5 份合并轮）已逐条处置，见
  `## metis 结论`）
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-098, ADR-096, ADR-097, ADR-092, ADR-093, ADR-094, ADR-095
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `ch-riscv-mini-soc` —— 共享 SoC 核心 + 无 cache 最小 SoC（AXI4-Lite/APB 参考协议）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）·
  ADR-096（ch-cpu 核 / CPU profile / D5 L5 单后端残余）· ADR-097（core/riscv 分层）·
  ADR-092/093/094（互连 L1/L2/协议适配器）· ADR-095 D1（示例轻量形态）· ADR-042 D5（顶层端口平铺）
- **关联 change**: `openspec/changes/ch-riscv-mini-soc-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖（硬）**: `ch-cpu-mem-bridge-2026-12`（`ChCpuMemBridge` 必须先落地/同批交付）；
  `ch-cache-stream-native-2026-12` **不**属本 change 前置（mini 无 cache）
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **设计前置（已写入本稿，builder 不再重开）**：共享 SoC core 用 `CachePolicy` 模板参数抽象——mini 用
     `NoCachePolicy`（common 内，**不 include ch-cache**）；full change 在 common 新增 cache policy 头（include
     `ch-cache`）并在 full 装配传入 ⇒ shared core 头本身不 include `ch-cache`，同一定义两档复用；
     测试落点：组件/结构 Catch2 放根 `tests/test_ch_riscv_soc*.cpp`（不 include examples，遵 C3），SoC 端到端
     `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` 为 main 程序（登记 `CH_TRACKED_EXAMPLE_TARGETS`，
     不进 CTest，避免产品线分组歧义）；**唯一结构护栏** = `scripts/verify_ch_riscv_soc_structure.sh`（本 change
     新建，full/多协议扩展规则；剥注释/字符串 + 正反例投毒；登记 `ci.yml` 主+self-test / `guard-reachability.md` /
     根 `AGENTS.md` 索引）；**唯一 emit 护栏 owner** = 扩展既有 `scripts/verify_examples_ch_cpu_emit.sh`（登记表/
     TB 列表扩展 + `--self-test`），不另造第二脚本；
     几何：mini `WindowDesc{0x8000_0000, 0x0002_0000}`（覆盖 I `0x8000_0000` + D/tohost `0x8001_0000`）；
     官方镜像子集固定枚举：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`
     （12 个，覆盖字节/半字/字读写与分支）；
     `tohost` 观测点 = 外部 RAM 从端对 `0x8001_0000` 的 store 事件（地址 + 数据），负向对照 tohost=3；
     **最小 RAM 从端模型**在示例 TB 内（非产品库、不复制进 `include/`），窗口/地址常量登记 `address-map-sites.tsv`（如引入）。
  2. **依赖口径**：mini 的硬前置 = `ch-cpu-mem-bridge-2026-12`；`ch-cache-stream-native-2026-12` **非** mini 硬前置
     （mini 无 cache；feature fragment 已写 `bridge ∥ cache → mini-soc → full-soc`；cache 可在 mini 期间并行）。
  3. **V5 缺口补齐**：mini 的 AXI4-Lite / APB 两个参考协议补 `SB/SH` 读回 + 邻字节保持判据，以及各自
     装配/emit/单读写 smoke（其余 6 个 wstrb-capable 协议 + AHB 归多协议 change）。
  4. **登记/护栏**：`.non-product-lines` 增 `examples/ch-riscv-soc-common`、`examples/ch-riscv-mini-soc` 两行；
     `input-port-required-registry.md` 增 SoC 顶层（及带 `rst_n` 的 wrapper）行 + 驱动用例指针（用 `set_input_value`
     驱动 `rst_n`；测试注释不写带 `rst_n` 类名）；`verify_ch_cpu_no_cpu_dep.sh` C1/C2 扫描面扩展至
     `examples/ch-riscv-soc-common/**` / `examples/ch-riscv-mini-soc/**` + 新测试目标 `.d` 闭包（full change 再扩
     full 示例）；`runtime-budget-registry.tsv` 增 guard-example 实测行；`examples-rtl-sim-exclusions.tsv` 行；
     根 `AGENTS.md` 手工 Test counts 表（`non-perf`/`tests/test_*.cpp`/`examples 的 main() 程序`）同步；
     `verify_product_lines.sh` / `verify_example_test_wiring.sh` / `verify_examples_rtl_sim_coverage.sh` /
     `verify_runtime_budget_registry.sh` / `verify_port_naming.sh` / `verify_component_naming.sh` 纳入 A8。
  5. **保护面措辞澄清**：保护面 = 源码/既有文档路径；`examples/CMakeLists.txt`、`examples/.non-product-lines`、
     `.rddf/checks/*`、`include/AGENTS.md`、根 `AGENTS.md` 锚点属登记/文档面，允许改动。
  6. **V 映射**：本稿 = ADR-098 **V4（mini 部分）+ V5（AXI4-Lite/APB 参考协议）+ V6 + V7（mini 相关部分）**；
     **V8** 由 architect 跨角色收口。

## 架构依据

- **ADR-098 D3**：`ch-riscv-mini-soc`（最小档）= `ch-cpu core` + I/D 腿 `ChCpuMemBridge` +
  `MemMappedCore<M=2, S=N>` + 每从口一个 L2 协议适配器；**无 cache**；与 full 档共享**同一** SoC core 定义。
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
- **拓扑（本 change）**：`WindowTable` 要求窗口数 == 从口数（S）。mini 首期端到端以 **`S=1`（单 RAM 窗口）**
  为准；每从口各自拥有自己的下游端口/适配器/从端（S>=2 时不做多窗口共享单 adapter 的隐式复用）。
- **顶层端口**：SoC 对外协议引脚 = `XxxSlavePorts`（宿主驱动外部从端：`awvalid` 等 `ch_out`），经对应
  L2 adapter 的 `slave_in`/`slave_out` + `MemMappedSlaveErrGate` 接 `MemMappedCore` 从口；顶层端口平铺
  （ADR-042 D5）、`rst_n` 根级；共享 SoC core 只暴露 canonical MemMapped 边界（**不含任何协议分支/协议字段**）。
  多协议 = 共享 SoC core + 每协议薄 wrapper（只实例化对应协议 adapter + 顶层端口）。
- **首期协议交付面（本 change）**：2 个参考协议薄 wrapper = **AXI4-Lite**（无 ID 路径，canonical IDW=1）与
  **APB**（共享总线两相，canonical IDW=1）；端到端跑官方 riscv-tests 子集 + 手推微程序（复用既有 images：
  `examples/riscv-mini/tests/riscv-tests/images/`）；其余 7 协议薄 wrapper 归
  `ch-riscv-soc-multiprotocol-2026-12`（官方镜像端到端为显式登记延后项）。
- **D7 系统复位契约**：SoC 顶层 `rst_n` = 系统级同步复位；SoC 内组件与**外部协议从端**共享同一 `rst_n`
  （示例 TB 的从端模型与 SoC 共接并被复位）；复位时全部端点放弃在途事务，外部从端不得复位后补送旧响应；
  SoC 级 **CPU-only 复位**（fabric/外部从端不复位保留在途）不在契约内。
- **D4 首期无额外缓冲**：组装路径固定 `core → bridge → fabric`；不新增 InstructionBuffer / StoreBuffer /
  直通 shim。
- **D6 保护面**：不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
  `include/core/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、ADR-092..097 正文。
- **观测口与镜像**：顶层观察口沿用 `obs_pc`/`obs_instret`/`fetch_err`/`data_err`/`opcode_err`
  （`opcode_err = core.opcode_err | I-bridge.opcode_err | D-bridge.opcode_err`）；`tohost` 观测 = 对
  `0x8001_0000` 的 store 事件；负向对照（如 tohost=3）须有判别用例。
- **结构判据（因既有 `verify_interconnect_protocol_isolation.sh` 不扫 examples）**：全仓仅一个共享 SoC core
  定义（mini/full 仅由模板参数/配置区分 cache 有无）；每个协议薄 wrapper 内不得实例化 `ChCpuCore` /
  `MemMappedCore` / cache，只含对应协议 adapter + 顶层端口；须新增/扩展护栏或测试（覆盖 examples）并带
  正反例投毒。
- **设计前置（已钉死，builder 不再重开）**：
  - **共享 SoC core 的 cache 抽象**：模板参数 `CachePolicy` —— mini 传 `NoCachePolicy`（common 内定义，**不 include
    ch-cache**）；full change 在 common 新增 cache policy 头（include `ch-cache`）并在 full 装配传入 ⇒ shared core
    头本身不 include `ch-cache`，两档共享同一 core 定义。
  - **测试/护栏落点**：结构判据 = **唯一脚本** `scripts/verify_ch_riscv_soc_structure.sh`（本 change 新建；full/
    多协议扩展规则，不另造脚本；剥注释/字符串 + 正反例投毒；登记 `ci.yml` 主 + `--self-test` / `guard-reachability.md` /
    根 `AGENTS.md` 索引）；协议 wrapper 组件 Catch2 = `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`
    （examples 侧可 include examples 头；注册 CTest + 同步 `EXAMPLES_TEST_SOURCES` / `CTEST_TOTAL` 锚点）；
    SoC 端到端 = `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` 为 main 程序（`CH_TRACKED_EXAMPLE_TARGETS`，
    不进 CTest）；emit 护栏 = 扩展既有 `scripts/verify_examples_ch_cpu_emit.sh`（唯一 owner；登记 TB 列表 + `--self-test`）。
  - **窗口/镜像几何**：mini `WindowDesc{0x8000_0000, 0x0002_0000}`（128KB，覆盖 I `0x8000_0000` 与 D/tohost
    `0x8001_0000`）；TB 内自建最小 RAM 从端模型（非产品库，不进 `include/`）；`tohost` 观测 = 外部 RAM 从端对
    `0x8001_0000` 的 store 事件（地址 + 数据），负向对照 tohost=3。
  - **官方镜像子集（固定枚举 12 个）**：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`
    （复用 `examples/riscv-mini/tests/riscv-tests/images/`，运行预算实测写入 `runtime-budget-registry.tsv`）。
  - **参考协议自身判据**：AXI4-Lite / APB 两个 wrapper 除端到端外，另必测 `SB`/`SH` 读回 + 邻字节保持（补齐
    ADR-098 V5 对 8 个 wstrb-capable 协议的 2 个参考协议）+ 各自装配/emit/单读写 smoke。
  - **护栏/登记扩展**：`verify_ch_cpu_no_cpu_dep.sh` C1/C2 扫描面扩至 `examples/ch-riscv-soc-common/**` +
    `examples/ch-riscv-mini-soc/**` 及新 `.d` 目标（含 `--self-test` 投毒）；`.non-product-lines` 增
    `examples/ch-riscv-soc-common` / `examples/ch-riscv-mini-soc` 两行；`input-port-required-registry.md` 增 SoC 顶层
    （及带 `rst_n` wrapper）行 + 驱动用例指针（`sim.set_input_value` 驱动 `rst_n`；测试注释不写带 `rst_n` 类名）；
    `verify_product_lines.sh` / `verify_example_test_wiring.sh` / `verify_examples_rtl_sim_coverage.sh` /
    `verify_runtime_budget_registry.sh` / `verify_port_naming.sh` / `verify_component_naming.sh` 纳入 A8。

## 范围

- **In Scope**：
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
- **Out of Scope**：
  - `ChStreamICache`/`ChStreamDCache` 与 full SoC（`ch-cache-stream-native-2026-12` / `ch-riscv-full-soc-2026-12`）·
    `S>=2`（RAM+MMIO）full SoC 微程序用例 · 其余 7 协议 wrapper（`ch-riscv-soc-multiprotocol-2026-12`）·
    AHB-Lite 能力门 · InstructionBuffer / StoreBuffer · 预取/burst · TL-C / CHI / AXI4-Stream ·
    中断/MRET/CLINT · `include/interconnect/**` 等保护面改动 · ADR-092..097 正文修改 · 既有 `examples/ch-riscv-mini` 改动。

## Why

- ch-cpu 核目前只有 `examples/ch-riscv-mini`（core + `ChCpuAdapter` → 平铺 A/DW/R 端口 → TB slave），
  没有接入 `include/interconnect` 的 L1/L2 与任何真实协议适配器。
- ADR-098 D3 要求先以 mini（无 cache）打通「核 + bridge + MemMappedCore + L2 adapter → 真实协议引脚」；
  共享 SoC core 落点 `examples/ch-riscv-soc-common/` 让 full 档复用同一定义，不复制 SoC/核。
- AXI4-Lite（无 ID 路径）与 APB（共享总线两相）是最能暴露桥/适配器集成缺陷的两个参考协议。

## What Changes

- 新建 `examples/ch-riscv-soc-common/`：唯一共享 SoC core 头（`ChCpuCoreT<Rv32iIsa,AW,IDW,DW,SW>` +
  每腿 `ChCpuMemBridge` + `MemMappedCore<M=2,S=1>` + `WindowTable` + `opcode_err` 汇总 + 观察口）+
  `CachePolicy` 模板参数（mini = `NoCachePolicy`，无 `ch-cache` include）；AXI4-Lite / APB 协议薄 wrapper
  （`XxxSlavePorts` 顶层引脚 + adapter `slave_in`/`slave_out` + `MemMappedSlaveErrGate` + per-protocol IDW
  static_assert）；`examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`（wrapper 组件测试）。
- 新建 `examples/ch-riscv-mini-soc/`：设计头 + `tb_ch_riscv_mini_soc.cpp`（main；官方 riscv-tests 子集 12 个 +
  手推微程序；复用既有 images；`tohost` 事件 `0x8001_0000`（外部 RAM 从端观测）；负向对照 tohost=3；
  `D7` 系统复位契约：TB 从端与 SoC 共接 `rst_n`，中途中止事务后首笔事务正确）；`--emit-rtl --out` 轻量形态。
- 新建结构护栏 `scripts/verify_ch_riscv_soc_structure.sh`（+ `ci.yml` / `guard-reachability.md` / AGENTS 索引）；
  扩展 `verify_examples_ch_cpu_emit.sh` + `verify_ch_cpu_no_cpu_dep.sh` 扫描面；登记（`CH_TRACKED_EXAMPLE_TARGETS` /
  `.non-product-lines` 两行 / exclusions / runtime-budget-registry / 计数锚点 / AUTO 块刷新）。
- 保护面零改动；`examples/ch-riscv-mini` 零回归。

## Acceptance

> 单一权威 = ADR-098 D3/D6/D7 + V4（mini 部分） + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 共享 SoC core 落点与结构判据**：`examples/ch-riscv-soc-common/` 存在唯一共享 SoC core 定义
  （含 `ChCpuCoreT`、每腿 `ChCpuMemBridge`、`MemMappedCore<M=2,S=1>`、`WindowTable` 静态校验、`opcode_err`
  汇总、观察口）；mini 示例仅含薄 wrapper/TB 不复制 core；结构判据（护栏/测试，覆盖 examples）断言「仅一个
  shared core 定义 / wrapper 内无 `ChCpuCore`/`MemMappedCore`/cache 实例化 / L1/Core 无协议分支」，带正反例
  投毒；`examples/ch-riscv-soc-common` 与 `examples/ch-riscv-mini-soc` 登记 `.non-product-lines` 且无 `src/`。
- [ ] **A2 协议薄 wrapper（AXI4-Lite + APB）**：两个 wrapper 均在 common 内，顶层协议引脚 `XxxSlavePorts`
  （宿主驱动外部从端）+ adapter `slave_in`/`slave_out` + `MemMappedSlaveErrGate`；顶层端口平铺、`rst_n` 根级；
  per-protocol `IDW` 与 adapter canonical 类型 `static_assert` 一致（IDW=1 变体 tag 回绕用例）；`AW/DW/SW` 固定；
  L1/Core 零协议字段/分支；**各自装配/emit/单读写 smoke + `SB`/`SH` 读回 + 邻字节保持判据**（测试落
  `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`，注册 CTest；或同文件按 change design 固定名）。
- [ ] **A3 mini SoC 端到端**：`examples/ch-riscv-mini-soc/` 设计头 + `tb_ch_riscv_mini_soc.cpp` 可构建运行；
  几何 `WindowDesc{0x8000_0000, 0x0002_0000}`；AXI4-Lite（id=0 路径）与 APB（共享总线两相）各跑端到端官方
  riscv-tests 子集（固定 12 个：`rv32ui-p-simple/add/beq/jal/lb/lh/lw/sb/sh/sw/ld_st/st_ld`）+ 手推微程序
  （复用既有 images；期望手推、禁抄仿真输出；负向对照 tohost=3）；顶层观察口 `obs_pc`/`obs_instret`/`fetch_err`/
  `data_err`/`opcode_err` + `tohost`（外部 RAM 从端对 `0x8001_0000` 的 store 事件）可观测；输出
  `RESULT: checks=N fails=0`（N>0）。
- [ ] **A4 D7 系统复位契约**：TB 从端与 SoC 共接 `rst_n`；途中在途事务被复位放弃后首笔事务正确（无旧响应
  误配）；`rst_n=0` 期间观察口/valid 行为稳定；不承诺 CPU-only 复位（文档与测试一致）。
- [ ] **A5 无额外缓冲**：路径只有 `core → bridge → fabric`；无 InstructionBuffer/StoreBuffer/直通 shim；
  无旧 `ICachePrefetch`/`DCacheWriteBuffer` 名号冒充。
- [ ] **A6 示例登记与守恒**：`CH_TRACKED_EXAMPLE_TARGETS` / `.non-product-lines`（`examples/ch-riscv-soc-common` 与
  `examples/ch-riscv-mini-soc` 两行）/ `examples-rtl-sim-exclusions.tsv` / 扩展后的 emit smoke 护栏（唯一 owner =
  `scripts/verify_examples_ch_cpu_emit.sh`）/ `runtime-budget-registry.tsv`（官方镜像子集实测 guard-example 行）/
  根 `AGENTS.md` `examples 的 main() 程序` 计数与 AUTO 块 / `verify_agents_size.sh` 同步且绿；
  `EXAMPLES_TEST_SOURCES` 锚点同步（新增 `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`）；
  `examples/ch-riscv-mini` 零回归；`verify_no_duplicate_rv32i_headers.sh` 通过（无 `src/`）。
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
  `.rddf/checks/*`、`include/AGENTS.md`、根 `AGENTS.md` 锚点属允许的登记/文档面）；ADR-092..097 正文零 diff；
  全量构建 0 error（并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）。

## Capabilities

- **新增**：`ch-riscv-soc-mini` —— 共享 SoC core + mini SoC 组合契约（共享 core 落点/结构判据 · 协议薄 wrapper
  形状 · 顶层 `XxxSlavePorts` 平铺 · 观察口/tohost 口径 · D7 系统复位契约 · 无额外缓冲）。经 change spec delta
  （ADDED）新增。
- **复用/不改**：`ch-cpu-isa-contract` / `ch-cpu-stream-native`（核）· `generic-interconnect-contract`（L1/L2）·
  `ch-cpu-mem-bridge`（上游 change）· `examples-rtl-sim-coverage`（示例登记守恒）。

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

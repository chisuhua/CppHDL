---
name: ch-riscv-full-soc-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D1/D3/D7/V4；用户 2026-12-21 批准 ADR-098 并指示 planner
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

# Improvement: `ch-riscv-full-soc` —— 带 I/D stream cache 的 full SoC（多从口窗口 + RAM/MMIO 旁路）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）·
  ADR-096（ch-cpu 核 / D5 L5）· ADR-097 · ADR-092/093/094（互连 L1/L2/适配器）· ADR-095 D1（示例形态）
- **关联 change**: `openspec/changes/ch-riscv-full-soc-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖（硬）**: `ch-riscv-mini-soc-2026-12`（共享 SoC core + 协议 wrapper 框架 + 参考协议）+
  `ch-cache-stream-native-2026-12`（`ChStreamICache` / `ChStreamDCache`）+ `ch-cpu-mem-bridge-2026-12`
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **设计前置（已写入本稿）**：cache 接入 = 共享 SoC core 的 `CachePolicy` 模板参数——本 change 在
     `examples/ch-riscv-soc-common/` 新增 cache policy 头（include `include/ch-cache/**`；I/D `ChStream*Cache`
     插在 bridge 与 `MemMappedCore` 之间）并在 full 装配传入；shared core 头本身不 include `ch-cache`（mini 仍
     用 `NoCachePolicy` 可独立编译）；全仓仍只有一个共享 SoC core 定义。
     窗口几何：`FullSocMap` = `{0x8000_0000, 0x0002_0000}`（RAM，含 I 与 D/tohost）与
     `{0x1000_0000, 0x0000_1000}`（MMIO，仅 S=2 用例）；cache 可缓存窗口 == RAM 窗口（= fabric 窗口之一，
     装配 `static_assert` 子集/相等 + 负例编译目标）；`S=2` 每从口各自 adapter/从端。
     `tohost` 观测点 = 写穿后**外部 RAM 从端**对 `0x8001_0000` 的 store 事件（地址 + 数据）；负向对照 tohost=3。
     官方镜像子集同 mini：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`。
     测试落点：结构 Catch2 放根 `tests/test_ch_riscv_full_soc*.cpp`（不 include examples）；SoC 端到端
     `examples/ch-riscv-full-soc/tb_ch_riscv_full_soc.cpp` 为 main 程序（`CH_TRACKED_EXAMPLE_TARGETS`，不进 CTest）；
     结构护栏扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（mini 新建，不另造脚本）；emit 护栏控
     `scripts/verify_examples_ch_cpu_emit.sh`（扩展 list + `--self-test`）。
  2. **与多协议 change 协调**：两者均触 `examples/ch-riscv-soc-common/**` 与共享登记/锚点；**建议实施顺序
     mini → full → multiprotocol**（后合入者统一刷新共享登记/锚点与计数；若并行则文件级互斥并声明 merge order）。
  3. **登记/护栏**：`.non-product-lines` 增 `examples/ch-riscv-full-soc`（full change 负责）；`input-port-required-registry.md`
     增 full SoC 顶层行 + 用例指针；`verify_ch_cpu_no_cpu_dep.sh` C1/C2 扩展覆盖 `examples/ch-riscv-full-soc/**` +
     新 `.d` 目标；`runtime-budget-registry.tsv` 增 guard-example 实测行；`examples-rtl-sim-exclusions.tsv` 行；
     根 `AGENTS.md` 手工 Test counts 表同步；带 cache SB/SH（AXI4-Lite/APB）读回 + 邻字节保持判据纳入 A2。
  4. **保护面措辞澄清**：保护面 = 源码/既有文档路径；登记/文档面（examples CMake/`.non-product-lines`/
     `.rddf/checks/*`/AGENTS 锚点）允许改动；不把 `include/ch-cache/**` 纳入「可按需修补」的开口（若发现 cache 缺陷
     按 blocker 退回/新开修复项，不在本 change 静默扩面）。
  5. **可判性修正**：删去「按 change 设计定 / 若需缺陷修复」措辞；删去 S=1 端到端与「官方镜像全部」的模糊组合，
     子集固定枚举；构建并发取 `scripts/build-budget.sh` token + `nice -n 10`。
  6. **V 映射**：本稿 = ADR-098 **V4（full 部分，含 S=2/MMIO/窗口子集）+ V6 + V7（full 相关部分）**；
     **V8** 由 architect 跨角色收口。

## 架构依据

- **ADR-098 D3**：`ch-riscv-full-soc` = mini 档 + I/D `ChStream*Cache`（位于 bridge 之后、fabric 之前，
  每腿一套）+ `MemMappedCore` 多从口窗口（RAM + MMIO 等；每从口各自适配器/从端）+ 协议适配器。
  两档共享**同一** SoC core 定义（`examples/ch-riscv-soc-common/`；mini/full 仅模板参数/配置区分 cache 有无），
  不分叉核、不复制 SoC core、不建 `examples/ch-riscv-full`（ADR-096 D3 取消的核线）。
- **cache 连接（D1/D2/D3）**：`ch-cpu core → ChCpuMemBridge → ChStreamICache/DCache → MemMappedCore → L2 adapter`；
  cache 端口为 canonical MemMapped（上游 `MemMappedMasterPorts` / 下游 `MemMappedSlavePorts`）；首期单拍 fill；
  write-through、窗口旁路。
- **D3 拓扑与窗口**：`WindowTable` 要求窗口数 == 从口数（S）。full SoC 须交付：
  - **S=1（单 RAM 窗口）** 端到端（AXI4-Lite + APB 参考协议，与 mini 同参考面但带 cache）；
  - **S=2（RAM + MMIO 窗口）微程序用例**：MMIO 窗口旁路/不分配/不填充/错误原样返回、cache 可缓存窗口与
    fabric RAM 窗口的子集/相等 `static_assert`（装配处）；`S>=2` 每从口各自拥有自己的下游端口/适配器/从端。
- **顶层端口/参数面**：`XxxSlavePorts` 平铺协议引脚 + adapter slave 侧 + `MemMappedSlaveErrGate` + `rst_n` 根级；
  共享 SoC core（ch-cpu 核 + 同参 bridge/cache/`MemMappedCore`）与薄 wrapper 内 adapter 同参
  `AW/IDW/DW/SW`（per-protocol IDW；`static_assert` 类型一致）；`IDW=1` 变体 tag 回绕用例。
- **D7 系统复位契约**：SoC 顶层 `rst_n` = 系统级同步复位（SoC 内组件 + 外部协议从端共接/同复位；
  复位时全部端点放弃在途事务、从端不得复位后补送旧响应）；full SoC 须验证带 cache 的途中复位后首笔事务正确、
  cache 状态被 `rst_n` 清空（不复活旧行）；CPU-only 复位不在契约内。
- **D4 无额外缓冲**：路径固定 `core → bridge → cache → fabric`；不新增 InstructionBuffer / StoreBuffer /
  直通 shim。
- **D6 保护面**：不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
  `include/core/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、ADR-092..097 正文；
  本 change **消费** `ch-cache-stream-native` 已交付的 `include/ch-cache/**`（不修改；若发现 cache 缺陷按 blocker
  退回 cache change 或另立修复项，不静默扩面）。
- **设计前置（已钉死，builder 不再重开）**：
  - **cache 接入 = 共享 SoC core 的 `CachePolicy` 模板参数**：本 change 在 `examples/ch-riscv-soc-common/` 新增
    cache policy 头（include `include/ch-cache/**` + 定义 `ChSocCachePolicy`：I/D `ChStream*Cache` 插在 bridge 与
    `MemMappedCore` 之间），full 装配传入该 policy；shared core 头本身不 include `ch-cache`（mini 用
    `NoCachePolicy` 独立编译）；全仓仍只一个 shared core 定义。
  - **窗口几何**：`FullSocMap` = `{0x8000_0000, 0x0002_0000}`（RAM，覆盖 I `0x8000_0000` 与 D/tohost
    `0x8001_0000`）+ `{0x1000_0000, 0x0000_1000}`（MMIO，仅 S=2 用例）；cache 可缓存窗口 == RAM 窗口
    （= fabric 窗口之一，装配 `static_assert` 子集/相等 + 负例编译目标）；`S=2` 每从口各自 adapter/从端。
  - **test/guard 落点**：结构判据扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（mini 新建；不另造脚本）；
    emit 护栏控既有 `scripts/verify_examples_ch_cpu_emit.sh`（扩展登记 TB 列表 + `--self-test`）；
    SoC 端到端 = `examples/ch-riscv-full-soc/tb_ch_riscv_full_soc.cpp` main 程序（`CH_TRACKED_EXAMPLE_TARGETS`，
    不进 CTest）；结构/组件 Catch2 放根 `tests/test_ch_riscv_full_soc*.cpp`（不 include examples，遵 C3）。
  - **官方镜像子集（固定枚举 12 个）**：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`
    （复用既有 images）；运行预算实测写入 `runtime-budget-registry.tsv`；负向对照 tohost=3。
  - **带 cache SB/SH**：AXI4-Lite / APB 参考协议带 cache 的 `SB`/`SH` 读回 + 邻字节保持判据纳入本 change。
  - **实施顺序**：建议 mini → full → multiprotocol（full 与 multiprotocol 均触 common/共享登记，后合入者统一
    刷新共享登记/锚点与计数；若并行则文件级互斥并声明 merge order）。
- **观测口与镜像**：`obs_pc`/`obs_instret`/`fetch_err`/`data_err`/`opcode_err`（`core | I-bridge | D-bridge`）；
  `tohost` 观测 = **写穿后外部 RAM 从端**对 `0x8001_0000` 的 store 事件（地址 + 数据）；官方镜像复用既有 images
  （`examples/riscv-mini/tests/riscv-tests/images/`）；手推期望；负向对照（如 tohost=3）。
- **首期无额外缓冲 / 无一致性 / 无写回**（ADR-098 D4/D6 非承诺）；full SoC 不恢复 ADR-096 D3 取消的 full 核微架构。

## 范围

- **In Scope**：
  - `examples/ch-riscv-soc-common/` 新增 cache policy 头（include `ch-cache`；`ChSocCachePolicy` 定义 I/D cache
    接入 bridge 与 `MemMappedCore` 之间）；cacheable window / fabric 窗口静态关系 `static_assert`；
  - `examples/ch-riscv-full-soc/**`：设计头（无 main）+ `tb_ch_riscv_full_soc.cpp`（main；手推期望断言、
    `RESULT: checks=N fails=0`、`--emit-rtl --out <dir>` 复用 `rtl_emit/cli.h`）+ `CMakeLists.txt`；
  - full SoC 端到端：AXI4-Lite（id=0）与 APB 参考协议（复用 mini 变更的薄 wrapper）带 cache 跑官方 riscv-tests
    子集（固定 12 个） + 手推微程序 + `SB`/`SH` 邻字节保持判据；`S=1` 端到端 + **`S=2`（RAM+MMIO）微程序用例**；
    I/D 并发功能不变量（固定拍数期望禁用）；
  - 观察口/tohost、D7 系统复位（带 cache 的途中复位/首笔事务正确/cache 状态清空）；
  - 示例登记：`examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS`）· `examples/.non-product-lines`（增
    `examples/ch-riscv-full-soc` 行）· `.rddf/checks/examples-rtl-sim-exclusions.tsv` · 扩展既有
    `scripts/verify_examples_ch_cpu_emit.sh` · `.rddf/checks/runtime-budget-registry.tsv` · 根 `AGENTS.md` 计数锚点与 AUTO 块；
  - 结构判据扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（覆盖 full 示例/规则 + 正反例投毒）；`verify_ch_cpu_no_cpu_dep.sh`
    扫描面扩至 `examples/ch-riscv-full-soc/**` + `.d`；`input-port-required-registry.md` 增 full SoC 顶层行 +
    驱动用例指针；`verify_no_duplicate_rv32i_headers.sh` examples 目录形态（无 `src/`）；`include/AGENTS.md` /
    `address-map-sites.tsv`（若增地址常量）同步。
- **Out of Scope**：
  - 其余 7 协议薄 wrapper + AHB-Lite 能力门（`ch-riscv-soc-multiprotocol-2026-12`）·
    `include/ch-cache/**` 主体实现（`ch-cache-stream-native-2026-12`）· bridge 实现（`ch-cpu-mem-bridge-2026-12`）·
    `S>=3` 窗口拓扑 · InstructionBuffer / StoreBuffer / 预取 / burst · 写回/一致性/多 outstanding ·
    TL-C / CHI / AXI4-Stream · 中断/MRET/CLINT · 保护面/ADR 正文修改。

## Why

- ADR-098 D3 定义 full 档为「mini 档 + I/D stream cache + 多从口窗口 + 多协议适配器」；它是 ADR-098 的核心
  产品形态之一（cache 是 performance 件，mini 不依赖它）。
- cache 的正确性不仅在组件级（`ch-cache-stream-native` 的 A3/A4），还必须在 SoC 集成面验证：cache 窗口与
  fabric 窗口关系、MMIO 旁路、I/D 并发、系统复位清空、带 cache 的端到端程序。
- 复用 `ch-riscv-soc-common/` 共享 core 与 mini 的协议 wrapper 框架，避免复制 SoC。

## What Changes

- 扩展 `examples/ch-riscv-soc-common/` 的共享 SoC core：cache-enabled 配置（引入 `include/ch-cache/*`，
  I/D cache 插在 bridge 与 MemMappedCore 之间）；保持无 cache 路径零回归；新增窗口关系 `static_assert`
  （cache 可缓存窗口 ⊂/== fabric RAM 窗口）。
- 新建 `examples/ch-riscv-full-soc/`：设计头 + TB（S=1 端到端 AXI4-Lite + APB；S=2 RAM+MMIO 微程序；
  官方镜像子集 + 手推微程序；tohost 事件；D7 系统复位用例；I/D 并发功能不变量；`--emit-rtl --out` 轻量形态）。
- 登记：`CH_TRACKED_EXAMPLE_TARGETS` / `.non-product-lines` / `examples-rtl-sim-exclusions.tsv` / emit smoke
  护栏 / `runtime-budget-registry.tsv` / 根 `AGENTS.md` 计数锚点与 AUTO 块 / emit smoke；结构判据覆盖 full。
- 保护面零改动；`examples/ch-riscv-mini` 与 mini SoC 零回归。

## Acceptance

> 单一权威 = ADR-098 D3/D7 + V4 + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 共享 SoC core 扩展（同一核心定义）**：cache policy 头在 `examples/ch-riscv-soc-common/` 内（include
  `ch-cache`；`CachePolicy` 模板参数，I/D cache 位于 bridge 之后、fabric 之前每腿一套；shared core 头不 include
  `ch-cache`）；全仓仍仅一个共享 SoC core 定义；扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`
  覆盖 full（+ 正反例投毒）绿；无 cache 路径（mini）零回归；`examples/ch-riscv-full-soc/` 设计头 + TB 存在、无 `src/`。
- [ ] **A2 S=1 带 cache 端到端**：AXI4-Lite（id=0）与 APB 参考协议带 cache 跑官方 riscv-tests 子集（固定 12 个：
  `rv32ui-p-simple/add/beq/jal/lb/lh/lw/sb/sh/sw/ld_st/st_ld`）+ 手推微程序 + `SB`/`SH` 读回 + 邻字节保持
  （复用既有 images；手推期望、禁抄仿真输出；负向对照 tohost=3）；顶层观察口 `obs_pc`/`obs_instret`/`fetch_err`/
  `data_err`/`opcode_err` + `tohost`（写穿后外部 RAM 从端 `0x8001_0000` store 事件）；输出
  `RESULT: checks=N fails=0`（N>0）；I/D 并发功能不变量（不写固定拍数期望）。
- [ ] **A3 S=2（RAM + MMIO 窗口）微程序用例**：`FullSocMap` = `{0x8000_0000, 0x20000}` + `{0x1000_0000, 0x1000}`；
  `MemMappedCore` + `WindowTable` 两窗口两从口（每从口各自下游/适配器/从端）；MMIO 窗口旁路/不分配/不填充、
  错误原样返回；cache 可缓存窗口 == fabric RAM 窗口 `static_assert`（含可编译正例/负例目标）；`S=1` 与 `S=2`
  两种装配均通过。
- [ ] **A4 D7 系统复位（带 cache）**：TB 从端与 SoC 共接 `rst_n`；途中在途事务/缓存 fill 被复位放弃后首笔事务
  正确、无旧响应误配；`rst_n` 清空 cache 有效位/tag/在途状态（不复活旧行）；`rst_n=0` 期间行为稳定；
  CPU-only 复位不在契约内（文档/测试一致）。
- [ ] **A5 无额外缓冲**：路径只有 `core → bridge → cache → fabric`；无 InstructionBuffer/StoreBuffer/直通 shim；
  无旧 `ICachePrefetch`/`DCacheWriteBuffer` 名号冒充。
- [ ] **A6 示例登记与守恒**：`CH_TRACKED_EXAMPLE_TARGETS` / `.non-product-lines`（含 `examples/ch-riscv-full-soc`）/
  `examples-rtl-sim-exclusions.tsv` / 扩展既有 `scripts/verify_examples_ch_cpu_emit.sh` / `runtime-budget-registry.tsv`
  （官方镜像实测 guard-example 行）/ 根 `AGENTS.md` `examples 的 main() 程序` 计数/AUTO 块 / `verify_agents_size.sh`
  同步且绿；`examples/ch-riscv-mini` 与 mini SoC 零回归；`verify_no_duplicate_rv32i_headers.sh` 通过。
- [ ] **A7 双后端/残余风险**：SoC 端到端首期单后端（继承 ADR-096 D5 L5）并在 change 显式登记残余风险；
  根 `tests/test_ch_riscv_full_soc*.cpp` 结构/组件测试双后端 parity（如该测试为纯组件判据；interpreter + verilator，
  `verilator_e2e` 标签）；计数锚点按实增同步。
- [ ] **A8 文档/护栏/保护面**：`include/AGENTS.md` 不改（本 change 不新增 include 目录）；`address-map-sites.tsv`（若增
  地址常量）同步；扩展
  `scripts/verify_ch_riscv_soc_structure.sh` / `verify_examples_ch_cpu_emit.sh` / `verify_ch_cpu_no_cpu_dep.sh`
  （均含 `--self-test` 投毒）；`verify_examples_ch_cpu_emit.sh` / `verify_example_test_wiring.sh` /
  `verify_examples_rtl_sim_coverage.sh` / `verify_runtime_budget_registry.sh` / `verify_product_lines.sh` /
  `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_test_counts.sh` / `verify_docs_links.sh` /
  `verify_input_port_required_registry.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh` 全绿；保护面
  （**源码/既有文档路径**，ADR-098 D6 清单）零 diff（`examples/CMakeLists.txt`、`.non-product-lines`、`.rddf/checks/*`、
  `include/AGENTS.md`、根 `AGENTS.md` 锚点属允许的登记/文档面）；ADR-092..097 正文零 diff；全量构建 0 error
  （并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）。

## Capabilities

- **新增**：`ch-riscv-soc-full` —— full SoC 组合契约（共享 core 的 cache-enabled 配置 · I/D cache 位置 ·
  S=1/S=2 多从口拓扑 · cache 窗口 ⊂ fabric RAM 窗口 · MMIO 旁路 · D7 系统复位 · 带 cache 端到端口径）。
  经 change spec delta（ADDED）新增。
- **复用/不改**：`ch-cache-stream-semantics`（上游 change）· `ch-riscv-soc-mini`（上游 change）·
  `ch-cpu-mem-bridge`（上游 change）· `generic-interconnect-contract` · `examples-rtl-sim-coverage`。

## Impact

- **改动面**：`examples/ch-riscv-soc-common/**`（扩展 cache 配置与窗口断言）· `examples/ch-riscv-full-soc/**`（新）·
  `examples/CMakeLists.txt` · `examples/.non-product-lines` · `.rddf/checks/examples-rtl-sim-exclusions.tsv` ·
  `.rddf/checks/runtime-budget-registry.tsv` · 结构判据护栏/测试（扩展）· 根 `AGENTS.md` 计数锚点/AUTO 块 ·
  change 文档。
- **保护面零改动**（源码/既有文档路径）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `include/ch-cpu/**`、`include/ch-cache/**`（仅消费，不修改；cache 缺陷按 blocker 退回）·
  `include/{chlib,core,bundle,utils}/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`、mini SoC）、
  ADR-092..097 正文；登记/文档面（`examples/CMakeLists.txt`、`.non-product-lines`、`.rddf/checks/*`、`include/AGENTS.md`、
  根 `AGENTS.md` 锚点）允许改动。
- **风险**：① 窗口子集关系未装配期校验 ⇒ 设备被缓存/越界 ⇒ A3 负例；② cache 与 fabric 复位语义不一致 ⇒
  A4；③ 共享 core 改 cache 路径导致 mini 回归 ⇒ 无 cache 路径回归用例；④ `S=2` 从口/窗口不匹配 ⇒ `WindowTable`
  N==S 静态断言；⑤ 官方镜像带 cache 的行为期望需手推；⑥ 单后端残余风险显式登记；⑦ 新 `main()`/target 计数锚点同步。
- **依赖**：上游硬依赖 = `ch-riscv-mini-soc-2026-12` + `ch-cache-stream-native-2026-12` +
  `ch-cpu-mem-bridge-2026-12`；ADR-098（Accepted）D1/D3/D7 为设计权威。

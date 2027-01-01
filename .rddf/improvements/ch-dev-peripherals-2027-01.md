---
name: ch-dev-peripherals-2027-01
priority: P1
source: ADR-106（Accepted · 2027-01-01 用户签批 · oracle 3 轮 → APPROVE · critic 1 轮 APPROVE
  · 0 BLOCKER；V10 dated addendum 同日签批）· 用户 2027-01-01 裁决：6 个 AXI4-Lite 外设迁 include/ch-dev
  + 寄存器归 IP 本体（DMA 单列）+ 共享 canonical 从端骨架 + 每 IP ≥1 条 ch-verif 驱动场景
phase: phase-6
category: interconnect
type: feature
状态: approved（planner 2027-01-01 起草并批准 · ADR-106 Accepted · metis 第 1 轮批量已处置 · 待 builder
  P0）
状态依据: planner 2027-01-01 依据 ADR-106（Accepted · 审稿记录 `.rddf/reviews/ADR-106-ch-dev-peripheral-ip.md`）+
  用户签批起草并批准；metis 第 1 轮（2027-01-01 · 与 ch-dev-dma-2027-01 合并轮）已逐条处置（见 `## metis 结论`）
created_at: 2027-01-01
evidence: unmeasured
依赖: ADR-106, ADR-099, ADR-094, ADR-101, ADR-092, ADR-093, ADR-083, ADR-104, ADR-105
上游依赖: 无（共享骨架由本 change 从 `ChMemMappedRegBlock` 协议部分抽出；不依赖未立项 change）
下游依赖: '`ch-dev-dma-2027-01`（硬前置 = 本 change：共享骨架 / `ChMemMappedRegBlock` 委托收敛 / `up↔SSig`
  helper 先落地）'
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
revision_count: 1
last_feedback_id: feedback-20270101-001
last_feedback_at: '2027-01-01T13:47:57+00:00'
feedback_status: needs-revision
---

# Improvement: `ch-dev` 外设 IP —— 6 个 AXI4-Lite 外设迁入 `include/ch-dev`（canonical 从端 + 寄存器归 IP 本体 + 共享骨架）

**主题**: ch-dev 外设 IP：6 AXI4-Lite 外设迁 ch-dev + DMA 继任（canonical）

- **关联 ADR**: `docs/adr/ADR-106-ch-dev-peripheral-ip.md`（**Accepted** · 2027-01-01 用户签批 · 含 `dated addendum（2027-01-01 · ch-verif 流量发生器驱动场景验收补充）` = V10 生效）· ADR-099 D4/D7（`ch-dev` 库边界，ADR-106 Amends ① 范围扩展）· ADR-094 D1（`include/axi4/**` 冻结，Amends ② 无决策变更）· ADR-101 D5（库族分类）· ADR-092/093（canonical/协议适配器）· ADR-083（地址映射单一真相）· ADR-104/105（`ch-verif` 流量库与流族 — V10 场景的护栏/契约依据）
- **审稿指针**: `.rddf/reviews/ADR-106-ch-dev-peripheral-ip.md`（oracle 3 轮 + critic 1 轮；V10 增补 oracle 2 轮 + critic 1 轮）
- **关联 change**: `openspec/changes/ch-dev-peripherals-2027-01/`（目录由 planner 创建；**`proposal.md` 待 builder P0 由本 improvement 生成** · planner 不创建 openspec proposal）
- **roadmap fragment**: `.rddf/roadmap/features/feat-ch-dev-peripherals.md`（`active` · phase-6）
- **上游依赖**: 无
- **下游依赖**: `ch-dev-dma-2027-01`（硬前置：本 change 的共享骨架 / RegBlock 收敛 / `up↔SSig` helper 先落地，见 ADR-107 D6）
- **不在本稿范围**: DMA 继任（`ch-dev-dma-2027-01`）· `include/axi4/**` 的改动或旧头物理淘汰（须另立退役 ADR + 独立移除 change，ADR-094 D1:45）· SoC 示例迁移（`examples/riscv-soc` / `stream-full-soc` / `axi_soc_example_top.h`）· `ChMemMappedRegBlock` 公开契约变更 · 通用寄存器 DSL · 窄读 / `len>0` burst / 多 outstanding · ADR-106 D1–D7 决策重开

## metis 结论

- **本轮覆盖清单（批量 1 轮 · 2027-01-01）**：① 新建 `ch-dev-peripherals-2027-01`（本稿）② 新建 `ch-dev-dma-2027-01`。metis 输出为**材料**，逐条处置由 planner 落盘：

| # | 严重度 | finding | 处置 |
|---|---|---|---|
| H1 | BLOCKER | ADR-106 V8b 要求 `backlog` 载体 = `.rddf/improvement-suggestions.md` 具名条目；实测零命中；ADR change 指针/AC 映射未回填 | ✅ 已补 `.rddf/improvement-suggestions.md` 两行（含前置/ADR 指针）+ `.rddf/improvement-approved.md` 两行 + 更新 `.planner-state.json` / `.planner-handoff.json`（awaiting_builder 顺序 peripherals 先、dma 后）· ⚠️ ADR 正文「关联 change / AC 映射」回填属 **architect 域**（planner 写集不含 `docs/adr`）⇒ 列为待 architect 回填（本稿 A1–A10 即 V1–V10 逐条映射） |
| A1 | BLOCKER | 骨架头 / `up↔SSig` helper 落点二选一未定 ⇒ 条件式 AC 不可预审 | ✅ 钉死：共享骨架头 = `include/ch-dev/ch_dev_slave_core.h`（非 Component）；`up↔SSig` helper 落同头（不落 `include/interconnect/**` ⇒ 不触发 `verify_interconnect_protocol_isolation.sh`）；`example-only-headers` 不登它（有库侧消费者），只登 6 叶头 |
| A2 | BLOCKER | 保留「或同一 change 严格串行」备选 ⇒ builder 会自选 | ✅ 删该备选：两 improvement / 两 change；硬前置 = 本 change 先落骨架 / RegBlock 收敛 / helper（DMA 稿 A9 增 grep 断言） |
| A3 | SHOULD_FIX | capability 两处留「或」（扩展 `ch-memmapped-device` 或新 capability） | ✅ 钉死：本 change 在 `ch-memmapped-device` 下 `## ADDED Requirements`；不可行才走 architect dated addendum |
| A4 | SHOULD_FIX | 语义表 + delta 表「写 RTL 前冻结」无落点/时点判据 | ✅ 钉死：落 `openspec/changes/ch-dev-peripherals-2027-01/design.md` 具名小节（语义表 / delta 表）；判据 = 表所在 commit 早于首笔 RTL 文件 commit |
| A5 | SHOULD_FIX | 复述丢判据：A3 漏「通用机制（含 W1C）专用最小夹具」；A9 把 V9 两腿压成二选一 | ✅ 已恢复：A3 补「通用机制（含 W1C）由专用最小夹具覆盖 + 每 IP 只覆盖语义表实际条目」；A9 恢复两腿（`Axi4LiteAdapter` ingress `IDW=1` 承 `BRESP/awsize/SLVERR/DECERR`；另 `IDW=4` `MemMappedCore` 同 `IDW` canonical 验 id 回显）；全部 AC 标「判据体以 ADR-106 Vk 原文为准」 |
| A6 | SHOULD_FIX | 数值登记面缺失：`EXPECTED` 未给数；`runtime-budget-registry.tsv` 未提；`verify_agents_size.sh` 缺；CI `EXPECT` 无 per-target 下界；先行批次 baseline 载体规则缺 | ✅ 补：`EXPECTED 71 → 77`；`runtime-budget-registry.tsv` 若登记 `budget_s == CMake TIMEOUT == 600`；A7 补 `verify_agents_size.sh` 与 `主 + --self-test` 括注；A10 补经 `EXPECT[test_ch_verif_<ip>_scenario]=该文件 DUAL_BACKEND_TEST_PAIR 调用数`；A7 补「先行批次 `__io` 头先合时 baseline 载体可暂指 V3 测试文件与具名用例」 |
| A7 | SHOULD_FIX | `verify_header_odr.sh` 对新头恒绿（只覆盖 `ch.hpp` 闭包） | ✅ A7 补「2-TU include 新头（骨架头 + 6 叶头）ODR 链接目标」；`verify_header_self_contained.sh` 扫描面含新头（逐头实测） |
| A8 | SHOULD_FIX | 漏 `verify_rst_n_wiring.sh` 注释禁类名陷阱 / `input-port-required-registry.md` 6 行 / 自证载体括注 | ✅ A7 补齐（6 组件行 + 宏体直接驱动 `rst_n`；测试注释不写带 `rst_n` 的类名，改用角色名） |
| A9 | SHOULD_FIX | 需负向判据：6 外设不引用 `ChRegSpec`/`RegEntry`（防退化通用寄存器 DSL） | ✅ A1 增该负向判据 |
| A10 | NIT | 四重复述 ADR 且 paraphrase 删改判据 | ✅ 架构依据/关键场景压指针 + 增量；AC 行明示「索引，判据体以 ADR-106 Vk 原文为准」 |
| B1 | SHOULD_FIX | 共享锚点/根 AGENTS.md 体积余量（71,013 B / FAIL 73,728 B） | ✅ 加规则：锚点取 peripherals 合入后实测值，禁并行改同一批数字；根 `AGENTS.md` 只改数字 + 一行指针（细节落 `include/ch-dev/AGENTS.md`） |
| B2 | SHOULD_FIX | K2 集合精确陷阱（`pwm_out_0..3` 展开、逗号无空格、`baseline_snapshot` 非空） | ✅ A7/A10 写「以 `verify_ch_verif_coverage.sh` K2 实测相等为准；excluded 展开字面名禁 `..`」 |
| B3 | NIT | `V8a/V9a` 已闭但仍未勾 / `verify_interconnect_fabric_boundary.sh` 噪声 | ✅ A8 拆 A8a `[x]`（ADR 收口已闭）与 A8b `[ ]`（实施 change 承接）；fabric boundary 保留为「确认 `FABRIC_DENY` 已含 `ch-dev/`（实测已有）」注记 |

## 架构依据

- **ADR-106 D1**：6 个外设 IP 落 `include/ch-dev/peripherals/`（`ch_gpio.h` / `ch_uart.h` / `ch_timer.h` / `ch_pwm.h` / `ch_i2c.h` / `ch_spi.h`；类 `ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`，namespace `ch::ch_dev`）；**一个 IP = 一个组件 = 一个 MMIO 窗口**；窗口几何（`WindowBase` / `WindowSize`）以模板实参注入（`ch-dev` 内禁 SoC 基址字面量）；编译期守卫（`offset+4 <= WindowSize`、`NUM_CHANNELS==4`、`DATA_WIDTH∈{8,32}`、`COUNTER_WIDTH==32` 等 + 固定 token + 负例 TU + 正例对照）。
- **ADR-106 D2**：端口封闭清单（`up` = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` 读写合计单 outstanding + 根级 `rst_n` + 旧功能侧根端口；I2C 删两个未读 `_in`）；`up` 绝对字节地址；装配拓扑 = `MemMappedCore` 下游 `SSig`（库层 cross-view helper：`up↔SSig`）；设备对到达 `up` 的一切非法请求回保持型 `SlaveErr`（绝不 `DecErr`、绝不 `ready=0` 拒收）；依赖边界不变（禁 `axi4/**` / `interconnect/proto/**`）。
- **ADR-106 D3**：寄存器与功能逻辑同属 IP 组件；**共享骨架不持业务寄存器存储**（只持协议 FSM / 锁存 / 错误计数 / 合法性 / 排空 / 保持 / id / 掩码）；IP 持全部业务 `ch_reg` 与每寄存器唯一 `next`；值通道 = `rd_hit`/`wr_hit`/`rd_data_in` + 一次性 `rd_accept`/`wr_commit`（`wr_commit` 附锁存写目标）+ `wr_data_raw`/`wstrb`/`byte_mask`；读快照/读清在 `rd_accept` 拍；写副作用只接 `wr_commit` 脉冲（反压不重触发）；不做通用寄存器 DSL；机制词汇表（RO/RW/W1C/读清/写触发脉冲/自硬件更新/组合输入/字段掩码）+ 专用最小夹具。
- **ADR-106 D4**：共享骨架从 `ChMemMappedRegBlock` 协议部分抽出；`ChMemMappedRegBlock` **内部委托同一骨架**（公开模板签名/端口/观测行为不变，`test_ch_dev` + `ch-memmapped-device` 判据为 golden）。
- **ADR-106 D5**：封闭 delta 白名单（四类互斥：`canonical强制` / `本 ADR 签批的缺陷修复 delta`（仅三项：CTRL `wstrb[0]`、Timer enable 门控+TIMEOUT W1C、`LENGTH` 无回绕计数…以 ADR-106 D5 原文为准）/ `等价` / `总线粒度 delta`）；语义表 + delta 表**写 RTL 前冻结**并评审；白名单外判红。
- **ADR-106 D6/D7**：同拍竞争/事件位/反压规则；不改 `include/axi4/**`；不授权物理淘汰（旧头淘汰另立退役 ADR）；三份主 spec 本批零 diff；V10 ch-verif 场景（`ch-verif-coverage.tsv` `kind=baseline` + 与 `__io` 头同批原子落地）。
- **用户裁决（2027-01-01）**：① 范围 = 6 外设迁 ch-dev + 寄存器归 IP 本体，DMA 单列 ② 共享骨架 + 各 IP 寄存器表 ③ 寄存器与功能同组件 ④ Timer 批准修复 ⑤ I2C 路线 A ⑥ SPI `CTRL.START` 触发 + 修复活 `wdata` 取样 ⑦ 维持 ADR-094 D1:45（不豁免另立退役 ADR）⑧ 每个新 IP ≥1 条 ch-verif 驱动场景（V10）。

## 范围

- **In Scope**：
  - **共享 canonical 从端骨架**（从 `ChMemMappedRegBlock` 协议部分抽出；非 Component、无端口面）——IP 手写寄存器语义接入其值通道（`rd_hit`/`wr_hit`/`rd_data_in`/`rd_accept`/`wr_commit`/`wr_data_raw`/`wstrb`/`byte_mask`）；
  - **`ChMemMappedRegBlock` 内部委托同一骨架**（公开契约/行为不变，V6）；
  - **6 个外设 IP**：`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`（`ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi` · `up` + 根级 `rst_n` + 功能引脚 · 寄存器表 · 功能逻辑 · 编译期守卫）；
  - **语义表 + delta 表**（写 RTL 前冻结；四类互斥；白名单外判红）与**每 IP 寄存器语义表**（偏移/宽度/复位/属性/读副作用/写副作用/更新源/功能侧驱动）；
  - **库层 cross-view helper**（`up` ↔ `SSig` 的接线 helper；ADR-106 D2）；
  - **判据**：V1–V9（双后端手推期望 + 变异自证 + 装配级链路）+ **V10** ch-verif 流量发生器驱动场景（6 IP 各 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp` + `ch-verif-coverage.tsv` `kind=baseline` 行 + excluded 行 + `ch-verif-coverage.tsv` 与 `__io` 头同批原子落地）；
  - **登记/护栏/锚点**：`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md`（`verify_agents_size.sh`）· 主题文档 · 字段契约表（`core:ch_dev` 6 新行）· `input-port-required-registry.md` · `example-only-headers.tsv` + `EXPECTED`（只登零库侧消费者新叶子头）· 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `non-perf` / `tests/test_*.cpp`）· CI ch-verif marker 证据步 `EXPECT` 数组；
  - **OpenSpec**：在 `ch-memmapped-device` 下以 `## ADDED Requirements` 扩展 6 外设 IP 契约（**不新开 capability**；若实施时发现结构不可行 ⇒ 走 architect dated addendum，不由 builder 自选）· `verify_openspec_delta.sh` 绿 · 禁 `--skip-specs` · `## Purpose` 归档后手工更新（`ch-memmapped-device` 的 Purpose 归档后同步适用面）。
- **Out of Scope**：
  - DMA 继任（`ch-dev-dma-2027-01`）；
  - `include/axi4/**` 的任何改动 · 旧外设/旧 DMA 的物理淘汰或 `[[deprecated]]`（须另立退役 ADR + 独立移除 change · ADR-094 D1:45）；
  - SoC 示例迁移（`examples/riscv-soc` / `stream-full-soc` / `axi_soc_example_top.h` 仍消费旧头）；
  - 三份主 spec（`axi-slave-conformance` / `dual-backend-test-coverage` / `axi-dma-boot`）的改动；
  - `ChMemMappedRegBlock` 公开模板签名/端口/观测行为变更；通用寄存器 DSL；窄读 / `len>0` burst / 多 outstanding / 任意 DW；
  - 旧测试（`tests/test_axi_dma*.cpp` / `examples/ch-dev` 既有场景）的改写（保持 golden）。

## 关键场景

- **S1 · 6 个外设 IP 迁入**：每 IP 在 `include/ch-dev/peripherals/` 为单个组件（`up` + `rst_n` + 功能引脚，功能引脚沿用旧名，delta 表登记者除外），寄存器与功能逻辑同组件，无 `reg_*` 裸线。
- **S2 · 共享骨架 + RegBlock 收敛**：骨架不持业务寄存器存储；6 IP 手写寄存器语义接入值通道；`ChMemMappedRegBlock` 内部委托同一骨架且公开行为/既有 `test_ch_dev` 判据零回归。
- **S3 · 语义表事前冻结 + 封闭 delta**：每 IP 语义表与 delta 表在写 RTL 前冻结评审（四类互斥）；白名单外判红；`CTRL wstrb[0]`、Timer enable 门控 + TIMEOUT W1C、I2C 路线 A（`CTRL 0x07 → 读回 0x01`）、SPI `CTRL.START` + 修复活 `wdata` 等按 ADR-106 D5 落地。
- **S4 · V10 ch-verif 驱动场景**：每 IP 一条 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（`MemMappedDriver` 绑 `up`；真值表单源 + 手推非零写值 + `@expect-source: hand-derived`/`@observe`；双后端；每 IP 读写往返 + 写副作用/事件锚点 + 真实未映射偏移错误路径）；`ch-verif-coverage.tsv` `kind=baseline` + excluded 行 K2/K4/K5 合法且与 `__io` 头同批原子落地。
- **S5 · 装配级链路（V9）**：≥2 个代表 IP 挂 `MemMappedCore`（或带 `Axi4LiteAdapter` ingress 链路）：合法读写 `OKAY` · RO 写 `BRESP=0` · 窗口内未命中偏移 `SLVERR(2)` · fabric 窗口外/`kErr` `DECERR(3)` 且设备请求计数 0 · L2 窄 `awsize` 拦截 `SLVERR` · `IDW≠1` 同 `IDW` canonical 信号回显 · 共享 `rst_n` 无死锁 · `toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND`/`WIDTHTRUNC`。

## Why

- **ADR-106 已 Accepted（2027-01-01 用户签批）**：6 个 AXI4-Lite 外设（`include/axi4/peripherals/axi_{gpio,uart,timer,pwm,i2c,spi}.h`）绑定 AXI4-Lite 端口面、且寄存器与功能逻辑（及 DMA 的 regs 块 + 裸线控制面）分离 ⇒ 无法在新互连层（fabric + `interconnect/proto/*` 适配器）复用 ⇒ 迁入 `include/ch-dev/` 统一用 canonical 从端 `up` 驱动。
- **`axi4-legacy-retirement` 资产矩阵 B3 批次**：8 个 AXI 外设无替代 ⇒ 继任路线 = `ch-dev` 原生重实现（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md:83,106-108`）；本 change 交付 6 个（DMA 单列 `ch-dev-dma-2027-01`）。
- **寄存器归 IP 本体（用户核心诉求）**：一个 IP = 一个组件 = 一个 MMIO 窗口；消除跨组件 `reg_*`/`status_*` 裸线。
- **共享骨架不重复协议样板**：协议 FSM / 反压 / 单 outstanding / 错误分层 / 字节道只一份（`ChMemMappedRegBlock` 也收敛到同一骨架）。

## What Changes

- 新增 `include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`（6 个 IP；各含 `up` + 根级 `rst_n` + 功能引脚 + 寄存器表 + 功能逻辑，寄存器语义手写接入骨架）。
- 新增/抽出共享 canonical 从端骨架头 **`include/ch-dev/ch_dev_slave_core.h`**（非 Component、无端口面）；`include/ch-dev/ch_mem_mapped_reg_block.h` 内部改为委托同一骨架（公开契约不变）。
- 新增 `up↔SSig` 库层 cross-view helper（落**同头** `include/ch-dev/ch_dev_slave_core.h`；不落 `include/interconnect/**`；不依赖 `examples/**`）。
- **语义表 + delta 表落 `openspec/changes/ch-dev-peripherals-2027-01/design.md` 具名小节**（语义表 / delta 表；写 RTL 前冻结；判据 = 表所在 commit 早于首笔 RTL 文件 commit）。
- 新增双后端判据（V1–V9 对应）：组件/端口封闭清单 + 编译守卫 + 寄存器语义与行为（含地址锁存/反压/跨拍/复位/波形/变异）+ 数据面（此处为从端）+ 装配级链路。
- 新增 V10 ch-verif 场景：`examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（6 个）+ CMake target + CI `EXPECT[test_ch_verif_<ip>_scenario]=该文件 DUAL_BACKEND_TEST_PAIR 调用数` + `CH4_ANCHOR` 增行 + `EXAMPLES_TEST_SOURCES` 锚点（按实际新增 `.cpp` 数）；`.rddf/checks/ch-verif-coverage.tsv` 增 `kind=baseline` 行（6 器件 up + excluded 行）+ `docs/architecture/ch-verif-traffic-library-contract.md` §10.1 dated 注；`runtime-budget-registry.tsv` 若登记 `budget_s == CMake TIMEOUT == 600`。
- 登记面/护栏/锚点同步（见「范围 · In Scope」）。
- OpenSpec：实施 change 以 `## ADDED Requirements` 扩展 `ch-memmapped-device`（或新 capability，由 proposal 定）；`verify_openspec_delta.sh` 绿。

## Acceptance

> 单一权威 = ADR-106 V1–V10（含文末 dated addendum V10）；**本表 A 行为索引（判据体以 ADR-106 Vk 原文为准）**；每条须有工具证据（命令 + 输出摘要），禁凭 AC 文本推断。

- [ ] **A1 = ADR-106 V1** 组件/端口封闭清单与编译守卫：6 组件存在（路径/类名）；`__io` 成员集合 == 每 IP 封闭端口清单（`up` + `rst_n` + 功能引脚；I2C 已删两个 `_in`）；无 `ChMemMappedRegBlock` 类型名/子实例；骨架为非 Component 且无 `ch_in`/`ch_out`；**6 外设不引用 `ChRegSpec`/`RegEntry`（防退化通用寄存器 DSL）**；端口全具名；`ch-dev` 内无 SoC 基地址字面量；编译守卫固定 token + 负例 TU + 正例对照（`STRICT_STATIC_ASSERT`）覆盖 `DW==32&&SW==4` / `AW>=8&&IDW>=1` / 窗口 pow2·对齐·不越 AW / 寄存器 `offset+4<=WindowSize` / `NUM_CHANNELS==4` / `DATA_WIDTH∈{8,32}` / `COUNTER_WIDTH==32`。
- [ ] **A2 = ADR-106 V2** 依赖/冻结/命名：`verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）绿；测试命名 `tests/test_ch_dev_periph*.cpp` / 负例 `tests/compile_fail/ch_dev_periph_*.cpp` / CTest target 名含 `ch_dev`（仅单测 target）；`tests/test_ch_dev_periph*.cpp` 不得 include/引用 ch-verif；`.d` 非空（先构建相关 target）；`include/axi4/**` 零 diff；三份主 spec 不动。
- [ ] **A3 = ADR-106 V3** 寄存器语义表与行为判据（双后端 · 手推期望）：语义表写 RTL 前冻结（落 `design.md` 具名小节 · 所在 commit 早于首笔 RTL commit）；**通用机制（含 W1C）由专用最小夹具覆盖 + 每 IP 只覆盖其语义表实际条目**；覆盖 CTRL 各 IP 的访问属性/字节道/读快照/RO 写 `Okay`/未命中偏移 `SlaveErr`/非法请求错误格式（`len+1` 拍末拍 `last=1`、`data=0`/`corrupt=0`、写排空至 `last` 后保持型 `SlaveErr`、`id` 回显）/反压保持 ≥2 拍/反压期副作用恰好 1 次/跨拍反压不丢事件/中途 `rst_n` 逃生/窗口外·未对齐禁别名/**地址锁存判别**/复位 reset 值/副作用时点（读 `rd_accept` 拍 / 写 `wr_commit` 拍）；载荷级波形手推断言（UART 8N1、SPI `cs/sclk/mosi` 含「提交后改写 `wdata` 不影响已启动帧」、PWM 周期/占空比、GPIO 引脚/`irq`、Timer 门控/重载/超时/W1C）；变异自证（去 set-over-clear / 副作用接电平 / 复活别名 / 读数据不锁存 / SPI 回活 `wdata` 源 ⇒ 必红，还原后重建复绿）。
- [ ] **A4 = ADR-106 V4** 语义/delta 表事前冻结：写 RTL 前落盘并评审；每行含 `旧代码 file:line` / 旧实际行为 / 新行为 / 类别（四类互斥）；白名单外 delta = 红；`canonical强制` 覆盖 D5 全部条目；预授权缺陷修复逐条对齐 D5；非 delta 公共子集可有新旧事务级差分（辅助，不作唯一判据）。
- [ ] **A5 = ADR-106 V5** 同拍竞争：D6 逐寄存器优先级/事件位读回/busy 时事件位规则在语义表钉死 + 同拍竞争判别用例（含读清×新数据、W1C/RW 写×硬件置位）。
- [ ] **A6 = ADR-106 V6** RegBlock 收敛：`ChMemMappedRegBlock` 内部委托共享骨架；公开模板签名/端口/观测行为不变；`test_ch_dev` 与 `ch-memmapped-device` 判据零回归。
- [ ] **A7 = ADR-106 V7** 登记面闭合清单（按各脚本真实自证载体全绿）：`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md`（**只改数字 + 一行指针**，细节落 `include/ch-dev/AGENTS.md`；现 ~71KB / FAIL 73,728 B ⇒ 余量 ~2.7 KB）· `docs/architecture/generic-interconnect-architecture.md`；`input-port-required-registry.md`（**6 个组件行**，每组件指向确实实例化它的测试文件 + 宏体直接驱动 `rst_n`）+ `verify_input_port_required_registry.sh` + `verify_rst_n_wiring.sh`（**测试注释不写带 `rst_n` 的类名，改用角色名**）；`example-only-headers.tsv` + **`EXPECTED 71 → 77`**（只登 6 个叶头；骨架头 `ch_dev_slave_core.h` 有库侧消费者**不登**；`AGENTS.md` 不计）+ `verify_example_only_headers.sh`；字段契约（6 新行 `core:ch_dev` 10 列 + 捕获测试名在 `interconnect_field_contracts.py` 扫描 glob 内 + 错转接变异）+ `verify_interconnect_field_contracts.sh`；`verify_port_naming.sh`；`address-map-sites.tsv` + `verify_address_map_single_truth.sh`（**由实跑结果决定是否扫到 `riscv::k*` 引用**）；`ch-verif-coverage.tsv`（K2/K4/K5；**以 `verify_ch_verif_coverage.sh` K2 实测相等为准**；excluded 展开 `pwm_out_0..3` 为字面名禁 `..`；逗号后无空格；`baseline_snapshot` 非空）+ `verify_ch_verif_coverage.sh`（主 + `--self-test`；**随 `__io` 头无条件生效**）+ `verify_interconnect_fabric_boundary.sh`（主 + `--self-test`；确认 `FABRIC_DENY` 已含 `ch-dev/` — 实测已有，无需改）；**`__io` 头 + `ch-verif-coverage.tsv` 行及载体同批原子落地**（**先行批次只合 `__io` 头时，`kind=baseline` 载体可暂指 V3 测试文件与具名用例**，V10 批再切场景载体）；新增 V10 examples 源文件时另需 `verify_example_assertion_quality.sh`（主；`CH4_ANCHOR` 增行）+ `verify_assertion_quality_fixtures.sh`（自检载体）+ `verify_example_test_wiring.sh`（主 + `--self-test`）+ `verify_dual_backend_parity.sh`（主 + `--self-test`）；`verify_agents_size.sh`；计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`（ch-dev 组按实际新增 `.cpp` 数） / `non-perf` / `tests/test_*.cpp` — **取合入后实测值**）；`verify_public_api_visibility.sh`（change `## 用户可见变更` + CHANGELOG）；`verify_header_self_contained.sh`（扫描面覆盖新头）+ **新增 2-TU include 新头（骨架头 + 6 叶头）的 ODR 链接目标**（`verify_header_odr.sh` 只覆盖 `ch.hpp` 既有面，不构成对新头的判据）；OpenSpec（在 `ch-memmapped-device` 下 `ADDED Requirements` + `verify_openspec_delta.sh` 绿 + 禁 `--skip-specs` + `## Purpose` 归档后手工更新）。
- [x] **A8a = ADR-106 V8a** ADR 收口（**已闭 ✓ 2027-01-01**）：四要素齐 · oracle→critic 双审闭合 · 审稿报告落 `.rddf/reviews/ADR-106-ch-dev-peripheral-ip.md` · 用户签批 · Status Accepted · 外部两份 dated addendum 生效标注已更新（V10 addendum 同日签批生效）。
- [ ] **A8b = ADR-106 V8b** 实施 change 承接：backlog 已登记（`.rddf/improvement-suggestions.md` + `.rddf/improvement-approved.md` 具名条目 · 2027-01-01）· `.planner-handoff.json` `awaiting_builder` 含本 change · ⚠️ **ADR 正文「关联 change 指针 + AC 映射」回填属 architect 域**（planner 写集不含 `docs/adr`）⇒ 待 architect 回填（本稿 A1–A10 即 V1–V10 逐条映射）；V1–V7/V9/V10 的勾选主体 = 实施 change。
- [ ] **A9 = ADR-106 V9** 装配级链路（双后端 · **两条腿都要跑，非二选一**）：**AXI 腿**（`Axi4LiteAdapter` ingress，`IDW=1`）：≥2 代表 IP 合法读写 `OKAY` · RO 写 AXI `BRESP=0` · 路由窗口内未命中偏移 `SLVERR(2)` · fabric 窗口外/`kErr` `DECERR(3)` 且设备请求计数 0 · L2 窄 `awsize` 拦截 `SLVERR`；**`IDW≠1` 腿**：在 `IDW=4` 的 `MemMappedCore` 上用同 `IDW` canonical 信号驱动/监测（不经 `Axi4LiteAdapter`）验 `rd_beat_id`/`wr_resp_id` 逐笔回显；共享 `rst_n` 复位无死锁；`toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND`/`WIDTHTRUNC` 且顶层端口 ≤64 位。
- [ ] **A10 = ADR-106 V10** ch-verif 流量发生器驱动场景（6 IP 各 ≥1 条，`examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`）：每 IP 一 `.cpp` + 一 target（`add_executable(...)` 单行 · 同名 `add_test` · 四件套 `LABELS "base;verilator_e2e"`/`RESOURCE_LOCK "verilator_backend"`/PATH/`TIMEOUT 600` · 禁 `add_dual_backend_test` · target 以 `test_ch_verif_` 开头不含 `ch_dev`）；`MemMappedDriver` 绑 `up`（`attach` + `total_single_outstanding(true)`）+ 面外 `ch_in` 全显式驱动 + `@observe` 只列 DUT `ch_out`；真值表单源 + 手推非零写值 + 宏体内 `// @expect-source: hand-derived` + `// @observe:`；双后端；每 IP 读写往返 + 写副作用/事件锚点（按 ADR-106 V10 表：Gpio `0x5A`/`0x0F`/`INTERRUPT`→`irq`；Uart `0xA5` + `uart_rx=1`；Timer enable→W1C；Pwm `INTERRUPT` 1/0；I2c 路线 A `CTRL 0x07 → 0x01` + 事件抑制；Spi `CTRL=0x3` + `spi_miso=0`）+ 真实未映射偏移 + 精确 `kRespSlaveErr(2)` + 错后合法读 `kRespOkay`；`ch-verif-coverage.tsv` `kind=baseline` + excluded 全成员 + 同批原子落地；护栏（`verify_ch_verif_no_forbidden_dep.sh` · `verify_ch_verif_oracle_whitelist.sh` · `verify_ch_verif_coverage.sh` · `verify_example_test_wiring.sh` · `verify_dual_backend_parity.sh` · `verify_interconnect_fabric_boundary.sh` 主 + `--self-test`；`verify_test_counts.sh` 主；`verify_example_assertion_quality.sh` 主 + `verify_assertion_quality_fixtures.sh` 自检）；CI marker `EXPECT` 数组下界（每宏体恰 1 次 `mark_verilator_ran()`）。

## Capabilities

- **扩展**：`ch-memmapped-device` —— 增 6 个外设 IP 的 canonical 从端契约（每 IP 端口/寄存器表/语义/副作用时点/错误分层/共享骨架 + RegBlock 委托收敛 + 编译期守卫 + 装配级行为 + ch-verif 场景口径），经 change spec delta（ADDED Requirements）添加（或按 proposal 决策新 capability）。
- **复用/不改**：`generic-interconnect-contract`（canonical profile / `MemMappedCore` / L1/L2 · 不改）· `ch-memmapped-device` 既有 RAM/RegBlock 条款（除 RegBlock 内部委托同一骨架的行为保持重构）· `axi-slave-conformance` / `dual-backend-test-coverage` / `axi-dma-boot`（旧头契约 · 不改，退役 change 移交）· `ch-verif` / `ch-verif-stream-family`（V10 场景消费者 · 不改库）。

## Impact

- **改动面**：`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`（新）· 共享骨架头（新）· `include/ch-dev/ch_mem_mapped_reg_block.h`（内部委托 · 行为保持）· cross-view helper（库层）· `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 主题文档 · `tests/test_ch_dev_periph*.cpp` + `tests/compile_fail/ch_dev_periph_*`（新）· `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（6 个新）· `examples/ch-dev/CMakeLists.txt` · `.github/workflows/ci.yml`（`EXPECT`）· 登记表与计数锚点 · OpenSpec delta。
- **保护面零改动**：`include/axi4/**` · 三份主 spec · 旧测试（`test_axi_dma*.cpp` · `test_dma_boot.cpp` · 既有 `test_axi_*` 外设测试）· `include/ch-cpu/**` / `include/ch-cache/**`（不得 include `ch-dev`）· `include/cpu/**`。
- **风险**：① 静默改软件可见 MMIO 语义 ⇒ 事前冻结语义/delta 表 + 封闭白名单 + 手推双后端 + 变异自证；② 双 FSM 漂移 ⇒ RegBlock 委托同一骨架（V6）且 `test_ch_dev` golden；③ 并发共享文件（`AGENTS.md` 锚点 / `ci.yml` / 登记表）⇒ **锚点取本 change 合入后实测值；`ch-dev-dma-2027-01` 的锚点基线 = 本 change 合入后的实测值，禁两 change 并行改同一批锚点/登记面**；④ `ch-verif-coverage.tsv` K2 常驻 ⇒ `__io` 头与 tsv 行同批原子落地；⑤ 旧 SoC 示例仍消费旧头 ⇒ 并行期，退役另立 ADR；⑥ 根 `AGENTS.md` 仅余 ~2.7 KB ⇒ 只改数字 + 一行指针。
- **依赖**：上游 = 无；下游 = `ch-dev-dma-2027-01`（硬前置 = 本 change 的 S1 共享骨架 / RegBlock 收敛 / `up↔SSig` helper 落地）；设计权威 = ADR-106（Accepted · 2027-01-01）。

## Feedback

### feedback-20270101-001

- **source**: rdd-builder
- **kind**: ac-fail
- **created_at**: 2027-01-01T13:47:57+00:00
- **ref_change**: ch-dev-peripherals-2027-01
- **resolution**: open

#### Body

① kind: ac-fail（design_drift：需改已签批 ADR 决策面 ADR-106 V2/V9 · ADR-099 D7 ⑥ 才能继续）
② 阻塞点: tests/test_ch_dev_periph_assembly.cpp:24-25（#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h" 与 axi4_lite_ports.h）；scripts/verify_ch_dev_no_forbidden_dep.sh 红（3 violation · EXIT=1）：C1 两行（扫描面 tests/test_ch_dev*.cpp）+ C3（build/tests/CMakeFiles/test_ch_dev_periph_assembly.dir/test_ch_dev_periph_assembly.cpp.o.d 的依赖闭包含 include/interconnect/proto/**，C3 按 .d 文件名含 ch_dev 匹配）。该 include 自 HEAD 0edda896（Task 11 IDW=4 腿批）已存在，非本轮引入。
冲突三方：ADR-106 V2（要求 verify_ch_dev_no_forbidden_dep.sh 绿 + 测试命名 tests/test_ch_dev_periph*.cpp）· ADR-106 V9（要求 AXI 腿 Axi4LiteAdapter ingress 装配级判据 ⇒ 必然 include interconnect/proto/**）· ADR-099 D7 ⑥（护栏 C1 扫 tests/test_ch_dev*.cpp、C3 扫名含 ch_dev 的 .d 闭包）。
③ 需要什么决策（候选路径，请用户/architect 裁决）：
  a) 改护栏 scripts/verify_ch_dev_no_forbidden_dep.sh：为装配级测试 tests/test_ch_dev_periph_assembly.cpp 开 interconnect/proto/** 豁免（C1 + C3 同步，限定该文件名）+ --self-test 正反例投毒 ⇒ 触及 ADR-099 D7 ⑥ 记录（需 architect）；
  b) 把 V9 装配级测试移到 examples/ch-dev/tests/（V10 先例；target 名不含 ch_dev 以避开 C3 的 .d 名匹配）⇒ 需改 design.md V9 落点 + ADR-106 V2 命名口径 + 计数锚点；
  c) 其它 architect 裁决（如 V9 拆两腿：IDW≠1 腿留 tests/，AXI 腿移 examples/）。
④ 已完成 / 未完成：Task 1–11 已实现；工作区未提交 3 文件（AGENTS.md · openspec/changes/ch-dev-peripherals-2027-01/tasks.md · tests/test_ch_dev_periph_assembly.cpp），./build/tests/test_ch_dev_periph_assembly 7 case / 211 assertion 全绿（双后端）；本护栏冲突未修（等裁决）；Task 12/13 未做；全量验证未做。已按 design_drift 停整个 change 的剩余 task。
⑤ 建议的下一步指令草案：按裁决路径（a/b/c）修复 verify_ch_dev_no_forbidden_dep.sh 冲突并 --self-test 复跑 → 提交 Task 11 工作（按路径 add，git commit 单独成段）→ 推进 Task 12/13 → 全量验证 → P2.5/P3。


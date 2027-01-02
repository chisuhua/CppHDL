# ch-dev-peripherals-2027-01

**ac_sharing**: full
**source_improvement**: ch-dev-peripherals-2027-01
**siblings**: []

## Why

- **ADR-106 已 Accepted（2027-01-01 用户签批）**：6 个 AXI4-Lite 外设（`include/axi4/peripherals/axi_{gpio,uart,timer,pwm,i2c,spi}.h`）绑定 AXI4-Lite 端口面、且寄存器与功能逻辑（及 DMA 的 regs 块 + 裸线控制面）分离 ⇒ 无法在新互连层（fabric + `interconnect/proto/*` 适配器）复用 ⇒ 迁入 `include/ch-dev/` 统一用 canonical 从端 `up` 驱动。
- **`axi4-legacy-retirement` 资产矩阵 B3 批次**：8 个 AXI 外设无替代 ⇒ 继任路线 = `ch-dev` 原生重实现（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md:83,106-108`）；本 change 交付 6 个（DMA 单列 `ch-dev-dma-2027-01`）。
- **寄存器归 IP 本体（用户核心诉求）**：一个 IP = 一个组件 = 一个 MMIO 窗口；消除跨组件 `reg_*`/`status_*` 裸线。
- **共享骨架不重复协议样板**：协议 FSM / 反压 / 单 outstanding / 错误分层 / 字节道只一份（`ChMemMappedRegBlock` 也收敛到同一骨架）。
…

> 完整 Why 见 `.rddf/improvements/ch-dev-peripherals-2027-01.md`

## What Changes

**In Scope**:

- **共享 canonical 从端骨架**（从 `ChMemMappedRegBlock` 协议部分抽出；非 Component、无端口面）——IP 手写寄存器语义接入其值通道（`rd_hit`/`wr_hit`/`rd_data_in`/`rd_accept`/`wr_commit`/`wr_data_raw`/`wstrb`/`byte_mask`）；
- **`ChMemMappedRegBlock` 内部委托同一骨架**（公开契约/行为不变，V6）；
- **6 个外设 IP**：`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`（`ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi` · `up` + 根级 `rst_n` + 功能引脚 · 寄存器表 · 功能逻辑 · 编译期守卫）；
- **语义表 + delta 表**（写 RTL 前冻结；四类互斥；白名单外判红）与**每 IP 寄存器语义表**（偏移/宽度/复位/属性/读副作用/写副作用/更新源/功能侧驱动）；
- **库层 cross-view helper**（`up` ↔ `SSig` 的接线 helper；ADR-106 D2）；
- **判据**：V1–V9（双后端手推期望 + 变异自证 + 装配级链路）+ **V10** ch-verif 流量发生器驱动场景（6 IP 各 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp` + `ch-verif-coverage.tsv` `kind=baseline` 行 + excluded 行 + `ch-verif-coverage.tsv` 与 `__io` 头同批原子落地）；
- **登记/护栏/锚点**：`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md`（`verify_agents_size.sh`）· 主题文档 · 字段契约表（`core:ch_dev` 6 新行）· `input-port-required-registry.md` · `example-only-headers.tsv` + `EXPECTED`（只登零库侧消费者新叶子头）· 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `non-perf` / `tests/test_*.cpp`）· CI ch-verif marker 证据步 `EXPECT` 数组；
- **OpenSpec**：在 `ch-memmapped-device` 下以 `## ADDED Requirements` 扩展 6 外设 IP 契约（**不新开 capability**；若实施时发现结构不可行 ⇒ 走 architect dated addendum，不由 builder 自选）· `verify_openspec_delta.sh` 绿 · 禁 `--skip-specs` · `## Purpose` 归档后手工更新（`ch-memmapped-device` 的 Purpose 归档后同步适用面）。

### 关键场景

- **S1 · 6 个外设 IP 迁入**：每 IP 在 `include/ch-dev/peripherals/` 为单个组件（`up` + `rst_n` + 功能引脚，功能引脚沿用旧名，delta 表登记者除外），寄存器与功能逻辑同组件，无 `reg_*` 裸线。
- **S2 · 共享骨架 + RegBlock 收敛**：骨架不持业务寄存器存储；6 IP 手写寄存器语义接入值通道；`ChMemMappedRegBlock` 内部委托同一骨架且公开行为/既有 `test_ch_dev` 判据零回归。
- **S3 · 语义表事前冻结 + 封闭 delta**：每 IP 语义表与 delta 表在写 RTL 前冻结评审（四类互斥）；白名单外判红；`CTRL wstrb[0]`、Timer enable 门控 + TIMEOUT W1C、I2C 路线 A（`CTRL 0x07 → 读回 0x01`）、SPI `CTRL.START` + 修复活 `wdata` 等按 ADR-106 D5 落地。
- **S4 · V10 ch-verif 驱动场景**：每 IP 一条 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（`MemMappedDriver` 绑 `up`；真值表单源 + 手推非零写值 + `@expect-source: hand-derived`/`@observe`；双后端；每 IP 读写往返 + 写副作用/事件锚点 + 真实未映射偏移错误路径）；`ch-verif-coverage.tsv` `kind=baseline` + excluded 行 K2/K4/K5 合法且与 `__io` 头同批原子落地。
- **S5 · 装配级链路（V9）**：≥2 个代表 IP 挂 `MemMappedCore`（或带 `Axi4LiteAdapter` ingress 链路）：合法读写 `OKAY` · RO 写 `BRESP=0` · 窗口内未命中偏移 `SLVERR(2)` · fabric 窗口外/`kErr` `DECERR(3)` 且设备请求计数 0 · L2 窄 `awsize` 拦截 `SLVERR` · `IDW≠1` 同 `IDW` canonical 信号回显 · 共享 `rst_n` 无死锁 · `toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND`/`WIDTHTRUNC`。

**Out of Scope**:

- DMA 继任（`ch-dev-dma-2027-01`）；
- `include/axi4/**` 的任何改动 · 旧外设/旧 DMA 的物理淘汰或 `[[deprecated]]`（须另立退役 ADR + 独立移除 change · ADR-094 D1:45）；
- SoC 示例迁移（`examples/riscv-soc` / `stream-full-soc` / `axi_soc_example_top.h` 仍消费旧头）；
- 三份主 spec（`axi-slave-conformance` / `dual-backend-test-coverage` / `axi-dma-boot`）的改动；
- `ChMemMappedRegBlock` 公开模板签名/端口/观测行为变更；通用寄存器 DSL；窄读 / `len>0` burst / 多 outstanding / 任意 DW；
- 旧测试（`tests/test_axi_dma*.cpp` / `examples/ch-dev` 既有场景）的改写（保持 golden）。

## Capabilities

- **扩展**：`ch-memmapped-device` —— 增 6 个外设 IP 的 canonical 从端契约（每 IP 端口/寄存器表/语义/副作用时点/错误分层/共享骨架 + RegBlock 委托收敛 + 编译期守卫 + 装配级行为 + ch-verif 场景口径），经 change spec delta（ADDED Requirements）添加（或按 proposal 决策新 capability）。
- **复用/不改**：`generic-interconnect-contract`（canonical profile / `MemMappedCore` / L1/L2 · 不改）· `ch-memmapped-device` 既有 RAM/RegBlock 条款（除 RegBlock 内部委托同一骨架的行为保持重构）· `axi-slave-conformance` / `dual-backend-test-coverage` / `axi-dma-boot`（旧头契约 · 不改，退役 change 移交）· `ch-verif` / `ch-verif-stream-family`（V10 场景消费者 · 不改库）。

## Impact

- **改动面**：`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`（新）· 共享骨架头（新）· `include/ch-dev/ch_mem_mapped_reg_block.h`（内部委托 · 行为保持）· cross-view helper（库层）· `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 主题文档 · `tests/test_ch_dev_periph*.cpp` + `tests/compile_fail/ch_dev_periph_*`（新）· `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（6 个新）· `examples/ch-dev/CMakeLists.txt` · `.github/workflows/ci.yml`（`EXPECT`）· 登记表与计数锚点 · OpenSpec delta。
- **保护面零改动**：`include/axi4/**` · 三份主 spec · 旧测试（`test_axi_dma*.cpp` · `test_dma_boot.cpp` · 既有 `test_axi_*` 外设测试）· `include/ch-cpu/**` / `include/ch-cache/**`（不得 include `ch-dev`）· `include/cpu/**`。
- **风险**：① 静默改软件可见 MMIO 语义 ⇒ 事前冻结语义/delta 表 + 封闭白名单 + 手推双后端 + 变异自证；② 双 FSM 漂移 ⇒ RegBlock 委托同一骨架（V6）且 `test_ch_dev` golden；③ 并发共享文件（`AGENTS.md` 锚点 / `ci.yml` / 登记表）⇒ **锚点取本 change 合入后实测值；`ch-dev-dma-2027-01` 的锚点基线 = 本 change 合入后的实测值，禁两 change 并行改同一批锚点/登记面**；④ `ch-verif-coverage.tsv` K2 常驻 ⇒ `__io` 头与 tsv 行同批原子落地；⑤ 旧 SoC 示例仍消费旧头 ⇒ 并行期，退役另立 ADR；⑥ 根 `AGENTS.md` 仅余 ~2.7 KB ⇒ 只改数字 + 一行指针。
- **依赖**：上游 = 无；下游 = `ch-dev-dma-2027-01`（硬前置 = 本 change 的 S1 共享骨架 / RegBlock 收敛 / `up↔SSig` helper 落地）；设计权威 = ADR-106（Accepted · 2027-01-01）。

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

## 用户可见变更

- **新增公开 API**：6 个外设 IP 组件 `ch::ch_dev::ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`（头 `include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`，canonical 从端 `up` + 根级 `rst_n` + 功能引脚）；共享 canonical 从端骨架头 `include/ch-dev/ch_dev_slave_core.h`（含 `up↔SSig` cross-view helper，非 Component）。
- **行为 delta（软件可见 · 已签批白名单）**：错误码改 canonical `SlaveErr`（原 AXI `DECERR`/`SLVERR` 分流由 L2 适配器承担）；低位别名消失（窗口外/未对齐回 `SlaveErr`）；读快照与读清/写副作用时点统一（读 `rd_accept` 拍、写 `wr_commit` 拍）；Timer `enable` 门控 + TIMEOUT W1C；I2C 路线 A（`CTRL 0x07 → 读回 0x01` + 删未读 `_in` 引脚）；SPI `CTRL.START` 触发 + 修复活 `wdata` 取样；UART 写 `TX_DATA` 按 `wstrb` 门控。逐行见 `design.md` 的 delta 表（四类互斥 · 白名单外判红）。
- **既有组件行为保持**：`ChMemMappedRegBlock` 内部委托共享骨架（公开模板签名 / 端口 / 观测行为不变）。
- **新增测试侧台账/护栏**：`.rddf/checks/ch-verif-coverage.tsv` 增 `kind=baseline` 行；`tests/test_ch_dev_periph*.cpp`（双后端）· `tests/compile_fail/ch_dev_periph_*.cpp`（编译守卫负例）· `examples/ch-dev/tests/test_ch_verif_*_scenario.cpp`（6 个 ch-verif 场景）。
- **文档/登记面**：`include/ch-dev/AGENTS.md` 扩外设 IP 契约；`include/AGENTS.md` / 根 `AGENTS.md` / `docs/architecture/generic-interconnect-architecture.md` 同步；字段契约表 `core:ch_dev` 6 新行；`input-port-required-registry.md` 6 组件行；`example-only-headers.tsv` `EXPECTED 71 → 77`；`docs/CHANGELOG.md` 一条。
- **不授权**：`include/axi4/**` 零改动（旧外设/旧 DMA 仍在役，物理淘汰另立退役 ADR）；三份主 spec 不动。


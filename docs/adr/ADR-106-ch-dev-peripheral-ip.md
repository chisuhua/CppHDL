# ADR-106 —— 外设 IP 迁入 `include/ch-dev`：canonical 从端接口 + 寄存器归 IP 本体（6 个 AXI4-Lite 外设；DMA 单列）

- **Status**: **Accepted**（2027-01-01 用户签批 · oracle 3 轮 → APPROVE · critic 1 轮 APPROVE（`mergeable: yes` · 0 BLOCKER））
- **Date**: 2027-01-01
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-099（`ch-dev` 库边界 · D4/D7）· ADR-094（`include/axi4/**` 冻结 · D1）· ADR-101（库族分类 · D5）· ADR-092（canonical MemMapped 分层）· ADR-083（地址映射单一真相）· ADR-093/094（协议适配器）
- **Amends**（含实质变更者已标注）：

  | # | 被修订对象 | 变更内容 | 性质 |
  |---|---|---|---|
  | ① | **ADR-099 D4**（首期交付 2 个组件） | 追加 6 个外设 IP + 1 个共享 canonical 从端骨架（非 Component）；首期 2 组件公开契约不变（`ChMemMappedRegBlock` 内部委托骨架，见 D4）；依赖边界 / 事务契约 / `DW==32&&SW==4` / 单 outstanding / 单拍全字口径逐字不变 | **含实质变更**（范围扩展） |
  | ② | **ADR-094 D1**（冻结，不删不迁） | dated note：仅指定 6 个 AXI4-Lite 外设的继任路线（本 ADR）；**不授权物理淘汰/移除、不加弃用标记、不改公开弃用行**；旧头淘汰仍须按 D1:45 另立退役 ADR + 独立移除 change | 无决策变更 |
  | ③ | **ADR-101 D5**（库族分类） | 不改（`ch-dev` 已列领域 IP） | 无 |

- **关联 change**: `openspec/changes/ch-dev-peripherals-2027-01/`（change 目录已由 planner 创建 2027-01-01 · planner 立项登记（improvement approved）· `proposal.md` 待 builder P0 生成 · 无决策变更）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7 · V8a→A8a · V8b→A8b · V9→A9 · V10→A10（A 编号当前载体 = `.rddf/improvements/ch-dev-peripherals-2027-01.md` `## Acceptance`；builder P0 派生 `proposal.md` 时 `## Acceptance` 逐字继承该表（若 P0 另编 AC 号须同批同步本行）；判据体以本 ADR 对应 V 项原文为准；回填 2027-01-01 · 无决策变更）
- **审稿指针**: `.rddf/reviews/ADR-106-ch-dev-peripheral-ip.md`
- **用户裁决记录（2027-01-01）**: ① 范围 = 6 个 AXI4-Lite 外设（gpio/uart/timer/pwm/i2c/spi）迁 `ch-dev` + 寄存器归属 IP 本体，**DMA 单列** ② 路线 = 共享 canonical 从端骨架 + 各 IP 自持寄存器表 ③ 寄存器与功能逻辑同属同一 IP 组件 ④ Timer 批准修复（`enable` 门控 + TIMEOUT 可清）⑤ I2C 路线 A（MMIO 对齐旧实际行为 + 登记引擎缺口 + 删未读 `_in` 引脚）⑥ SPI：`CTRL.START` 触发 + 修复活 `wdata` 取样 ⑦ 维持 ADR-094 D1:45（不豁免另立退役 ADR）
- **上游材料**: `metis` gap 分析（2027-01-01）· 资产矩阵 `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`

## 1. 背景与问题

### 1.1 触发

用户 2027-01-01 提问：`include/axi4/peripherals` 下的设备是否需要移植到 `include/ch-dev` 并统一用 ch-dev 的接口驱动；并指出移植后 IP 的寄存器应与功能模块属于同一 IP 设备（如 DMA 的寄存器属 DMA 本体）。查证确认这是 `axi4-legacy-retirement` 资产矩阵的 **B3 批次**（8 个 AXI 外设无替代 ⇒ 继任路线 = `ch-dev` 原生重实现），但 ADR-099 D4 首期只交付 RAM slave + RegBlock，尚无外设 IP 的形态决策。

### 1.2 事实基线（每条带证据）

| # | 事实 | 证据 |
|---|---|---|
| ① | `ch-dev` 现只有 RAM slave + `ChMemMappedRegBlock`；后者寄存器为块内私有 `ch_reg`，对外仅 `rd_se_*`/`wr_se_*` 观测脉冲+计数（无值通道）；`RegAccess` 仅 `RO/RW/W1C` | `include/ch-dev/ch_mem_mapped_reg_block.h:76-119` · `ch_dev_common.h:89` |
| ② | `ch-dev` 依赖边界禁 include `axi4/**`（含 `axi4/byte_lane.h`）与 `interconnect/proto/**`、`interconnect.h`；反向 `ch-cpu` / `ch-cache` 不得 include `ch-dev` | `openspec/specs/ch-memmapped-device/spec.md` Req1 · `scripts/verify_ch_dev_no_forbidden_dep.sh` |
| ③ | 6 个旧外设归 `dual-backend-test-coverage` 管辖（其 `:756-757`）；`axi-slave-conformance` 仅 `:116-117` 引用 `axi_gpio.h` 握手形态。⚠ 主 spec 与代码已有漂移：`dual-backend-test-coverage/spec.md:705-708` 要求未解码地址回 `DECERR`，但 GPIO/UART/Timer/SPI 读侧恒回 `OKAY` | `openspec/specs/dual-backend-test-coverage/spec.md:705-708,756-757` · `axi-slave-conformance/spec.md:4-12,116-117` |
| ④ | 旧错误/寻址行为（实测）：GPIO/UART/Timer/SPI 读 `rresp` 恒 `OKAY`（SPI 未映射读回 0+`OKAY`）；低位别名：gpio/uart/timer `addr>>2 & 3`、pwm `&15`（mod 64B）、i2c `&7`（mod 32B）⇒ 窗口外地址可别名写入并回 `OKAY`；未对齐 `addr[1:0]` 被吞；未映射写回 `DECERR(0b11)`；canonical `SlaveErr=2`（`interconnect/canonical/fields.h:39`）经 `Axi4LiteAdapter` 映成 AXI `SLVERR=2`（`proto/axi4_lite/axi4_lite_adapter.h:45-54`），**不是** `DECERR(3)` | `axi_gpio.h:100-150` · `axi_uart.h:137-179` · `axi_timer.h:98-140` · `axi_pwm.h:128,194` · `axi_i2c.h:177,327` · `axi_spi.h:318-326` |
| ⑤ | 6 外设**无一个 W1C**（GPIO/PWM `INTERRUPT` 是 RW 覆盖写；Timer `STATUS` RO；UART `RX_FRAME_ERROR` 仅复位清）。实际语义：部分 32 位存储 `RO/RW` 寄存器（GPIO `DATA_OUT`、PWM `PERIOD`/`DUTY`、SPI `TX_DATA`）全宽读回，窄存储寄存器（UART `STATUS`、I2C `TX_DATA`/`PRESCALE`、SPI `BAUD`）按各自存储宽度读回；读清（UART `RX_DATA`，旧实现 R 完成拍）、写触发（UART `TX_DATA` 写发帧、SPI `CTRL.START/CLR_RX`、I2C `CTRL` START/STOP 恒 0 缺陷）、硬件更新（Timer `COUNT`/`STATUS`、PWM `counter`/`INTERRUPT`、UART/SPI `STATUS`）、组合输入（GPIO `DATA_IN` 读 `gpio_in` 活值） | `axi_gpio.h:127-167` · `axi_timer.h:155-168` · `axi_uart.h:1-24,155-225,337-355` · `axi_pwm.h:176-184` · `axi_spi.h:130,252-263,300-324,410-431` · `axi_i2c.h:106-108,192-194` |
| ⑥ | 旧缺陷（代码事实）：I2C 写 CTRL `~6` 恒清 START/STOP ⇒ FSM 恒 IDLE、`irq=0`、`RX_DATA=0`、两个 `_in` 引脚声明后从未读取；SPI `shift_reg` 装活 `io().wdata`（写提交后 ≥2 拍）且 `START` 位驻留会排队补发；UART `we_tx_data` 不看 `wstrb`（`wstrb==0` 也发，取原始 `wdata[7:0]`）；Timer `timeout` 不受 `enable` 门控 ⇒ 复位后 `STATUS=1`/`irq=1` 且 RO 不可清；`COUNTER_WIDTH`/`NUM_CHANNELS` 模板参数未 honor | `axi_i2c.h:153-156,238-257,290-316` · `axi_spi.h:252-263,300-311,410-431` · `axi_uart.h:155,200-225` · `axi_timer.h:155-168` · `axi_pwm.h:32,62-65` |
| ⑦ | `ch-dev` 不得 include `cpu/**`、不得含 SoC 专属窗口基址（ADR-099 D4/G-9）；基地址唯一真相 = `include/cpu/riscv/rv32i_mem_map.h:97-104`（`riscv::k*` · 4KB 段）⇒ 只能由装配层以模板实参传入 | ADR-099:108,294-295 · `rv32i_mem_map.h:97-104` |
| ⑧ | 8 个 AXI 外设无替代；B3 = ch-dev 原生重实现（逐个）；DMA 含主端数据面 ⇒ 不属从端设备库；`axi4_full.h` 被 `axi_dma.h` 依赖 ⇒ 不可同批退役 | `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md:83,106-108` |

### 1.3 问题（3 条）

1. 6 个 AXI4-Lite 外设的继任 IP 落在哪、用什么端口面？
2. 寄存器与功能逻辑如何归属与协作（一个组件还是两块 + 裸线）？
3. 与既有决策/契约的边界：错误码、地址别名、行为等价怎么裁；既有 `ChMemMappedRegBlock` 与 `include/axi4/**` 冻结面如何处置？

## 2. 决策

### 2.1 **D1 —— 落点、命名、模板与编译期守卫**

- 6 个外设 IP 落 **`include/ch-dev/peripherals/`**：`ch_gpio.h` / `ch_uart.h` / `ch_timer.h` / `ch_pwm.h` / `ch_i2c.h` / `ch_spi.h`；组件类 `ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`（namespace `ch::ch_dev`）。
- **一个外设 IP = 一个组件 = 一个 MMIO 窗口**：寄存器表与功能逻辑都在该组件内；窗口几何（`WindowBase` / `WindowSize`）以模板实参注入（与 `ChMemMappedRamSlave` 同型）；`ch-dev` 内**不得**出现 `0x8010_xxxx` 等 SoC 基地址字面量（ADR-099 D4/G-9）。
- 能力天花板沿用 ch-dev 既有契约：`DW==32 && SW==4`、单拍 `len==0`、全字 `size==log2(DW/8)`、`burst==INCR`、合计单 outstanding、正常响应反压保持、错误分层；**不**泛化窄读/burst/多 outstanding。
- 编译期守卫（固定 token + 负例 TU + 正例对照，`expect_compile_failure.cmake` 的 `STRICT_STATIC_ASSERT` 诊断校验；**类作用域 `static_assert`**）：宽度/窗口沿用 `ch_dev_*_violation`；**新增寄存器表 `offset+4 <= WindowSize`**（现有 `regspec_layout_ok` 未查）；模板参数 fail-closed：`ChPwm` `NUM_CHANNELS==4` · `ChSpi` `DATA_WIDTH∈{8,32}` · `ChTimer` `COUNTER_WIDTH==32`。
- 其余旧功能模板参数（`NUM_GPIOS`、`UART_BIT_PERIOD`、`PRESCALE_WIDTH`、`BAUD_WIDTH`）名称、默认值与生效语义沿用旧头；新增窗口/总线参数另列并显式给默认值或要求实参。
- 共享骨架 = `ch-dev` 库内共享头（**非 Component、无端口面**）；具体文件名/签名/钩子形态留给 change design。

### 2.2 **D2 —— 端口、协议边界与装配拓扑**

- 端口面（逐 IP **封闭清单**，端口全具名 `ident{"ident"}`）：canonical 从端 `up`（`canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`）+ 根级 `ch_in<ch_bool> rst_n` + 旧功能侧根端口（`gpio_out/gpio_in/gpio_dir/irq`；`uart_tx/uart_rx/irq`；PWM 输出；`i2c_sda/i2c_scl/irq` —— **删除**未读的 `i2c_sda_in/i2c_scl_in`；`spi_cs/spi_sclk/spi_mosi/spi_miso/irq`）。**不得**暴露 AXI4-Lite 端口面。
- **`up` 地址 = 绝对字节地址**（与 `WindowBase` 同域），设备内部 `offset = addr - WindowBase`。
- **装配拓扑**：原生 `up` 挂 **`MemMappedCore` 下游 `SSig` 链路**（`up` 是 ports bundle、`SSig` = `canonical::MemMappedSlaveSignals` 是 signals 视图 ⇒ 形态不同需交叉接线、不能直插；`MemMappedFabric` 对外 `s{j}` 是协议端口，同样不经 Core 插不进 `up`）；外部 AXI4-Lite / APB 等主端经 L2 adapter ingress 进 Core。库层提供纯非 Component 的 `SSig ↔ MemMappedMasterPorts` 交叉接线 helper（落 canonical 或骨架头，零协议依赖）；**不得**让消费者 include `examples/**` 的装配 helper。
- **错误分层（钉死）**：任何到达设备 `up` 的非法请求（`!in_window`、未对齐、坏 `opcode/size/len/burst/last`、未命中偏移）**由设备回保持型 `SlaveErr`**（读 `len+1` 拍末拍 `last=1`、`id` 回显、`data=0`、`corrupt=0`；写排空 `wr_beat` 至 `last` 后保持型 `wr_resp`、`id` 回显）；**绝不回 `DecErr`、绝不靠 `ready=0` 永久拒收**。`DecErr` 只由 Core/L2 在未路由到设备前产生。
- 依赖边界不变（禁 include `axi4/**` / `interconnect/proto/**` / `interconnect.h`）。

### 2.3 **D3 —— 寄存器归 IP 本体 + 骨架 ↔ IP 契约（钉死）**

- **寄存器存储与语义（含复位值、位域、访问属性、副作用）与功能逻辑同属一个 IP 组件**；不得再出现「寄存器块 + 功能组件 + 裸线」形态。
- **职责切分**：骨架 = 非 Component 协议 helper，持有协议 FSM、地址/ID/读数据锁存、错误计数、`in_window`/对齐/合法性检查、非法写 W 排空至 `last`、保持型响应、`id` 回显、`wstrb` 掩码展开；**不持有业务寄存器存储**。IP = 全部业务 `ch_reg` 与**每个寄存器唯一的 `next` 赋值**、功能逻辑与寄存器语义 ⇒ 从结构上消除 `next` 双写冲突。
- **值通道**：IP→骨架（骨架纯输入）为地址相静态译码命中 `rd_hit` / `wr_hit`（分别对应当拍请求地址/当拍请求偏移，仅供地址相合法性判定）与组合读值 `rd_data_in`；骨架→IP 为一次性事件与载荷：`rd_accept`（合法读 `rd_req` 握手成功拍脉冲，附本次受理读偏移）、`wr_commit`（合法写末拍提交拍脉冲，**附锁存写偏移 `wr_offset_latched` 或逐寄存器锁存写选择 `wr_sel_latched`**，写更新目标 MUST 取该锁存目标）及 `wr_data_raw` / `wstrb` / `byte_mask`（原始 `wdata`、`wstrb` 与展开掩码都给）。
- **读时点**：`rd_data_r` 在 `rd_accept` 沿采样锁存；`rd_beat_data` 由 `rd_data_r` 驱动且 `ready=0` 期间保持；**读副作用统一在 `rd_accept` 拍触发一次**（替代旧 UART 的 R 完成拍读清与 SPI 的活 `arvalid` 读清）；同拍「硬件置位/新数据写入」优先于读清（set-over-clear）；响应反压期间到达的新数据/新事件**不受影响**（读清已在请求拍完成、数据已按快照交出）。
- **写时点**：写副作用**只**响应 `wr_commit` 一次性脉冲（**严禁**接 `wr_resp_valid` 状态电平，否则反压 N 拍触发 N 次）；非法写不产生 `wr_commit`；`wstrb==0` 全局不触发副作用。触发是否要求目标字节道使能、触发数据取原始字节还是合并值，**逐寄存器在事前语义表中钉死**。
- **机制词汇表（非「每 IP 必备」）**：`RO`/`RW` 存储、`W1C`、读清、写触发脉冲/自清事件位（读回 0）、硬件更新源、组合输入源、字段掩码/保留位读 0。**不做通用寄存器 DSL**（不扩 `RegAccess` 枚举 / 编译期反射元编程）；寄存器语义各 IP 手写接入骨架。通用机制（含 W1C）在**一个专用最小协议夹具**上有双后端判别测试；每个真实 IP 只覆盖**其事前语义表中实际用到的条目**。
- **读回宽度**：保留旧 32 位全宽读回（GPIO `DATA_OUT` / PWM `PERIOD` / SPI `TX_DATA`（`DATA_WIDTH=8`）等**不**按功能位宽掩码读回；只在引脚/比较器截断）。
- 寄存器语义表（偏移/宽度/复位/属性/读副作用/写副作用/功能逻辑更新源/功能侧驱动）逐 IP **事前落盘**（change design 或 spec）并配判别性测试。

### 2.4 **D4 —— 共享骨架与 `ChMemMappedRegBlock`**

- 共享骨架从 `ChMemMappedRegBlock` 的协议部分**抽出/共用**；`ChMemMappedRegBlock` **内部改为委托同一骨架**（公开模板签名 / `up` / `rd_se_*` / `wr_se_*` 端口 / 寄存器语义 / 观测行为**全部不变**；既有 `test_ch_dev` 与 `ch-memmapped-device` 判据即 golden）。消除「双 FSM 漂移」。
- **不得**把外设语义塞进 `RegSpec`、不得让骨架托管业务寄存器存储（见选项表 #2）；`ChMemMappedRegBlock` 定位仍为 SoC 内部通用 MMIO 寄存器块，不作外设壳体复用。

### 2.5 **D5 —— 封闭 delta 白名单（堵住「静默改 MMIO 语义」）**

- 语义表 + delta 表必须在**写 RTL 之前**冻结并评审；每行含 `旧代码 file:line` / 旧实际行为 / 新行为 / 类别（`canonical强制` / `预授权缺陷修复` / `等价`）。**未标 delta 的项 MUST 与旧代码实际行为一致**。
- **`canonical强制` 封闭集**：RO 写 = 不改值 + `Okay`（含 `wstrb==0`）· 窗口内未命中偏移 = `SlaveErr`（AXI 上 = `SLVERR=0b10`）· 设备 `up` 上窗口外/未对齐/非法请求 = 保持型 `SlaveErr` 且禁低位截断别名 · `DecErr`（AXI `DECERR=0b11`）仅由 Core/L2 产生 · 读 `data=0`/`corrupt=0`/错误拍数与写排空 · 地址口径 = 窗口内字节偏移（`up` 地址仍绝对）· 读数据快照 + 反压保持（旧 R 保持期跟随活值 → 快照）· 读清时点 = `rd_accept` 拍 · 未对齐访问 = `SlaveErr`（旧 `>>2` 吞位）。
- **`预授权缺陷修复` 封闭集（逐条点名，不得扩）**：
  - **UART**：`wstrb==0` 不再触发 TX；TX 发送数据不再无视 `wstrb` 取原始 `wdata[7:0]`（具体合并公式与部分 `wstrb` 下是否触发 TX，按 D3 由事前语义表唯一钉死）。
  - **SPI**：移位数据源 = `TX_DATA` 寄存器（不再采活 `io().wdata`）；`CTRL.START` 为写触发事件位（读回 0；`busy` = `transfer_active` 时再写忽略；不复现旧 START 位驻留导致的延迟补发）；`CLR_RX` 为写触发事件位（读回 0；busy 时行为**保持旧代码 = 不受 `transfer_active` 门控、照常清除 `rx_valid`/`rx_overrun`**，无新增 busy delta）；`DATA_WIDTH∈{8,32}` 静态断言。
  - **Timer**：`enable` 门控 timeout；`STATUS.TIMEOUT` 改 W1C（复位 0）；`irq = TIMEOUT`；`COUNTER_WIDTH==32` 静态断言；超时装载 `LOAD`（`CTRL.AUTO_RELOAD` 位保持不生效，等价）；写 `LOAD` 不立即装载 `COUNT`（等价）。
  - **I2C**：MMIO 语义（寄存器偏移/位域/CTRL 行为/`RX_DATA` 恒 0/`irq` 恒 0）**对齐旧实际行为**；删除未读的 `i2c_sda_in` / `i2c_scl_in` 端口；登记「I2C 串行引擎未工作」为已知缺口 —— **不构成旧 I2C 完整功能继任**（退役判据不得宣称功能等价）。
  - **PWM**：`NUM_CHANNELS==4` 静态断言；**不新增 delta**（32 位全宽读回；`INTERRUPT` 同拍优先级 = 写优先于溢出，等价）。
- **白名单之外**（尤其偏移/位域/复位值/波特或分频语义/IRQ 极性/引脚增删改名）⇒ 判红，须先经用户裁决并以 dated addendum 修订本 ADR；**不得**由 change design 自行扩权。
- 公开迁移：实施 change 落 `docs/CHANGELOG.md` 公告 + proposal `## 用户可见变更`；delta 表同步到 `include/ch-dev/AGENTS.md` 或 capability spec。

### 2.6 **D6 —— 同拍竞争、事件位与反压规则**

- 「硬件事件置位优先于同拍写清/读清」**只强制作用于纯事件状态位**；`RW` 覆盖存储寄存器逐寄存器在事前语义表给出优先级公式（PWM `INTERRUPT` = 写优先，等价）。
- 事件位读回规则由事前语义表唯一给出（本 ADR 统一模型 = 写触发、存储位读 0）；busy 时再写事件位逐项定义（SPI START：忽略）。
- 写副作用**恰好一次**（接 `wr_commit` 脉冲，与 `wr_resp` 反压拍数无关；计数器断言 `==1`）。
- 跨拍反压不丢事件（D3 读快照 + 读清在 `rd_accept` 拍）；`wstrb==0` 不触发任何写副作用/事件。
- 总线写与硬件更新对同一普通 `RW` 寄存器同拍竞争的优先级逐 IP 表钉死并配测试，不得留白。

### 2.7 **D7 —— 范围外、退役关系与 spec 移交**

- **DMA 单列**：`axi_dma.h` / `axi_dma_lite_regs.h` 继任不在本 ADR（原则：DMA 继任时寄存器同样归 DMA 本体）。
- **本 ADR 不授权物理淘汰 / 不加 `[[deprecated]]` / 不改公开弃用行**；`include/axi4/**` 本批零 diff；不解锁目录级退役（DMA + `axi4_full.h` 仍被依赖）。
- **旧头物理移除门槛**：仍须先按 **ADR-094 D1:45 另立退役 ADR**（用户 2027-01-01 裁决：不豁免）+ 独立移除 change；该退役 ADR 门槛对齐 ADR-094 §8.2.1/§8.2.3 精神（继任者实现 / 等价或 delta 已有判据 / 测试 target 在位 / capability 覆盖 / 产品消费端迁移与清零同原子或分片门 / 公告与迁移指引先于物理删除 / `public-api-surface.md` 迁移指引 / 跨仓下游影响登记）。**本 ADR 的「新库侧交付完成判据」= V1–V10 实施项**，不等于可物理移除；`ChI2c` 带已知缺口 ⇒ 不得宣称完整功能继任。
- **spec**：本 ADR 不改任何主 spec；未来退役 change 改 `axi-slave-conformance` / `dual-backend-test-coverage` / `axi-dma-boot` 时 Requirement 走 delta，`## Purpose`（如 `axi-slave-conformance:10` 旧路径）走归档后手工更新通道，并同批处理主 spec↔旧代码的 DECERR 漂移（§1.2 ③）与公开 API 移除登记。实施 change 以 **`## ADDED Requirements`** 扩展 `ch-memmapped-device`（或新 capability），archive 前 `verify_openspec_delta.sh` 绿（禁 `--skip-specs`），`## Purpose` 归档后手工更新（或独立 `skip_specs` 纯 Purpose change）。
- SoC 示例迁移（`examples/riscv-soc`、`examples/stream-full-soc`、`axi_soc_example_top.h`）与骨架接线迁移由后续 change 承担；外部旧 AXI SoC 需协议壳时，薄 wrapper 落 **examples/装配层**（`ch-dev` 之外），不属本 ADR。

## 3. 选项对比表

| # | 选项 | 结论 | 理由 |
|---|---|---|---|
| 1 | 共享 canonical 协议骨架（不持业务存储）+ 各 IP 自持寄存器表接入值通道 | ✅ 采纳 | 协议样板只写一份；寄存器语义留 IP 内；无通用 DSL 元编程 |
| 2 | 骨架托管业务寄存器存储 + 扩 `ChMemMappedRegBlock` `RegSpec` 作外设基座 | ❌ 拒 | 6 外设核心寄存器多非纯软件 RW（读清/事件/硬件更新/组合读/多源拼装）⇒ 需发明「硬件更新优先级 DSL」；外设语义塞进通用块会膨胀契约 |
| 2b | 骨架不持业务存储，`ChMemMappedRegBlock` 内部委托同一骨架（公开契约不变） | ✅ 采纳（D4） | 消除双 FSM 漂移；`RegBlock` 本无外设语义；既有 `test_ch_dev` 为 golden |
| 3 | 每个 IP 自包含协议 FSM | ❌ 拒 | 6 份同构 FSM 复制，易漂移（重蹈 `axi4` 样板债） |
| 4 | 寄存器留独立 regblock + 裸线控制面（现状形态） | ❌ 拒 | 用户裁决：寄存器属 IP 本体；跨组件裸线债应消除 |
| 5 | 保留 AXI4-Lite 端口面 / 双端口面 | ❌ 拒 | 与 `ch-dev` 协议无关定位冲突；协议接入归 proto + fabric |
| 6 | 严格逐字等价（保留旧 DECERR / 低位别名） | ❌ 拒 | 与 `ch-memmapped-device` 硬契约冲突（禁别名、RO 写 Okay、未命中 SlaveErr） |
| 6b | canonical 强制项统一 + 封闭缺陷修复 delta 白名单 + 非 delta 子集新旧对照（辅助） | ✅ 采纳（D5） | 白名单封闭可判；非 delta 子集可做事务级新旧差分交叉印证（不盲逐拍、不把旧 bug 当 golden） |

## 4. 后果 / 代价

**正面**

- 6 外设成为协议无关可复用 IP（经 L2 adapter + `MemMappedCore` 挂任意协议）；寄存器与功能逻辑同组件 ⇒ 消除「寄存器块 + 裸线控制面」跨组件接线；协议样板单份维护（含 `ChMemMappedRegBlock` 收敛）。

**负面 / 代价**

- 并存期两套外设 + 两套契约直到旧头退役 change；`ChMemMappedRegBlock` 内部重构以既有判据作 golden；行为 delta（错误码、别名消失、读快照、读清时点、Timer/SPI/I2C 差异）软件可见 ⇒ 须 delta 表 + 迁移公告；每 IP 语义表与双后端判据是实打实的体量；旧 SoC 示例仍用旧头 ⇒ 并行期。

**风险 / 回滚**

- 风险：静默改软件可见 MMIO 语义 ⇒ 事前冻结 delta 白名单 + 手推双后端测试 + 变异自证 + 装配级判据 V9。
- 回滚路径：本 ADR 产物 = 1 份 ADR + 审稿报告（+ **ADR-094 / ADR-099 外部两份 dated 段**；不含本 ADR 文末的 V10 addendum 与 V9 载体分离 dated addendum）⇒ 回滚 = 删除 ADR-106 并撤销外部两份 dated 段（本 ADR 文末 V10 addendum 与 V9 载体分离 dated addendum 另行撤除；腿二/腿一载体回退单文件需重走裁决）；实施后回滚 = 删除 `include/ch-dev/peripherals/**` + 骨架头 + 测试/登记增量（含 `address-map-sites.tsv` / 字段契约 / `input-port-required-registry.md` / `ch-verif-coverage.tsv` 行 / 计数锚点），旧 `include/axi4/**` 零改动故在役产品线不受影响。

## 5. Verification（前瞻可勾选验收判据 · 目标态）

- [ ] **V1 组件/端口封闭清单与编译守卫**：6 组件存在（路径/类名）；`__io` 成员集合 == 每 IP 封闭端口清单（`up` + `rst_n` + 功能引脚；I2C 已删两个 `_in`）；无 `ChMemMappedRegBlock` 类型名/子实例；骨架为非 Component 且无 `ch_in`/`ch_out`；端口全具名 `ident{"ident"}`；`ch-dev` 内无 SoC 基地址字面量；编译守卫固定 token + 负例 TU + 正例对照（`STRICT_STATIC_ASSERT` 诊断校验）覆盖：`DW==32&&SW==4`、`AW>=8&&IDW>=1`、窗口 pow2/对齐/不越 AW、寄存器 `offset+4<=WindowSize`、`NUM_CHANNELS==4`、`DATA_WIDTH∈{8,32}`、`COUNTER_WIDTH==32`。
- [ ] **V2 依赖/冻结/命名**：`verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）绿；测试命名 `tests/test_ch_dev_periph*.cpp`、负例 `tests/compile_fail/ch_dev_periph_*.cpp`、CTest target 名含 `ch_dev`（**仅约束 `tests/test_ch_dev_periph*.cpp` 单测 target**；V10 examples target 按 `test_ch_verif_*` 命名、不含连续子串 `ch_dev`）（或同批扩脚本 glob + 投毒自证）；`tests/test_ch_dev_periph*.cpp` **不得** include/引用 ch-verif；`.d` 非空（先构建相关 target）；`include/axi4/**` 零 diff；三份主 spec 不动。
- [ ] **V3 寄存器语义表与行为判据（双后端 · 手推期望）**：每 IP 语义表落盘且覆盖其实际用到的机制条目（通用机制含 W1C 由专用最小夹具覆盖）；断言含：`wstrb` 各通道 / `wstrb==0` 不改值不触发、RO 写回 `Okay` 不改值、未命中偏移 `SlaveErr`、非法请求 `SlaveErr`（`id` 回显、读错 `data=0`/`corrupt=0`/拍数、写排空至 `last`）、正常**与**错误响应 `ready==0` ≥2 拍保持 payload、反压期副作用恰好 1 次、跨拍反压事件不丢（t0 读受理取快照 → t2 新事件到达 → t5 响应握手 ⇒ 读得快照值且新事件仍可见）、中途 `rst_n` 逃生（写等数据/读反压/串行帧中途复位 → 清控制态、释放后首笔干净、无陈旧响应）、窗口外/未对齐禁别名、**地址锁存判别**（`wr_addr` 握手后、`wr_commit` 前改写活 `up.wr_addr_addr` 为另一合法寄存器地址 B 并保持到提交后 ⇒ 写入仍只落原锁存地址 A 对应寄存器、B 不变；`rd_req` 握手后至读响应期间改变活 `rd_req_addr`/`rd_req_valid` 不影响已锁存读数据与读副作用目标）、复位恢复 reset 值、副作用时点（读 `rd_accept` 拍 / 写 `wr_commit` 拍）；载荷级波形手推断言（UART 8N1 逐拍、SPI `cs/sclk/mosi` 逐拍含「提交后立即改写 `wdata` 不影响已启动帧」、PWM 周期/占空比、GPIO 引脚/`irq`、Timer 门控/重载/超时/W1C）；变异自证（去 set-over-clear / 副作用接电平 / 复活别名 / 读数据不锁存 / SPI 回活 `wdata` 源 ⇒ 必红；还原后全量重建相关 target 复绿）。
- [ ] **V4 语义/delta 表事前冻结**：写 RTL 前落盘并评审；每行含 `旧代码 file:line` / 旧实际行为 / 新行为 / 类别；白名单外 delta = 红；`canonical强制` 覆盖 D5 全部条目；预授权缺陷修复逐条对齐 D5；非 delta 公共子集可有新旧事务级差分（辅助，不作唯一判据）。
- [ ] **V5 同拍竞争**：D6 逐寄存器优先级/事件位读回/busy 时事件位规则在语义表钉死 + 同拍竞争判别用例（含读清×新数据、W1C/RW 写×硬件置位）。
- [ ] **V6 RegBlock 收敛**：`ChMemMappedRegBlock` 内部委托共享骨架；公开模板签名/端口/观测行为不变；`test_ch_dev` 与 `ch-memmapped-device` 判据零回归。
- [ ] **V7 登记面闭合清单**（适用项护栏按**各脚本真实自证载体**全绿：支持 `--self-test` 者跑主 + `--self-test`；`verify_test_counts.sh` 仅主判据；`verify_example_assertion_quality.sh` 主 + `verify_assertion_quality_fixtures.sh` 自检载体）：`include/ch-dev/AGENTS.md`（新端口/寄存器表/读清与写副作用时点/窗口绝对地址/无 SoC 字面量）· `include/AGENTS.md` · 根 `AGENTS.md`（锚点 + `verify_agents_size.sh`）· `docs/architecture/generic-interconnect-architecture.md`（ADR-099 D7 ⑰）；`input-port-required-registry.md`（每组件指向确实实例化它的测试文件）+ `verify_input_port_required_registry.sh` + `verify_rst_n_wiring.sh`；`example-only-headers.tsv`（只登零库侧消费者新叶子头；骨架头有库侧消费者**不登**）+ `EXPECTED` + `verify_example_only_headers.sh`；字段契约：6 组件**各追加新行**（`core:ch_dev`，不改既有 RAM/RegBlock 行）10 列全非空 + 捕获测试名在 `interconnect_field_contracts.py` 扫描 glob 内 + 错转接变异 + `verify_interconnect_field_contracts.sh`；`verify_port_naming.sh`；若扫到 `riscv::k*` 引用 ⇒ `address-map-sites.tsv` + `verify_address_map_single_truth.sh`；**`ch-verif-coverage.tsv`（K2 清点相等 + K4/K5 合法）+ `verify_ch_verif_coverage.sh`（主 + `--self-test`）—— 随 `__io` 头无条件生效（K2 是 CI 常驻判据，不随 V10 addendum 签批状态开关）** + `verify_interconnect_fabric_boundary.sh`（主 + `--self-test`）；**`__io` 头 + `ch-verif-coverage.tsv` 行及其 `carrier_cpp/carrier_case` 在同一 commit/批次原子落地**（若先行批次只合 `__io` 头，`kind=baseline` 行载体可暂指 V3 测试文件与具名用例，V10 批再切场景载体）；**新增 V10 examples 源文件时另需**：`verify_example_assertion_quality.sh`（`CH4_ANCHOR` 增行）+ `verify_example_test_wiring.sh` + `verify_dual_backend_parity.sh`（主 + `--self-test`）；计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / **`EXAMPLES_TEST_SOURCES`（`ch-dev` 组按实际新增 examples 测试 `.cpp` 数更新；V10 文件未落地时增量为 0）** + `non-perf` / `tests/test_*.cpp` 快照）；`verify_public_api_visibility.sh`（change `## 用户可见变更` + CHANGELOG）；`verify_header_self_contained.sh` + `verify_header_odr.sh`；OpenSpec：`ADDED Requirements`（或新 capability）+ `verify_openspec_delta.sh` 绿 + 禁 `--skip-specs` + `## Purpose` 归档后手工更新。
- [x] **V8a ADR 收口（本次闭勾）**：四要素齐、oracle→critic 双审闭合且 BLOCKER 全闭（oracle 3 轮 → APPROVE · critic APPROVE `mergeable: yes`）、审稿报告落 `.rddf/reviews/ADR-106-ch-dev-peripheral-ip.md`、**用户签批（2027-01-01）**、Status 转 Accepted、**ADR-094 / ADR-099 外部两份 dated addendum** 更新生效标注（已生效 · 2027-01-01）；**本 ADR 文末 V10 addendum 已于 2027-01-01 用户签批生效**（见文末）。
- [ ] **V8b 实施 change 承接**（不阻塞 ADR 转 Accepted）：`backlog: ch-dev-peripherals-2027-01` 已登记即可收口；planner 立项后回填 change 指针与 AC 映射；V1–V7/V9/V10 的勾选主体 = 实施 change（ADR 阶段保持 `[ ]`）。
- [ ] **V9 装配级链路（双后端）**：≥2 个代表 IP（如 GPIO + UART 或 SPI）挂 `MemMappedCore`（或带 `Axi4LiteAdapter` ingress 链路）：合法读写往返 `OKAY`；RO 写 AXI `BRESP=0`；路由窗口内未命中偏移 → AXI `SLVERR(2)`；fabric 窗口外/`kErr` → AXI `DECERR(3)` 且设备请求计数 0；L2 窄 `awsize` 拦截 → `SLVERR`（以上 AXI `BRESP/RRESP` 与 `awsize` 判据在 `IDW=1` 的 `Axi4LiteAdapter` ingress 链路跑 —— `Axi4LiteAdapter` `MSig/SSig` 固定 `ID_W=1`）；另在 `IDW≠1`（如 `IDW=4`）的 `MemMappedCore` 上用同 `IDW` 的 canonical 信号驱动/监测（不经 `Axi4LiteAdapter`），验证 `rd_beat_id` / `wr_resp_id` 逐笔回显正确；共享 `rst_n` 复位无死锁；`--emit-rtl` 经 Verilator `--lint-only` 无 `WIDTHEXPAND`/`WIDTHTRUNC` 且顶层端口 ≤64 位。

---

## dated addendum（2027-01-01 · ch-verif 流量发生器驱动场景验收补充 · 用户裁决）

> **来源**：用户 2027-01-01 裁决（每个新 IP 各 ≥1 条 ch-verif 驱动业务场景；形态 = `examples/ch-dev/tests` 场景用例；沿用 ADR-104 机制/语料分离与 dev/cache 场景先例）· **不改 D1–D7；不改 V1–V9 判据体**
> **生效状态**：已生效（2027-01-01 · 用户签批本 addendum）。

- [ ] **V10 ch-verif 流量发生器驱动场景示例**（并入 Verification 目标态；勾选主体 = 实施 change）：
  - **覆盖与落点**：6 个新外设 IP（`ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi`）**每个 ≥1 条**场景，落 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（**每 IP 一 `.cpp` + 一 target** 控冷缓存墙钟；场景内容落 examples 测试侧，**不进** `include/ch-dev`）；每源一 target：`add_executable(test_ch_verif_<ip>_scenario tests/test_ch_verif_<ip>_scenario.cpp)` **单行**、`add_test(NAME <stem> COMMAND <stem>)` 同名；四件套 `LABELS "base;verilator_e2e"` · `RESOURCE_LOCK "verilator_backend"` · PATH `ENVIRONMENT` · `TIMEOUT 600`（**禁 examples 调 `add_dual_backend_test`**）；target 名以 `test_ch_verif_` 开头、**不含连续子串 `ch_dev`**（CI 完整性循环只认 `test_ch_verif` 前缀；`.d` 文件名子串扫描不扩面）；`tests/test_ch_dev_periph*.cpp`（V3 单测）**不得** include/引用 ch-verif（否则撞 ch-verif 逃逸防线 ④）。
  - **驱动与真值表**：`MemMappedDriver` 绑 `up`（`drv.attach(sched)`；`drv.set_total_single_outstanding(true)`）；面外 `ch_in` 全部显式驱动（`rst_n` + 该 IP 功能输入：`gpio_in` / `uart_rx=1` / `spi_miso`；I2C 不得引用已删 `_in` 口）；`@observe` 只列 DUT `ch_out`；`DUAL_BACKEND_TEST_PAIR` 的 `DUT_TYPE` 用具体 `ChXxx<...>`（裸 `ch_device`）、宏体内直接驱动 `rst_n` 并调 `mark_verilator_ran()`（沿用 `#include "ch_verif_test_support.h"`）；真值表单源（同一张手写表同时生成激励与期望）+ 手推期望 + **宏体内物理包含** `// @expect-source: hand-derived`（白名单三值 `hand-derived`/`preloaded-pattern`/`protocol-invariant` 之外的写法无效）与 `// @observe: ...`；`DW=32/SW=4/IDW=4`（id 取 `1..15` 并 `static_assert`）；**非零对齐 `WindowBase`** + `WindowSize=0x1000`（`up` 地址 = `WindowBase + offset` 绝对地址；`size=2, len=0, burst=kBurstIncr`；正向写 `wstrb=0xF` + `kOpPutFull`）；所有等待循环有显式拍数上界。
  - **每 IP 最小覆盖**：寄存器读写往返（手推期望）+ ≥1 个该 IP 的**写副作用/事件锚点** + ≥1 条错误路径。**所有用于「读写往返」判据的写入值 MUST 为非零手推字面量（复位非 0 的寄存器还须取非复位值）；写副作用/事件锚点必须断言由写引起的可观测状态翻转，不得只断恒等于复位态的电平**。错误路径 = 从 V4 冻结语义表取该 IP **真实未映射偏移**（`off%4==0`、`off+4<=WindowSize`、**非 RO 偏移**、不在寄存器偏移集内），断言 `resp == kRespSlaveErr`（**精确值 2**，禁 `!= Okay`）、读错 `data==0`/`corrupt==false`/`id` 回显，错误后再合法读回 `kRespOkay`。

    | IP | 最小锚点（手推） |
    |---|---|
    | `ChGpio` | `DATA_OUT(0x00)` 写 `0x5A` → 读回 `0x5A` 且 `gpio_out==0x5A`；`DIR(0x08)` 写 `0x0F` → 读回 `0x0F` 且 `gpio_dir==0x0F`；`INTERRUPT(0x0C)` 写 `1` → `irq` `0→1`（复位后先确认 `irq==0` 基线）；错误偏移 `WindowBase+0x10` |
    | `ChUart` | `TX_DATA(0x00)` 写 `0xA5` → 读回 `0xA5`；写 `TX_DATA` 触发 `uart_tx` 起始位→空闲高（有界窗口）或 `STATUS.TX_EMPTY` 1→0→1；`uart_rx` 显式 `1` |
    | `ChTimer` | `LOAD`/`CTRL` 写读（非零值）；`CTRL=1`(enable) → 有界轮询 `irq==1` → 写 `CTRL=0` 停用（`irq` 仍 1）→ `STATUS` W1C 写 `1` → `irq==0` 且读 `STATUS` bit0==0；错误偏移取未映射字（**非 RO `COUNT`**） |
    | `ChPwm` | `PERIOD` 写读（32 位全宽，非零值）；`INTERRUPT` 写 1 → `irq==1`、写 0 → `irq==0`（D5 写优先无竞争）或小周期+`ENABLE` 观测 `pwm_out_0` |
    | `ChI2c`（路线 A 特化） | `TX_DATA` 写读（非零值 `0xA5`）；写 `CTRL` `0x07` → 读回 **`0x01`**（证写落地且 START/STOP 被 `~6` 掩掉）→ 有界步进后 `i2c_sda==1`/`i2c_scl==1`/`irq==0`、`RX_DATA==0`；**不要求正向串行事件**（通用「写副作用/事件」对 I2C 特化为「路线 A 写掩码 + 串行事件抑制」）；错误偏移 `WindowBase+0x14` |
    | `ChSpi` | `BAUD` 先写小值（加速，非零）写读；`TX_DATA` 写读（非零 `0xA5`）；`CTRL=0x3`（`ENABLE`+`START`；`enable` 门控保留）→ 观测 `spi_cs==0`→有界回 `1`/busy 清 0；`CTRL` START 位读回 0；`spi_miso` 显式 `0` |

  - **登记与护栏（主 + `--self-test` 全绿）**：
    - `.rddf/checks/ch-verif-coverage.tsv`：新器件面行用 **`kind=baseline`**（**禁 `kind=covered`** —— K3 钉死 covered 行集 == ADR-105 表 B 5 行；不改 `TABLE_B`、不计入表 B 求和）；`device`=去模板类名、`face_family=canonical-memmapped`、`channel_group=up`（逗号后**无空格**）、`roles=MemMappedDriver`、`carrier_cpp`=场景 `.cpp` 相对路径、`carrier_case`=`DUAL_BACKEND_TEST_PAIR` 第 2 实参原始完整字面量（不带 ` [interpreter]` 等后端后缀）、`exclusion_class/reopen_predicate/baseline_snapshot`=`-`；**其余全部顶层 `__io` 成员**（`rst_n`、`irq`、功能引脚含 `pwm_out_0..3` —— 登记时展开为 `pwm_out_0,pwm_out_1,pwm_out_2,pwm_out_3` 字面名，禁写 `..` 省略号进 TSV 单元格）合并 `kind=excluded` 行：`exclusion_class=non-flow-scalar`、`reopen_predicate=group-set-changed`、`baseline_snapshot`=实际组名清单（禁 `-`）⇒ `(device,channel_group)` 集合与 `__io` 清点集**精确相等**（K2/K5）；**`__io` 头 + tsv 行 + `carrier_cpp/carrier_case` 同批原子落地**（先合头时 baseline 载体可暂指 V3 测试文件与具名用例，V10 批切场景载体）；`docs/architecture/ch-verif-traffic-library-contract.md` §10.1 加 dated 注（baseline 承载新语料、不扩 ADR-105 表 A 原始 4 器件、不改表 B）。
    - 护栏（**按各脚本真实自证载体**）：主 + `--self-test`：`verify_ch_verif_no_forbidden_dep.sh` · `verify_ch_verif_oracle_whitelist.sh` · `verify_ch_verif_coverage.sh` · `verify_example_test_wiring.sh` · `verify_dual_backend_parity.sh` · `verify_interconnect_fabric_boundary.sh`；主判据（无独立 `--self-test` 分支，`verify_test_counts.sh` 仅跑主判据）；主判据 + 专属 fixture 自检：`verify_example_assertion_quality.sh`（主；每新 `.cpp` 在 `CH4_ANCHOR` 增线下界）+ `verify_assertion_quality_fixtures.sh`（自检载体）；**CI ch-verif marker 证据步的 `EXPECT` 数组**为每个新 target 增 `target=下界`（下界 = 每个 `DUAL_BACKEND_TEST_PAIR` 宏体各调 1 次 `mark_verilator_ran()` 时的宏调用数 —— 本 ADR 即要求每宏体恰好 1 次）且本地 `-V` 等价复跑通过（无 WARN-skip、marker 达标）；锚点同步 `EXAMPLES_TEST_SOURCES`（`ch-dev` 组 +N）· `CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`（`lib` 组 +N）· `DUAL_BACKEND_PARITY_*` · `non-perf` 快照 · `verify_agents_size.sh`；`runtime-budget-registry.tsv` 若登记则 `budget_s` MUST 等于 CMake `TIMEOUT`。
  - **边界**：V10 为补充业务场景语料，**不替代** V3–V5 组件级判据；字段契约捕获测试名仍取自 `interconnect_field_contracts.py` 扫描 glob（`tests/test_ch_dev_periph*.cpp`，本批不扩 glob）；`input-port-required-registry.md` 行可指 V3 或 V10 文件（须满足 R3 实例化解析 + 宏体直接驱动 `rst_n`）。

---

## dated addendum（2027-01-01 · V9 装配级链路两腿载体分离与 V2 命名口径澄清 · 用户裁决）

> **来源**：用户 2027-01-01 裁决（选路径 c：V9 拆两腿 —— `IDW≠1` 腿留 `tests/`，AXI 腿移 `examples/`）。冲突事实：ADR-099 D7 ⑥ 的 ch-dev 库边界护栏 `verify_ch_dev_no_forbidden_dep.sh` 扫描面含 `tests/test_ch_dev*.cpp`（C1）与 `.d` 文件名含 `ch_dev` 的闭包（C3），禁 `interconnect/proto/**`；而 V9 的 AXI 腿（`Axi4LiteAdapter` ingress）必然 include `interconnect/proto/**` ⇒ 该腿只能落库边界之外（examples 侧先例：V10 场景、ADR-099 D7 ⑲）。
> **范围**：**不改 D1–D7；不改 V1–V9 判据体**（两条腿都跑、`IDW=1` AXI 腿与 `IDW≠1` 腿判据、共享 `rst_n`、emit/lint 口径逐字不变）；**仅澄清 V9 两腿的载体落点与 V2 命名口径**；`verify_ch_dev_no_forbidden_dep.sh` 与 ADR-099 D7 ⑥ 文本**不改**。
> **生效状态**：已生效（2027-01-01 · 用户裁决）。

- **V9 腿一 · AXI 腿（`IDW=1`，`Axi4LiteAdapter` ingress）载体**：`examples/ch-dev/tests/test_periph_assembly_axi.cpp`（target `test_periph_assembly_axi`）—— 落 examples 侧，不入 ADR-099 D7 ⑥ 护栏扫描面。target 命名：**不含连续子串 `ch_dev`**（C3 按 `.d` 文件名子串匹配）且**不以 `test_ch_verif_` 开头**（那是 V10 场景前缀，`verify_ch_verif_oracle_whitelist.sh` ① 会给该前缀文件加 `@expect-source:` / `@observe:` 义务）；target 四件套 `LABELS "base;verilator_e2e"` · `RESOURCE_LOCK "verilator_backend"` · PATH `ENVIRONMENT` · `TIMEOUT 600`（examples 侧无 `add_dual_backend_test`），`add_executable(test_periph_assembly_axi tests/test_periph_assembly_axi.cpp)` 单行（`verify_example_test_wiring.sh` MAP 解析）＋同名 `add_test(NAME test_periph_assembly_axi COMMAND test_periph_assembly_axi)`（`dual_backend_parity.py` 交叉核验按 CTest 条目名索引 build target）；该文件**不得**引用 `ch-verif` / `ch_verif`（`verify_ch_verif_oracle_whitelist.sh` ④ 依赖触发逃逸防线）；判据体 = V9 原文中 AXI 腿全部断言（含 `OKAY` 往返 / RO 写 `BRESP=0` / 窗口内未命中 `SLVERR(2)` / fabric 窗口外·`kErr` `DECERR(3)` 且设备请求计数 0 / L2 窄 `awsize` `SLVERR` / 共享 `rst_n` 复位无死锁 / `toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND`·`WIDTHTRUNC` 且顶层端口 ≤64 位）。
- **V9 腿二 · `IDW≠1` 腿载体**：`tests/test_ch_dev_periph_assembly.cpp`（target `test_ch_dev_periph_assembly`，V2 命名照旧）—— MUST **仅**含 canonical-only 判据（`IDW≠1` 的 `MemMappedCore` 上用同 `IDW` canonical 信号驱动/监测、`rd_beat_id` / `wr_resp_id` 逐笔回显）；**MUST NOT** include `interconnect/proto/**`（含间接闭包；否则撞 ADR-099 D7 ⑥ 护栏 C1/C3 —— C3 查 `.d` 全闭包）；include 面边界：canonical/** · `window_desc.h` · `include/core/**` · `include/chlib/**` + 装配 helper `interconnect/core/**`（`MemMappedCore` 等）—— 后者与 `interconnect/l2_err_gate.h` 不在 ADR-099 D7 ⑥ 护栏禁用集内（ADR-099 D4 的「只可依赖」列举约束 `include/ch-dev/**` 库头，不含测试载体）；`interconnect/fabric/**` 等装配依赖仅归腿一、腿二不保留。
- **V2 命名口径澄清**：`tests/test_ch_dev_periph*.cpp` 与「CTest target 名含 `ch_dev`」的命名约束只适用于 `tests/` 侧 target（含 V9 `IDW≠1` 腿）；examples 侧 V9 AXI 腿 target 按上文命名（`test_periph_assembly_axi`，不含 `ch_dev`、不以 `test_ch_verif_` 开头）。
- **护栏与记账不变**：`verify_ch_dev_no_forbidden_dep.sh` 主 + `--self-test` 原样（C1 扫描面 = `include/ch-dev/**` ∪ `tests/test_ch_dev*.cpp` ∪ `tests/compile_fail/ch_dev_*.cpp`；C3 按 `.d` 文件名子串 `ch_dev` 匹配）⇒ examples 侧 target 不含 `ch_dev` 即不入扫描面，无需豁免分支。
- **登记面增量（实施 change 同步）**：新 examples 测试源 ⇒ `EXAMPLES_TEST_SOURCES`（`ch-dev` 组 +1）· `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL`（`lib` 组 +1）· `DUAL_BACKEND_PARITY_TOTAL`（+1 文件；`DUAL_BACKEND_PARITY_PAIRS` 不变 —— 2 对 `DUAL_BACKEND_TEST_PAIR` 随腿搬家）· `verify_example_assertion_quality.sh` `CH4_ANCHOR` 增行 · `non-perf` 快照同步；字段契约捕获测试名仍只取自 `tests/` 侧 glob（`tests/test_ch_dev_periph*.cpp`），新 examples 文件不入捕获面；实施 change 同批同步：`openspec/changes/ch-dev-peripherals-2027-01/design.md` 判据映射 V9 行与 `tasks.md` Task 11 改写为两腿落点（旧单文件描述会复现护栏 3 violations）；CI ch-verif marker `EXPECT` **不动**（只覆盖 `test_ch_verif_*`）。

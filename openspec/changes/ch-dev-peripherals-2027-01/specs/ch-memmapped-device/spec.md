## ADDED Requirements

### Requirement: 外设 IP MUST 以单组件 + 封闭端口清单落于 ch-dev 外设目录

6 个外设 IP MUST 落 `include/ch-dev/peripherals/`：`ch_gpio.h` / `ch_uart.h` / `ch_timer.h` /
`ch_pwm.h` / `ch_i2c.h` / `ch_spi.h`，组件类 MUST 为 `ChGpio` / `ChUart` / `ChTimer` /
`ChPwm` / `ChI2c` / `ChSpi`（namespace `ch::ch_dev`）。**一个外设 IP = 一个组件 = 一个 MMIO 窗口**：
寄存器表与功能逻辑 MUST 同属该组件；组件 MUST NOT 内含 `ChMemMappedRegBlock` 类型名或子实例、
MUST NOT 暴露 AXI4-Lite 端口面、MUST NOT 出现 `reg_*` / `status_*` 裸线控制面。
端口面 MUST 为**封闭清单**（逐 IP）：canonical 从端 `up` = `MemMappedMasterPorts<AW,IDW,DW,SW>`、
根级 `ch_in<ch_bool> rst_n`、旧功能侧根端口（沿用旧名）；I2C MUST NOT 暴露已删的
`i2c_sda_in` / `i2c_scl_in`。全部端口 MUST 具名（`ident{"ident"}`）。其中 `up` 的地址 MUST 为
**绝对字节地址**（与 `WindowBase` 同域），设备内部 `offset = addr - WindowBase`；`ch-dev` 内
MUST NOT 出现任何 SoC 专属基地址字面量；窗口几何（`WindowBase` / `WindowSize`）MUST 以模板实参注入。
6 个外设 MUST NOT 引用 `ChRegSpec` / `RegEntry`（避免退化为通用寄存器 DSL）。
全部注册面 MUST 闭合：`include/ch-dev/AGENTS.md` 描述同步、`input-port-required-registry.md`
每组件一行、`example-only-headers.tsv` 只登 6 个零库侧消费者叶头。

#### Scenario: 端口封闭清单与结构约束

- **WHEN** 静态检查 6 个外设 IP 的 `__io` 成员集合与依赖
- **THEN** 每 IP 的 `__io` 成员集合 MUST 精确等于该 IP 的封闭端口清单（`up` + `rst_n` + 功能引脚）
- **AND** 出现 `ChMemMappedRegBlock` 类型名/子实例、AXI4-Lite 端口或 SoC 基址字面量 MUST 判红

#### Scenario: I2C 已删的两个 `_in` 引脚 MUST 不存在

- **WHEN** 检查 `ChI2c` 的 `__io` 与旧功能引脚接线
- **THEN** MUST 不存在 `i2c_sda_in` / `i2c_scl_in` 端口
- **AND** 功能侧只保留 `i2c_sda` / `i2c_scl` / `irq`

### Requirement: 共享 canonical 从端骨架 MUST 不持业务寄存器且值通道以一次性事件驱动

库 MUST 提供非 Component、无 `ch_in`/`ch_out` 端口面的共享 canonical 从端骨架
（`include/ch-dev/ch_dev_slave_core.h`），并 MUST 同时持有纯非 Component 的 `up ↔ SSig`
cross-view 接线 helper（落同头，MUST NOT 落 `include/interconnect/**`，MUST NOT 依赖 `examples/**`）。
骨架 MUST 持有协议 FSM、地址/ID/读数据锁存、错误计数、`in_window`/对齐/合法性检查、非法写
`wr_beat` 排空至 `last`、保持型响应、`id` 回显、`wstrb` 掩码展开；MUST NOT 持有任何业务寄存器存储。
IP↔骨架值通道 MUST 为：IP→骨架 = 地址相静态译码命中 `rd_hit` / `wr_hit` 与组合读值
`rd_data_in`；骨架→IP = 一次性事件与载荷 `rd_accept`（合法读受理拍脉冲，附本次读偏移）·
`wr_commit`（合法写末拍提交拍脉冲，**附锁存写偏移或逐寄存器锁存写选择**）· `wr_data_raw` ·
`wstrb` · `byte_mask`。读数据 MUST 在 `rd_accept` 沿锁存且由 `rd_data_r` 驱动、`ready == 0`
期间 MUST 保持；读副作用 MUST 统一在 `rd_accept` 拍触发一次。写副作用 MUST 只响应 `wr_commit`
一次性脉冲（MUST NOT 接 `wr_resp_valid` 状态电平）；非法写 MUST NOT 产生 `wr_commit`；
`wstrb == 0` MUST NOT 触发任何写副作用。同拍「硬件置位/新数据写入」MUST 优先于读清
（set-over-clear）。机制词汇表 MUST 覆盖 `RO`/`RW` 存储、`W1C`、读清、写触发脉冲/自清事件位、
硬件更新源、组合输入源、字段掩码/保留位读 0；通用机制 MUST 由一个专用最小夹具配双后端判别测试，
每个真实 IP MUST 只覆盖其事前语义表实际用到的条目。读回宽度 MUST 保留旧 32 位全宽读回
（只在引脚/比较器截断）。寄存器语义表（偏移/宽度/复位/属性/读副作用/写副作用/功能逻辑更新源/
功能侧驱动）MUST 逐 IP 事前落盘（change design）并配判别性测试。

#### Scenario: 地址锁存与一次性事件

- **WHEN** `wr_addr` 握手后、提交前把活的 `up.wr_addr_addr` 改写为另一合法寄存器地址 B 并保持到提交后
- **THEN** 该次写 MUST 只落到握手时锁存的地址 A 对应寄存器，B MUST 不变
- **AND** 在 `wr_resp` 反压 ≥2 拍期间，写副作用 MUST 恰好触发一次

#### Scenario: 读快照跨拍反压不丢事件

- **WHEN** t0 受理一次读并取得快照值、t2 新事件到达、t5 响应握手
- **THEN** 本次读 MUST 得到 t0 的快照值，且 t2 到达的新事件在响应握手后 MUST 仍可见

#### Scenario: 同拍竞争 set-over-clear

- **WHEN** 读清/写操作与硬件置位在同一拍相遇（读清×新数据、W1C 或 RW 写×硬件置位）
- **THEN** 优先级 MUST 按该 IP 事前语义表钉死的 set-over-clear 规则取值

### Requirement: 非法请求 MUST 由设备回保持型 SlaveErr 且不得别名

任何到达设备 `up` 的非法请求（`!in_window`、未对齐、坏 `opcode`/`size`/`len`/`burst`/`last`、
未命中偏移、以及读未映射偏移）MUST 由设备回**保持型 `SlaveErr`**：读 = `len+1` 拍、
末拍 `last = 1`、`id` 回显、`data = 0`、`corrupt = 0`；写 = 先排空 `wr_beat` 至 `last`，
再回保持型 `wr_resp`、`id` 回显。设备 MUST NOT 回 `DecErr`，MUST NOT 以 `ready = 0` 永久拒收。
`DecErr` MUST 只由 Core/L2 在未路由到设备前产生。窗口外/未对齐地址 MUST NOT 经低位截断别名
落到已实现寄存器。正常与错误响应在 `ready == 0` 期间 MUST 保持 payload（≥2 拍判别）。
中途 `rst_n == 0` MUST 清控制态并释放后首笔干净（无陈旧响应）。
RO 寄存器的写 MUST 回 `Okay` 且不改值。

#### Scenario: 窗口外地址不别名到寄存器

- **WHEN** 以窗口外地址（含 `WindowBase + WindowSize`）或未对齐地址发起读写
- **THEN** 响应 MUST 为 `SlaveErr`（精确值 2），读 `data == 0` / `corrupt == false` / `id` 回显
- **AND** 已实现寄存器的值 MUST 不变

#### Scenario: 非法写先排空至 last 再回保持型响应

- **WHEN** 以非法写地址发起多拍写（`len > 0`）并逐拍送达 `wr_beat` 至 `last`
- **THEN** 设备 MUST 先排空全部 `wr_beat` 至 `last`，再回保持型 `wr_resp` `SlaveErr`
- **AND** 该次写 MUST NOT 产生写副作用

### Requirement: 外设 IP MUST 有编译期守卫（固定 token + 负例 TU + 正例对照）

6 个外设 IP MUST 在**类作用域**用 `static_assert` fail-closed 并带固定诊断 token：
`DW == 32 && SW == 4`、`AW >= 8 && IDW >= 1`、窗口合法性（pow2 / 对齐 / 不越 AW）、
寄存器表 `offset + 4 <= WindowSize`、`ChPwm` 的 `NUM_CHANNELS == 4`、`ChSpi` 的
`DATA_WIDTH ∈ {8, 32}`、`ChTimer` 的 `COUNTER_WIDTH == 32`；token 沿用
`ch_dev_width_violation` / `ch_dev_window_violation` / `ch_dev_regspec_violation` 并新增
寄存器表超窗 token。每类约束 MUST 配负例 TU（`tests/compile_fail/ch_dev_periph_*.cpp`）与
正例对照（`STRICT_STATIC_ASSERT` 诊断校验），负例与正例对照 MUST 在 CTest 中可见。

#### Scenario: 非法模板参数 MUST 触发固定诊断 token

- **WHEN** 以非法 `NUM_CHANNELS` / `DATA_WIDTH` / `COUNTER_WIDTH`、超窗寄存器表或非法窗口
  实例化对应外设 IP
- **THEN** 编译 MUST 失败且诊断 MUST 含对应固定 token
- **AND** 合法参数 MUST 可实例化编译通过

### Requirement: ChMemMappedRegBlock MUST 内部委托同一共享骨架且公开契约不变

`ChMemMappedRegBlock` MUST 从协议部分抽出共享骨架并改为**内部委托同一骨架**；其公开模板签名、
`up` / `rd_se_*` / `wr_se_*` 端口、寄存器语义与观测行为 MUST 全部不变（既有判据为 golden：
`test_ch_dev` 与 `ch-memmapped-device` 判据零回归）。外设语义 MUST NOT 塞进 `RegSpec`，
`RegSpec` 策略模型 MUST 保持仅服务 `ChMemMappedRegBlock`；骨架 MUST NOT 托管业务寄存器存储。

#### Scenario: RegBlock 收敛后既有观测行为零回归

- **WHEN** 重跑既有 `test_ch_dev` 与 `ch-memmapped-device` 判据
- **THEN** 公开端口集合与寄存器语义行为 MUST 与收敛前逐位一致（零回归）
- **AND** 骨架头 MUST 被 RegBlock 与外设 IP 共同消费

### Requirement: 装配链路 MUST 以库层调用方接线且错误分层保持

`up` MUST 挂在 `MemMappedCore` 下游 `SSig` 链路（或经 L2 adapter ingress）——库层 cross-view
helper MUST 为纯非 Component 且零协议依赖，消费者 MUST NOT include `examples/**` 的装配 helper。
装配级行为 MUST 验证：≥2 个代表 IP 合法读写往返 `Okay`；RO 写 `BRESP` 保持 `Okay`；
路由窗口内未命中偏移 → `SlaveErr(2)`；fabric 窗口外 / `kErr` → `DecErr(3)` 且设备请求计数为 0；
L2 窄 `awsize` 拦截 → `SlaveErr`；`IDW != 1` 时 `rd_beat_id` / `wr_resp_id` 逐笔回显；
共享 `rst_n` 复位无死锁；`toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND` / `WIDTHTRUNC`
且顶层端口 ≤ 64 位。每个新外设 IP MUST 有 ≥1 条 ch-verif 流量发生器驱动场景
（`examples/ch-dev/tests/` 下每 IP 一个场景源文件，命名 `test_ch_verif_*_scenario.cpp`；
`MemMappedDriver` 绑 `up`，手推期望，错误路径精确断言 `kRespSlaveErr == 2`），并 MUST 在
`.rddf/checks/ch-verif-coverage.tsv` 以 `kind=baseline` 登记且与 `__io` 头同批原子落地。

#### Scenario: 窗口内未命中偏移 vs 未路由窗口的分层

- **WHEN** 经 `MemMappedCore` 访问窗口内未命中偏移与未路由地址
- **THEN** 前者 MUST 为 `SlaveErr(2)`，后者 MUST 为 `DecErr(3)` 且设备侧请求计数 MUST 为 0

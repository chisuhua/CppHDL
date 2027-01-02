# ch-memmapped-device Specification

## Purpose

定义 canonical MemMapped 家族**从端侧**片上设备库（`include/ch-dev/` · namespace `ch::ch_dev`）的契约 —— 提供与 `ch-cpu`（主端）/ `ch-cache`（cache）对称的第三类可复用 IP 库：协议无关、SoC 无关的片上 RAM 从端、寄存器块从端，以及基于共享 canonical 从端骨架的外设 IP。

- **覆盖**：① **依赖边界**（只依赖 canonical / `window_desc.h` / core / chlib / bundle / utils，禁止依赖 `cpu/` `ch-cpu/` `ch-cache/` `axi4/` `interconnect/proto/`，反向同守）⇒ ⇒ ② **端口面与编译期守卫**（canonical 从端端口 + 根级 `rst_n`；宽度 / 容量-窗口一致 / 窗口合法性 / 寄存器表以固定诊断 token fail-closed）⇒ ⇒ ③ **事务语义**（4 字节银行无 RMW · 读 1 拍 · 写沿上提交 · 合计单 outstanding · 反压保持 · DecErr/SlaveErr 分层）⇒ ⇒ ④ **direct 写口与 `wr_obs` 写观测语义**（绝对字节地址 / 4B 对齐 / 不受 `rst_n` 影响 / 仅合法总线写产生观测）⇒ ⇒ ⑤ **寄存器块语义**（RO/RW/W1C / 保留位 / 读副作用握手拍 / 写副作用提交拍且 `wstrb != 0`）⇒ ⇒ ⑥ **共享从端骨架与外设 IP 语义**（`ChDevSlaveCore` 非 Component 值通道；6 个外设 IP `ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi` 的单组件单窗口、封闭端口清单、寄存器副作用时点、错误分层与装配链路契约；ADR-106）。
- **为什么存在**：闭合单芯片形态需要片上从端设备作为承重件（ADR-099 D4）；协议无关的可复用设备库必须与主端库在边界、事务契约与观测语义上统一口径，而不是散落在各 SoC 示例里。
- **边界**：本 capability **只管**设备库自身的语义与边界；**不**管辖 SoC 组合形态（拓扑 / 地址映射 / tohost 装配）⇒ **不**管辖具体协议适配器（L2）⇒ **不**管辖窄读 / 多 outstanding 等后续扩展项。

## Requirements

### Requirement: 片上从端设备库 MUST 独立且保持协议无关的依赖边界

设备库 MUST 位于 `include/ch-dev/`、namespace MUST 为 `ch::ch_dev`，并 MUST 只依赖
`include/interconnect/canonical/**`、`include/interconnect/window_desc.h`、`include/core/**`、
`include/chlib/**`、`include/bundle/**`、`include/utils/**`。库 MUST NOT include `cpu/**`、
`ch-cpu/**`、`ch-cache/**`、`axi4/**`、`interconnect/proto/**` 或 `include/interconnect.h`
聚合头，且 MUST NOT 含任何 SoC 专属语义（tohost 判定 / 装载窗口属装配层）。反向同守：
`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include `ch-dev/**`。依赖边界 MUST 有
常驻护栏（正反向 + `.d` 闭包 + 正反例投毒自证）。

#### Scenario: 禁止依赖 MUST 被常驻护栏拒绝

- **WHEN** `include/ch-dev/**`、`tests/test_ch_dev*.cpp` 或 `tests/compile_fail/ch_dev_*.cpp`
  出现对 `cpu/`、`ch-cpu/`、`ch-cache/`、`axi4/`、`interconnect/proto/` 或 `interconnect.h`
  的 include
- **THEN** 零依赖护栏 MUST 报红
- **AND** `include/ch-cpu/**` 或 `include/ch-cache/**` 出现 `ch-dev/` include 时护栏 MUST 同样报红
- **AND** 装配层同时 include `ch-dev/` 与 `ch-cpu/`、`ch-cache/` MUST 不触发报红

#### Scenario: 压缩依赖闭包 MUST 不含禁止路径

- **WHEN** 设备判据目标（`test_ch_dev`）完成编译产生 `.d` 依赖闭包
- **THEN** 闭包 MUST NOT 含 `include/cpu/`、`include/ch-cpu/`、`include/ch-cache/`、
  `include/axi4/`、`include/interconnect/proto/` 或 `include/interconnect.h`
- **AND** 违规时护栏 MUST 报红

### Requirement: 端口面与编译期守卫 MUST 在模板参数层静态约束

RAM 从端与寄存器块 MUST 复用 `canonical::MemMappedMasterPorts<AW, IDW, DW, SW>` 作为从端侧
端口结构体，复位 `ch_in<ch_bool> rst_n` MUST 为根级端口。全部 `ch_out` MUST 无条件驱动。
宽度（`DW == 32 && SW == 4`）、容量-窗口一致（`Words * (DW/8) == WindowSize`）、窗口合法性
（基线对齐 / 大小为 2 的幂 / 落入地址域）与寄存器表（偏移 4B 对齐且互不重叠）MUST 以固定
诊断 token 在编译期 fail-closed，并且每类约束 MUST 配负例 TU 与正例对照。

#### Scenario: 非法模板参数 MUST 触发固定诊断 token

- **WHEN** 取非法宽度、容量-窗口不一致、非法窗口或重叠/未对齐寄存器表实例化设备
- **THEN** 编译 MUST 失败且诊断 MUST 含 `ch_dev_width_violation`、
  `ch_dev_capacity_violation`、`ch_dev_window_violation` 或 `ch_dev_regspec_violation`
- **AND** 合法参数 MUST 可实例化编译通过（正例对照）

#### Scenario: 端口方向与根级复位 MUST 与 canonical 从端侧一致

- **WHEN** 设备接收一笔规范 MemMapped 请求
- **THEN** 请求面（`rd_req_*` / `wr_addr_*` / `wr_beat_*`）MUST 为输入、应答面（`rd_beat_*` /
  `wr_resp_*`）MUST 为输出，与 `MemMappedMasterPorts` 的方向语义逐字一致
- **AND** `rst_n` MUST 为根级 `ch_in<ch_bool>` 而非 Ports 结构体成员

### Requirement: RAM 从端 MUST 以 4 字节银行实现无 RMW 读写与单 outstanding

RAM 从端 MUST 以 4 个 `ch_mem<ch_uint<8>, Words>` 字节银行存储，bank *i* 存每字第 *i* 字节，
小端字节序，字行 = `addr[AW-1:2]`。读 MUST 复用并行 `sread`（1 拍、读恒为全字）；写 MUST 按
`wstrb[i]` 选银行且 `wstrb == 0` 的银行不写（邻字节天然保持、无 RMW）；`rst_n == 0` MUST 清空
控制状态（含 `rd_beat_valid` / `wr_resp_valid`）而保持字节银行内容。读 / 写合计 MUST 至多
一笔在途（单 outstanding）；正常响应在 `ready == 0` 时 MUST 保持 `valid` + payload；请求合法性
之外的请求（含窗口外别名、未对齐、非法 `size/len/burst/opcode`、`last != 1`）MUST 显式回
`SlaveErr`（读 `len+1` 拍末拍 `last=1` 且 id 回显；写排空 `wr_beat` 至 `last` 后保持型
`wr_resp` 且 id 回显），MUST NOT 静默丢弃或低位截断别名。

#### Scenario: 部分写后邻字节保持且读 1 拍可观测

- **WHEN** 先整字写 `0xAABBCCDD`，再以 `wstrb = 0b0101` 写 `0x11223344`
- **THEN** 读回值 MUST 为 `0xAA22CC44`
- **AND** 读请求接受后下一拍 MUST 给出 1 beat（`last=1` · id 回显 · `resp=Okay`）的拼接字

#### Scenario: 窗口外地址 MUST 显式失败且不得低位截断别名

- **WHEN** 对 `WindowBase + WindowSize + k` 或低位截断后会落回窗口内的窗口外地址发起读/写
- **THEN** 设备 MUST 回 `SlaveErr` 且 MUST NOT 命中窗口内任一地址
- **AND** 被禁止的写 MUST NOT 改变任何字节银行内容、MUST NOT 产生写观测

#### Scenario: 写观测 MUST 只在已提交的总线写上产生

- **WHEN** 一笔合法总线写的数据拍提交
- **THEN** `wr_obs_valid` MUST 给出单拍脉冲，`wr_obs_addr` MUST 为绝对字节地址，
  `wr_obs_data` MUST 为该次写数据整字
- **AND** 非法写 / 错误应答的写 MUST NOT 产生观测
- **AND** `wstrb == 0` 的合法写 MUST 产生观测且不改动存储内容，响应仍 MUST 为 `Okay`

#### Scenario: 直接写口 MUST 不受复位影响且不产生写观测

- **WHEN** `rst_n == 0` 期间以 4B 对齐且落窗口内的地址拉高单拍 `direct_we`
- **THEN** 释放复位后总线读 MUST 读到该写入值
- **AND** direct 写窗口外或未对齐 MUST 无效果
- **AND** direct 写 MUST NOT 产生 `wr_obs_valid` 脉冲

#### Scenario: 合计单 outstanding MUST 挡住另一方向与同方向第二笔

- **WHEN** 任一读或写在途时另一方向或同方向再次发起请求
- **THEN** 对应 `ready` MUST 为 0，直到前一笔完成回到空闲后才恢复

### Requirement: 寄存器块 MUST 由策略类型驱动并显式实现访问属性与副作用时点

寄存器块 MUST 由 `RegSpec` 策略类型提供寄存器表（offset / width / reset / access /
read-side-effect / write-side-effect），组件 MUST NOT 绑定具体外设语义。RO 写 MUST 不改值且
响应 `Okay`；W1C MUST 写 1 清位、写 0 保持；保留位写 MUST 忽略且读 MUST 为 0；无命中偏移 MUST
回 `SlaveErr`。读副作用 MUST 在该次读的握手成功拍触发（重复读每次各触发一次，`rst_n == 0`
期间不触发）；写副作用 MUST 在提交拍触发且 `wstrb == 0` 的写不触发；副作用 MUST 以单拍脉冲 +
累计计数可观测。

#### Scenario: 访问属性与保留位 MUST 被显式区分

- **WHEN** 对 RO / RW / W1C 寄存器与保留位分别读写
- **THEN** RO 写 MUST 保持原值并回 `Okay`；W1C 写 1 MUST 清位、写 0 MUST 保持；保留位写 MUST
  被忽略且读回 MUST 为 0
- **AND** 非法偏移 MUST 回 `SlaveErr`

#### Scenario: 副作用触发时点与复位 MUST 可观测

- **WHEN** 对带读副作用的寄存器重复读，对带写副作用的寄存器以 `wstrb != 0` 与 `wstrb == 0`
  分别写，并在 `rst_n == 0` 期间保持读请求
- **THEN** 每次读握手成功 MUST 各触发一次并累加计数；`rst_n == 0` 期间 MUST NOT 触发
- **AND** 仅提交拍且 `wstrb != 0` 的写 MUST 触发写副作用（`wstrb == 0` MUST NOT 触发）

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

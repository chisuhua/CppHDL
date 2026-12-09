# axi-interconnect-routing Specification

## Purpose
定义 CppHDL 中 **AXI 路由层**（interconnect / matrix）的协议语义契约：
地址映射、路由锁存、仲裁、响应反查、错误响应。

路由层是**多 master / 多 slave 之间唯一的仲裁与译码点**：它决定「哪一笔事务在
哪一个时刻能访问哪一个从设备」以及「响应回到哪个 master」。这三件事任一错位都
是**静默的数据损坏或永久死锁**（不报错、不崩溃，只是拿到错的数据或挂在那里），
因此本 capability 把这些语义写成可验证的 Requirement，而不是留给实现自由裁量。

适用对象：

- `include/axi4/axi_interconnect_4x4.h` 的 `AxiInterconnect4x4`（AXI4 Full 5 通道，4×4）
- `include/axi4/axi4_lite_matrix.h` 的 `AxiLiteMatrix2x2`（AXI4-Lite，2×2）
- `include/axi4/axi_lite_crossbar.h` 的 `AxiLiteCrossbar`（AXI4-Lite，N×M · 2026-11-30 补登记）
- **通用 stream 路由引擎** `include/axi4/stream_interconnect_s6.h` 的 `EngineMS<M,S,…>`（+ 端口结构体
  `stream_interconnect.h` + Lite adapter `stream_interconnect_lite.h` · **ADR-087** · Full + Lite · 2026-12-09 补登记）——
  管辖口径按其薄 wrapper 的**端口结构体形态**（端口名 == `实例前缀 + 成员名`；`rst_n` 根级、不参与前缀）。

与既有 capability 的分工：

- `axi-slave-conformance` 管辖**从设备侧**的规范形态（`AxiLiteSlave` /
  `AxiToAxiLiteConverter`），本 capability 管辖**互连侧**。
- `dual-backend-test-coverage` 管辖「同一场景在 interpreter 与 verilator 两后端的一致性」；
  本 capability **不重复**该维度，只在新增行为引入时要求双后端覆盖。
- 互连层 MUST NOT 改变下游从设备的协议形态；
  从设备侧的规范形态以 `axi-slave-conformance` 为准。

### 本 capability 的由来

本 capability 由 change `axi4-interconnect-routing-2026-10`
（归档于 `openspec/changes/archive/2026-10-26-axi4-interconnect-routing-2026-10/`）建立。

在此之前两个互连组件**没有任何 capability 管辖**，也**没有任何单元测试** ——
`AxiInterconnect4x4` 名义 4×4、实际只有 1×4 可用（`m1-3` 的 `wready`/`arready`、
`s1-3` 的 AR/B/R、`m0-3` 的 `rresp` 全部零赋值），`AxiLiteMatrix2x2` 的读响应
走**写**通道的 grant。两者共 15 项缺陷，全部在**静默**状态下存在。

所以本 capability 的每一条 Requirement 都配了 **`#### Scenario`**，且落地时：
- 16 个 (master, slave) 对逐一有行为断言（不只比握手信号，断言 `wdata` / `rdata` /
  `bresp` / 地址落点）；
- 每条 Requirement 的关键不变量做过**变异验证**（改坏实现 ⇒ 对应用例必须转红，
  验证「绿 ≠ 对」不成立）。

> 📌 **给未来的维护者**：本 capability 的错误路径（DECERR / 幻影 AW / 多 beat 未映射写）
> 是**测试盲区高发区** —— 这些路径的共同特征是「正常路径全绿时它们仍然错」。
> 改动路由层时 MUST 同步复核
> `tests/test_axi_interconnect_4x4.cpp` / `tests/test_axi_lite_matrix_2x2.cpp`
> 里的对应用例，而不是只看 `ctest` 是否全绿。

## Requirements

### Requirement: AXI 互连层 MUST 对全部 (master, slave) 对提供完整路由

`AxiInterconnect4x4` MUST 对 4 × 4 = **16 个 (master, slave) 对**中的每一对提供完整路由：

1. **AW 通道**：`awaddr` / `awid` / `awlen` / `awsize` / `awburst` / `awvalid` / `awready`
2. **W 通道**：`wdata` / `wid` / `wstrb` / `wlast` / `wvalid` / `wready`
3. **AR 通道**：`araddr` / `arid` / `arlen` / `arsize` / `arburst` / `arvalid` / `arready`
4. **B 通道（反向）**：`bid` / `bresp` / `bvalid` / `bready`
5. **R 通道（反向）**：`rdata` / `rid` / `rresp` / `rlast` / `rvalid` / `rready`

> 📌 `WID` 是 AXI3 遗留（AXI4 已删除该信号），仓内 `Axi4Slave` 与互连都带着它
> → 本 capability 只要求**透传**，MUST NOT 语义化。

任何一对的缺失 MUST 被视为**实现缺陷**（不是「暂不支持」），
MUST 由单元测试逐一覆盖。

`AxiLiteMatrix2x2` 的同一要求适用于它的 2 × 2 = 4 个对
（其通道集合为 AXI4-Lite 的 AW / W / B / AR / R）。

#### Scenario: 每个 master 都能到达每个 slave

- **WHEN** 依次让 m0 / m1 / m2 / m3 各自发起一次写事务，目标地址分别落在
  s0 / s1 / s2 / s3 的窗口内
- **THEN** 4 次写 MUST 全部被对应的 slave 接受
- **AND** 每个 slave MUST 收到**自己的**地址（不串扰）

#### Scenario: 每个 slave 的响应 MUST 回到发起它的 master

- **WHEN** m2 向 s3 发起写事务，s3 返回 B 响应
- **THEN** 该 B 响应 MUST 只出现在 m2 的 `bvalid` / `bresp` / `bid` 上
- **AND** m0 / m1 / m3 的 `bvalid` MUST 保持 0

### Requirement: AXI 互连层 MUST 锁存路由目标

互连层 MUST 在 **AW / AR 握手当拍**把目标 slave 索引**锁存**进寄存器，
**握手完成之后**的转发 MUST 基于**锁存值**。

1. 写侧与读侧 MUST **各自独立**锁存（写路由 MUST NOT 用于读通道，读路由反之）。
2. 锁存的依据 MUST 是**该通道自己的地址**
   （写路由来自 `awaddr`，读路由来自 `araddr`），MUST NOT 用写地址驱动读路由。
3. W 通道与 B 通道 MUST 使用**写路由锁存**；
   R 通道与 `RREADY` MUST 使用**读路由锁存**。
4. **握手决策 vs 握手后转发**（本条是契约的一部分，MUST NOT 混淆）：
   - **握手决策**（`s*_awvalid` / `s*_arvalid` 的正向转发、
     `m*_awready` / `m*_arready` 的反查）MUST 用**当拍**地址解码 + **当拍** grant。
     理由：路由锁存是在握手当拍才写入的，握手要完成就必须用当拍地址解码
     （AXI 规定 master 在 `awvalid && !awready` 期间 MUST 保持 `awaddr` 稳定，
     故握手窗口内的「活地址」是安全的）。
   - **握手后的转发**（W / B / R 通道）MUST 用**锁存路由**，
     MUST NOT 用活的 `awaddr` / `araddr` 或活的仲裁 grant。
   - ⚠️ **正向转发 MUST 同时吃「在途门控」**（`!write_active[m]` /
     `!read_active[m]`）：该 master 在自己的事务在途期间合法地举起**下一笔**
     `awvalid` / `arvalid`（AXI4 允许多 outstanding）时，本笔请求 MUST NOT
     被转发给 slave —— 否则 slave 会接受一个**互连从未锁存路由**的请求
     （幻影 AW / AR）⇒ slave 等不到 W、master 等不到 `awready`
     ⇒ **双向永久死锁**。该门控与第 5 条的 `m*_awready` 门控是**同一件事的
     两面**：master 侧看不到 `awready` ⇒ slave 侧也 MUST NOT 看到 `awvalid`。
5. **在途门控**：`m*_awready` MUST 被 `!write_active[m]` 门控，
   `m*_arready` MUST 被 `!read_active[m]` 门控
   —— 在途期间 MUST 为 0，否则 master 认为 AW/AR 被接受而互连悄悄吞掉
   （AW 静默丢失）。
6. 每次多路选择 MUST **单次赋值**（MUST NOT 写成「先赋 m0 再读回 `io().s0_awaddr`」
   这类输出读自己的自环形式 —— 会导致拓扑排序报 `Cycle detected in IR graph`）。
7. **命令平面的 grant 稳定性（live-until-locked）**：
   - 第 4 条「握手决策用当拍 grant」在**首次**握手决策（`valid` 抬起那一拍）成立；
   - 一旦 `valid` 已抬起而 `ready` 未到（stall 窗口），命令平面（AW / AR）的多路选择
     MUST 改用**锁存的仲裁结果**（`grant_lat`，在 `valid` 抬起那拍写入），
     **MUST NOT** 继续使用会随另一 master 加入而切换的裸组合 `grant`；
   - 空闲（未 `valid`）时 MUST 使用组合当拍 grant（保 0 拍转发等价，MUST NOT 引入 +1 拍）。

   ⚠️ **偏离登记（对第 4 条的收窄，不是推翻）**：纯组合 `round_robin_selector::grant` 是 `request`
   的纯组合函数 —— 若另一 master 在 `valid && !ready` 窗口内加入，grant 会随之切换 ⇒
   从口看到的 payload / 目标从口在**未完成握手下**变化。故本条第 3 点在**该窗口**用锁存 grant。
   这是对「当拍 grant」的唯一允许偏离面（窗口限定），其余一律仍按第 4 条第 1 点。

#### Scenario: AW 握手后改写 AWADDR 不改变落点

- **WHEN** master 完成 AW 握手后改写 `awaddr` 为另一个 slave 窗口内的地址
- **AND** 随后提供 W 数据
- **THEN** W 数据 MUST 仍被转发到 **AW 握手时锁存**的那个 slave
- **AND** 该 slave 的寄存器 MUST 收到数据

#### Scenario: 在途事务期间不接新 AW

- **WHEN** master 有一笔写事务在途（AW 已握手、W 未完成）
- **THEN** `m*_awready` MUST 为 0
- **AND** master 发出的第二个 AW MUST NOT 被接受
- **AND** 该 AW MUST NOT 被静默吞掉（`awready` 为 0 时 master 会保持 `awvalid`）

#### Scenario: stall 窗口内另一 master 加入不得改变从口可见的请求

- **WHEN** master 0 的 AW 已抬起 `valid` 但目标从口 `ready = 0`（stall 窗口）
- **AND** 在此期间 master 1 举起一笔指向**另一个**从口的 AW 请求
- **THEN** 被 stall 的那个从口 MUST 继续看到 **master 0**（首拍锁存）的 `awaddr` / `awvalid`，逐拍不变
- **AND** 该从口 MUST NOT 看到 master 1 的地址
- **AND** 若实现改用纯组合 grant，则本 Scenario MUST 失败（判别力基线）

#### Scenario: 空闲态命令转发 MUST 保持组合 0 拍

- **WHEN** 命令平面无在途、无 `valid`
- **THEN** AW / AR 的转发 MUST 与既有 golden 实现**同拍**（MUST NOT 因引入锁存而多 1 拍）

#### Scenario: 读事务按读地址路由

- **WHEN** master 的 `awaddr` 落在 slave 0 窗口、`araddr` 落在 slave 2 窗口
- **THEN** 写事务 MUST 路由到 slave 0
- **AND** 读事务 MUST 路由到 slave 2
- **AND** 读响应 MUST 从 slave 2 返回

### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器

1. AW 通道与 AR 通道 MUST 各有一套独立的 round-robin 仲裁器。
2. 仲裁请求 MUST 取自**该通道自己的 valid 信号**
   （写仲裁用 `awvalid`，读仲裁用 `arvalid`），
   MUST NOT 用写请求驱动读授权。
3. **仲裁 MUST NOT 出现「所有 grant 恒为 0」的饿死状态**：
   当至少一个 master 有请求且**无在途事务**时，MUST 至少有一个 grant 为 1
   （指针指向无请求的 master 时，MUST 让位给有请求的 master）。
   ⚠️ 「无在途事务」限定词是契约的一部分：在途期间 grant MUST 保持给在途 master，
   此时其他 master 的 grant 为 0 是**正确**行为，不构成饿死。
   ⚠️ **「在途」的粒度 MUST 是 `(master, slave, 方向)`** —— MUST NOT 把「某 slave 有在途」
   扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 使其它 master 对其它 slave 的 grant 为 0**
   （与「同一 slave MUST 串行（写与读各自一套）」同口径）。
4. 轮转指针 MUST 在**事务真正完成**时轮转：
   写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`；
   读侧 = **当前获授权 master** 的读事务在响应通道上的**事务完成拍**握手
   （其锁存路由目标 slave 的最后一个响应 beat；
   **AXI4 Full** = 末拍；**AXI4-Lite** = 唯一响应拍；
   **其它协议 MUST 提供等价的事务结束判据（否则本点对其不适用）并在本 capability 另行登记其完成判据**）。
   MUST NOT 用「某个 slave 的 `awready` 为 1」这类与事务完成无关的条件，
   MUST NOT 用「任一 slave 的 `bvalid && bready`」（后者是原缺陷的换皮）。
5. **在途事务的 master MUST 保持授权**，直到其事务完成。

#### Scenario: 在途写事务期间授权不切换

- **WHEN** m0 完成 AW 握手，W 数据尚未到达
- **AND** 此时 m1 也在请求
- **THEN** m0 的 W 数据 MUST 仍被转发到 m0 的目标 slave
- **AND** m0 的 B 响应 MUST 回到 m0

#### Scenario: 读事务不被写请求阻塞

- **WHEN** m0 只有读请求（`arvalid = 1`，`awvalid = 0`），m1 只有写请求
- **THEN** m0 的读事务 MUST 能被接受
- **AND** m1 的写事务 MUST 能被接受

#### Scenario: 多拍读的指针 MUST 只在事务完成拍推进

- **WHEN** m0 完成一笔含多个 beat 的读事务
- **AND** 其余**全部** master 在该事务**完成前**即同时提出请求，且**均指向 m0 本次读的同一 slave**
- **AND** m0 在该事务完成后 MUST 亦对同一 slave 重新提出请求
- **THEN** 该读事务**完成拍**之后的那一笔授权 MUST 是 round-robin 中**紧随 m0 的 master**
- **AND** MUST NOT 是跳过 m0 之后的下一个 master

### Requirement: AXI 互连层的地址映射 MUST 可配置且能产生 DECERR

1. 地址到 slave 索引的映射 MUST 由**编译期可配置**的参数决定
   （base / size 或等价的窗口定义），MUST NOT 硬编码为固定位宽的移位。
2. 读通道 MUST 用**读地址**解码，MUST NOT 用写地址。
3. 窗口内的地址 MUST 被转发给对应 slave，且**原样转发**（MUST NOT 改写地址），
   除非该互连明确声明了地址重映射语义。
4. `WSTRB` MUST 随 W 通道一起转发到目标 slave（不得在互连层被丢弃或清零）——
   否则下游从设备的字节道语义会被破坏。
5. **未映射地址 MUST 由互连层自己应答**（互连是纯路由，没有下游 slave 可应答）：
   - **写侧**：MUST 被接受（`awready` 拉高），
     并由互连层产生 `bvalid = 1` + `bresp = DECERR`；
     `bvalid` MUST **保持到 `bready`**（MUST NOT 用组合单拍脉冲 ——
     合规 master 看不到 BVALID → 永久死锁）。
   - **读侧**：MUST 被接受（`arready` 拉高），
     并由互连层返回 **`arlen + 1` 个 beat**：每拍 `rvalid = 1` + `rresp = DECERR`，
     末拍 `rlast = 1`（MUST NOT 只回 1 拍 —— master 等不到 `rlast` 会挂死）。
   - 该 responder 的状态 MUST 是**寄存器**（MUST NOT 组合直出）。
6. ⚠️ **默认映射的覆盖度 MUST 被记录**：若默认映射与「地址高 2 bit」等价，
   则**全部**地址空间都被映射 → 默认配置下 DECERR **不可触发**。
   → DECERR 场景 MUST 用**非默认配置**实例化；该事实 MUST 写进文档。

#### Scenario: 未映射地址写返回 DECERR

- **WHEN** master 向一个落在所有窗口之外的地址发起写事务
- **THEN** `bresp` MUST 为 `DECERR`
- **AND** 任何 slave 的寄存器 MUST 保持原值
- **AND** `bvalid` MUST 保持到 `bready`（不是组合单拍脉冲）

#### Scenario: 未映射地址读返回 arlen+1 个 DECERR beat

- **WHEN** master 向一个落在所有窗口之外的地址发起读事务，`arlen = 3`
- **THEN** 互连层 MUST 返回 **4 个** beat
- **AND** 每个 beat 的 `rresp` MUST 为 `DECERR`
- **AND** 只有第 4 个 beat 的 `rlast` MUST 为 1
- **AND** `rdata` MUST 为 0

#### Scenario: 窗口内地址原样转发

- **WHEN** master 向 slave 1 窗口内的地址 `0x4000_0004` 发起写事务
- **THEN** slave 1 的 `awaddr` MUST 等于 `0x4000_0004`（未被改写）

#### Scenario: WSTRB 被完整转发

- **WHEN** master 以 `wstrb = 0x5` 发起写事务
- **THEN** 目标 slave 的 `wstrb` MUST 等于 `0x5`

### Requirement: AXI 互连层 MUST 提供低有效复位

`AxiInterconnect4x4` 与 `AxiLiteMatrix2x2` MUST 暴露 `ch_in<ch_bool> rst_n`
（低有效，**在时钟沿生效** —— `select(!io().rst_n, <init_val>, ...)` 落在 `ch_reg` 的
`next` 表达式上，由时钟沿采样），其**全部**状态寄存器
（路由锁存、`active` 标志、AW/AR 仲裁指针、error responder 状态）MUST 使用该复位 pattern，
`<init_val>` MUST 带该寄存器的**显式位宽**（同 `axi-slave-conformance` 的
「复位初值必须带显式位宽」）。

`rst_n` 是**必需端口**，实例化点 MUST 显式接线；
未接线读出为 0 = **永久复位**（同 `axi-slave-conformance` 的
「未接线的 rst_n 等价于永久复位」）。

**与 `axi-slave-conformance` 的分工**：互连层是 rst_n 链路的**中间节点**，
MUST 与下游 slave 在**同一复位窗口内**复位 —— 否则 slave 的在途标志被清零
而互连的路由锁存残留，该 master 永久等不到响应（**静默死锁**）。

**为什么 MUST 而非豁免**（裁决记录，2026-10-21）：

1. 改造完成后互连层**不再是纯路由**（路由锁存 + `active` 标志 + 双仲裁指针 +
   error responder 状态），「纯路由故由 INIT 保证复位」的前提不成立。
2. 「backend reset pulse 保证复位」**只在 t=0 成立**：
   `Simulator::reset()` 把 `data_map_` 全清 0 且**不委派给 backend**
   （`src/simulator.cpp:422-441`），
   interpreter 清 0 而 verilator 加载 INIT → **两后端中途复位语义分歧**。
   唯一两后端一致、testbench 可控的中途复位机制 = 组件级 `rst_n`。
3. 互连在 rst_n 链路上是**唯一断点**：
   `examples/axi4/phase3a_top.h`（设计定义）的顶层 `rst_n` 已透传到 converter 与
   AXI4-Lite slave，唯独互连没有该端口；`examples/axi4/tb_axi_soc_example.cpp`
   同理（顶层 `rst_n` → gpio/uart，唯独 matrix 断开）。
   ⚠️ **证据按符号定位、不按行号**（2026-11-20）：原文引用的
   `phase3a_complete.cpp` 已拆为 `phase3a_top.h`（设计定义）+
   `tb_phase3a_example.cpp`（激励驱动），`axi_soc_example.cpp` 亦已改名
   —— 行号随重构漂移
   ⇒ ⇒ 引用 MUST 落在**文件 + 符号**上，否则会随重构悬空。
4. 「可选端口」在本框架**不可行**：未接线的 `ch_in<ch_bool>` 读出为 0，
   配标准 pattern 即永久复位；「未接线 = 不复位」需要运行期「是否被驱动」查询，
   而 `num_srcs()` / `driver()` 是**构图期**属性（子组件 `describe()` 执行时
   父的 `<<=` 接线尚未发生）→ 不可靠。

#### Scenario: 复位清零全部互连状态

- **WHEN** `rst_n` 为 0 并经过至少 1 个时钟沿
- **THEN** 全部路由锁存 MUST 为 0，全部 `active` 标志 MUST 为 0
- **AND** 仲裁指针 MUST 回到初值
- **AND** error responder 状态 MUST 为空闲
- **AND** 复位 MUST NOT 依赖外部 testbench 预先清零状态

#### Scenario: 中途复位提供逃生路径

- **WHEN** 一笔事务在途（AW 已握手、W 未完成）时拉低 `rst_n` 至少 1 拍
- **THEN** 全部 `active` 标志 MUST 被清零
- **AND** 复位后互连层 MUST 能接受一笔**全新**的事务
- **AND** 该行为 MUST 在 interpreter 与 verilator 两后端下一致
  （两后端的中途复位语义只由组件级 `rst_n` 保证一致）

#### Scenario: 实例化点不得 tie 常量

- **WHEN** 审查互连层的实例化点
- **THEN** `rst_n` MUST 透传自父级的复位源
- **AND** MUST NOT 出现 `interconnect.io().rst_n <<= ch_bool(true)` 之类的 tie 常量
  （那会永久掩盖复位路径，使中途复位无法验证）

### Requirement: AXI 互连层 MUST 有单元测试覆盖

`AxiInterconnect4x4` 与 `AxiLiteMatrix2x2` MUST 各有专门的单元测试文件，
且 MUST 走 `tests/dual_backend_fixture.h::DUAL_BACKEND_TEST_PAIR` macro
（interpreter + verilator 双后端跑）。

测试 MUST 包含**数据断言**（不只比较握手信号）——
只比较握手信号的测试无法发现「W 被路由到错误的 slave」这类缺陷。

#### Scenario: 全扇出被逐一覆盖

- **WHEN** 枚举单元测试中出现的 (master, slave) 对
- **THEN** 结果 MUST 覆盖 `AxiInterconnect4x4` 的全部 16 对
- **AND** MUST 覆盖 `AxiLiteMatrix2x2` 的全部 4 对

#### Scenario: 缺陷回归护栏存在

- **WHEN** 任一 (master, slave) 对的路由被移除，或路由目标改用活地址
- **THEN** 对应的单元测试 MUST 变红
- **AND** MUST NOT 出现「只断言握手信号因而仍然绿」的情况

### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道

`AxiLiteCrossbar<Map, ADDR_WIDTH = 32, DATA_WIDTH = 32>` 的**每个** master / slave 面
MUST 是 AXI4-Lite 的 **19 根**通道：

- MUST 无 ID、无 burst（`awlen` / `arlen`）、无 `last`。
- 地址 MUST 是**绝对地址**（MUST NOT 重定基）。
- 端口面固定 **2 个 master × 7 个 slave**，且每个端口 MUST **具名**（标识符 == 名字串）。
- 每个从口面 = **19 根** = 主→从 **11**（`awaddr`/`awprot`/`awvalid`/`wdata`/`wstrb`/`wvalid`/`bready`/
  `araddr`/`arprot`/`arvalid`/`rready`）+ 从→主 **8**（`awready`/`wready`/`bresp`/`bvalid`/
  `arready`/`rdata`/`rresp`/`rvalid`）。

> ⚠️ **适用范围限定**：本 Requirement 的「标识符 == 名字串」**scoped 到 `AxiLiteCrossbar` 的
> 手写 `__io` 端口**。以**端口结构体**（成员是真 `ch_in` / `ch_out`，构造时给名字前缀）承载端口面的
> **新路由引擎薄 wrapper 不在本 Requirement 的适用范围内** —— 其端口命名口径见下条：

- **端口结构体形态的命名口径（管辖新引擎）**：端口名 MUST == `实例前缀 + 成员名`（单次拼接、
  后缀 == 结构体成员标识符）；每个实例 MUST 给**唯一**前缀（否则顶层端口名冲突）；
  该口径由端口命名护栏承重（其「标识符 == 名字串」判据对结构体形态扩展为「后缀 == 成员标识符」）。

#### Scenario: 端口面不含 Lite 之外的信号

- **WHEN** 例化 `AxiLiteCrossbar<Map>`
- **THEN** 每个 master 面与 slave 面 MUST 各为 19 根
- **AND** MUST NOT 出现 `awid` / `awlen` / `wlast` / `rlast`
- **AND** 端口命名棘轮 MUST 报 0 条新增未具名端口

#### Scenario: 第 7 个从口 MUST 可被独立路由

- **WHEN** `Map::windows` 中某个窗口的 `target` 为 `6`，且 `Map::windows` 的 `size` 为 **2 的幂**（至少 8）
- **THEN** 落在该窗口内的写 / 读事务 MUST 只被转发到 `s6_*` 面
- **AND** `s6_*` 的 `awaddr` / `araddr` MUST 等于该绝对地址
- **AND** 其余从口面在该事务期间 MUST 无 `awvalid` / `arvalid`

#### Scenario: 全部 (master, slave) 对 MUST 有行为判据

- **WHEN** 例化 2×7 的互联并对其做路由判据
- **THEN** **14** 个 (master, slave) 对 MUST 各自有写与读的行为断言
- **AND** 每条断言 MUST 落在 `wdata` / `rdata` / 地址上，MUST NOT 只比握手信号

#### Scenario: 端口结构体形态的端口名 = 前缀 + 成员名

- **WHEN** 以端口结构体形态例化新引擎薄 wrapper（实例前缀 `m0_`，成员 `awaddr`）
- **THEN** 生成的顶层端口名 MUST 为 `m0_awaddr`（前缀 + 成员名）
- **AND** 同名多实例 MUST 因前缀不同而不冲突
- **AND** 该形态 MUST NOT 被上面「标识符 == 名字串」判据误判为不合规（判据对该形态用「后缀 == 成员标识符」）

### Requirement: 路由 MUST 在握手当拍锁存且写读独立

- AW / AR 握手当拍 MUST 锁存目标 slave。
- 写路由与读路由 MUST **各自独立**（MUST NOT 用写地址驱动读路由）。
- W / B 通道 MUST 使用**写路由锁存**；R 通道 MUST 使用**读路由锁存**。
- 每次多路选择 MUST **单次赋值**（MUST NOT 先赋 m0 再读回 `io().s0_*`）。

#### Scenario: 握手后改地址不影响在途事务

- **WHEN** master 0 的 AW 已在 slave 1 完成握手
- **AND** master 0 随后把 `awaddr` 改指向 slave 0
- **THEN** 该笔事务的 W / B MUST 仍转发到 slave 1
- **AND** slave 0 MUST NOT 看到该笔事务的任何通道信号

#### Scenario: 读响应跟随读路由而不是写授权

- **WHEN** master 1 的 AR 在 slave 0 完成握手（同一拍 master 0 正在写 slave 2）
- **THEN** 该笔 R MUST 回到 master 1、来自 slave 0
- **AND** MUST NOT 因写方向的授权 / 路由而改道

### Requirement: 仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持

- 仲裁 MUST 是**每方向独立**的 round-robin（AW / AR 各一套指针）。
- 指针 MUST 只在该方向**事务完成**后推进（完成判据见「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 4 点）；
  MUST NOT 每拍自转，MUST NOT 在每个响应握手拍都推进。
- 未获授权的请求 MUST **保持**（level 信号，MUST NOT 被丢弃或吞掉）。
- 状态（在途标志 / 路由 / 响应）MUST **只在握手当拍**更新。
- **命令平面 grant 锁存的写入时机（live-until-locked 的机制必需偏离）**：
  命令平面在 `valid` 抬起那一拍写入 `locked`（在途标志）与 `grant_lat`（锁存仲裁结果），
  **早于**握手（`valid && ready`）。该写入是 stall 窗口稳定性的机制必需 ——
  挪到握手当拍即退化为 +1 拍或使命令平面在该窗口内被另一 master 抢占。
  ⚠️ 该偏离**仅限命令平面的 `locked` / `grant_lat`**；W / B / R 平面的路由 / 在途标志
  仍严格遵循「只在握手当拍更新」。

#### Scenario: 两 master 同时请求同一 slave

- **WHEN** master 0 与 master 1 同拍向同一 slave 发出 AW（或 AR）
- **THEN** 只有被授权者看到 `awready=1`（或 `arready=1`）
- **AND** 连续多次请求的授予顺序 MUST 轮转（MUST NOT 固定优先 m0）
- **AND** 未获授权者的 `valid` MUST 保持到其被授予

#### Scenario: 命令平面 grant 锁存在 valid 抬起那拍写入

- **WHEN** master 0 举起 AW `valid`（而目标从口 `ready = 0`）
- **THEN** 该拍 MUST 写入 master 0 的 `locked` 与 `grant_lat`（早于握手）
- **AND** 后续 stall 拍的命令平面选择 MUST 用 `grant_lat` 而非组合 grant
- **AND** 写 / 读数据平面的路由 / 在途标志 MUST 仍只在各自握手当拍更新

### Requirement: 同一 slave MUST 串行（写与读各自一套）

- 某个 slave 已有在途写时，同方向的**另一笔**请求 MUST 不被接受：
  master 侧 `ready` MUST 为 0，**且**该 slave MUST NOT 看到第二次 `valid`。
- 读方向同型，且读写各自独立（一读一写到同一 slave 可并存）。
- 该限制 MUST 只影响**同一 slave**；不同 slave 的并发事务 MUST NOT 被阻塞。
- **该限制的粒度 MUST 是 `(master, slave, 方向)`**：MUST NOT 把「某 slave 有在途」
  扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权**
  （与「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 3 点同口径）。

#### Scenario: 两 master 同时写同一 slave

- **WHEN** master 0 与 master 1 同拍向同一 slave 发出 AW
- **THEN** 第一笔被接受后，第二笔的 `awready` MUST 为 0
- **AND** 该 slave MUST NOT 看到第二笔的 `awvalid`（`valid ∧ ready` 就是握手）
- **AND** 第一笔的 B 完成后，第二笔 MUST 被接受

#### Scenario: 指向不同 slave 的并发事务 MUST NOT 互相阻塞

- **WHEN** master 0 指向 slave 0 且 master 1 指向 slave 1，两笔请求同时提出
- **THEN** 两笔 MUST 都能被接受（各自的目标 slave MUST 看到对应的 `valid`）
- **AND** 任一笔的在途 MUST NOT 使另一笔的 `ready` 为 0

### Requirement: 未映射地址 MUST 由互连自应答 DECERR 且不挂死

- 未命中任何窗口（或命中 `kErr` 窗口）的访问 MUST 在互连层完成。
- 写侧 `bresp` 与读侧 `rresp` MUST 为 `DECERR (0b11)`；读侧 `rdata` MUST 为 0。
- master MUST NOT 因等待响应而永久挂死。

#### Scenario: 未映射写与读

- **WHEN** master 访问未映射地址（或 `kErr` 窗口）
- **THEN** AW / AR MUST 被接受（`ready=1`）
- **AND** 随后 MUST 收到 `bresp = 0b11`（写）或 `rresp = 0b11` + `rdata = 0`（读）
- **AND** MUST NOT 有任何真实 slave 看到该笔访问

### Requirement: SoC 的 Lite 窗口表 MUST 派生自库层地址表

SoC 侧的 `Map::windows[]` MUST **派生**自 `include/cpu/riscv/rv32i_mem_map.h`，
MUST NOT 手写基地址字面量。

- 派生关系 MUST 由**编译期断言**逐段钉住（`base` / `size` 相等）。
- 设备尚未接入的段 MUST 映射到 `kErr`（互连自应答 DECERR）⇒ MUST NOT 留死从口。

#### Scenario: 地址表改动 MUST 编译失败而不是静默漂移

- **WHEN** 有人只改了 `rv32i_mem_map.h` 的某段 `base` / `size`
- **AND** 没有同步 SoC 窗口表
- **THEN** 编译 MUST 因 `static_assert` 失败
- **AND** MUST NOT 出现「编译通过但地址路由错位」的静默漂移

### Requirement: AXI 互连层的地址窗口表 MUST 两两不重叠

互连层的**地址窗口表**（`Map::windows[]`）MUST 是**两两不重叠**的；
MUST NOT 存在**区间相交**的两个窗口。

- **窗口语义**：窗口 `w = {base, size}` 的**有效覆盖集** = `[base, min(base + size, 2^addr_width))`
  ⇒ ⇒ **溢出部分 MUST NOT 回绕到低地址**。
- **相邻不算重叠**：前窗末地址 == 后窗首地址 ⇒ 两个窗口 MUST NOT 被判为重叠。

#### Scenario: 相邻窗口 MUST 判定为不重叠

- **WHEN** 一张窗口表含两个**相邻**窗口（如 `[0x0000,0x1000)` 与 `[0x1000,0x2000)`）
- **THEN** 这两个窗口 MUST 被判定为**不重叠**
- **AND** 实例化该互连组件 MUST 编译成功

#### Scenario: 相交窗口 MUST 判定为重叠

- **WHEN** 一张窗口表含两个**相交**窗口（如 `[0x0000,0x1000)` 与 `[0x0800,0x1800)`）
- **THEN** 这两个窗口 MUST 被判定为**重叠**
- **AND** 窗口表整体 MUST 被判定为**非两两不重叠**

### Requirement: 重叠判定 MUST 溢出安全

重叠判定 MUST **不依赖 `base + size` 的加法结果**。

- MUST NOT 用 `base + size` 与另一窗口的 `base` 直接比较 ⇒ ⇒
  MUST 用「**小数减大数 + 比 `size`**」⇒ ⇒ 该判据与「有效覆盖集不相交」**完全等价**
  （无漏判 · 无误判）。
- 等价性**仅对合法窗口**成立（`size` 为 2 的幂且 `base` 对齐）⇒ ⇒
  非法窗口 MUST 由既有的单窗口校验**先行拒收**。

#### Scenario: 溢出声 MUST 按有效覆盖集判定

- **WHEN** 两个窗口都靠近 `2^addr_width` 上界，且**较小者恰好结束于** `2^addr_width`
- **THEN** 两者 MUST 按**有效覆盖集**（截断到 `2^addr_width`）判定 ⇒ ⇒ **重叠**
- **AND** MUST NOT 因 `base + size` 在 64 位运算下回绕而误判为不重叠

#### Scenario: 非法窗口 MUST 被先行拒收

- **WHEN** 某个窗口的 `size` 非 2 的幂 或 `base` 未按 `size` 对齐
- **THEN** MUST 由既有的单窗口校验拒收
- **AND** 重叠判定 MUST NOT 对该形态给出结论

### Requirement: 互连层 MUST NOT 依赖「窗口顺序即优先级」语义

窗口表两两不重叠 ⇒ ⇒ 「窗口顺序即优先级」的解码结果 MUST NOT 被任何逻辑依赖；
MUST NOT 引入依赖它的新行为。

#### Scenario: 优先级解码结果 MUST NOT 成为可依赖的行为

- **WHEN** 两个窗口相交（即便该配置被绕过编译期校验）
- **THEN** 「窗口顺序即优先级」的解码结果 MUST NOT 成为**可依赖**的行为
- **AND** 编译期拒收 MUST 是该形态的**唯一防线**

> ⚠️ **本 Scenario 的前提（两窗口相交）已被「编译期拒收」判为不可达** ⇒ ⇒ 它是
> **设计约束（代码评审判）**，**不是可执行判据** ⇒ ⇒ verifier MUST NOT 为它构造运行期用例。

### Requirement: 重叠的地址窗口表 MUST 在编译期被拒收

窗口表相交时，实例化该互连组件的翻译单元 MUST **编译失败**。

- MUST 在**编译期**拒收 ⇒ ⇒ MUST NOT 只在运行期报错。
- 判据 MUST **唯一** ⇒ ⇒ 每个互连组件 MUST **引用**该判据 ⇒ ⇒ MUST NOT 写第二份判据。
- 守卫 MUST 位于**类作用域** ⇒ ⇒ MUST NOT 放在非 static 成员函数体内。
- MUST 覆盖**每个**互连组件 ⇒ ⇒ 新增互连组件时 MUST 在**同批**接入该判据。
- 诊断 MUST 可定位 ⇒ ⇒ 编译诊断 MUST 指向**窗口表重叠**这一事实
  ⇒ ⇒ 守卫文本 MUST 含**纯 ASCII** 的可 grep token。
- MUST 零运行期开销 ⇒ ⇒ MUST NOT 引入运行期节点。

#### Scenario: 重叠窗口 MUST 编译失败

- **WHEN** 一张窗口表含两个**相交**窗口
- **THEN** 实例化该互连组件 MUST 编译失败
- **AND** 编译诊断 MUST 指向**窗口表重叠**这一事实（MUST NOT 是无关的编译错误）

#### Scenario: 既有非重叠窗口表 MUST 零行为变化

- **WHEN** 窗口表全部两两不重叠（既有全部实例化点均属此形态）
- **THEN** 编译 MUST 通过
- **AND** 互连层的**端口面**、路由锁存、仲裁、DECERR 语义 MUST **逐位不变**

### Requirement: 共享 AXI4 从口的 **2:1 单事务串行 mux** MUST 持 grant 到完成握手

当一个 AXI4 从口被**两个** master 共享、且**不要求并发**时（例：RV32I 的 I-TCM 被取指与 DMA 共用），
MUST 用**单事务串行 mux**（`axi4::TcmAxiPortMux`）而不是 ID 路由或双实例：

- **grant 区间 = 首个有效握手 → 完成握手**：
  读方向的完成握手 = `r_valid & r_ready & r_last`；写方向的完成握手 = `bvalid & bready`。
  ⚠️ MUST NOT 用 `w_last` 当代替完成条件 —— 那会在 B 响应之前释放 grant，
  让另一侧插入请求 ⇒ 丢响应 / `bid` 中途变化。
- **未授予侧 MUST 双向 mask**：既不得把其 `*_valid` 转发到共享侧，
  也不得把共享侧 `*_ready` 回送给它（只做单向 mask ⇒ 会出现**双 master 幻影握手**）。
- **每 burst 轮转**：完成握手后，grant MUST 转向另一侧（若其有请求）；两侧都有请求时 MUST NOT 饿死任一侧。
- **停摆上界 = 1 个 burst**：被饿死的一侧最多等对面**一个完整 burst**。
  ⇒ 共享侧 MUST 在有限拍内完成（burst 长度有限）；**MUST NOT** 依赖总线超时/watchdog（仓内无该设施）。
- **复位**：暴露 `ch_in<ch_bool> rst_n`（低有效，**在时钟沿生效**），全部状态寄存器
  （grant / 在途标志）MUST 带 `select(!io().rst_n, <init>, ...)` 复位 pattern，
  且 MUST 与**下游从口**（被共享的 slave）**同窗口**复位（否则在途标志与路由锁存不一致 ⇒ 永久死锁）。

#### Scenario: 两个 master 同时请求时 grant 交替

- **WHEN** fetch 侧与 DMA 侧在同一拍都拉高 `arvalid`，且共享侧 `arready` 为 1
- **THEN** 该拍 MUST **恰好一个** master 的 `arvalid` 被转发到共享侧
- **AND** 另一侧的 `arready` MUST 为 0（不得出现双握手）
- **AND** 第一笔 burst 完成后，grant MUST 转向另一侧

#### Scenario: 写方向 grant 持有到 B 握手

- **WHEN** DMA 侧完成 `aw` 握手并逐拍发出 `wvalid`，但 `bready` 直到 `w_last` 之后才拉高
- **THEN** grant MUST 在 `bvalid & bready` 之前保持不变
- **AND** 用 `w_last` 判完成的实现 MUST 被判为缺陷（该拍之后另一侧即可插队）

#### Scenario: 复位中途清零 grant 与在途标志

- **WHEN** 一笔 burst 在途时 `rst_n` 被拉低并经至少 1 个时钟沿
- **THEN** grant 与在途标志 MUST 清零
- **AND** `rst_n` 释放后 mux MUST 能重新接受请求（不是永久卡死）

### Requirement: AXI4-full 互连的窗口表 MUST **按下标**对应从口，且 MUST 派生自地址表

`AxiInterconnect4x4<Map>` 的 `Map::windows` MUST 是 **4** 个 `AxiAddrWindow{base, size}` 元素
（**MUST NOT** 有 `target` 字段）⇒ ⇒ **窗口下标 MUST 等于从口下标**（`h0 → s0` … `h3 → s3`）
⇒ ⇒ 窗口的 `base` / `size` MUST **派生自库层地址表**（`rv32i_mem_map.h`）⇒ ⇒ MUST NOT 手写第二份基址。

#### Scenario: 窗口下标即从口下标

- **WHEN** SoC 用一张自绘窗口表例化 `AxiInterconnect4x4`
- **THEN** 落在窗口 *i* 内的事务 MUST 只被转发到 `s<i>_*` 面
- **AND** 其余从口面在该事务期间 MUST 无 `awvalid` / `arvalid`

#### Scenario: 窗口的编译期约束

- **WHEN** 窗口表被例化
- **THEN** 窗口 MUST 两两不重叠、`size` MUST 非 0 且为 **2 的幂**、`base` MUST 按 `size` 对齐
  ⇒ ⇒ 由 `axi_windows_non_overlapping` / `axi_window_is_valid` 承担（ADR-081）
- **AND** 每段 MUST 有一条 `static_assert` 把 `base` / `size` 钉死到库层地址表
- **AND** 库层地址表改动时编译 MUST 失败

#### Scenario: 未映射地址由互连自应答 DECERR

- **WHEN** 访问一个**不在**窗口表内的地址
- **THEN** MUST 收到 `rresp` / `bresp` = **DECERR**
- **AND** MUST NOT 无响应（挂死）
- **AND** 被访问的从口 MUST NOT 看到该笔事务

### Requirement: 互连路由的判据 MUST 覆盖**未映射**语义，且 MUST 与「已映射」可判别

路由判据 MUST 同时覆盖「命中某从口」与「未映射」两种结局 ⇒ ⇒ 未映射 MUST 是 **DECERR**
（响应码 `2'b11`）+ **ID 回显** ⇒ ⇒ 二者 MUST 可判别（**不得**用同一现象表示两种结局）。

#### Scenario: 未映射与已映射的判据 MUST 可判别

- **WHEN** 对一个**未映射**地址发起访问
- **THEN** 主口 MUST 收到响应且响应码 MUST 为 **DECERR**
- **AND** 响应 MUST 回显请求的 ID
- **AND** 该现象 MUST 与「已映射 ⇒ 从口产生应答」**可判别**

### Requirement: 窗口表扩段 MUST 保持「段下标 == 从口下标」且 MUST NOT 静默改变既有段的路由

窗口表新增段时 MUST 保持**段下标与从口下标一一对应** ⇒ ⇒ 既有段的**下标 MUST NOT 移动**
⇒ ⇒ 否则「某地址原来走 s1、现在走 s2」会成为**静默的语义变化** ⇒ ⇒ MUST 逐段复核。

#### Scenario: 扩段后既有地址的落点不变

- **WHEN** 窗口表新增内存段（w3 → s3）
- **THEN** 既有段的**下标** MUST 逐字不变 ⇒ ⇒ 既有地址 MUST 仍路由到**同一个从口**
- **AND** 未映射段 MUST **仍是 DECERR + ID 回显**（既有语义 MUST NOT 退化）

#### Scenario: 「在表里但无设备」的段 MUST 与「未映射」区分

- **WHEN** 某段已在窗口表内、但其从口尚未接设备
- **THEN** 该段的访问 MUST 被**路由**到那个从口（⇒ ⇒ 从口侧无应答 ⇒ ⇒ **挂死**）
- **AND** 该形态 MUST **NOT** 被当作 DECERR ⇒ ⇒ 二者 MUST 可判别

## MODIFIED Requirements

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

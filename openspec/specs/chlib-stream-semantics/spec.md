# chlib-stream-semantics Specification

## Purpose

约束 `chlib` FIFO / stream 组合子的**数据通路语义**：`chlib::sync_fifo`（`include/chlib/fifo.h`）的指针与写口 MUST 自保护（空/满门控），`chlib::stream_fifo`（`include/chlib/stream.h`）的 `pop_stream` MUST 提供 FWFT（0-cycle 队首视图，`q_async`）语义；`sync_fifo` 的 `DEPTH` MUST 支持任意 `>= 1`（含 `DEPTH=1` 容量 = 1；非 2 次幂按 `ptr == DEPTH-1 ? 0 : ptr+1` 回绕）并带**末尾可选 `flush`** 入参（沿上清空状态与 occupancy）—— 2026-12-16 起（ADR-091 D3.2）取代 ADR-045 §2.3 的「`DEPTH` MUST 是 2 的幂」约束。覆盖三层：`sync_fifo` 自身、其 stream 包装（`stream_fifo`）、以及 interpreter + Verilator 双后端的行为 parity；配套行为级断言与 sample 自检保证契约可判别。

## Requirements

### Requirement: FIFO 数据通路的指针 MUST 受空/满门控（自保护）

`chlib::sync_fifo`（`include/chlib/fifo.h`）的**写口**、**写指针**与**读指针**
MUST 全部使用与 `count` **同源**的门控信号（`will_write` = `wren & !flush & !is_full(count)`、
`will_read` = `rden & !flush & !is_empty(count)`），其中 `flush` 为末尾可选入参
（存量调用不驱动时恒 0）。满阈值 = 模板参数 `DEPTH`。

⇒ 契约 MUST 从「**调用方保证** `rden` 只在非空时拉高」改为「**自保护**」：
调用方 MAY 在任何时候拉高 `wren` / `rden`（`flush` 见下方的 flush Requirement），
FIFO MUST NOT 因此损坏数据或失步。

#### Scenario: 空 FIFO 上连续拉高 rden MUST NOT 前进读指针

- **WHEN** FIFO 为空且 `rden` 连续为高
- **THEN** 读指针 MUST NOT 前进
- **AND** `count` MUST 保持 0
- **AND** 之后写入的元素 MUST 能被正常读出（不得因指针漂移而丢失）

#### Scenario: 满 FIFO 上再写 MUST NOT 破坏已写入的数据

- **WHEN** FIFO 已满且 `wren` 仍为高（`flush == 0` 的拍）
- **THEN** 写指针 MUST NOT 前进
- **AND** 已写入的元素 MUST NOT 被覆写（排空后 MUST 逐个等于原值）
- **AND** `count` MUST 保持深度值（MUST NOT 溢出回绕成「满而空」）

#### Scenario: 排空后再写 MUST 能被读回

- **WHEN** FIFO 被填满、在满时多写一次、随后排空、再写入一个新元素
- **THEN** 新元素 MUST 能被读回（MUST NOT 落在读指针不会到达的槽位）

#### Scenario: count MUST 只统计真正发生的传输

- **WHEN** 空 FIFO 上 `rden` 为高，或满 FIFO 上 `wren` 为高
- **THEN** `count` MUST NOT 改变
- **AND** `count` MUST 与指针的推进**保持同源**（MUST NOT 出现「计数与指针脱钩」）

### Requirement: FIFO 类组件的输出时序 MUST 被定义

`chlib::stream_fifo` 的 `pop_stream.payload` MUST 是 **FWFT（0-cycle）**语义：
MUST 与 `pop_stream.valid` **同拍**有效，且呈现**当前队首**。

⚠️ **同名不同义**：`sync_fifo::q` 是「**沿弹出**」语义（1-cycle 寄存视图），
`stream_fifo::pop_stream.payload` 是「**队首 show-ahead**」语义（0-cycle）。
两者 MUST NOT 被当作可互换。

#### Scenario: push 沿之后同拍呈现刚写入的数据

- **WHEN** 一个元素被 push 进空 FIFO
- **THEN** 在该沿之后的**同一拍**，MUST 同时满足 `valid == 1` 与
  `payload == 刚写入的数据`
- **AND** 该「写穿透（write-through）」语义 MUST 与 `mem-read-timing` capability
  已确立的「同拍写 + 同址组合读 ⇒ 返回写后值」一致

#### Scenario: pop 沿之后 payload 指向下一个队首

- **WHEN** 一个元素被 pop 出
- **THEN** 在该沿之后，`payload` MUST 指向**下一个**队首
- **AND** 消费者 MUST 在 pop 沿**之前**采样才能拿到**正在被弹出**的那个元素
  （与 ADR-044 裁决 5 同型）

#### Scenario: empty 时的数据输出 MUST 是 don't-care

- **WHEN** FIFO 为空
- **THEN** 数据输出 MUST 被视为 **don't-care**
- **AND** MUST NOT 被强制为 0（那会用**假的**「数据是 0」掩盖 FIFO 空的真实状态）
- **AND** 测试 MUST NOT 在 `empty` 时断言 payload 的具体值

> ⚠️ 两后端实测都返回 0（存储零初始化）⇒ 极易「顺手钉 0」把 don't-care 固化成契约。

#### Scenario: DEPTH MUST 是 2 的幂

- **WHEN** 声明一个 FIFO 的 `DEPTH`
- **THEN** ⚠️ **2026-12-16 dated 订正（ADR-091 D3.2 取代 ADR-045 §2.3 的 2 的幂约束）**：
      原标题按 OpenSpec「按标题匹配 Scenario」保留；**现行契约 = `DEPTH` MUST 支持任意
      `>= 1`**（含 `DEPTH=1` 容量 MUST 为 1；`3` / `5` / `6` 等非 2 次幂的读写指针 MUST
      按 `ptr == DEPTH-1 ? 0 : ptr+1` 回绕，容量 / occupancy / full / empty 与声明值一致）
- **AND** `DEPTH=1` 的容量 MUST 为 1（MUST NOT 因索引位宽退化为 2）
- **AND** `stream_fifo` MUST 经 `sync_fifo` 单点引擎实现（MUST NOT 在 `stream.h` 重抄指针/count）

#### Scenario: fwft_fifo MUST NOT 被当作 FWFT 参照

> ⚠️ **本 Scenario 的标题已过时**（组件已**物理删除** ⇒ 「MUST NOT 被当作
> 参照」升级为「**MUST 不存在**」）⇒ 标题**保留**的原因：OpenSpec CLI 按
> **标题**匹配 Scenario ⇒ 改标题会被判为「丢弃旧 + 新增」⇒ **拒绝归档**
> （本仓 ADR-053 的同型先例：只能**原地订正内容**，不能删/改标题）。

- **WHEN** 参照仓库中的 FIFO 组件
- **THEN** `chlib::fwft_fifo` MUST **不存在**（名字 over-promise：实测其 `q`
  在写入后仍恒为初值，直到发起读才出现队首 ⇒ ⇒ 名字承诺 FWFT 而行为不是）
- **AND** 它的**唯一**消费者是它自己的测试，而该用例对 FWFT 语义**零判别力**
  （只断言复位后的 `empty` / `full`）⇒ ⇒ 删除**零判别力损失**
- **AND** MUST NOT 重新引入**名为 FWFT 却非 show-ahead** 的组件
  ⇒ ⇒ 该「不得回归」MUST 由**结构护栏**守住（源文件 MUST NOT 再出现该符号）
- **AND** FWFT 语义 MUST 以本 Requirement 为准（真 show-ahead = `sync_fifo`
  的 `q_async`，0-cycle `aread`）

> ⚠️ **收口订正（2026-10-22，对抗审稿 BLOCKER）**：本 capability 归档时曾误并入两条
> 「构造期纪律 / 两阶段 ready」Requirement。它们描述的是**尚未实施的后续立项**
> `chlib-stream-ready-ownership-2026-10`，且现存代码（如 `stream.h` 的组合子硬编码
> `ready = true`）并不满足 ⇒ 以「MUST 已生效契约」存在于正式主 spec 属于
> 「契约与实现不一致」。这两条已从 in-force 契约移除，待该 follow-up change
> 以 ADDED delta 重新提出。**本 capability 的 in-force 契约共 4 条**（ADR-091 增 flush Requirement）。

### Requirement: `chlib::stream_fifo` 的行为 MUST 有双后端 parity 覆盖

`chlib::stream_fifo` 的 **payload / valid 序列** MUST 在 `InterpreterBackend` 与
`VerilatorBackend` 上**逐拍一致**。

⚠️ FWFT 的 0-cycle 语义是历史上漂移过的地方（`sim-mem-read-timing-align-2026-10`
才发现 interpreter 与 Verilog 差 1 拍）⇒ 只跑 interpreter 的断言 MUST NOT 被当作
该契约已被守住的证据。

#### Scenario: payload / valid 逐拍一致

- **WHEN** 用 `DUAL_BACKEND_TEST_PAIR` 跑 `chlib::stream_fifo`
- **AND** 序列包含 push / pop / 空 FIFO / 满 FIFO
- **THEN** 两后端的 `payload` 与 `valid` **逐拍**序列 MUST 完全一致

### Requirement: FIFO flush 语义 MUST 被定义

`chlib::sync_fifo` MUST 接受末尾可选的 `flush` 入参（存量调用不驱动时恒 0）；`flush=1` 的拍
MUST 抑制写/读（`will_write` / `will_read` 均含 `!flush`）并在时钟沿后清零读写指针与 `count`。
`chlib::stream_fifo` MUST 只做端口转发与接口层门控：`flush=1` 的拍 **不观测任何握手**
（`push_stream.ready = 0`、`pop_stream.valid = 0`），禁止「`ready=1` 且丢弃写入」。
`StreamBuilder::queue()` MUST NOT 新增 flush 句柄（需要 flush 时用显式 `stream_fifo` 组合）。

#### Scenario: flush 真值表（接口层 + 内部）

- **WHEN** 对 `stream_fifo` 施加 `flush=1` 一拍（`input.valid` / 消费端 ready 任意）
- **THEN** 该拍接口层 MUST 满足 `push_stream.ready == 0` 且 `pop_stream.valid == 0`
  （不观测握手、不接收写入、不弹出）
- **AND** 内部 `sync_fifo` 的沿后状态 MUST 为 empty=1、full=0、occupancy=0
- **AND** `flush=0` 时 MUST 恢复 `push_stream.ready = !full`、`pop_stream.valid = !empty`
- **AND** 行为判据 MUST 覆盖「flush 拍写入不得留下」与「flush 后新写入可正常弹出」

#### Scenario: flush MUST NOT 前进指针或破坏门控同源

- **WHEN** 在非空 FIFO 上施加 `flush=1`
- **THEN** `will_write` / `will_read` MUST 被 `!flush` 抑制（MUST NOT 前进指针或弹出数据）
- **AND** `count` MUST 在沿后清零（与指针清零同源）

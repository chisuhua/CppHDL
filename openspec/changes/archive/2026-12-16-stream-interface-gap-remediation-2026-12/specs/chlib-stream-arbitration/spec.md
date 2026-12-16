# Capability: chlib-stream-arbitration

## ADDED Requirements

### Requirement: 仲裁器 MUST 收敛为单一参数化引擎

`chlib` 的 stream 仲裁器 MUST 收敛为**单一参数化引擎**（`stream_arbiter_engine`）；
既有 `stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock`
MUST 为薄封装委托（MUST NOT 5+ 平行实现）。`MUST NOT` 复活 `stream_arbiter_sequence` 符号。

#### Scenario: 既有仲裁器 MUST 为薄封装委托

- **WHEN** 检查 `stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock`
- **THEN** 它们 MUST 委托 `stream_arbiter_engine`（MUST NOT 各自平行实现仲裁逻辑）
- **AND** 标称路径行为 MUST 逐位不变（priority 高位优先 · lock 事务锁语义不变）

### Requirement: 仲裁策略 × 锁矩阵 MUST 被定义

合法组合矩阵 MUST 为 `{lower_first, round_robin} × {no_lock, transaction_lock}` 加
`sequential_order`（固有 `transaction_lock`；**MUST NOT 提供** `sequential_order × no_lock`）。

#### Scenario: lowerFirst MUST 低索引优先

- **WHEN** 多个输入同时有效（例如 0/1/2 同时有效）
- **THEN** 被选中通道 MUST 是最低索引（0）
- **AND** 与既有 `stream_arbiter_priority` 的**高位优先**形成显式对照（后者标称行为 MUST 逐位不变）

#### Scenario: sequentialOrder MUST 严格顺序且头阻塞

- **WHEN** 期望口无 valid 而后续口有 valid
- **THEN** MUST 阻塞后续口（输出 valid=0 且全部 input.ready=0）
- **AND** 仅 `out.fire` 推进计数器，越界回绕到 0
- **AND** `ch_stream` 没有 last/end-of-frame ⇒ 本策略 MUST NOT 声称 end-of-frame 释放语义

#### Scenario: transactionLock MUST 在 stall 期保持选中与 payload

- **WHEN** 某通道被授予且 `out.fire` 尚未发生（消费端不就绪）
- **THEN** 选中通道与 payload MUST 保持不变（即使其它通道变得更优先）
- **AND** 锁释放条件 = `out.fire`；`round_robin` 的 `last_grant` MUST 仅在 `output.fire`
  推进（stall 期不振荡），标称无 stall 路径 MUST 逐位不变

#### Scenario: 合法矩阵 MUST 由编译期判据守卫

- **WHEN** 实例化 `sequential_order × no_lock`
- **THEN** MUST 编译期拒绝（`static_assert`）
- **AND** 既有 priority / roundRobin / lock 标称路径与新单引擎回归 MUST 全绿

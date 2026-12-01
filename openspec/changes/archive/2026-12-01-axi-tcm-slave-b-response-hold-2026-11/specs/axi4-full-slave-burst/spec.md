## ADDED Requirements

### Requirement: AXI4 Full 的存储包装从口（`TcmAxiSlave`）MUST 遵守同一相位分离与响应保持形态

本 capability 的「AW→W 相位分离 + 响应保持」规范形态（见主 spec 的
`通用 AXI4 Full slave MUST 收敛到 AW→W 相位分离 + 响应保持的规范形态`）
**MUST 同样适用于存储包装从口 `axi4::TcmAxiSlave`** —— 它虽是 TCM 的包装层，
但在 AXI 侧**就是一个 AXI4 Full slave**，其 master 侧行为（含 DMA 这类合规 master）**不得**因实现方式不同而改变。

- **响应保持**：`bvalid` MUST 保持到 `bready` 握手，**MUST NOT** 由组合握手单拍产生（AXI4 禁 AXI3 式提前/脉冲应答）。
- **置 1 优先于清 0**：`b_valid` 的置位条件 MUST 优先于清除条件。
- **写方向单 outstanding 跨 B**：新的 AW MUST NOT 在上一笔**写**事务 B 握手完成前被接受
  （否则两笔写共用 B 通道 ⇒ 响应丢失 / `bid` 中途变化）。
- **`bid` 锁存**：`bid` MUST 是 AW 握手时锁存的 ID，且在其保持期内逐拍不变。
- **读侧不受本条新增约束影响**：读通道的保持形态已达成本条要求，本条不改变其语义。

#### Scenario: `bready` 持续为低时 `bvalid` 持续为高

- **WHEN** 写事务完成且 master 在 K 拍（K ≥ 2）内保持 `bready` 为低
- **THEN** `bvalid` MUST 在这 K 拍内**每拍**为 1
- **AND** 期间 `aw_ready` MUST 为 0（写方向单 outstanding 跨 B）

#### Scenario: `bready` 拉高那一拍完成握手并撤销

- **WHEN** `bvalid` 为 1 且 master 拉高 `bready`
- **THEN** 该拍 MUST 计为一次 B 握手
- **AND** `bvalid` MUST 在**下一拍**撤销
- **AND** 同一笔写事务的 B 握手计数 MUST **恰好为 1**

#### Scenario: 合规 master 的 `bready` 晚一拍（DMA 形态）仍能完成

- **WHEN** master 在 `WLAST` 握手**之后一拍**才拉高 `bready`（`AxiDma` 的 `is_wr_resp` 相位即如此）
- **THEN** `bvalid` MUST 在该拍仍为高并被握手
- **AND** 事务 MUST 完成，`bresp` MUST 为 OKAY
- **AND** MUST NOT 出现「master 等 `bvalid`、`TcmAxiSlave` 已撤销」的死锁

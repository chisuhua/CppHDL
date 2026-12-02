## ADDED Requirements

### Requirement: write-through 的 D-L1 MUST NOT 暴露**永不兑现**的写响应通道

D-L1 是 **write-through** ⇒ ⇒ 写 MUST 必达下一级 ⇒ ⇒ 它 **不等待**写响应 ⇒ ⇒
其端口面 MUST NOT 保留**永不兑现**的写响应端口（否则下游会误以为「D-L1 会回写响应」）。

#### Scenario: D-L1 的写响应面 MUST 与其 write-through 语义一致

- **WHEN** D-L1 是 write-through 的
- **THEN** 它的端口面 MUST NOT 包含**永不兑现**的写响应端口
- **AND** 若该端口 MUST 被移除 ⇒ ⇒ MUST 走「移除 / 改名登记」
- **AND** **核的产品端口面 MUST 逐字不变**（写响应在核边界被丢弃 ⇒ ⇒ 不是核端口）

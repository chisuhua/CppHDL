## ADDED Requirements

### Requirement: 锚点护栏 MUST 在**锚点形态**下实际比较，且 MUST **fail-closed**

锚点护栏 MUST 认得仓内**实际使用**的锚点形态（标量与**分组**两种）⇒ ⇒ 解析不到 MUST **判红**
⇒ ⇒ **MUST NOT** 「跳过 ⇒ 绿」⇒ ⇒ 因为「跳过而绿」的护栏会被当**证据**引用 ⇒ ⇒ 比红更危险。

#### Scenario: 分组形态的锚点 MUST 被实际比较

- **WHEN** 锚点写成**分组**形态（按产品线分组的多值锚点）
- **THEN** 锚点护栏 MUST **实际比较**它与实际值
- **AND** 不一致时 MUST **判红**（MUST NOT 报「没有该锚点 ⇒ 跳过」）

#### Scenario: 解析不到锚点 MUST fail-closed

- **WHEN** 锚点护栏**认不出**某个已声明的锚点形态
- **THEN** 它 MUST **判红**
- **AND** 它 MUST **MUST NOT** 以「跳过」为理由**通过**

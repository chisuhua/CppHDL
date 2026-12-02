## ADDED Requirements

### Requirement: 窗口表扩段 MUST 保持「段下标 == 从口下标」且 MUST NOT 静默改变既有段的路由

窗口表新增段时 MUST 保持**段下标与从口下标一一对应** ⇒ ⇒ 既有段的**下标 MUST NOT 移动**
⇒ ⇒ 否则「某地址原来走 s1、现在走 s2」会成为**静默的语义变化** ⇒ ⇒ MUST 逐段复核。

#### Scenario: 扩段后既有地址的落点不变

- **WHEN** 窗口表新增 L2 / DRAM 两段
- **THEN** 既有段的**下标** MUST 逐字不变 ⇒ ⇒ 既有地址 MUST 仍路由到**同一个从口**
- **AND** 未映射段 MUST **仍是 DECERR + ID 回显**（既有语义 MUST NOT 退化）

#### Scenario: 「在表里但无设备」的段 MUST 与「未映射」区分

- **WHEN** 某段已在窗口表内、但其从口尚未接设备
- **THEN** 该段的访问 MUST 被**路由**到那个从口（⇒ ⇒ 从口侧无应答 ⇒ ⇒ **挂死**）
- **AND** 该形态 MUST **NOT** 被当作 DECERR ⇒ ⇒ 二者 MUST 可判别

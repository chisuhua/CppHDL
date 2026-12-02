## ADDED Requirements

### Requirement: full 线的**互连路由行为** MUST 有**双后端**的等价判据

full 线 SoC 的**互连路由**（哪个地址命中哪个从口 · 未映射如何应答）MUST 在**解释器**与
**Verilog 产物**两个后端上都有判据 ⇒ ⇒ 覆盖 MUST 进入双后端覆盖登记面
⇒ ⇒ **MUST NOT** 以「两后端一致」充当正确性证据（两后端同源 ⇒ 同构缺陷会一致地错）。

#### Scenario: 路由判据在两个后端上都被执行

- **WHEN** 运行 full 线的互连路由判据
- **THEN** 解释器与 Verilog 产物 MUST 都执行该判据
- **AND** 该判据 MUST 同时含**手推的绝对期望**（不只是一致性）
- **AND** 覆盖登记 MUST 反映该用例（双后端覆盖口径的单调计数 MUST 上升）

#### Scenario: 库层互连件已有覆盖时 MUST NOT 重复造

- **WHEN** 库层互连件已有双后端用例覆盖其协议语义
- **THEN** SoC 装配层的新判据 MUST 只覆盖**装配层特有**的语义（窗口表 / 段序 / 接线）
- **AND** MUST NOT 新建与库层用例同型的重复用例

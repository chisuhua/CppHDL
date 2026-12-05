## ADDED Requirements

### Requirement: 互连路由的判据 MUST 覆盖**未映射**语义，且 MUST 与「已映射」可判别

路由判据 MUST 同时覆盖「命中某从口」与「未映射」两种结局 ⇒ ⇒ 未映射 MUST 是 **DECERR**
（响应码 `2'b11`）+ **ID 回显** ⇒ ⇒ 二者 MUST 可判别（**不得**用同一现象表示两种结局）。

#### Scenario: 未映射与已映射的判据 MUST 可判别

- **WHEN** 对一个**未映射**地址发起访问
- **THEN** 主口 MUST 收到响应且响应码 MUST 为 **DECERR**
- **AND** 响应 MUST 回显请求的 ID
- **AND** 该现象 MUST 与「已映射 ⇒ 从口产生应答」**可判别**

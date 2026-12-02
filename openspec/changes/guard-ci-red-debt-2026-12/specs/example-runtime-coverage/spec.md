## ADDED Requirements

### Requirement: 运行时护栏 MUST 区分「**失败**」与「**超时**」，且 MUST 报出实测耗时

运行时护栏 MUST 把「进程非零退出」与「**超时被杀掉**」区分开 ⇒ ⇒ 超时 MUST 以**超时**形态报告
（并给出**实测耗时**）⇒ ⇒ **MUST NOT** 把「慢」当成「失败」⇒ ⇒ 同时 MUST NOT 因此**放松判据**
（放宽只放宽**时间**⇒ ⇒ 判据本身 MUST 不变）。

#### Scenario: 超时 MUST 与失败可区分

- **WHEN** 一个 examples 测试条目**超时**（被时间上限杀掉）
- **THEN** 护栏 MUST 以**超时**形态报告该条目，且 MUST 给出实测耗时
- **AND** MUST **MUST NOT** 把它记为「断言失败」
- **AND** 护栏的**判定阈值** MUST NOT 因该条目而放宽（判据本身 MUST 不变）

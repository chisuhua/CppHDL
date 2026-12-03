## ADDED Requirements

### Requirement: 运行时护栏 MUST 区分「**失败**」与「**超时**」，且 MUST 报出实测耗时

运行时护栏 MUST 把「进程非零退出」与「**超时被杀掉**」区分开 ⇒ ⇒ 超时 MUST 以**超时**形态报告
（并给出**实测耗时**）⇒ ⇒ **MUST NOT** 把「慢」当成「失败」⇒ ⇒ 同时 MUST NOT 因此**放松判据**
（放宽只放宽**时间**⇒ ⇒ 判据本身 MUST 不变）。

超时 MUST **仍使护栏整体判红**（退出码非零）——「超时 ≠ 失败」**只改报告口径**，
MUST NOT 被实现成「超时不计入失败数 ⇒ 退出码 0」。

#### Scenario: 超时 MUST 与失败可区分

- **WHEN** 一个 examples 测试条目**超时**（被时间上限杀掉）
- **THEN** 护栏 MUST 以**超时**形态报告该条目，且 MUST 给出实测耗时
- **AND** MUST **MUST NOT** 把它记为「断言失败」
- **AND** 护栏的**判定阈值** MUST NOT 因该条目而放宽（判据本身 MUST 不变）

#### Scenario: 超时 MUST 仍使护栏判红

- **WHEN** 某个条目超时
- **THEN** 护栏的退出码 MUST 非零（门内仍判红）
- **AND** MUST NOT 因为「超时已单独计数」而以退出码 0 结束

## MODIFIED Requirements

### Requirement: 被跟踪的 example MUST 纳入自动化运行护栏

`run_all_ported_tests.sh` 跟踪的**每一个** example MUST 在 CI 中被执行，
且 MUST 以**退出码 0** 结束。

护栏 MUST 对**每个** example 检查退出码；任一 example 非零退出 MUST 使护栏
失败。

#### Scenario: example 在 CI 中被执行

- **WHEN** reviewer 检查 CI 配置
- **THEN** MUST 有一个 CI job 执行该脚本
- **AND** 该 job MUST 在 PR 上运行
- **AND** 该 job 失败 MUST 使该 workflow 失败
- **AND** 该 job MUST 设定**超时预算**（job 级 `timeout-minutes`）

#### Scenario: 脚本 MUST 有超时保护

- **WHEN** 某个 example 挂死（不退出）
- **THEN** 脚本 MUST 在**有限时间**内终止它，并以**独立类目**报告为**超时**（附**实测耗时**）
- **AND** 超时 MUST **仍使护栏整体判红**（退出码非零）—— 报告类目单列 **不等于** 通过
- **AND** MUST NOT 让整个 CI job 无限期挂起
- **AND** 超时（退出码 124）与崩溃（退出码 139）MUST 在汇总中**可区分**

#### Scenario: 超时工具 MUST 可移植

- **WHEN** 护栏脚本在 macOS 上运行
- **THEN** MUST 使用可用的超时命令（`timeout` 或 `gtimeout`）
- **AND** MUST NOT 因缺少 GNU `timeout` 而 command-not-found

#### Scenario: 缺失二进制 MUST 判失败

- **WHEN** 被跟踪的 example 的二进制不存在（例如构建失败）
- **THEN** 护栏 MUST 把它记为**失败**
- **AND** MUST NOT 记为 SKIP —— SKIP 语义会让 example **静默退出**受护集合
  （与 samples 护栏的 C3 同型）

#### Scenario: 缺失二进制 MUST NOT 中止整轮运行

- **WHEN** 某个被跟踪的 example 的二进制不存在
- **THEN** 护栏 MUST **继续执行**其余被跟踪的 example
- **AND** MUST NOT 在该点**中止**（中止 ⇒ 后续 example 从不执行 ⇒ 受护集合
  **静默缩面** ⇒ 比 SKIP 更坏）
- **AND** MUST 在汇总中给出**失败计数**与**缺失清单**

#### Scenario: 实际执行数 MUST 等于跟踪数

- **WHEN** 护栏跑完一轮
- **THEN** 实际执行的 example 数 MUST 等于被跟踪的 example 数
- **AND** 不等时 MUST 判**失败**（对齐 samples 护栏的 C2 数量守恒）

#### Scenario: 被跟踪集合 MUST 有**单一来源**

- **WHEN** reviewer 检查「哪些 example 被跟踪」
- **THEN** 该集合 MUST 由**一处**定义，且 MUST 同时驱动构建侧的聚合 target
  与运行侧的护栏
- **AND** MUST NOT 存在「构建侧有、运行侧无」的新增即漏缺口

#### Scenario: 未被跟踪的程序 MUST 有归属

- **WHEN** `examples/` 下存在 main() 程序或已注册的测试二进制，但它们**不在**
  被跟踪集合内
- **THEN** 它们 MUST 被**显式登记**（带理由与归位条件）
- **AND** MUST NOT 处于「既不被跟踪、也没有归属」的静默状态

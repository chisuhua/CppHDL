## ADDED Requirements

### Requirement: 逐用例断言扫描 MUST 对**raw string** 稳健，且 MUST 与分析器报告的用例数一致

逐用例扫描 MUST 不被源文件里的 **raw string**（`R"delim(...)delim"`）破坏 brace-matching
⇒ ⇒ 扫描 MUST **跳过 raw string 区段**且**不**把其中的内容当代码 ⇒ ⇒ 逐用例计数 MUST 与
分析器报告的**字面用例数相等**⇒ ⇒ 不相等 MUST 判违规（MUST NOT 只判「无用例」而放过）。
⚠️ **该「计数一致」判据 MUST 对任何会破坏 brace-matching 的词法形态成立** —— 已实测的一种是
**C++14 数字分隔符**（撇号：`{1, 0x1234<撇号>5000ull},` 的 `}` 会被误判吞掉 ⇒ 用例收尾
`}` 永远等不到 ⇒ 零 `C` 行）⇒ ⇒ 不得只修 raw string 而放过它。

#### Scenario: 含 raw string 的文件 MUST 被完整扫描

- **WHEN** 一个测试文件含 raw string 且其内部有不配平的 `{` / `}`
- **THEN** 逐用例扫描 MUST 完整覆盖该文件的**全部**字面用例
- **AND** 逐用例计数 MUST 与分析器报告的字面用例数**相等**
- **AND** 不等时 MUST **判违规**（MUST NOT 以「0 个用例」静默通过）

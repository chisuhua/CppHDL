# Capability: verilator-error-flow

## MODIFIED Requirements

### Requirement: 错误码到 ADR-035 风险的可追溯映射
每个 `VerilatorErrorCode` 变体 **SHALL** 在枚举定义处标注其对应的 ADR-035 §5 风险登记编号，**或**显式标注 `@adr no-ADR`（无对应风险）。已标注的映射：`VerilatorCompile` → R8（codegen 回归），`Dlopen` → R1 + R10（ABI 不兼容 + 符号冲突），`DlsymMissing` → R5（IO 字段名错）；其余 5 个变体标注 `no-ADR`。

#### Scenario: 风险追溯注释
- **WHEN** 阅读 `include/core/verilator_backend.h` 的 `enum class VerilatorErrorCode` 定义
- **THEN** 每个变体旁有 `@adr ADR-035 §5 R<n>` 注释（n ∈ {1, 5, 8, 10}）或显式 `@adr no-ADR`
- **AND** `VerilatorCompile` → R8 · `Dlopen` → R1 + R10 · `DlsymMissing` → R5；其余变体标注 `no-ADR`

#### Scenario: design.md D5 表格完整
- **WHEN** 阅读 `include/core/verilator_backend.h` 的 `enum class VerilatorErrorCode` 定义并逐项核对
- **THEN** 8 个变体全部标注对应的 ADR-035 风险编号或显式 `no-ADR`（无 ADR 风险）

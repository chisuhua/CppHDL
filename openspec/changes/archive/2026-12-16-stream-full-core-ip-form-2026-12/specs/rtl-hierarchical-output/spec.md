## ADDED Requirements

### Requirement: RV32I 层次化交付物的 8-module 约束 MUST 仅作用于核复合体交付

本 capability 的「交付粒度下产物 MUST 含 8 个 module（7 stage + 顶层 `top`）」条款 MUST 仅约束 **核复合体**（`Rv32iFullCoreTop`）交付单元；**非核复合体 / 非 SoC 根**的 IP 级第二形态（`StreamFullCoreTop` · 内部含核复合体 + `StreamFullCoreIc` + 两个 TCM 从口 + 内联 `ch_mem`）**不受**该 8-module 数字约束（dated 澄清 · 2026-12-15 · ADR-090）。该形态的层次化判据 MUST 沿用通用条款「≥ 2 module 且含根 `top`」与「顶层端口表两形态同源」，并由既有 `verify_examples_rtl_sim.sh` ⑧′ 与 `verify_hierarchical_rtl.sh` R8′（手推 tuple）承担。

#### Scenario: 检查 IP 级第二形态层次化产物

- **WHEN** 以 `--emit-rtl --hierarchical` 发射 `StreamFullCoreTop`
- **THEN** 产物 MUST 含 ≥ 2 个 `module` 且含根 `top`
- **AND** MUST NOT 因 module 数不等于 8 而被判定违反本 capability
- **AND** 顶层端口表 MUST 与扁平产物同源（69 根 · R8′ 手推 tuple）

#### Scenario: 核复合体交付单元仍受 8-module 约束

- **WHEN** 发射 `Rv32iFullCoreTop` 的交付粒度层次化产物
- **THEN** 产物 MUST 仍含 8 个 module（7 stage + `top`），原条款逐字不变

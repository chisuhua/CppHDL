## MODIFIED Requirements

### Requirement: 两形态交付单元 MUST 提交可审计的产物面证据

适用于 examples-rtl-sim-coverage 登记表中 status=verified 的 kind=hier 行（riscv-mini-rv32i-soc-hier、riscv-full-rv32i-core-hier、riscv-full-rv32i-soc-hier、stream-mini-rv32i-soc-hier、stream-full-rv32i-soc-hier、stream-full-core-hier），生效日期 2026-12-13（只约束此后新交付或新改动的交付单元；`stream-full-core-hier` 自 2026-12-15 起纳入）。证据 MUST 含 git HEAD sha、两支护栏 verify_examples_rtl_sim.sh 与 verify_hierarchical_rtl.sh 的退出码、两形态 RESULT: checks=N fails=0、端口表手推判定、⑧′ 形态判定、⑩ 零驱动判定、工作树干净声明；以「跑过了」或「人工确认」代替者不构成证据。⑩ 的 -Wno-fatal -Wwarn-UNDRIVEN 调用是独立采集调用，不构成对既有 lint 条款（禁 -Wno-fatal 或任何 -Wno-单项）的规避。内联的 target 名集合 MUST 与 .rddf/checks/examples-rtl-sim-targets.tsv 的 kind=hier 集合双向相等。

#### Scenario: verifier 按 AC 收取两形态证据

- **WHEN** 交付单元（status=verified 的 kind=hier 行）被交付
- **THEN** 证据块 7 项齐备且 HEAD 可归属

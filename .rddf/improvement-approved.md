# 已批准提案（Plan 阶段输入）

> **本文件** = `.rddf/improvements/` 下**已批准**improvement 的索引 ⇒ ⇒ ⇒
> 批准后可直接进入实施（openspec change → builder）。
> 生命周期：提案池 `.rddf/improvement-suggestions.md` → **审查批准** → 本文件 → 实施 → 归档。
> ⚠️ **本文件托管在 `.rddf/`** ⇒ ⇒ 表内链接按**相对本文件**解析（`improvements/<name>.md`）。

## 已批准提案

| 提案 | 优先级 | 批准时间 | 批准者 |
|---|---|---|---|
| [axilite-matrix-removal-2026-12](improvements/axilite-matrix-removal-2026-12.md) | P1 | 2026-12-29 | planner 批准（ADR-094 §8 G6 Accepted · metis 第 1 轮批量已处置 · 待 builder P0） |
| [ch-riscv-full-soc-2026-12](improvements/ch-riscv-full-soc-2026-12.md) | P1 | 2026-12-21 | planner（ADR-098 Accepted；**2026-12-23 按 ADR-099 回写产品形态** · metis 第 2 轮已处置 · 待 builder P0） |
| [ch-riscv-soc-multiprotocol-2026-12](improvements/ch-riscv-soc-multiprotocol-2026-12.md) | P1 | 2026-12-21 | planner（ADR-098 Accepted；**2026-12-23 按 ADR-099 回写产品形态** · metis 第 2 轮已处置 · 待 builder P0） |

> ℹ️ **2026-11-27 销账**：此前 2 条已批准提案**均已实施并归档** ⇒ 已迁入下方「## 已实施」段
> （消除 `rddf dashboard` 的 divergence warning —— 「approved 计数在撒谎」，doctor 曾评 CRITICAL）。
> 2026-12-14 起本表重新有 1 条待实施（A2 · planner 批准 · 待 builder P0）。
> 2026-12-15：新增 1 条待实施（`stream-full-core-ip-form-2026-12` · P1 · planner 批准 · 待 builder P0）。
> 2026-12-17：新增 1 条待实施（`generic-interconnect-architecture` · P1 · planner 批准 · 待 builder P0 · ADR-092/093 Accepted）。
> 2026-12-18：`generic-interconnect-architecture` 已实施并归档（change `generic-interconnect-architecture-2026-12`，归档 commit `94effb0b`）⇒ 移入「已实施」段。
> 2026-12-18：新增 1 条待实施（`interconnect-real-protocol-adapters-and-examples` · P1 · planner 批准 · 设计权威 ADR-094/095 · 待 builder P0）。
> 2026-12-19：`ch-cpu-stream-native-2026-12` 批准并实施（已实施段）。
> 2026-12-21：新增 1 条待实施（`ch-cpu-stream-native-gap-closure-2026-12` · P1 · planner 批准 · 上游 change 验收未闭合项收口 · metis 1 轮已处置 · 待 builder P0）。
> 2026-12-21：新增 5 条待实施（ADR-098 拆分立项：`ch-cpu-mem-bridge-2026-12` / `ch-cache-stream-native-2026-12` / `ch-riscv-mini-soc-2026-12` / `ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12` · P1 · planner 批准 · metis 1 轮批量已处置 · 待 builder P0）。
> 2026-12-25：新增 2 条待实施（`stream-component-library-2026-12` · P1 · **ADR-100 Accepted**（用户签批 · oracle 2 轮 + critic 3 轮）· metis 第 1 轮 14 条已处置 · 待 builder P0；`axi4-legacy-retirement-2026-12` · P1 · **ADR-094 §7 G5 已决生效** · metis 第 1 轮 18 条已处置 · B1 形态经用户裁决改为 R1 · 待 builder P0）。
> 2026-12-26：新增 2 条待实施（`fabric-assembly-layer` · P1 · **ADR-101 Accepted** · `include/interconnect/fabric/` 装配层首批 MemMapped · metis 第 1 轮批量已处置 · 待 builder P0；`noc-routing-layer` · P1 · **ADR-102 Accepted** · `include/noc/` 多跳路由层 · metis 第 1 轮批量已处置 · 待 builder P0）。
> 2026-12-23：新增 1 条待实施（`ch-riscv-soc-product-shape-2026-12` · P1 · **ADR-099 Accepted** · 新 `include/ch-dev/**` 片上从端设备库 · metis 第 2 轮已处置 · 待 builder P0）；同日按 ADR-099 回写 `ch-riscv-mini-soc-2026-12` / `ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12`（D7 ⑱ AC 面 + P0-2 展开规格 + Amends ②-⑥ 责任指派）· metis 第 2 轮批量 4 份已处置。
> 2026-12-28：新增 2 条待实施（`adr-092-102-governance-alignment-2026-12` · P2 · ADR-092~102 治理对齐批（architect 已落笔并提交 34f223ad；oracle 第 6 轮 + critic 第 1 轮已闭合 · metis 第 1 轮 22 条已处置 · 待 builder P0）；`interconnect-address-map-sites-registration-2026-12` · P2 · 地址常量登记补账（R1-a + R2 两支同批 · G-8/G-10 前置已落 · metis 9 条 + oracle 第 1–2 轮已处置 · 待 builder P0））。

> 2026-12-29：新增 3 条待实施（`fabric-window-target-2026-12` · P1 · ADR-103 Accepted · `RoutedWindowDesc`/`kErr`/`N≠S`；`axilite-matrix-removal-2026-12` · P1 · ADR-094 §8 G6 Accepted · matrix 独立移除；`axilite-crossbar-fabric-migration-2026-12` · P1 · ADR-101 §7 Accepted · 片 2 crossbar 迁移 · 硬前置 = 第一份；metis 第 1 轮批量已处置 · 待 builder P0）。

## 已实施

| 提案 | 优先级 | 完成时间 | 状态 |
|---|---|---|---|
| [ch-verif-stream-family-2026-12](improvements/ch-verif-stream-family-2026-12.md) | P1 | 2026-12-31 | 已实施 |
| [ch-verif-dev-cache-scenarios-2026-12](improvements/ch-verif-dev-cache-scenarios-2026-12.md) | P1 | 2026-12-30 | 已实施 |
| [ch-dev-dma-2027-01](improvements/ch-dev-dma-2027-01.md) | P1 | 2027-01-02 | 已实施 |
| [ch-dev-peripherals-2027-01](improvements/ch-dev-peripherals-2027-01.md) | P1 | 2027-01-02 | 已实施 |
| [ch-verif-traffic-library-2026-12](improvements/ch-verif-traffic-library-2026-12.md) | P1 | 2026-12-30 | 已实施 |
| [axilite-crossbar-fabric-migration-2026-12](improvements/axilite-crossbar-fabric-migration-2026-12.md) | P1 | 2026-12-29 | 已实施 |
| [fabric-window-target-2026-12](improvements/fabric-window-target-2026-12.md) | P1 | 2026-12-29 | 已实施 |
| [interconnect-address-map-sites-registration-2026-12](improvements/interconnect-address-map-sites-registration-2026-12.md) | P2 | 2026-12-28 | 已实施 |
| [adr-092-102-governance-alignment-2026-12](improvements/adr-092-102-governance-alignment-2026-12.md) | P2 | 2026-12-28 | 已实施 |
| [noc-routing-layer](improvements/noc-routing-layer.md) | P1 | 2026-12-27 | 已实施 |
| [fabric-assembly-layer](improvements/fabric-assembly-layer.md) | P1 | 2026-12-26 | 已实施 |
| [axi4-legacy-retirement-2026-12](improvements/axi4-legacy-retirement-2026-12.md) | P1 | 2026-12-26 | 已实施 |
| [axi4-legacy-retirement-2026-12.md.research](improvements/axi4-legacy-retirement-2026-12.md.research.md) | P1 | 2026-12-26 | 已实施 |
| [stream-component-library-2026-12](improvements/stream-component-library-2026-12.md) | P1 | 2026-12-26 | 已实施 |
| [ch-riscv-mini-soc-2026-12](improvements/ch-riscv-mini-soc-2026-12.md) | P1 | 2026-12-24 | 已实施 |
| [ch-riscv-soc-product-shape-2026-12](improvements/ch-riscv-soc-product-shape-2026-12.md) | P1 | 2026-12-23 | 已实施 |
| [ch-cpu-test-gap-closure](improvements/ch-cpu-test-gap-closure.md) | P1 | 2026-12-23 | 已实施 |
| [ch-cache-test-gap-closure-2026-12](improvements/ch-cache-test-gap-closure-2026-12.md) | P1 | 2026-12-22 | 已实施 |
| [ch-cache-stream-native-2026-12](improvements/ch-cache-stream-native-2026-12.md) | P1 | 2026-12-22 | 已实施 |
| [ch-cpu-mem-bridge-2026-12](improvements/ch-cpu-mem-bridge-2026-12.md) | P1 | 2026-12-21 | 已实施 |
| [ch-cpu-stream-native-gap-closure-2026-12](improvements/ch-cpu-stream-native-gap-closure-2026-12.md) | P1 | 2026-12-21 | 已实施 |
| [ch-cpu-stream-native-2026-12](improvements/ch-cpu-stream-native-2026-12.md) | P1 | 2026-12-19 | 已实施 |
| [interconnect-real-protocol-adapters-and-examples](improvements/interconnect-real-protocol-adapters-and-examples.md) | P1 | 2026-12-18 | 已实施 |
| [generic-interconnect-architecture](improvements/generic-interconnect-architecture.md) | P1 | 2026-12-18 | 已实施 |
| [stream-interface-gap-remediation-2026-12](improvements/stream-interface-gap-remediation-2026-12.md) | P0 | 2026-12-18 | 已实施 |
| [stream-wrapper-incremental-hooks-2026-12](improvements/stream-wrapper-incremental-hooks-2026-12.md) | P2 | 2026-12-12 | 已实施 |
| [stream-soc-integration-gate-2026-12](improvements/stream-soc-integration-gate-2026-12.md) | P1 | 2026-12-15 | 已实施 |
| [stream-full-core-ip-form-2026-12](improvements/stream-full-core-ip-form-2026-12.md) | P1 | 2026-12-15 | 已实施 |
| [hier-delivery-evidence-2026-12](improvements/hier-delivery-evidence-2026-12.md) | P1 | 2026-12-14 | 已实施 |
| [stream-dma-boot-program-diff-2026-12](improvements/stream-dma-boot-program-diff-2026-12.md) | P2 | 2026-12-14 | 已实施 |
| [verilator-parity-all-tests](improvements/verilator-parity-all-tests.md) | P0 | 2026-12-13 | 已实施 |
| [uart-tx-fsm-live-logic-2026-10](improvements/uart-tx-fsm-live-logic-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [stream-width-adapters-crash-on-simulate-2026-11](improvements/stream-width-adapters-crash-on-simulate-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [stream-interface-hw-and-soc-2026-12](improvements/stream-interface-hw-and-soc-2026-12.md) | P1 | 2026-12-13 | 已实施 |
| [stream-forward-ready-closure-2026-10](improvements/stream-forward-ready-closure-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [stream-bus-composition-mapped-fixes-2026-12](improvements/stream-bus-composition-mapped-fixes-2026-12.md) | P1 | 2026-12-09 | 已实施 |
| [stream-bus-composition-compliance-2026-12](improvements/stream-bus-composition-compliance-2026-12.md) | P1 | 2026-12-09 | 已实施 |
| [stream-bus-composition-2026-12](improvements/stream-bus-composition-2026-12.md) | P2 | 2026-12-09 | 已实施 |
| [stream-builder-chain-silent-word-loss-2026-11](improvements/stream-builder-chain-silent-word-loss-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [stream-arbiter-rr-rotation-2026-10](improvements/stream-arbiter-rr-rotation-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [stream-arbiter-lock-selects-channel-zero-2026-11](improvements/stream-arbiter-lock-selects-channel-zero-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [stdlib-expected-missing-in-libcxx-2026-11](improvements/stdlib-expected-missing-in-libcxx-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [spi-fsm-fixture-live-logic-2026-10](improvements/spi-fsm-fixture-live-logic-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [soc-rtl-product-and-tb-2026-11](improvements/soc-rtl-product-and-tb-2026-11.md) | P1 | 2026-11-17 | 已实施 |
| [selector-round-robin-not-rotating-2026-11](improvements/selector-round-robin-not-rotating-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [rv32i-trap-csr-crossbackend-2026-11](improvements/rv32i-trap-csr-crossbackend-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-tcm-slave-cache-port-cleanup-2026-12](improvements/rv32i-tcm-slave-cache-port-cleanup-2026-12.md) | P1 | 2026-12-05 | 已实施 |
| [rv32i-store-byte-enable-2026-10](improvements/rv32i-store-byte-enable-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-soc-dual-parity-2026-10](improvements/rv32i-soc-dual-parity-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-pipeline-commit-path-2026-10](improvements/rv32i-pipeline-commit-path-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-obs-vector-axil-2026-11](improvements/rv32i-obs-vector-axil-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-load-byte-lane-2026-10](improvements/rv32i-load-byte-lane-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-jump-sra-2026-10](improvements/rv32i-jump-sra-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-isa-gap-closure-2026-11](improvements/rv32i-isa-gap-closure-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-i-l1-ready-semantics-correction-2026-11](improvements/rv32i-i-l1-ready-semantics-correction-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-hierarchical-example-2026-11](improvements/rv32i-hierarchical-example-2026-11.md) | P2 | 2026-11-15 | 已实施 |
| [rv32i-full-l2-dram-2026-12](improvements/rv32i-full-l2-dram-2026-12.md) | P1 | 2026-12-07 | 已实施 |
| [rv32i-full-interconnect-parity-2026-12](improvements/rv32i-full-interconnect-parity-2026-12.md) | P1 | 2026-12-06 | 已实施 |
| [rv32i-full-fetch-bus-2026-11](improvements/rv32i-full-fetch-bus-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-forwarding-decision-2026-10](improvements/rv32i-forwarding-decision-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-fetch-skid-buffer-2026-10](improvements/rv32i-fetch-skid-buffer-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-dual-backend-obs-vector-guard-2026-11](improvements/rv32i-dual-backend-obs-vector-guard-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rv32i-canonical-convergence-2026-10](improvements/rv32i-canonical-convergence-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [rv32i-branch-type-constants-contradict-impl-2026-11](improvements/rv32i-branch-type-constants-contradict-impl-2026-11.md) | P3 | 2026-12-13 | 已实施 |
| [rv32i-b-type-immediate-bit11-misplaced-2026-11](improvements/rv32i-b-type-immediate-bit11-misplaced-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rtl-verification-single-source-2026-11](improvements/rtl-verification-single-source-2026-11.md) | P1 | 2026-11-19 | 已实施 |
| [rtl-productization-surface-2026-11](improvements/rtl-productization-surface-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [rtl-emit-product-tooling-2026-11](improvements/rtl-emit-product-tooling-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [roadmap-fragments-consistency-guard-2026-10](improvements/roadmap-fragments-consistency-guard-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [riscv-mini-test-triage-2026-10](improvements/riscv-mini-test-triage-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [riscv-mini-cache-wrapper-live-logic-2026-10](improvements/riscv-mini-cache-wrapper-live-logic-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [public-api-remove-visibility-2026-11](improvements/public-api-remove-visibility-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [port-naming-ratchet-2026-11](improvements/port-naming-ratchet-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [port-naming-contract-guard-2026-11](improvements/port-naming-contract-guard-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [port-name-literal-parity-2026-11](improvements/port-name-literal-parity-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [perf-baseline-refresh-2026-10](improvements/perf-baseline-refresh-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [p8-hierarchical-equivalence-public-helper-2026-11](improvements/p8-hierarchical-equivalence-public-helper-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [p6-hierarchy-friendliness-diagnosis-2026-11](improvements/p6-hierarchy-friendliness-diagnosis-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [node-name-prefix-consistency-2026-11](improvements/node-name-prefix-consistency-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [multi-if-acceptance-surface-2026-10](improvements/multi-if-acceptance-surface-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [memory-timing-contract-2026-11](improvements/memory-timing-contract-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [mem-port-arg-cross-layer-2026-11](improvements/mem-port-arg-cross-layer-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [interpreter-eq-wide-operand-miscompare-2026-11](improvements/interpreter-eq-wide-operand-miscompare-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [input-port-required-registry-2026-10](improvements/input-port-required-registry-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [input-port-driving-guard-2026-10](improvements/input-port-driving-guard-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [input-port-driving-event-diff-check-2026-10](improvements/input-port-driving-event-diff-check-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [input-port-assignment-antipattern-fix-2026-10](improvements/input-port-assignment-antipattern-fix-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [id-stage-header-not-self-contained-2026-11](improvements/id-stage-header-not-self-contained-2026-11.md) | P3 | 2026-12-13 | 已实施 |
| [hierarchical-port-landing-matrix-2026-11](improvements/hierarchical-port-landing-matrix-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [hierarchical-parent-side-landing-implementation](improvements/hierarchical-parent-side-landing-implementation.md) | P1 | 2026-12-13 | 已实施 |
| [hierarchical-corpus-regression-2026-11](improvements/hierarchical-corpus-regression-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [hier-struct-port-member-direction-2026-12](improvements/hier-struct-port-member-direction-2026-12.md) | P1 | 2026-12-13 | 已实施 |
| [guard-ci-red-debt-2026-12](improvements/guard-ci-red-debt-2026-12.md) | P0 | 2026-12-13 | 已实施 |
| [get-lnode-entry-set-2026-10](improvements/get-lnode-entry-set-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [framework-undriven-field-diagnostic-2026-10](improvements/framework-undriven-field-diagnostic-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [firmware-load-chain-2026-11](improvements/firmware-load-chain-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [examples-rtl-sim-coverage-2026-11](improvements/examples-rtl-sim-coverage-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [dual-backend-rv32i-integration-2026-10](improvements/dual-backend-rv32i-integration-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [dual-backend-full-coverage-inventory-2026-10](improvements/dual-backend-full-coverage-inventory-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [dual-backend-criterion-revision-2026-10](improvements/dual-backend-criterion-revision-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [cross-dut-bit-select-out-of-range-2026-11](improvements/cross-dut-bit-select-out-of-range-2026-11.md) | P2 | 2026-12-13 | 已实施 |
| [clint-mtime-autoincrement-2026-10](improvements/clint-mtime-autoincrement-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [chlib-stream-ready-ownership-2026-10](improvements/chlib-stream-ready-ownership-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [chlib-naming-honesty-audit-2026-11](improvements/chlib-naming-honesty-audit-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [chlib-guard-contribution-priority-2026-10](improvements/chlib-guard-contribution-priority-2026-10.md) | P0 | 2026-12-13 | 已实施 |
| [chlib-fsm-semantics-2026-10](improvements/chlib-fsm-semantics-2026-10.md) | P2 | 2026-12-13 | 已实施 |
| [chlib-fsm-action-semantics-2026-10](improvements/chlib-fsm-action-semantics-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [chlib-dtor-noexcept-composability-2026-11](improvements/chlib-dtor-noexcept-composability-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [chlib-conditional-semantics-2026-10](improvements/chlib-conditional-semantics-2026-10.md) | P1 | 2026-12-13 | 已实施 |
| [cache-stub-physical-removal.research](improvements/cache-stub-physical-removal.research.md) | P0 | 2026-12-13 | 已实施 |
| [cache-stub-physical-removal](improvements/cache-stub-physical-removal.md) | P0 | 2026-12-13 | 已实施 |
| [cache-complete-rewrite-session-handoff](improvements/cache-complete-rewrite-session-handoff.md) | P1 | 2026-12-13 | 已实施 |
| [cache-complete-doa-note](improvements/cache-complete-doa-note.md) | P1 | 2026-12-13 | 已实施 |
| [axi-interconnect-window-overlap-guard-2026-11](improvements/axi-interconnect-window-overlap-guard-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [axi-address-map-single-truth-closure-2026-11](improvements/axi-address-map-single-truth-closure-2026-11.md) | P1 | 2026-12-13 | 已实施 |
| [axi-tcm-slave-b-response-hold-2026-11](improvements/axi-tcm-slave-b-response-hold-2026-11.md) | P0 | 2026-12-01 | 已实施（验收 **PASS** · AC1–AC11 · 轮次 1/3 · 归档 `2026-12-01-axi-tcm-slave-b-response-hold-2026-11`）|
| [openspec-purpose-placeholders-2026-11](improvements/openspec-purpose-placeholders-2026-11.md) | P2 | 2026-11-19 | 已实施 |
| [arch-residual-registry-2026-11](improvements/arch-residual-registry-2026-11.md) | P2 | 2026-11-08 | 已实施 |

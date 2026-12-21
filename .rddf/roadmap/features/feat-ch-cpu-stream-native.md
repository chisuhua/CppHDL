---
id: feat-ch-cpu-stream-native
kind: feature
status: completed
phase_refs: [phase-6]
主题: stream-native RV32I 微架构（ADR-096/ADR-097）
---

## 概述

stream-native RV32I 微架构产品线（ADR-096 / ADR-097）：`include/ch-cpu/**` = 独立第二条
RV32I 微架构权威（与旧 `include/cpu/**` 并行、零 `include/cpu` 依赖、全链路 `ch_stream`）。
ADR-097 起分层为 `core/`（ISA 无关通用微架构模板）与 `riscv/`（RV32I 适配器 + 兼容门面）；
旧 `include/ch-cpu/*.h` 根头保留为转发/兼容层。

已归档交付：
- `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/` —— 首期 stream-native 微架构 +
  `examples/ch-riscv-mini` + 两条护栏（ADR-096 V1–V8；验收报告 `.rddf/reviews/ch-cpu-stream-native-2026-12-verify.md`）
- `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/` —— `core/` + `riscv/`
  分层重构（ADR-097 V1–V6；验收报告 `.rddf/reviews/ch-cpu-isa-independent-core-2026-12-verify.md`）
- `openspec/changes/archive/2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/` —— 首期未闭合项收口
  （early-DW 暂存槽 / 孤儿 DW、`len!=0`·`last!=1` 闭集拒收、半笔写复位与 tag 回绕上界用例、
  `valid` 不组合依赖 `ready` 的机判、R7 共享 RAM 单拍 R 仲裁；验收报告
  `.rddf/reviews/ch-cpu-stream-native-gap-closure-2026-12-verify.md`）

残余（未立项，归后续批次）：ADR-096 D5 L5 —— 单后端（interpreter）判据；双后端 parity /
Verilator lint 覆盖待 `third_party/verilator` 子模块构建就绪后补齐。

## 跨阶段拆分

### phase-6
- 首期 stream-native RV32I 微架构 + `examples/ch-riscv-mini` + 护栏（已归档）
- ISA 无关 `core/` + RV32I `riscv/` 适配器分层（已归档）
- 首期未闭合项收口：early-DW 暂存槽 / 孤儿 DW、`len!=0`·`last!=1` 闭集拒收、半笔写复位与 tag 回绕上界用例、
  `valid` 不组合依赖 `ready` 的 IR/静态判据、R7 共享 RAM 单拍 R 仲裁（已归档）

## 验收标准
- [x] ADR-096 首期交付（`ch-cpu-stream-native-2026-12` 已归档）：微架构 / 示例 / 护栏 / 登记
- [x] ADR-097 分层重构（`ch-cpu-isa-independent-core-2026-12` 已归档）：`core/` + `riscv/` + 兼容面
- [x] 首期未闭合项收口（`ch-cpu-stream-native-gap-closure-2026-12` 已归档）：见对应 improvement 的 Acceptance

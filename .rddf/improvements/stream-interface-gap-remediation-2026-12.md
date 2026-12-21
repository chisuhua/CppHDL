---
name: stream-interface-gap-remediation-2026-12
priority: P0
source: >-
  ADR-091（Accepted · 2026-12-16）《stream 接口组件库补全：对标 SpinalHDL Stream
  的缺口清单与实施边界》—— D2 唯一缺口清单与 V1–V12 验收判据
phase: phase-6
category: chlib
type: feature
状态: "已完成"
created_at: 2026-12-16
evidence: test:tests/chlib/test_stream_gap.cpp
---

# Improvement: chlib stream 接口组件库补全（ADR-091 全量落地）

- **关联 ADR**：`docs/adr/ADR-091-stream-interface-gap-remediation.md`（Accepted）
- **关联 change**：`openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-2026-12/`
  + Purpose 载体 `openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-purpose-2026-12/`
- **Status**: 已完成（2026-12-16 · V1–V12 / A1–A12 全部落地并归档）

## Why

`chlib` 的 `ch_stream<T>` 对照 SpinalHDL Stream 存在能力缺口（任意深度 FIFO + flush、
Bundle payload、仲裁策略 × 锁、异步 fork、safe-select 路由、事务展长/计数、width adapter
order/padding、N 路异型 join），且既有实现存在缺陷边缘（round_robin stall 振荡、join
ready 未门控、s2m_pipe 无 skid、DEPTH 2 次幂约束/`DEPTH=1` 容量 2、width adapter 非整数倍
静默截断与 8 位移位溢出）。ADR-091 已裁定唯一范围内清单与验收判据。

## What Changes

- V1 `isFree()` / `queue<DEPTH>()`；V2 任意深度 FIFO + flush；V3 Bundle payload 封闭清单；
  V4 参数化仲裁单引擎（策略 × 锁 + lower_first/sequential_order + round_robin stall 订正）；
  V5 异步 fork 方程；V6 safe-select Mux/Demux；V7 TransactionExtender/Counter；
  V8 width adapter order/padding；V9 join 门控订正 + join_combine；V10 s2m skid；
  V11 文档/登记/护栏/spec delta/Purpose 载体/锚点；V12 边界与共享回归。

## Acceptance

- [x] A1–A12 == ADR-091 V1–V12（逐条见归档 change `proposal.md` Acceptance Criteria）：
  判据 = `tests/chlib/test_stream_gap.cpp`（32 TEST_CASE / 553 assertions；2026-12-17 补测
  DEPTH=6 / 嵌套 Bundle / async fork reset / wide→narrow 大位宽 / 3 路 join_combine /
  extender 背靠背连续事务 / counter done+trigger 同拍）·
  `tests/test_stream_gap_dual.cpp`（6 pairs / 12 TEST_CASE / 348 assertions）·
  width adapter padding=false 编译拒收负例 ×2 + `sequential_order × no_lock` 非法矩阵
  编译拒收负例 ×1 · 既有 `test_stream*` 迁移后全绿 · 护栏自测 + 共享回归面。

## Capabilities

- `chlib-stream-semantics`（MODIFIED ×2 + ADDED flush Requirement）
- `chlib-stream-ready-ownership`（MODIFIED ×1 · fork 异步 Scenario）
- `chlib-stream-arbitration`（ADDED 参数化引擎/策略矩阵 Requirement）
- 两处 Purpose 由 skip_specs 载体归档后手工同步。

## Impact

`include/chlib/{stream.h,fifo.h,stream_pipeline.h,stream_width_adapter.h,stream_arbiter.h,stream_transaction.h}`、
`include/bundle/stream_bundle*.h`、`include/chlib.h`、护栏 `scripts/lib/stream_ready_ownership.py`、
`docs/usage_guide/06-spinalhdl-comparison.md`、`.rddf/checks/chlib-naming-honesty-registry.md`、
测试与锚点。`stream-bus` 产品线与 `include/axi4/stream_interconnect*` 零改动。

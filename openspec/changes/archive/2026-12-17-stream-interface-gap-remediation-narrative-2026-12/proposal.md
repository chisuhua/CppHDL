# stream-interface-gap-remediation-narrative-2026-12

> **配套 change**：`stream-interface-gap-remediation-2026-12`（ADR-091 实现）
> **决策依据**：ADR-091 D3.4（仲裁单引擎）· D3.6（异步 fork dated 订正 ADR-057 D2）

## Why

两份主 spec 的**历史状态叙述**（非 Requirement / Scenario）仍保留 ADR-091 实施前的
旧表述，容易被误读为现行契约：

- `openspec/specs/chlib-stream-arbitration/spec.md` 的 2026-11-01 历史状态段末句
  「本 capability 的仲裁器清单收敛为 **3 个**」——ADR-091 D3.4 后现行公开仲裁器为
  `stream_arbiter_engine` 单引擎 + `lower_first` / `sequential_order`（旧三仲裁器薄封装）。
- `openspec/specs/chlib-stream-ready-ownership/spec.md` 的 2026-11-01 进度段仍写
  `fork ... synchronous=false 建图期响亮拒绝`——ADR-091 D3.6 已改为真异步语义。

## What Changes

- 归档**之后**手工在两处历史状态叙述追加 dated 更新说明（指向 ADR-091 对应决策与现行
  Requirement/Scenario）。
- **不改**任何 `## Purpose` / `## Requirements` / Scenario 编号 / 公开 API / 行为；
  因 openspec delta 无法携带叙事段，本 change 为 `skip_specs: true` 载体且无 `specs/` 目录。

## 目标 / 非目标

- 目标：消除主 spec 历史叙述与现行契约的表面矛盾（加 dated 澄清，保留历史原文）。
- 非目标：不改 Requirements / Scenario；不改实现 / 测试 / 公开 API。

## 验证

- [x] 归档后 `chlib-stream-arbitration/spec.md` 的「清单收敛为 3 个」段落后含
  `2026-12-16 dated 更新（ADR-091 D3.4）` 说明并指向 `## Purpose` / 参数化引擎 Requirement。
- [x] 归档后 `chlib-stream-ready-ownership/spec.md` 的 fork 进度段后含
  `2026-12-16 dated 更新（ADR-091 D3.6）` 说明并指向现行 fork Scenario。
- [x] 本 change 无 `specs/` 目录且 `.openspec.yaml` 含 `skip_specs: true`；
  `bash scripts/verify_openspec_purpose.sh` 与 `bash scripts/verify_docs_links.sh` 绿。

## 执行顺序

1. 归档本 change（`skip_specs`，不做 spec 合并）；
2. 手工追加两处 dated 更新说明（仅叙述段）。

## 用户可见变更

- 无（仅同步主 spec 的历史状态叙述，不改公开 API / 行为 / Requirements）

# stream-interface-gap-remediation-purpose-2026-12

> **配套 change**：`stream-interface-gap-remediation-2026-12`（承载 MODIFIED/ADDED spec delta）
> **决策依据**：ADR-091 D3.9（`chlib-stream-semantics` / `chlib-stream-arbitration` 的
> `## Purpose` 在新增能力后失真 ⇒ 走 skip_specs 载体 / 人工同步通道）

## Why

openspec 的 change delta 不包含 `## Purpose`（归档不会合并）⇒ 改不了已存在 capability 的
Purpose ⇒ 只能归档后手工写入。承载 Requirements delta 的 change 必须正常合并 spec（不能带
`skip_specs`）⇒ 两个通道互斥 ⇒ MUST 拆成两个 change。本 change = 无 `specs/` 目录 +
`skip_specs: true` 的 Purpose 专用载体。

需订正的 Purpose 文本：

- `openspec/specs/chlib-stream-semantics/spec.md` `## Purpose` 仍写「模板深度 MUST 为
  2 的幂」⇒ 已由 ADR-091 D3.2 取代为「任意 `DEPTH >= 1`（`DEPTH=1` 容量=1）」+ flush。
- `openspec/specs/chlib-stream-arbitration/spec.md` `## Purpose` 仍写「仲裁器清单收敛为
  **3 个**」⇒ 已由 ADR-091 D3.4 扩为单参数化引擎（`higher_first` / `lower_first` /
  `round_robin` / `sequential_order` × 锁）+ 旧三仲裁器薄封装。

## What Changes

- 归档**之后**手工改写上述两处 `## Purpose`（仅 Purpose 文本，不动 `## Requirements`）。
- 不在本 change 内改任何 `## Requirements`（属配套 change）。
- 无 `specs/` 目录、`skip_specs: true`。

## 目标 / 非目标

- 目标：两 capability 的 Purpose 与 ADR-091 实施后的当前能力面一致。
- 非目标：不改 Requirements；不引入代码。

## 用户可见变更

- 无（本载体只同步两份 capability spec 的 `## Purpose` 文本，不改变公开 API / 行为）

## 验证

- [ ] 归档后 `openspec/specs/chlib-stream-semantics/spec.md` `## Purpose` 含「任意 `DEPTH >= 1`」
  且不再声称「模板深度 MUST 为 2 的幂」。
- [ ] 归档后 `openspec/specs/chlib-stream-arbitration/spec.md` `## Purpose` 明确参数化引擎
  与策略 × 锁矩阵（不再写「收敛为 3 个」）。
- [ ] 本 change 无 `specs/` 目录且 `.openspec.yaml` 含 `skip_specs: true`。

## 执行顺序

1. 先归档 `stream-interface-gap-remediation-2026-12`（MODIFIED/ADDED 合并进主 spec）；
2. 再归档本 change（skip_specs）；
3. 归档后手工更新两处 Purpose（`verify_openspec_purpose.sh` + `verify_openspec_delta.sh` 绿灯）。

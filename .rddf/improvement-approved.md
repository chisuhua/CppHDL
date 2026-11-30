# 已批准提案（Plan 阶段输入）

> **本文件** = `.rddf/improvements/` 下**已批准**improvement 的索引 ⇒ ⇒ ⇒
> 批准后可直接进入实施（openspec change → builder）。
> 生命周期：提案池 `.rddf/improvement-suggestions.md` → **审查批准** → 本文件 → 实施 → 归档。
> ⚠️ **本文件托管在 `.rddf/`** ⇒ ⇒ 表内链接按**相对本文件**解析（`improvements/<name>.md`）。

## 已批准提案

| 提案 | 优先级 | 批准时间 | 批准者 |
|---|---|---|---|
| [axi-address-map-single-truth-closure-2026-11](improvements/axi-address-map-single-truth-closure-2026-11.md) | P1 | 2026-11-29 | 用户（口令：把建议 2/3 各立一条 improvement）· 架构依据 = **ADR-083 Accepted** · metis 第 1 轮已闭 · ⚠️ **硬前置两条**：① ADR-081 的 L1–L7 收口 + 实现落地 ② 本 improvement 的 **L1–L7**（全在 ADR-083 侧）已由 architect 收口 |
| [axi-interconnect-window-overlap-guard-2026-11](improvements/axi-interconnect-window-overlap-guard-2026-11.md) | P1 | 2026-11-29 | 用户（口令：把建议 1 落成 change → 切 architect 出 ADR → 切 planner 立项）· 架构依据 = **ADR-081 Accepted rev.4** · metis 第 1 轮已闭 · ⚠️ 开工前须先收口 improvement §「待落地项」L1–L7（design/tasks/ADR §7 侧） |
| [axi-tcm-slave-b-response-hold-2026-11](improvements/axi-tcm-slave-b-response-hold-2026-11.md) | P0 | 2026-11-30 | 用户（口令：批准 C-B1′，然后 builder 建 change 并实施 1 批）· 架构依据 = **ADR-084 D3**（Accepted）· metis 第 1 轮已闭（14 条 finding 全处置）· ⚠️ 禁止项 6 条见 improvement 的 What Changes |

> ℹ️ **当前为空**（2026-11-27 销账）：本仓曾有 2 条已批准提案，**均已实施并归档**
> ⇒ ⇒ 已迁入下方「## 已实施」段 ⇒ ⇒ 消除 `rddf dashboard` 的 divergence warning
> （「approved 计数在撒谎」—— doctor 评其为 CRITICAL 级）。

## 已实施

| 提案 | 优先级 | 完成时间 | 状态 |
|---|---|---|---|
| [openspec-purpose-placeholders-2026-11](improvements/openspec-purpose-placeholders-2026-11.md) | P2 | 2026-11-19 | 已实施 |
| [arch-residual-registry-2026-11](improvements/arch-residual-registry-2026-11.md) | P2 | 2026-11-08 | 已实施 |

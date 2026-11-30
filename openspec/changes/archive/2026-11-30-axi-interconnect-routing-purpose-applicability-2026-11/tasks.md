# tasks · axi-interconnect-routing-purpose-applicability-2026-11

> **载体型 change**（`skip_specs: true`）⇒ **零 Requirement 改动** ⇒ 任务只有「补一行 + 校验 + 归档」。

- [x] T1 主 spec `openspec/specs/axi-interconnect-routing/spec.md` 的 `## Purpose`「适用对象」
      追加 `AxiLiteCrossbar` 一行（与 `include/axi4/AGENTS.md` 的措辞一致）
- [x] T2 校验：`openspec validate --specs` exit 0（requirement 数 = 16 不变）·
      `openspec list --specs` 中该 capability = 16 条 ·
      `scripts/verify_openspec_purpose.sh` exit 0 ·
      `scripts/verify_openspec_delta.sh` 全绿
- [x] T3 归档本载体 change（`skip_specs: true` ⇒ 归档零 spec 合并）
- [x] T4 关闭 follow-up 登记：`.rddf/checks/openspec-spec-debt.tsv` 的 `obs O8` 改 `status=closed`
      （`trigger` / `owner` 保留 ⇒ 留痕）

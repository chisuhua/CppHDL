# tasks · openspec-spec-debt-cleanup-2026-12

- [x] T1 写 7 个 capability 的 delta（MODIFIED / REMOVED / ADDED）
- [x] T2 `bash scripts/verify_openspec_delta.sh openspec-spec-debt-cleanup-2026-12` 全绿
- [x] T3 `openspec archive openspec-spec-debt-cleanup-2026-12 --yes` 合并主 spec
- [x] T4 `.rddf/checks/openspec-spec-debt.tsv` 18 行 `status=closed` 并更新 location 行号
- [x] T5 `openspec validate --specs` exit 0 · `bash scripts/verify_openspec_purpose.sh` 绿

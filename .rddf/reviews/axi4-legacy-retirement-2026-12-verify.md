# axi4-legacy-retirement-2026-12 — 验收报告（rdd-verifier）

- 判据来源：`openspec/changes/axi4-legacy-retirement-2026-12/proposal.md` §Acceptance（AC-1–AC-8）
- 实现分支 tip：`87c9cecc`（worktree `.rddf/wt/axi4-legacy-retirement-2026-12`）
- 已用轮次：1（首次验收即通过）
- 判决缓存：`.rddf/state/verifier/.ac-verdict-axi4-legacy-retirement-2026-12.json`（verification_state = passed · failed_acs = []）

## 逐条判定（AC-1–AC-8：全部 pass）

| AC | 判定 | 证据摘要 |
|---|---|---|
| AC-1 弃用登记 | pass | 已弃用章行数 8 / 4 符号命中 / 章标题等值 1 / 窗口+指引 4 / 禁粗体 0；`verify_public_api_visibility.sh` 无新增违规（`EXPECTED_REMOVAL_ROWS=37` 不变） |
| AC-2 前置 gate | pass | ADR-094 §7 G5 落盘（7 命中 · Status Accepted）+ 审稿记录 12 命中 |
| AC-3 byte_lane 中立化 | pass | `include/chlib/byte_lane_mask.h` 3 个 `inline`；旧/新符号路径编译探针均 exit 0；`git diff 5076d7f2 -- include/cpu` 0 文件；`verify_header_self_contained` / `verify_header_odr` 绿 |
| AC-4 零物理移动 | pass | `git diff 5076d7f2 -- include/axi4` 仅 `AGENTS.md` + `byte_lane.h`；类 4 另 3 头 0 文件 |
| AC-5 零 spec delta / 零测试变动 | pass | `openspec/specs` + `tests` + `tests/CMakeLists.txt` 均 0 文件 |
| AC-6 锚点零变动 + 护栏 | pass | 根 `AGENTS.md` / `verify_axi_window_overlap_guard.sh` 0 文件；6 条护栏 exit 0；2 条基线红同 main |
| AC-7 回归面零影响 | pass | 全量重建 886/886；`ctest -LE perf` 385/385；samples 44 PASS；48 个 tracked example PASS；`examples` 0 文件 |
| AC-8 归档连带 + 资产矩阵 | pass | proposal 含 `touched-components` 空标记（:159）+ `## 用户可见变更`（:199，非空）；research.md 符号 2 / 头名 5；`CHANGELOG ## 2026-12-25` |

## 失败项与基线红（非本 change 引入，同 main 复现）

- `perf_regression`：verilator/jit 微基准 1.3x–3.4x（环境漂移，同既有 verifier 报告定性）。
- `verify_public_api_visibility.sh` R1 / `verify_chlib_naming_honesty.sh` R3：既有归档 change（`2026-12-24-ch-riscv-mini-soc-2026-12` / `2026-12-24-ch-riscv-soc-product-shape-2026-12`）缺段或缺标记（同 main 红）。
- `run_all_ported_tests.sh`：`.rddf/checks/runtime-budget-registry.tsv` 17 行 `review_by=2026-12-24 < today` 导致预检退出 1（同 main）。
- `tb_ch_riscv_mini_soc`：登记表预算 4800s，未在本轮跑完；examples 无改动。

## 遗留清扫

- TODO/FIXME/临时日志/被 skip 测试：diff 扫描 0 命中；无探针残留。
- 处置记录：AC-1 的 awk 期望值在 proposal/plan 里原写 `== 6`（实际 4 基线行 + 4 新行 = 8）⇒ 已在 proposal 与 plan 更正为 8（`表头 + 分隔 + 既有 2 + 新增 4`）。

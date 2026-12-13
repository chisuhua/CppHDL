# 验收报告 —— hier-delivery-evidence-2026-12

- **判据来源**：`openspec/changes/hier-delivery-evidence-2026-12/proposal.md` 的 `## Acceptance`（8 条 V1–V8）
- **实现锚点**：分支 tip `ff25e25e2e9b735bc3941cb25b057077b5ac019a`（`openspec/hier-delivery-evidence-2026-12`）
- **verdict cache**：`.rddf/state/verifier/.ac-verdict-hier-delivery-evidence-2026-12.json`（state=passed · failed_acs=[]）
- **已用轮次**：1 / 3

## 逐条判定

| AC | 判定 | 证据（命令 + 输出摘要） |
|---|---|---|
| V1 | **pass** | `verify_openspec_delta.sh` ⇒ 4 条全绿；delta vs tsv 集合比对 ⇒ `equal=True`，含 `2026-12-13` 与「独立采集调用」句 |
| V2 | **pass** | `verify_hierarchical_rtl.sh` ⇒ `R8′ 覆盖守恒（4 · 双向相等 · 锚点=4）` + `路由自证（4/4）`；未知 target 在 `hier_r8p_compare.py` 返回 2 |
| V3 | **pass** | `--self-test` ⇒ `16/16`；新增 12（tsv 删行）/13（发射器缺失点名）/14（单单元宽度路由） |
| V4 | **pass（有边界）** | `hier_r8p_expectations.py` 4 条 tuple 各带推导指针；投毒 14 证明比对生效。⚠️ 手推性未逐行重推 53 项（审计属性，靠指针 + expectations 一致） |
| V5 | **pass** | `examples-rtl-expectations.md:1824` 权威列改手推 + tuple（明示 manifest 同源）；`:2044` 组视图 + tuple 为权威 |
| V6 | **pass** | `evidence.md` 7 项齐备（HEAD / porcelain 空 / 两 rc / 两形态 RESULT / R8′ / ⑧′ / ⑩ / 自检 / 成本） |
| V7 | **pass** | gates 文件 `:17 GATE G3c` · `:18 EVIDENCE`；`select_integration_gates --self-test` ⇒ 7/7（⑦ = 发射层 ⇒ G3b+G3c） |
| V8 | **pass** | 上游提案 `:16` 「P2 已收口 … 落地 change = hier-delivery-evidence-2026-12」 |

## 额外回归

| 命令 | 结果 |
|---|---|
| `ctest -R 'test_hierarchy_(verilog/equivalence)'` | **2/2 passed**（rc=0，22s） |
| `verify_examples_rtl_sim.sh`（实现期实测） | PASS 24 项（450s） |
| `verify_hierarchical_rtl.sh --self-test` | PASS 16/16 |

## 失败项与路由

无（0 fail）。`implementation_gap` / `proposal_drift` 均不适用。

## 遗留清扫复核

| 项 | 结果 |
|---|---|
| TODO / 半截实现 | 无（`build` 符号链接为本地只读便利，已进 `.git/info/exclude`，不入库） |
| 临时日志 | 全在 `/tmp/opencode/**`，未入库 |
| 被 skip 的测试 | 无（自检 16 条全跑） |
| 临时 fallback | 无 |
| 已知偏差 | Task 7 改「一次性机判 + 复算命令」（delta 是 change-local），已在 `evidence.md` 登记；其永久化（对主 spec 的常驻判据）留给归档后另行登记 |
| 上游回填 | 已做（V8） |

## 结论

**8/8 pass ⇒ archive-ready**（`route="archive-ready"`）。可进 P3 归档。

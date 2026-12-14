# 已知 doctor WARNING 登记表（snapshot 2026-12-14）

> 目的：记录**本轮不修**的 doctor 发现及其理由，避免每次复核重新论证（上游交接的 T5「只登记不修」）。
> 本表是**处置登记**，不是判据 —— 计数随代码演进变化，以 `rddf doctor` 实时输出为准；
> 复核命令：`rddf doctor`（分类型：`rddf doctor --category <cat>`）。

## 当前快照

- **0 CRITICAL · 83 WARNING · 5 INFO**（2026-12-14）。
- 本轮已清的项见 §本轮已清；残留 WARNING 见 §残留。

## 残留 WARNING（只登记不修）

| 类别 | 条数 | 处置 | 理由 | 复评条件 |
|------|-----:|------|------|----------|
| `deferral-registration` | 57 | 接受 | 历史 improvement 里「另立」无目标；一次性补全易造假，且多为已关闭提案 | 触碰某提案时顺手补目标 |
| `review-debt.unticketed-marker` | 20 | 接受 | 全在 `third_party/verilator/test_regress/**`（vendor 子模块）；doctor 的 `_SKIP_TOP_DIRS` 不含 `third_party` ⇒ 属产品侧扫描口径缺口，改 vendor 不妥 | 产品侧把 `third_party/` 纳入 skip |
| `roadmap-feature.iteration-drift` | 2 | 接受（用户裁决） | `feat-hdl-logical-deprecation` / `feat-hierarchical-rtl-output` 为 active，但其**已登记** change 全 archived ⇒ 派生 `done`；剩余工作（hier P7 / deprecation 2027 日历锁移除）**尚未立项** | 剩余工作立项后自然收敛 |
| `state` | 2 | 接受 | doctor 报 `sessions_schema.json` / `iteration_schema.json`「not found」，但二者实存于产品包 `_lib/schemas/`；`state_schema_check` 按 **project_root** 解析 schema ⇒ 属产品侧路径解析缺陷 | 产品侧修复（改按包根解析） |
| `baseline-freshness.missing-file` | 1 | 接受（用户裁决） | 本仓不维护 `tests/KNOWN_FAILURES.txt`；doctor 的 fix_hint 指向 `tests/scripts/refresh_known_failures.sh`，该脚本**只存在于产品仓**、本仓无；仓内**零消费者** ⇒ 不启用该基线；且不手写 refresh summary（避免伪造刷新记录） | 本仓引入真正的基线刷新机制时 |
| `ai-context-bootstrap` | 1 | 接受（用户裁决） | 需向手维护的 `AGENTS.md` 追加 rdd-workflow Layer 0 块（`rddf setup ai-context`）；用户选择不动 `AGENTS.md` | 用户决定部署 Layer 0 时 |

## INFO（advisory，不修）

| 类别 | 条数 | 说明 |
|------|-----:|------|
| `layout.unregistered` | 2 | `.rddf/checks` / `.rddf/handoffs` 不在产品 `RDFF_LAYOUT`（用户自有目录，advisory） |
| `arch-audit` | 3 | 架构产物计数摘要（theme docs / ADR / arch-handoff），informational |

## 本轮已清（对照本轮早先快照）

- `layout.missing-required`（1）：补 `.rddf/project.yaml`（`git.openspec_tracked: true`，与本仓 `openspec/` 整树入库一致）。
- `layout.class-mismatch`（3）：`.gitignore` 补 `.rddf/detectors/` · `.rddf/actions/` · `.rddf/issues/`（ADR-0026 runtime-only）。
- `objective-structure`（15 CRITICAL → 0）：台账 kind 收敛到合法 5 值枚举（commit `0fc4ce48`）。
- `roadmap-feature.iteration-drift`（2 CRITICAL → 0）：`iteration.json` 的 feature_view 补 `parent_feature` 登记（本地 state，gitignored）。

## 范围外遗留：额外 U+FFFD 乱码（未修，登记）

> T6 只修了 `tests/test_hierarchy_verilog.cpp` 的 1 处（`①` 之后一段 U+26AD + U+FFFD 的损坏序列，已还原为 `⚠️`）。以下为**其余**历史损坏，
> 均落在注释 / 字符串（非本轮 scope）；**不猜修**（原字符不可完全确定，臆断有改错语义风险）。
> 定位：`grep -n $'\ufffd' <file>`。
- `.rddf/plans/2026-10-26-phase5-followup-execution-plan.md`
- `.rddf/plans/arch-residual-registry-2026-11.md`
- `examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp`
- `openspec/changes/archive/2026-10-28-perf-baseline-refresh-2026-10/design.md`
- `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md`
- `scripts/verify_flat_rtl_emit.sh`
- `scripts/verify_input_port_additions.sh`
- `tests/chlib/test_if_stmt_dual.cpp`

（`.rddf/handoffs/next-session-2026-12-14-stream-soc-gates.md` 里的 `①` 后的损坏序列（U+26AD + U+FFFD） 是**引用示例**，故意保留。）

# 验收报告：`guard-ci-red-debt-2026-12`（C-D2）

> **角色**：verifier（builder **不得**自签本报告）
> **报告落点**：`.rddf/reviews/guard-ci-red-debt-2026-12-verify.md`
> **被验对象**：change `openspec/changes/guard-ci-red-debt-2026-12/`（批次 g1–g5）
> **验收日期**：2026-12-03 · **已用轮次 1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 0. 判据来源（按优先级）

| 优先级 | 来源 | 本次取用 |
|---|---|---|
| ① | 用户本次明确给出的验收条件 | 「确认 push 以跑一次 CI 验证 → 切 verifier 出 T5.5 验收报告 → 然后归档」⇒ ⇒ 流程约束（报告必须由 verifier 出；归档在验收后）；**不含** AC 级判据 |
| ② | `openspec/changes/guard-ci-red-debt-2026-12/proposal.md` 的 `## 验收标准` | **主判据 = AC1–AC7**（本报告 §2 逐条判定）|
| ③ | 本次变更自己声明的行为 | `tasks.md §4.1` / `§5.1` 的落地清单与自证 |
| ④ | `docs/adr/ADR-085-runtime-guard-budget-and-timeout-semantics.md` 的 Verification 章 | D1–D5 / V1–V12（AC4 的口径来源）|

**分流判定**：`openspec/changes/guard-ci-red-debt-2026-12/` 存在且 `proposal.md` 含 `## 验收标准` ✓；
但该 change **不在** `.rddf/state/iteration.json` ⇒ ⇒ **P3 archive gate 信号不成立**
⇒ ⇒ **不走 `rdd-verifier` skill**（其 canonical preconditions 不满足）⇒ ⇒ 走**本地验收 1–5 步**。

## 1. 结论摘要

| AC | 判据 | 判定 |
|---|---|---|
| AC1 | ④ 锚点护栏 fail-closed（分组形态真比较 + 投毒自证）| ✅ **PASS** |
| AC2 | ② 分析器稳健（计数 == 字面用例数 + raw string fixture）| ✅ **PASS** |
| AC3 | ① 命名债零残留（`verify_port_naming.sh` MUST 绿）| ✅ **PASS** |
| AC4 | ③ 运行时预算口径（= ADR-085 D1–D4）| ✅ **PASS** |
| AC5 | ⑤ CI 失败逐条结论（每条处置或登记）| ⚠️ **部分通过** —— 四条失败的**处置**全部完成且本地可验；**最终 CI run 的转绿确认待补**（run `47147195892` 运行中）⇒ ⇒ **归档前必须补齐** |
| AC6 | 零回归（每个被改护栏的 `--self-test` 绿）| ✅ **PASS** |
| AC7 | 登记面 / 锚点 / 期望源同批重算且全绿 + 遗留清扫 | ✅ **PASS** |

⇒ ⇒ **AC1–AC4 / AC6–AC7 全 PASS；AC5 待一条 CI run 的证据收口。**
⇒ ⇒ **不构成「失败」**（没有任何一条判据被证伪）⇒ ⇒ **不需回 builder 返工**；
⇒ ⇒ 但**归档的前置 = AC5 的 CI 证据**（见 §4）。

## 2. 逐条判定 + 工具证据

### AC1 —— ④ 锚点护栏 fail-closed ✅

| 判据 | 证据（命令 + 输出摘要）|
|---|---|
| MUST 在**分组形态**锚点下**实际比较**（MUST NOT 报「跳过」）| `bash scripts/update_test_count_anchors.sh --check` ⇒ **rc=0**；输出 `DUAL_BACKEND_PARITY_PAIRS: 339 ✓` · `EXAMPLES_TEST_SOURCES: 32 ✓` · `✅ 全部锚点与实际一致` ⇒ ⇒ **逐条实际比较**，无「跳过」字样 |
| 锚点与实际不一致时 MUST 判红 + MUST 有**投毒自证** | `bash scripts/update_test_count_anchors.sh --self-test` ⇒ **rc=0**；`投毒 2（锚点行缺失 ⇒ fail-closed）⇒ 必红 ✓` · `投毒 3（分组串非法 ⇒ fail-closed）⇒ 必红 ✓` · `✅ self-test: 分组锚点真比较 + 解析不到即 fail-closed（三份投毒全部转红 · 基线绿）` |
| CI 侧的锚点守门 | `bash scripts/verify_test_counts.sh` ⇒ **rc=0**（已在 CI 门内）|

### AC2 —— ② 分析器稳健 ✅

| 判据 | 证据 |
|---|---|
| `test_rv32i_soc_dual_parity` MUST 报「逐用例计数 == 分析器字面用例数」⇒ 零违规 | `bash scripts/verify_example_assertion_quality.sh` ⇒ **rc=0**；输出 `OK  examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp → 15 个字面用例，每个都 ≥ 1 条断言` ⇒ ⇒ **15 == 15**；`✅ verify_example_assertion_quality: PASS` |
| MUST 有 fixture 覆盖「文件含 raw string」形态 | `bash scripts/verify_assertion_quality_fixtures.sh` ⇒ **rc=0**；`✅ verify_assertion_quality_fixtures: PASS`（fixture 集 = 该护栏的 spec，与护栏**共用同一个分析器实现** ⇒ ⇒ 不会分叉）|

### AC3 —— ① 命名债零残留 ✅

| 判据 | 证据 |
|---|---|
| `verify_port_naming.sh` MUST 绿 | `bash scripts/verify_port_naming.sh` ⇒ **rc=0**；`R2 登记表条目数 = 1432（== EXPECTED_EXEMPT_PORTS）` · `✅ verify_port_naming: PASS (R0 fail-closed · R1 P1+棘轮双向 · R2 计数锚点)` |
| 债的根因 / 失效条件 / 退出条件 MUST 有载体 | `read .rddf/checks/port-naming-debt.md` ⇒ 存在（含判据 / 78 条的分布与根因 / 失效条件 / 退出条件与归属 / 复核命令）|
| 棘轮方向（MUST NOT 恒绿）| `--self-test` 的 M3（豁免文件新增未命名端口 ⇒ 正向红）+ M4（登记表少一行 ⇒ 反向红）在 78 行登记**之后**仍各自必红（见 `tasks.md §4.1` g3 记录）|

### AC4 —— ③ 运行时预算口径（= ADR-085 D1–D4）✅

| 判据 | 证据 |
|---|---|
| 运行时护栏 MUST 区分「失败」与「超时」 | `run_all_ported_tests.sh` 的 fixture（`sleep 5` + 预算 1 s）⇒ 报告行 `TIMEOUT (>1s, elapsed 1s)` + 汇总 `PASS: 0  FAIL: 0  TIMEOUT: 1` ⇒ ⇒ 超时**独立类目**（不进 FAIL）|
| 超时 MUST 报出**实测耗时** | 同上 ⇒ `elapsed 1s` 出现在报告行内 |
| 超时 MUST **仍使护栏整体判红**（退出码非零 = D1）| 同 fixture ⇒ **rc=1**（期望 1）|
| **反向判据（V2 的禁止形态必须被抓）** | 负向对照：把「`TIMEOUT`」从最终判红条件里去掉（`if [ ${#FAIL_NAMES[@]} -gt 0 ]; then`）的副本 ⇒ **rc=0** ⇒ ⇒ 真实现的**红色确实依赖 TIMEOUT** ⇒ ⇒ 「超时不计数 ⇒ exit 0」这个 D1 禁止形态**会被抓出** |
| MUST 有**书面口径**（处置顺序 = ADR-085 D2）| `read openspec/changes/guard-ci-red-debt-2026-12/tasks.md` §4.1「D2 的处置选择（必须留痕）」⇒ ⇒ 11 个条目走 **D2 第 2 步（登记抬预算 · 例外）**，并逐条给出**为何不走第 1 步**（9 条 ctest 压回需删 ISA 用例/换后端 ⇒ 触 D3；2 个 TB 减拍属产品行为变更 ⇒ Out of Scope）|
| **判据 MUST NOT 被放松**（D3 允许/禁止清单）| 同上 ⇒ 报告口径变化仅限「类目单列 + 实测耗时」；**门的通过性未变**（超时仍 exit 非零）⇒ ⇒ 无放宽 |
| 预算 MUST 按**构建配置**分别定值（D4）| `bash scripts/verify_runtime_budget_registry.sh --check --build-dir build` ⇒ **rc=0**；`--check --build-dir build-debug` ⇒ **rc=0** ⇒ ⇒ 登记表的 `ctest` 行 == 两套构建配置**实际**的 `ctest TIMEOUT`（交叉核对）|
| `tb_riscv_soc` / `tb_riscv_full_soc` 的 30 s 超时 MUST 有明确结论 | `read .rddf/checks/runtime-budget-registry.tsv` ⇒ 两条 `guard-example` 行：`tb_riscv_soc` 预算 300 s（basis=lower-bound · 实测下界 30 s）· `tb_riscv_full_soc` 预算 180 s（basis=measured · 18.3 s）⇒ ⇒ **有结论**（含处置与复核期）|
| **登记载体路径 MUST 在本 change 内点名**（V1）| `read openspec/changes/guard-ci-red-debt-2026-12/proposal.md` ⇒ AC4 段内点名 `.rddf/checks/runtime-budget-registry.tsv`（+ 人读说明 / 校验器 / CMake 消费者）⇒ ⇒ 否则不可勾选的前置已满足 |
| 抬预算只作**例外**（须理由 + 失效条件 + **复核期**）+ 到期 **fail-closed**（D4）| 登记表的 `review_by=2026-12-24`（全部例外行）⇒ ⇒ `bash scripts/verify_runtime_budget_registry.sh --self-test` ⇒ **rc=0**，含投毒 `stale-review-period`（复核期已过 ⇒ 必红）⇒ ⇒ 到期未复核 ⇒ 判红 ⇒ 例外不会静默变成常规路径 |
| 登记表 schema 与唯一性 | 同上 `--self-test`：1 基线 + 5 投毒（预算不大于实测 / 复核期已过 / action 非法 / 字段数错 / 重复键）+ 1 条 lookup 优先级 ⇒ 全 PASS |

### AC5 —— ⑤ CI 失败逐条结论 ⚠️（处置全部完成；最终 run 的转绿确认待补）

**定位**（run `46867171163`，`tasks.md §5` T5.1）：三条独立原因 —— ① Debug job 的 ctest 9 条 `TIMEOUT 300` · ② Examples Runtime Guard 的 `tb_riscv_soc` >30 s · ③ Release job 的 `verify_address_map_single_truth` 违规。

**逐条处置**（本报告的判定对象）：

| # | 处置 | 证据 |
|---|---|---|
| ① | **g4 批处置**：按构建配置登记抬预算（9 条 `Debug` 行）| `verify_runtime_budget_registry.sh --check --build-dir build-debug` ⇒ rc=0（登记 == Debug 配置的实际 TIMEOUT）|
| ② | **g4 批处置**：`tb_riscv_soc` 登记 300 s（`guard-example` 行）| 同上 `--check` ⇒ rc=0 |
| ③ | **g5 批处置**（用户裁决 = B）：`.rddf/checks/address-map-sites.tsv` 补登记 full / full-soc 两线 **32 行**（期望值**手推**自库层表 `rv32i_mem_map.h`）| `bash scripts/verify_address_map_single_truth.sh` ⇒ **rc=0**；`✅ PASS（登记 227 行 · P2′ 命中 132 个 (文件, 表达式) 对）`；`--self-test` ⇒ **rc=0**（5 项投毒全红 + 基线/还原全绿）|
| ④ | **g5 批处置**：`verify_full_fetch_isolation.sh` 的 R3 从「`git show <老 commit> \| diff`」改成**内容 blob SHA**（浅克隆下把「无法取证」误判成「内容漂移」）| 浅克隆复现：`git clone --depth=1` 后 `git show d77c560:…` ⇒ **rc=128**（= CI 条件）、`git hash-object --stdin < …/if_stage.h` ⇒ `843e10ae…` **== 基线 pin ✓**；改后护栏 ⇒ PASS · `--self-test` ⇒ PASS；哈希口径独立复核（`sha1("blob <len>\0"+content)`）与 git 逐字相同 |
| 「MUST NOT 一直红所以不管」| 每条都有**具体处置**（不是登记了就算）⇒ ⇒ 另：ci.yml 第 813 行之后的**全部 57 个 step** 已本地逐个跑 ⇒ **0 失败** ⇒ ⇒ 无「未知红」|

**CI run 证据（按 step 判，不看 job 总状态）**：

| run | commit | 结论 |
|---|---|---|
| `47093895655` | `253f654f`（g4 之前）| 三个失败 step：`Verify product lines registry`（⑥）· `Run examples runtime guard`（②）· Debug `Run tests`（①）⇒ ⇒ ③ 从未跑到（排在 ⑥ 之后）|
| `47122014773` | `d73675b0`（g4+g5）| ② ✅ · ⑥ ✅ · ③ ✅ · ① ✅（Debug `Run tests` 通过）⇒ ⇒ 唯一红 = ④（浅克隆假红）⇒ ⇒ **①②③⑥ 四条处置均已在 CI 上验证** |
| `47147195892` | `9aa914e3`（含 ④ 修法）| **运行中** ⇒ ⇒ ⏳ **待补**（这是归档的前置）|

⇒ ⇒ **判定**：AC5 的「逐条结论 + 处置」**已满足**；「最终 run 全绿」的**确认**待一条 CI 证据
⇒ ⇒ **路由**：不返工 builder；等 run `47147195892` 的结论后**补写本节**（并把 AC5 从
「部分通过」改为「PASS」）⇒ ⇒ 然后方可归档。

### AC6 —— 零回归 ✅

| 判据 | 证据 |
|---|---|
| 每个被改护栏 MUST 跑 `--self-test`（若支持）⇒ MUST 绿 | `verify_runtime_budget_registry.sh --self-test` ⇒ rc=0 · `verify_full_fetch_isolation.sh --self-test` ⇒ rc=0 · `run_all_ported_tests.sh --self-test` ⇒ rc=0 · `verify_example_test_wiring.sh --self-test` ⇒ rc=0 · `update_test_count_anchors.sh --self-test` ⇒ rc=0（三份投毒全红 + 基线绿）|
| 无 `--self-test` 的被改护栏 | `verify_example_assertion_quality.sh` **无** `--self-test` ⇒ ⇒ 由**同一分析器实现**的 fixture 集承担：`verify_assertion_quality_fixtures.sh` ⇒ rc=0 ⇒ ⇒ AC6 的「（若支持）」条款满足 |
| MUST 在**无改动**时保持原有判定口径（除本批明确放宽的项）| `git diff --name-only 253f654f..HEAD` ⇒ **零 `include/**` / `src/**` 文件** ⇒ ⇒ 产品行为 / 判据面**零改动** ⇒ ⇒ 本批只动**护栏 / 登记面 / CI 配置** ⇒ ⇒ 「放宽」仅限报告口径（超时类目单列 + 实测耗时），**门的通过性未放宽** |

### AC7 —— 登记面 / 锚点 / 期望源同批重算且全绿 + 遗留清扫 ✅

| 载体 | 证据 |
|---|---|
| 护栏可达性登记 | `bash scripts/verify_guard_reachability.sh` ⇒ **rc=0**（66 个被引用脚本 · 登记表双向 1:1 · 排除类型逐字派生一致）|
| 产品线登记（预存红 ⑥）| `bash scripts/verify_product_lines.sh` ⇒ **rc=0**；`--self-test` ⇒ **rc=0**（5 条投毒全红 + 还原复绿）|
| 地址映射登记 | `bash scripts/verify_address_map_single_truth.sh` ⇒ **rc=0**（227 行 · 132 对）；`--self-test` ⇒ **rc=0** |
| 运行时预算登记 | `--check`（两套 build-dir）⇒ rc=0；`--self-test` ⇒ rc=0 |
| openspec delta（归档前的实际门）| `bash scripts/verify_openspec_delta.sh guard-ci-red-debt-2026-12` ⇒ **rc=0**（R1–R4 全绿）|
| 其余治理面 | `verify_roadmap_fragments.sh` rc=0 · `verify_docs_links.sh` rc=0 · `verify_agents_size.sh` rc=0 · `verify_test_counts.sh` rc=0 · `verify_openspec_purpose.sh` rc=0 · `verify_dual_backend_parity.sh` rc=0 |
| 锚点 | `update_test_count_anchors.sh --check` ⇒ 全锚点与实际一致（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`）⇒ ⇒ 本批**未新增/移除测试 target** ⇒ 锚点**不变但已复算** |

## 3. 遗留清扫复核（本次范围内）

| 检查项 | 结果 |
|---|---|
| TODO / FIXME / XXX / HACK / 临时调试输出（g4 + g5 范围文件）| **0**（`grep -nE "TODO|FIXME|XXX|HACK|MUTATED|DEBUG"` 命中 0）|
| 已删除开关的残留 env | **已清**（`RB_SKIP_REGISTRY_CHECK` ⇒ 提交 `c995fcbc`）|
| 死代码（写了未用的 helper）| **已清**（`run_all_ported_tests.sh` 的 `run_fixture` ⇒ 未被调用 ⇒ 删除）|
| 被 skip 的测试 / 未替换的 mock | **不适用**（g4 + g5 范围**无 C++ 改动** ⇒ `git diff --name-only 253f654f..HEAD` 里无 `.cpp/.h`）|
| 临时 fallback 分支 | **0**（两个自证都提供**合法**登记表 ⇒ 没有「跳过校验」的开关 ⇒ D5 禁止的形态做不到）|
| 登记面与来源一致 | `runtime-budget-registry.tsv`（20 行 · 复核期 fail-closed）· `address-map-sites.tsv`（227 行 · 期望值手推 + provenance 注释）· `guard-reachability.md`（66 脚本 · 定点更新 3 行）· `product-lines.md`（重生成）⇒ **全部与来源一致**（各护栏 rc=0 为证）|
| 范围外的历史遗留（**只记录、不在本批修**）| ① C-B7 的 roadmap 行仍写「未开工」而 p1 已完成 ⇒ 归 C-B7 自己的 T3.4 · ② 根 `AGENTS.md` 护栏索引标题「57 个」已陈旧（表内 54 · 无护栏校验该数字）· ③ `verify_example_test_wiring.sh` 收到 SIGTERM 只清临时目录**不退出**（既有小缺陷）⇒ 三条均**不构成**本批的失败项 |

## 4. 失败项与路由建议

| 项 | 性质 | 路由 |
|---|---|---|
| AC5 的最终 CI run 确认（run `47147195892`）| **不是失败**（判据未被证伪）⇒ 是**证据未齐** | **不返工 builder**；等 run 结论后补写 §2 的 AC5 小节 ⇒ 把 AC5 改为 PASS ⇒ 然后归档 |
| 若该 run 仍红 | — | 归 builder：按「哪个 step 红了」重新定位（**不要**沿用旧的成因假设）⇒ ⇒ **须先读该 run 的 failed steps**，再判定成因（上一轮已证：修好一个红会**露出**下一个被挡住的红）|

## 5. 已用轮次

- **轮次 1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）—— 本报告即第 1 轮；未产生返工 ⇒ ⇒ 额度未消耗
- 下一轮（如需）= 补 AC5 的 CI 证据那一轮

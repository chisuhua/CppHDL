# 验收报告：`guard-ci-red-debt-2026-12`（C-D2）

> **角色**：verifier（builder **不得**自签本报告）
> **报告落点**：`.rddf/reviews/guard-ci-red-debt-2026-12-verify.md`
> **被验对象**：change `openspec/changes/guard-ci-red-debt-2026-12/`（批次 g1–g5）
> **验收日期**：2026-12-03（轮 1 · AC1–AC4 / AC6–AC7）· 2026-12-04（轮 2 · 补 AC5 的 CI 证据）
> **已用轮次 2 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）—— 轮 2 只补 AC5，**未产生返工**，额度未消耗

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
| AC5 | ⑤ CI 失败逐条结论（每条处置或登记）| ✅ **PASS** —— ①–⑦ 逐条有具体处置 + 可复现证据；最终 run `47278165659` **整轮 success**（Release 的 C3 真跑并转绿 · Debug 的 `Run tests` 转绿）⇒ ⇒ 见 §2 AC5 |
| AC6 | 零回归（每个被改护栏的 `--self-test` 绿）| ✅ **PASS** |
| AC7 | 登记面 / 锚点 / 期望源同批重算且全绿 + 遗留清扫 | ✅ **PASS** |

⇒ ⇒ **AC1–AC7 全部 PASS**（轮 1 判出 AC1–AC4 / AC6–AC7；轮 2 补齐 AC5 的 CI 证据）。
⇒ ⇒ **无失败项、无返工** ⇒ ⇒ 可进入归档（T5.6）。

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

### AC5 —— ⑤ CI 失败逐条结论 ✅ PASS

**定位**（run `46867171163`，`tasks.md §5` T5.1）：三条独立原因 —— ① Debug job 的 ctest 9 条 `TIMEOUT 300` · ② Examples Runtime Guard 的 `tb_riscv_soc` >30 s · ③ Release job 的 `verify_address_map_single_truth` 违规。

**逐条处置**（本报告的判定对象；行号 ①–⑦ 是**本表序号**，`tasks.md §5.1` 的批次条目在处置列另行点名，两套编号**不混用**）：

| # | 处置 | 证据 |
|---|---|---|
| ① | **g4 批处置**：按构建配置登记抬预算（9 条 `Debug` 行）| `verify_runtime_budget_registry.sh --check --build-dir build-debug` ⇒ rc=0（登记 == Debug 配置的实际 TIMEOUT）|
| ② | **g4 批处置**：`tb_riscv_soc` 登记 300 s（`guard-example` 行）| 同上 `--check` ⇒ rc=0 |
| ③ | **g5 批处置**（用户裁决 = B）：`.rddf/checks/address-map-sites.tsv` 补登记 full / full-soc 两线 **32 行**（期望值**手推**自库层表 `rv32i_mem_map.h`）| `bash scripts/verify_address_map_single_truth.sh` ⇒ **rc=0**；`✅ PASS（登记 227 行 · P2′ 命中 132 个 (文件, 表达式) 对）`；`--self-test` ⇒ **rc=0**（5 项投毒全红 + 基线/还原全绿）|
| ④ | **g5 批处置**：`verify_full_fetch_isolation.sh` 的 R3 从「`git show <老 commit> \| diff`」改成**内容 blob SHA**（浅克隆下把「无法取证」误判成「内容漂移」）| 浅克隆复现：`git clone --depth=1` 后 `git show d77c560:…` ⇒ **rc=128**（= CI 条件）、`git hash-object --stdin < …/if_stage.h` ⇒ `843e10ae…` **== 基线 pin ✓**；改后护栏 ⇒ PASS · `--self-test` ⇒ PASS；哈希口径独立复核（`sha1("blob <len>\0"+content)`）与 git 逐字相同 |
| ⑤ | **g5 批处置**（`tasks.md §5.1` **⑦** · **用户裁决 = A**）：C3 在「无 verilator 的构建」里判 verilator-only 条目 ⇒ 加**显式 allowlist 例外**（`verilator_e2e` 标签 ∧ `BUILD_VERILATOR:BOOL=OFF` ∧ wrapper 为空）+ ON 构建里注入 wrapper 目录 | 逐字复现：本机 `build-debug`（OFF）+ 纯净 PATH + 冷 `HOME` ⇒ `rc=4` · `4 failed / 96 断言`（与 CI 日志逐字相同）；改后 OFF ⇒ 该条目**显式列出但本会判违规时不判**、ON（完整构建）⇒ **PASS 且零例外**；`--self-test` 3→**7 条（15 项）**，变异 M1/M2/M3 全转红（⚠️ **M2 起初恒绿**，补 ⑥/⑦ 才抓住 ⇒ 已如实登记）|
| ⑥ | **g5 批处置**（`tasks.md §5.1` **⑧**）：C3 的预算上限（无登记行 ⇒ 回落 300 s）比 ctest 更严 ⇒ 3 条按 schema 补登记，预算 = **ctest 的既有 TIMEOUT**（900 / 1500 / 600 · 逐字相等）| 实测（本机 ctest 单条 · ON/Release · verilator v5.048 暖缓存 · 4 核 load 12.3）：`hier_rtl` 5 s · `dual_parity` 478 s · `cache_smoke` 3 s ⇒ 478 s ≫ 300 s = 假红确认；`--check`（`build` / `build-debug`）· `--self-test` · `--lookup` ⇒ 全绿 |
| ⑦ | **g5 批处置**（`tasks.md §5.1` **⑨** · **用户裁决 = A**）：Debug leg 的 C3 是**纯重复**（同 job 的 `Run tests` 刚并行跑过整套）且实测 **~3 h** ⇒ 只给主 step 加 `if: matrix.build_type == 'Release'` | 判据**一字未改**，Release leg 仍逐条跑（含 error/fatal 日志检查）；Debug 的 exit 码仍由 `Run tests` 覆盖（**55 个 `assert()` 只在无 `-DNDEBUG` 的构建里执行** ⇒ 该 leg MUST 保留）；`verify_guard_reachability.sh` ⇒ rc=0（`gate_type = none` ⇒ 登记表无需改）|
| 「MUST NOT 一直红所以不管」| 每条都有**具体处置**（不是登记了就算）| ⚠️ **诚实更正**：g5 中期曾记「ci.yml 第 813 行之后的**全部 57 个 step** 已在本地逐个跑 ⇒ **0 失败** ⇒ 无未知红」—— 该结论**是错的**，已被 ⑤ 证伪：本地跑的是 `BUILD_VERILATOR=ON` 的构建 ⇒ **环境依赖型红在本地结构性不可见**（`test_rv32i_hier_rtl` 本机 188 断言全绿、CI 的 OFF job 里 `4 failed`）⇒ ⇒ 「未知红」只能靠 **CI 实跑**排除 |

**CI run 证据（按 step 判，不看 job 总状态）**：

| run | commit | 结论 |
|---|---|---|
| `47093895655` | `253f654f`（g4 之前）| 三个失败 step：`Verify product lines registry`（⑥）· `Run examples runtime guard`（②）· Debug `Run tests`（①）⇒ ⇒ ③ 从未跑到（排在 ⑥ 之后）|
| `47122014773` | `d73675b0`（g4+g5）| ② ✅ · ⑥ ✅ · ③ ✅ · ① ✅（Debug `Run tests` 通过）⇒ ⇒ 唯一红 = ④（浅克隆假红）⇒ ⇒ **①②③⑥ 四条处置均已在 CI 上验证** |
| `47147195892` | `9aa914e3`（含 ④ 修法）| **④ 转绿** ⇒ ⇒ **露出 ⑤**：`Verify example test wiring` 在 **Release + Debug 两个 leg** 都红（`test_rv32i_hier_rtl` 退出码 4 · `4 failed / 96 断言`）⇒ ⇒ 再次印证「修好一个红会**露出**下一个被挡住的红」|
| `47255890406` | `7b11e1f8`（⑤ + ⑥ 的修法）| Release leg **全绿**：`Verify example test wiring` = **success** · `(self-test)` = **success** ⇒ ⇒ **⑤ 在 OFF 配置上确已转绿**；Debug leg 的该 step 跑到 ~100 min 仍未结束（= ⑦ 的成本证据），随后被新 push 取消 |
| `47278165659` | `82d6fceb`（⑦ 的修法）| **整轮 `success`**（Release **81.6 min** / Debug **88.3 min**）⇒ Release `Verify example test wiring` = **success（15.7 min）**；Debug 该主 step = **skipped**、`(self-test)` = **success**；Debug `Run tests` = **success** |

**判定**：AC5 **PASS**。

- **「逐条结论 + 处置」**：①–⑦ 每条都有具体处置 + 可复现证据（不是「登记了就算」）。
- **「最终 run 全绿」**：`47278165659` **整轮 success**，两项都在 —— Release 的 C3 **真跑了并转绿**
  （15.7 min · 含 error/fatal 日志检查）· Debug 的 `Run tests` 转绿（assert 覆盖保留）。
  ⚠️ **证据构成的诚实说明**：Debug leg 的 C3 主 step 是 **skipped**（⑦ = 用户裁决 A），所以
  「整轮全绿」**不等于**「同一套 C3 在两个配置上各跑一次」。这不构成判据放松 —— C3 的判定逻辑
  **一字未改**，只是不再对同一份判定做**第二次串行重复**；Debug 侧被放弃的只有「日志含
  error/fatal」这一项信号（已登记为 `tasks.md §5.1 ⑨` 的「代价」行）。
- **产品行为面零改动**：`git diff --name-only 253f654f..82d6fceb` 中 **无 `.cpp` / `.h`**
  （改动全在 `scripts/**` · `.github/**` · `.rddf/checks/**` · `openspec/**` · `CMakeLists.txt` ·
  `AGENTS.md` · `docs/**`）⇒ ⇒ 本批不引入行为回归面。

### AC6 —— 零回归 ✅

| 判据 | 证据 |
|---|---|
| 每个被改护栏 MUST 跑 `--self-test`（若支持）⇒ MUST 绿 | `verify_runtime_budget_registry.sh --self-test` ⇒ rc=0 · `verify_full_fetch_isolation.sh --self-test` ⇒ rc=0 · `run_all_ported_tests.sh --self-test` ⇒ rc=0 · `verify_example_test_wiring.sh --self-test` ⇒ rc=0 · `update_test_count_anchors.sh --self-test` ⇒ rc=0（三份投毒全红 + 基线绿）|
| 无 `--self-test` 的被改护栏 | `verify_example_assertion_quality.sh` **无** `--self-test` ⇒ ⇒ 由**同一分析器实现**的 fixture 集承担：`verify_assertion_quality_fixtures.sh` ⇒ rc=0 ⇒ ⇒ AC6 的「（若支持）」条款满足 |
| MUST 在**无改动**时保持原有判定口径（除本批明确放宽的项）| `git diff --name-only 253f654f..82d6fceb` ⇒ **零 `include/**` / `src/**` / `.cpp` / `.h`** ⇒ ⇒ 产品行为面零改动，本批只动**护栏 / 登记面 / CI 配置** ⇒ ⇒ 判据口径的**明示变更恰有三处，全部有裁决与登记**：① **报告口径**（超时类目单列 + 报实测耗时；门的通过性未变）② **⑤ 的显式 allowlist 例外**（仅 `BUILD_VERILATOR=OFF` ∧ wrapper 空 ⇒ 生效 · ON 构建零例外 · 标签查询失败/键缺失 ⇒ fail-closed）③ **⑦ 的 Debug leg skip**（C3 判定逻辑一字未改 · 代价已登记）⇒ ⇒ **无静默放松** |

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
| 被 skip 的测试 / 未替换的 mock | **不适用**（g4 + g5 范围**无 C++ 改动** ⇒ `git diff --name-only 253f654f..82d6fceb` 里无 `.cpp/.h`）|
| 被 skip 的 **CI step** | **1 处**：Debug leg 的 `Verify example test wiring` 主 step（⑦ 的显式裁决）⇒ ⇒ **不是遗留**：判据逻辑一字未改 · 代价已登记 · Debug 的 assert 覆盖由 `Run tests` 保留 ⇒ ⇒ 且 `(self-test)` 仍**两端都跑** |
| 临时 fallback 分支 | **0**（两个自证都提供**合法**登记表 ⇒ 没有「跳过校验」的开关 ⇒ D5 禁止的形态做不到）|
| 登记面与来源一致 | `runtime-budget-registry.tsv`（**23 行** · 复核期 fail-closed；本批 +3 条 `ctest any` = `hier_rtl` 900 / `dual_parity` 1500 / `cache_smoke` 600，预算 = ctest 既有 TIMEOUT 逐字相等）· `address-map-sites.tsv`（227 行 · 期望值手推 + provenance 注释）· `guard-reachability.md`（66 脚本 · 定点更新 3 行）· `product-lines.md`（重生成）⇒ **全部与来源一致**（各护栏 rc=0 为证）|
| 范围外的历史遗留（**只记录、不在本批修**）| ① C-B7 的 roadmap 行仍写「未开工」而 p1 已完成 ⇒ 归 C-B7 自己的 T3.4 · ② 根 `AGENTS.md` 护栏索引标题「57 个」已陈旧（表内 54 · 无护栏校验该数字）· ③ `verify_example_test_wiring.sh` 收到 SIGTERM 只清临时目录**不退出**（既有小缺陷）⇒ 三条均**不构成**本批的失败项 |

## 4. 失败项与路由建议

**无失败项。** AC1–AC7 全部 PASS（轮 2 补齐 AC5 的 CI 证据后）⇒ ⇒ **不返工 builder**，可直接进入归档（T5.6）。

| 项 | 性质 | 路由 |
|---|---|---|
| 本批**新发现但范围外**（只记录、不在本批做）| **不是**本 change 的失败项 | ① **ccache 缓存从未生效**：ci.yml 两处 `path: ~/.ccache`，而 runner 的 ccache 4.x 默认目录是 `~/.cache/ccache` ⇒ actions/cache 日志原文 `Path Validation Error: … does not exist, hence no cache is being saved` ⇒ ⇒ 每轮**冷编译**（最终 run 的 Release `Build` = 47.8 min）⇒ **用户 2026-12-04 裁决：归档后以独立 commit 落地**（CI 配置修复，不改任何判据）② 247 个 test target 各自编译 `catch_amalgamated.cpp`（冷构建主体）③ Debug 的 official suite 4 条 1793–2248 s/条 ④ C3 串行跑（可并行化）⇒ ⇒ ②③④ 记为候选项，**本批不做** |

## 5. 已用轮次

- **轮次 1 / 3**（2026-12-03）—— AC1–AC4 / AC6–AC7 判定；未产生返工 ⇒ 额度未消耗
- **轮次 2 / 3**（2026-12-04）—— 只补 AC5 的 CI 证据（run `47278165659`）⇒ AC5 转 PASS；
  **未产生返工**（没有任何一条判据被证伪）⇒ 额度仍未消耗
- **剩余额度 1 轮** —— 本 change 已可归档，不再需要

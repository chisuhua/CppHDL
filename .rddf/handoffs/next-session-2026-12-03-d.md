# 交接：四个 change 的推进状态（2026-12-03 · builder 会话 · C-D2 **g4 完成**）

> **本文件 = 上下文压缩产物** ⇒ ⇒ 下一轮**先读本文件** ⇒ ⇒ 再读
> `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md`（裁决记录）
> 与四个 change 的 `tasks.md`（进度载体）。
> **工作树状态**：本文件写入时**干净**（HEAD = `c995fcbc`）⇒ ⇒ 本会话 **3** 个提交已落地
> （**本交接件自身的提交在其后** ⇒ ⇒ 落库后共 **4** 个）。
>
> ⚠️ **本文件已在本会话内更新过一次**（HEAD 推进到 `3254f622` = g5 批）⇒ ⇒ §0 / §2 / §4 / §5
> 已反映 g5 的进展 ⇒ ⇒ **以本文件的当前内容为准**。
>
> ⚠️ **上一份交接** = `next-session-2026-12-03-c.md`（其 §1 裁决 / §3 事实**仍然有效**）
> ⇒ ⇒ 本文件是它的**续篇**（g4 + g5 的实现细节已在 change 的 `tasks.md` §4.1 / §5.1 里，不在此重复）。

## 0. 一页速览（本会话做了什么）

| # | 提交 | 内容 | 批次 |
|---|---|---|---|
| 1 | `6c41efdf` | **C-D2 g4**：运行时预算口径（超时 ≠ 失败但**门内仍判红** · 预算按构建配置登记 · 9 条 ctest + 2 个 guard example 全部有结论）| C-D2 |
| 2 | `22aa1b7c` | g4 的补遗：`verify_example_test_wiring.sh` 启动检查接上 **ctest TIMEOUT 交叉核对**（V11）| C-D2 |
| 3 | `c995fcbc` | g4 的**遗留清扫**：删掉已移除开关的残留 env（`RB_SKIP_REGISTRY_CHECK`）+ 修登记说明里的一处路径笔误 | C-D2 |
| 4 | `3254f622` | **C-D2 g5**（T5.2–T5.4）：两个运行时护栏**补齐 `--self-test`** + **新护栏进 CI** + **预存红 ⑥ 收口**（`product-lines.md` 重生成）⇒ ⇒ ③（地址映射漂移）**只作登记** | C-D2 |

⇒ ⇒ **本会话净结果**：C-D2 **g4 + g5 的可做部分完成** ⇒ ⇒ 预存红 ①②③④⑥ 已闭（⑤ = CI `main` 全红
本身）⇒ ⇒ **只剩 g5 的 T5.5（验收报告 · 须 verifier 出）+ T5.6（归档）**，二者都卡在
「**一次 CI run 验证 ①② 转绿**」上（⇒ ⇒ 需要 push ⇒ ⇒ 等用户确认）。

## 1. g4 的三个决定（都有据 · 可复核）

| 项 | 决定 | 依据 / 形态 |
|---|---|---|
| **11 个超预算条目的处置** | **D2 第 2 步（登记抬预算 · 例外）**，**不是**第 1 步（优化用例）| 9 条 ctest 的耗时由 **Debug `-O0` + 解释器**决定 ⇒ 压回 300 s 需**删 ISA 用例 / 换后端** ⇒ 分别触犯 D3「删覆盖」与「改判据」；2 个 TB 减拍属**产品 TB 行为变更** ⇒ 本 change Out of Scope；ADR-085 §6 明文「**构建配置差异 MUST NOT 被当作判据缺陷**」|
| **预算的来源** | **CI run `46867171163`** 的 ctest 逐条耗时 + 5 条两配置用例实测的 **Debug/Release 倍率 6.4**（5.10–7.68）⇒ ⇒ Debug 预算按 **Release × ~10** 设 | ⚠️ **不是本机数字**（本机 4 核 · load ≈ 20 ⇒ 计时类证据不可跨机比较）⇒ ⇒ 登记表同时记**机器条件**（ADR-085 D4）|
| **复核期** | 全部例外行 `review_by=2026-12-24` ⇒ ⇒ 到期未复核 ⇒ `--check` 判红 ⇒ ⇒ 两个护栏启动即 exit 1（D4 **fail-closed**）| 复核动作见 `.rddf/checks/runtime-budget-registry.md` §4 |

⚠️ **V3 / V4 为空集**（本批**没有优化任何用例**）—— 这是**处置选择的结果**，不是遗漏 ⇒ ⇒
理由已逐条落在 `tasks.md §4.1`。

## 2. 四个 change 的当前状态

| change | roadmap | task | 状态 | 下一步 |
|---|---|---|---|---|
| `guard-ci-red-debt-2026-12` | **C-D2** | **g1–g5 全部完成（27/27）** | ✅ 已归档 `2026-12-04-guard-ci-red-debt-2026-12` | —（**已收口**：verifier 轮 2 · AC1–AC7 全 PASS · CI run `47278165659` 整轮 success）|
| `rv32i-tcm-slave-cache-port-cleanup-2026-12` | C-B8 | **c1 + c2 已完成**（16/20 task）| ✅ `c5f87ac5` | **c3 收口**：零回归复核 + **验收报告（verifier 出）** + 归档 + 回填母 improvement / roadmap 行 |
| `rv32i-full-interconnect-parity-2026-12` | C-B7 | **p1 已完成**（6/15 task）| ✅ `988c52ce`（上一会话）| **p2 批**（T2.1–T2.5）：产物面判据（非零哨兵 write → `lw` readback 闭环 + DECERR **活性侧** liveness + 两种形态 + `verilator_e2e` 标签）⇒ ⇒ **MUST NOT 新建同型库层用例** |
| `rv32i-full-l2-dram-2026-12` | C-B6 | **0/20** | ⏸ Q1 已闭（用户采纳 ①′）| **b1 批**（库层地址表 + 窗口表扩段 · **零行为变化**）⇒ ⇒ 前置 **T0.2 / T0.3 须先定**（Q2/Q3 = L2 形态与参数）⇒ ⇒ ⚠️ 中间态必须登记（s2/s3 在表里但仍 tie 0 ⇒ **路由但无响应**，不是 DECERR）|
| （未建 change）| C-D3 | — | ⏸ 已裁决 = A | 前置 = **ADR-077 D4′ dated 订正**（下一轮 **architect** 回合 · oracle → critic · arch 档）⇒ ⇒ 实现层 MUST 先盘点护栏三桶消费面 |

## 3. 关键事实（**可复核 · 下轮直接用**）

### 3.1 g4 落地的载体（5 个 + 3 处接线）

| 载体 | 作用 |
|---|---|
| `.rddf/checks/runtime-budget-registry.tsv` | **脚本可读的单一真相**（`#COLUMNS` 10 列 · 20 行数据）|
| `.rddf/checks/runtime-budget-registry.md` | 人读说明（字段语义 / 复核纪律 / 范围说明）|
| `scripts/verify_runtime_budget_registry.sh` | 校验器（`--check` / `--lookup` / `--build-dir` / `--self-test`）|
| 根 `CMakeLists.txt` 的 `ch_apply_test_budget()` | configure 期读登记表 ⇒ 按 `Release` / `Debug` 覆盖 9 条慢 ctest 的 `TIMEOUT` |
| `run_all_ported_tests.sh` + `scripts/verify_example_test_wiring.sh` | 两个护栏的**消费面**（超时独立计数 + 实测耗时 + **退出码仍非零**）|

### 3.2 g4 的自证（都能重跑）

| 证据 | 命令 / 形态 | 期望 |
|---|---|---|
| 登记表自证 | `bash scripts/verify_runtime_budget_registry.sh --self-test` | 1 基线 + 5 投毒 + 1 lookup 优先级 ⇒ 全 PASS |
| ctest TIMEOUT 交叉核对 | `bash scripts/verify_runtime_budget_registry.sh --check --build-dir build`（+ `build-debug`）| 均 PASS（登记 == `ctest --show-only=json-v1` 的实际 TIMEOUT）|
| **超时 ⇒ 仍判红**（V2 反向判据）| `RB_REPO_ROOT=<fixture> RB_REGISTRY=<合法表> bash run_all_ported_tests.sh <fixture>/build` | fixture 里放 `sleep 5` ⇒ **exit 1** + `TIMEOUT (>1s, elapsed 1s)` + 汇总 `TIMEOUT: 1`（`FAIL: 0`）|
| **变异：超时不计入判红** | 同 fixture，把「超时」从最终判红条件去掉 | **exit 0** ⇒ ⇒ 证明真实现的红色**确实**依赖 TIMEOUT（V2 禁止形态会被这条 fixture 抓出）|
| 表缺失 ⇒ fail-closed | 同 fixture，`RB_REGISTRY=<不存在的路径>` | **exit 1** + `ERROR: runtime budget registry is missing/invalid/stale` |
| wiring 的 C3 超时单列 | fixture 的 ctest 条目 `TIMEOUT 1` + 实体 `sleep 5` | `**超时**（>1s, elapsed 1s）` 判违规；同批 `ok_test` 仍 PASS |

### 3.3 g4 跑绿的护栏（改动后已复跑）

`verify_openspec_delta`（R1–R4）· `verify_guard_reachability` · `verify_docs_links` ·
`verify_agents_size` · `verify_test_counts` · `verify_openspec_purpose` ·
`verify_roadmap_fragments` · `verify_dual_backend_parity` · `verify_runtime_budget_registry`（两套 build-dir + `--self-test`）

### 3.4 g4 的 spec delta

`openspec/changes/guard-ci-red-debt-2026-12/specs/example-runtime-coverage/spec.md`：
**ADDED**（补「超时仍使护栏判红」）+ **MODIFIED**（完整重述「被跟踪的 example MUST 纳入自动化运行护栏」，
把 `记为失败` 改成 `独立类目 + 实测耗时 + 门内仍判红`）⇒ ⇒ `verify_openspec_delta.sh` R1–R4 全绿。

## 4. g5 —— CI 定位与收口（**本会话已做完可做的部分**）

`tasks.md §5` 的 6 条：**T5.1–T5.4 已完成**（`3254f622`）⇒ ⇒ **T5.5 / T5.6 仍受阻**。

### 4.1 三条 CI 失败原因的逐条结论（run `46867171163`）

| # | 原因 | 归属 | 状态 |
|---|---|---|---|
| ① | Debug job 的 ctest **9 条 `TIMEOUT 300`**（第 ① 层预算）⇒ 本地同 TIMEOUT 全绿 ⇒ 差异 = **Debug `-O0` + CI runner** | ADR-085 决策面（V10 ①）| **g4 已处置**（按配置抬预算）⇒ ⇒ **待一次 CI run 验证转绿** |
| ② | Examples Runtime Guard 的 `tb_riscv_soc` **>30 s**（第 ② 层预算）| 同上 | **g4 已处置**（登记 300 s）⇒ ⇒ 同上 |
| ③ | Release job 的 `verify_address_map_single_truth` —— **实测已从 20 项涨到 23 项**（`[R-a] 命中但未登记` ×23 · full / full-soc 两条新线的地址表**从未登记**进 `address-map-sites.tsv`）| ⚠️ **不属 ADR-085 决策面**（= **V10 ③**）⇒ ⇒ 只作**登记**（AC5 明文）⇒ ⇒ **归属 = full / full-soc 线**（地址表仍在演进 ⇒ 现在手写登记会立刻陈旧）| **已登记**（`tasks.md §5.1` ④）⇒ ⇒ **不在本 change 修** |

### 4.2 g5 的两个硬阻塞（**必须先解**）

1. **需要一次 CI run** ⇒ ⇒ 需要 **push** ⇒ ⇒ **push MUST 等用户确认**（不得自行推）。
   ⇒ 在 CI 转绿前，① ② 只能算「已登记 + 已抬预算」，**不是「已验证转绿」**。
2. **验收报告 MUST 由 verifier 角色出**（`.rddf/reviews/<change>-verify.md`）⇒ ⇒
   builder **不得**自签 ⇒ ⇒ 走角色切换或派发 verifier 后端。

### 4.3 g5 的剩余执行顺序

1. **push（用户确认）⇒ 等 CI run ⇒ 核 ① ② 转绿**（若仍红 ⇒ ⇒ 回到「预算/用例」重新定位）
2. T5.5 验收报告（verifier 出 · 逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
3. T5.6 归档 + 回填母 improvement + roadmap 行

### 4.4 g5 已落地的部分（细节见 `tasks.md §5.1`）

- **两个运行时护栏补齐 `--self-test`**（此前**没有** ⇒ 护栏约定「每个都支持 `--self-test`」在它们身上是破的）
  ⇒ ⇒ `run_all_ported_tests.sh` 5 条断言 · `verify_example_test_wiring.sh` 3 条断言（fixture = 最小仓根）
  ⇒ ⇒ **负向对照已实跑**：D1 的红线（超时仍判红 / 超时是独立类目）**变异即转红**。
- **新护栏 `verify_runtime_budget_registry.sh` 第一次有直接门**（此前只被两个运行时护栏**间接**覆盖）。
- CI 新增 4 个 step（`build-and-test` ×3 · `pr-verilator-fast` ×1 · `examples-runtime` ×1）。
- `.rddf/checks/guard-reachability.md` 定点更新 3 行；根 `AGENTS.md` 护栏索引 +1 条。

## 5. 遗留 / 已知漂移（**记录 · 本批不修**）

| # | 项 | 说明 | 归属 |
|---|---|---|---|
| ① | ~~`verify_product_lines.sh` 红~~ | **g5 已收口**：`python3 scripts/gen_product_lines.py` 重生成（`--print | diff` 确认**只差那 1 行**）⇒ ⇒ 护栏绿 + `--self-test` 绿 | ✅ 已闭（`3254f622`）|
| ② | **C-B7 的 roadmap 行陈旧** | 行 34 / 354 仍写「**未开工**」，而 **p1 批已完成**（`988c52ce` · T0.x + T1.x 共 6 条 task 已勾）⇒ ⇒ 该 commit **未同步 roadmap** | C-B7 自己的 **T3.4**（「回填母 improvement + roadmap 行」）会一并修 ⇒ ⇒ **本批不碰**（范围外历史遗留）|
| ③ | 存量非 300 的 ctest `TIMEOUT` **55 条**（Release 配置实测 · `ctest --show-only=json-v1`）| `spinalhdl_*`（30 s）· `perf_build_us`（30 s）· verilator 双后端（180/210/…）等 ⇒ ⇒ 在 ADR-085 之前就存在、且**调用点带理由** ⇒ ⇒ **不回溯登记**（会给表灌入没有 CI 实测的数字）⇒ ⇒ 后续若调整这些值 ⇒ MUST 按 schema 登记 | 已写进 `.rddf/checks/runtime-budget-registry.md` §5 |
| ④ | 本机计时不可用 | 4 核 · load 常在 8–24（另一项目在编译）⇒ ⇒ **任何计时类证据 MUST 取 CI 数据** | 见 §1 第 2 行 |
| ⑤ | **AGENTS.md 护栏索引的标题数字「57 个」已陈旧** | 表内实测 **53** 条（本会话 +1 = **54**）⇒ ⇒ **无护栏校验该数字**（仓内既有记载：「『护栏索引 56 个』**不是锚点**」）⇒ ⇒ 本批**只加行、不改标题**（改它 = 追一个历史漂移）| 记录项 |
| ⑥ | **护栏的 SIGTERM 不终止**（既有小缺陷） | `verify_example_test_wiring.sh` 的 `trap 'rm -rf "$TMP"' EXIT INT TERM` 在收到 SIGTERM 时**只清理临时目录、不退出** ⇒ ⇒ 被 `timeout` 打断后脚本仍继续跑（本次会话的冒烟验证即遇到）⇒ ⇒ 孤儿子进程会继续占 CPU | 记录项 · **不属本 change**（本次会话已手动 kill）|

## 6. 纪律提醒（下轮直接照做）

- **`git add` 逐条显式路径**（MUST NOT `git add -A`）—— 本仓多人 / 多会话并行。
- **`git commit` 单独成段**：`git commit -F <msgfile>`，**`shell` 工具不要传 `workdir`**
  （传了会被拼成 `cd ... &&` ⇒ commit-gate 以「必须单独成段」拒绝）。
- **期望值 MUST 手推**（禁抄仿真输出）；**「两后端一致」不是正确性证据**（同构缺陷会一致地错）。
- **改了 `include/**` / `src/**` ⇒ 跑 ctest 前 MUST 全量重建**（`cmake --build build -j$(nproc)`）
  ⇒ ⇒ 只重建被点名的 target 时其余跑的是**旧二进制** ⇒ 假绿。
- **计时类证据不可跨机比较** ⇒ ⇒ 登记 MUST 带机器条件（ADR-085 D4）。
- **范围外的历史遗留只记录、不趁机清理**（本文件 §5 就是本批的登记面）。

## 7. 后续候选批次（按「可独立推进 / 依赖」排序）

| 序 | 批次 | 依赖 | 备注 |
|---|---|---|---|
| 1 | **C-D2 g5 收尾**（T5.5 + T5.6）| push（用户确认）+ CI run + verifier | §4 的剩余顺序在上（只差「跑一次 CI + verifier 出报告 + 归档」）|
| 2 | **C-B8 c3** | verifier（验收报告）| c1 + c2 已就位 ⇒ ⇒ 只差零回归复核 + 验收 + 归档 |
| 3 | **C-B7 p2** | 无 | 判据设计已定（Q2/Q3 = 两者都要 / 加标签）⇒ ⇒ 可直接开工 |
| 4 | **C-B6 b1** | **T0.2 / T0.3 定案**（L2 形态与参数）| 需用户或 architect 给 Q2/Q3 |
| 5 | **C-D3** | **ADR-077 D4′ dated 订正**（architect 回合）| 前置是架构面 ⇒ ⇒ builder 不该自己动 ADR 决策 |

## 8. 本轮追加（2026-12-04 · builder · g5 ⑦）

**第五个 CI 红已定位 + 处置（用户裁决 = A）**：`verify_example_test_wiring.sh` 的 C3 在「无 verilator 的构建」
里判 verilator-only 条目 —— `test_rv32i_hier_rtl` **exit 4**（`test cases: 4 / 0 passed / 4 failed` ·
`assertions: 96 / 92 passed / 4 failed`）。**逐字复现** = 本机 `build-debug`（`BUILD_VERILATOR=OFF`）
+ 纯净 PATH + 冷 `HOME`（= CI 条件）。

- 处置 = C3 **显式例外**：`verilator_e2e` 标签 ∧ `BUILD_VERILATOR:BOOL=OFF` ∧ `CPPHDL_VERILATOR_WRAPPER` 为空
  ⇒ 该条目**本会判违规**时**不判**，但 MUST **显式列出 + 计数 + 打印实际结果**；`ON` 构建 **MUST 零例外**
  （且护栏自己把 wrapper 目录注入 PATH ⇒ ON 构建里**真跑**）。**无 spec delta**（落主 spec 既有
  「既有例外 MUST 走**显式 allowlist**（带根因 + 归位条件 + stale 检查）」条款）。
- `--self-test` 3 → **7 条**（15 项检查）；变异对照 **M1 / M2 / M3** 全部转红
  （⚠️ **M2 起初恒绿** ⇒ 补 ⑥/⑦ 才抓住 ⇒ 如实登记）。
- 顺带修好**第六个**红：`pr-verilator-fast`（`BUILD_VERILATOR=ON`）也跑本护栏（ci.yml:2449），
  但该 job **不把 verilator 放进 `GITHUB_PATH`** ⇒ 护栏直接跑二进制同样找不到 ⇒ 本批由护栏注入 wrapper 目录。
- **第七个**红（g5 ⑧）= **C3 的「预算上限」比 ctest 更严** ⇒ 慢条目假超时（本地 ON 配置暴露）：
  C3 的预算 = 登记表 `ctest` 行，**无行则回落 300 s 默认** ⇒ 而这 3 条的 ctest `TIMEOUT` 是
  900 / 1500 / 600 ⇒ ⇒ **C3 的上限比 ctest 低** ⇒ ctest 能过（rc=0）的条目在 C3 里超时判红。
  受影响**恰好 3 条** = 「C3 域 ∩ ctest TIMEOUT > 300 ∩ 无登记行」= 「C3 域 ∩ CI-ctest-排除集」
  ⇒ ⇒ 与 ⑦ 的「运行前置」缺口落在**同一组条目**上。实测（本机 ctest 单条 · build=ON/Release ·
  verilator v5.048 暖缓存 · 4 核 / load 12.3）：`dual_parity` **478 s** · `hier_rtl` **5 s** ·
  `cache_smoke` **3 s**。处置 = 3 条按 schema 补登记（预算 = **ctest 的既有 TIMEOUT** · **值一字未改**）
  + 接进 `examples/riscv-mini/CMakeLists.txt` 的 `ch_apply_test_budget()` foreach（零行为变化）。
- **⑨ CI 成本**（**不是红**）= Debug leg 的 C3 实测 **~3 h**（与同 job 的 `Run tests` **纯重复**）
  ⇒ 只给主 step 加 `if: matrix.build_type == 'Release'`；**保留** Debug 的 `Run tests`
  （55 个 `assert()` 只在无 `-DNDEBUG` 的构建里执行 ⇒ 仓内已有「被 NDEBUG 掩盖」的缺陷先例）。
- ⚠️ **上一轮「ci.yml 第 813 行之后 57 个 step 本地全绿 ⇒ ④ 是最后一个红」的结论已被证伪**：本地跑的是
  `BUILD_VERILATOR=ON` 构建 ⇒ **环境依赖型红在本地结构性不可见** ⇒ ⇒ 下轮 MUST 记得
  **本地全绿 ≠ CI 全绿**（OFF / ON 两种构建配置都要看）。

**下一步（照做）**

1. 真实仓验证（**两条后台任务 · 串行**）：
   - **ON 配置**（`build` · 完整构建）⇒ 第一次跑 ⇒ **1 处违规**（`test_rv32i_soc_dual_parity`
     超时 >300s）⇒ ⇒ 由此发现**第七个红**（C3 预算上限比 ctest 更严）⇒ 已补登记 3 条 + 接进 foreach
     ⇒ ⇒ **重跑中**（期望 PASS + **零例外** + 「已注入 PATH」提示）。
   - **OFF 配置**（`build-debug` · **部分构建**）⇒ **只取 `NOT-JUDGED` 证据**（其余违规 = 未构建条目的
     噪声）⇒ ⚠️ **不能**当忠实复现（未全量构建）⇒ OFF 的**权威**验证 = 推送后的 CI OFF job。
   - ⚠️ 两条教训：① **后台跑护栏期间 MUST NOT 编辑该脚本**（bash 惰性读 ⇒ 结果作废）；
     ② `kill` 的 SIGTERM **杀不掉**它（`trap` 只清临时目录**不退出** ⇒ §5 ⑥ 记录的既有缺陷）⇒ 必须 `kill -9`；
     ③ 别用 `pkill -f <脚本名>`（会匹配到自己的命令行 ⇒ 把自己的 shell 一起杀）⇒ 用显式 PID。
2. `git add` **逐路径** → `git commit -F <msgfile>`（**单独成段 · `shell` 不传 `workdir`**）→
   **`git push`（等用户确认）**。
3. ~~CI 全绿后：切 **verifier** 补 AC5~~ ⇒ ⇒ **✅ 已完成**（2026-12-04）：最终 run `47278165659`
   （`82d6fceb`）**整轮 success** ⇒ 切 verifier 出 **轮 2** 报告：AC5「部分通过」→ **PASS**
   （+ 处置表补 ⑤⑥⑦ 三行 + 诚实更正「57 个 step 本地全绿」那句 + 登记表 20→23 行）⇒ 提交 `e31e1758`。
4. ~~切回 **builder** 归档~~ ⇒ ⇒ **✅ 已完成**（2026-12-04）：`verify_openspec_delta.sh` 绿 →
   `openspec archive -y guard-ci-red-debt-2026-12`（**未**用 `--skip-specs` ⇒ 3 个 spec 已合并）→
   `rddf archive-sync` → 勾 **T0.2 / T5.5 / T5.6**（T0.2 是账面遗漏：Q1/Q2 在 g1/g3 内已定案）+
   回填 `.rddf/improvements/guard-ci-red-debt-2026-12.md`（`状态: implemented` + `残余:`）+
   母 improvement 的 `进度:` + roadmap C-D2 两行。

**✅ 已处置（g5 ⑨ · 用户裁决 = A）**：Debug leg 的 `Verify example test wiring` 实测 **~3 h**
（C3 **串行**重跑整套 = 与同 job 的 `Run tests` **纯重复**）⇒ ⇒ **只给主 step 加
`if: matrix.build_type == 'Release'`** ⇒ ⇒ 每轮 CI 省 **~3 h**（Debug leg 4.5 h → 1.5 h）。
⚠️ **不整 leg 移除**的原因：Release 定义 `-O2 -DNDEBUG`（`CMakeLists.txt:160`）⇒
**55 个 `assert()` 被编译掉**；Debug（`-g -O0`）才执行 ⇒ 仓内已有「被 NDEBUG 掩盖」的缺陷先例
（`include/axi4/axi4_lite_matrix.h:250-254` · 修复 `63831536`）⇒ Debug 的 `Run tests` **MUST 保留**。
⚠️ 代价（已登记）：Debug 下「日志含 error/fatal」不再由 C3 检（exit 码仍由 `Run tests` 覆盖）。
⚠️ **AC5 的判据 = 整轮 run 全绿**（Release leg 的 C3 + Debug leg 的 `Run tests` 都要绿）。

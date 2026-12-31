# 架构面审稿：`ch-verif-stream-family-2026-12`（ADR-105 边界流族 · 归档前）

- **审查者**：`critic` subagent（第 **1** 轮 / 上限 2）· sessionID `ses_d348af3a6ffeMwcOW9RVgg4420`
- **日期**：2026-12-31 · **对象**：工作区未提交改动（tracked 21 文件 + 16 个新文件；基线 HEAD `5147a624`）
- **review_profile**：`build`
- **结论原文**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**
- **待 architect 清单**：`.rddf/checks/architect-decisions-pending-2026-12-31.md`（A-1 / A-2 / A-3）

## 1. BLOCKER

无。

critic 核对通过的面（摘要）：

- **spec delta ↔ 实现**：`req-stream-roles` / `req-stream-oracle` / `req-stream-control` 的 MUST
  （三叶 traits · 三维度 static_assert 固定 token · 通道句柄记分板 · 六 token 两两不包含 ·
  L1/L2 两层 · drain+quiescence 后判笔数 · `max_cycles` 具名超时 · 复位豁免保持 ·
  unexpected 先于 idle）逐条对上实现与 5 个双后端判据用例（含 R-1..R-6）；调度载体只走
  `MemMappedScheduler::step_once()`，未新建第二套 tick 循环。
- **裁决 C**：`build_port_access_table`（只跳后代宽 `type_output`）与
  `emit_sim_main_postlude`（`is_wide_descendant_port` 三处 case 同口径跳过）判据同源；
  顶层宽端口仍拒（`WideSignalRejection` 不回归）；`dual_backend_fixture.h` 同口径镜像；
  AGENTS.md / `verilator_backend.h` 描述已同步。
- **护栏 / 台账 / 锚点**：五计数锚点自洽（PAIR +18 = 1+2+8+5+2 · CTEST +10 = 5 dual + 3 负例 +
  1 正例 + 1 自测）· `ci.yml` coverage 两步 + 5 EXPECT 下界 + 实跑 step 闭环 ·
  C1 尖括号收紧 10 条投毒 + 正例 · C3 禁表有负例 · ⑤ 词法禁项 18 条投毒各有宿主。

## 2. SHOULD_FIX（3 条 · 记录后放行）

1. **复位清在途期望口径三处不一致**（ADR-105:127 / 契约 §10 / 实现）：
   实现 `notify_reset()` 只清 BFM 在途激励队列，`StreamScoreboard` 期望**不**被复位清
   （且 `fetchdata` 测试依赖「期望跨复位存活」）；`StreamConsumer::notify_reset` 注释
   「期望队列由记分板侧清」与事实相反。
   - **已修**：`StreamConsumer::notify_reset` 注释改为「`StreamScoreboard` 期望不由复位清」。
   - **未做（记 notes）**：ADR-105:127 / 契约 §10 措辞收窄需改已签批 ADR 正文
     ⇒ 留给 architect（本会话不单方面改已签批 ADR 的决策内容）。
   - 影响：中段复位残留期望 ⇒ `finalize()` 抛 `stream-count` 为**预期行为**（已在注释写明）。
2. **`StreamConsumer::idle()` 语义错误**（原 `return observed_.empty();` ⇒ 交付过 ≥1 笔后永久
   非 idle ⇒ `MemMappedScheduler::run()`/`all_idle()` 在流族场景假超时）。
   - **已修**：`idle()` 恒 `true`（消费者无在途事务概念）；注释同步。重建 + 流族双后端 5 目标复跑 PASS。
3. **裁决 C 未落 ADR-035 dated Amends**（后端 standing 契约变更史断在 ADR 链上）。
   - **未做（记 notes）**：需改已签批 ADR-035 ⇒ 留给 architect / 用户裁决；当前出处 =
     change `design.md §13` + AGENTS.md + `verilator_backend.h` 注释。

## 3. NITS（2 条）

1. `.rddf/checks/guard-reachability.md` 两行 ANSI 转义（render 控制台输出被捕获）——
   **已修**：删 2 行（`── R0：…` 标题行 + `\x1b` 行）⇒ `verify_guard_reachability` rc=0。
2. `expect_compile_failure.cmake` ④ 的 `no type named` 排除词较宽（只会更早红，无恒绿风险）
   —— 记录，不修。

## 4. 验证（critic 建议 · 收尾核对）

- 全量 ctest 收尾后核对 `/tmp/opencode/ctest_full.log`：5 个 `test_ch_verif_stream_*` 双后端 target
  （`verilator=RAN`）+ 3 编译负例 + 正例对照 + `test_ch_verif_stream_diag_selftest` 均 PASS。
- 裁决 C 双向判据：`ctest -R test_verilator_backend` · `WideSignalRejection` 仍拒。
- `verify_ch_verif_coverage.sh` / `--self-test` · `verify_ch_verif_no_forbidden_dep.sh --self-test` ·
  `verify_ch_verif_oracle_whitelist.sh --self-test` 独立复跑 rc=0。
- ✅ 已补（2026-12-31）：「根组件自有 >64 位 `ch_out`」子形态回归用例 =
  `tests/test_verilator_backend.cpp` 的 `TEST_CASE("VerilatorBackend - WideSignalRejection
  (root-component-owned port)")`（`try_initialize` ⇒ `PortBitwidthOverflow`）；
  既有 `WideSignalRejection` 仍覆盖无归属节点形态。

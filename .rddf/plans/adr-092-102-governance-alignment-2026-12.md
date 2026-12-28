# adr-092-102-governance-alignment-2026-12 Implementation Plan

> **纯簿记 change**：实施面（13 篇 ADR 文档 + 主审账本 + 审稿记录追加）已由 architect 会话交付并提交 `34f223ad`（33 文件 / +1597 −137）；本 change 只做 builder 侧簿记（change 工件落盘 / AC 取证复核 / 闭环），零代码改动。

**Goal:** 把已交付的「ADR-092~102 治理对齐批」纳入 openspec change 生命周期，核对 7 条 AC 并留痕。

**Architecture:** 零代码改动（不改 `include/**` / `src/**` / `tests/**` / `scripts/**`）；只读核对文档面交付 + 护栏实跑证据；不新增 capability / 测试 / 护栏。

**Tech Stack:** bash 护栏 + git 只读核验。

---

### Task 1 (A1–A5): 核验 architect 交付面（commit `34f223ad`）

**Files:**

- [x] Step 1: 核对 `git show --stat 34f223ad` = 33 文件（13 ADR + 5 improvement/索引 + 15 review）
- [x] Step 2: 核对 13 篇 ADR 的 99 条顶格 checkbox = 89 勾 / 10 未勾（6 条带三态原因）；94 条既有判据 86 勾 / 8 未勾
- [x] Step 3: 核对元数据回填（关联 change / AC 映射字段行）+ A3④ 残留校验（6 旧路径串 × 9 文件 = 0 命中）

### Task 2 (A6–A7): 核对审稿记录与护栏

**Files:**

- [x] Step 1: 核对 oracle 第 6 轮处置（账本 §6.2）+ critic 第 1 轮结论（账本 §8）在位
- [x] Step 2: 核对 13 篇 ADR 既有 `.rddf/reviews/ADR-*.md` 末尾已追加本批复审结论（既有行零删改）
- [x] Step 3: 复跑护栏 `verify_docs_links` / `verify_agents_size` / `verify_guard_reachability` / `verify_examples_rtl_sim_coverage` 全绿

### Task 3 (簿记收口): AC / tasks 勾选与状态落盘

**Files:**
- Modify: `openspec/changes/adr-092-102-governance-alignment-2026-12/proposal.md`
- Modify: `openspec/changes/adr-092-102-governance-alignment-2026-12/tasks.md`

- [x] Step 1: `proposal.md` 7 条 AC 勾选（逐条对应 Task 1/2 证据）
- [x] Step 2: `tasks.md` 勾选 + improvement 的 A1–A7 勾选
- [x] Step 3: change 状态落盘（execution completed → review → archive）

---
name: guard-ci-red-debt-2026-12
priority: P0
source: C-B5a 收口时登记的预存红 ①–④ + CI main 全红 + 一条空转护栏
phase: phase-6
category: tooling
type: feature
状态依据: >-
  2026-12-04 归档 + verifier **轮 2** 判定 **AC1–AC7 全 PASS** ⇒ change 已归档
  `openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/`（tasks 全勾 · 3 个 spec 已合并）；
  前置 CI run `47278165659`（`82d6fceb`）= **整轮 success**；验收报告
  `.rddf/reviews/guard-ci-red-debt-2026-12-verify.md`（轮次 2/3 · **无返工**）
状态: implemented
残余: >-
  范围外、已记录未做（均不属本 change 的判据面）：① ci.yml 的 ccache 缓存路径失效
  （`~/.ccache` vs ccache 4.x 的 `~/.cache/ccache` ⇒ 缓存从未保存 ⇒ 每轮冷编译）⇒ **已于
  2026-12-04 归档后独立落地**（两处 `path` 修正 + `Show ccache stats` step）② 247 个 test target
  各自编译 `catch_amalgamated.cpp` ③ Debug 的 official suite 4 条 1793–2248 s/条 ④ C3 串行跑
  （可并行化）⇒ ②③④ 为候选项，未立项
created_at: 2026-12-03
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: 预存红 / **空转护栏** / CI `main` 全红的收口

- **Date drafted**: 2026-12-03
- **Drafted by**: planner（build agent 代执行）
- **Status**: 🟢 **已完成并归档**（roadmap **C-D2** · 归档
  `openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/` · verifier **AC1–AC7 全 PASS**）
- **来源**: C-B5a 收口时的实测登记（`tasks.md §6` ①–④）+ CI 观察（最近 5 次 run 全 failure）

## 1. Why (背景与动机)

- **④ 是假绿**（最危险）：`update_test_count_anchors.sh --check` 只认**标量**锚点，而仓内锚点是
  **分组**形态 ⇒ ⇒ 五个锚点全「跳过」且**以绿退出** ⇒ ⇒ 而它被多份验收报告当**证据**引用。
- **①–③ 是真红**：命名债 5 条 · 分析器对 raw string 不稳健（`test_rv32i_soc_dual_parity` 14≠15 ⇒
  该文件后半段用例**没被检查**）· 运行时护栏把「慢」当「失败」（CI 上也红：`PASS 29 / FAIL 1`）。
- **⑤ 是门不可用**：CI `main` 全红 ⇒ ⇒ 任何新提交都在红 CI 上 ⇒ ⇒ 无法用 CI 当门。

⇒ ⇒ **决策前置 = `docs/adr/ADR-085-runtime-guard-budget-and-timeout-semantics.md`**（**Accepted**
2026-12-03 · 用户裁决「预算不足 ⇒ **优化用例**，不是抬预算」⇒ ⇒ **D1–D5** 是本 change 的口径来源）。

## 2. What Changes (变更范围)

④ 锚点护栏改 **fail-closed**（认得分组形态；认不到 ⇒ 判红）+ 投毒自证 · ② 分析器对 raw string
稳健 + fixture · ① 命名债（改名 或 登记，附根因 + 失效条件）· ③ 运行时预算口径（**超时 ≠ 失败**
只改**报告类目**；**门内仍判红**；处置顺序 = 优化 → 登记抬预算 → known-failing；复核期
fail-closed；预算按**构建配置**分别定值）· ⑤ CI **三条**失败原因逐条处置.

## 3. Acceptance (验收标准)

AC1 = ④ fail-closed（分组形态下实际比较 + 投毒自证必红）· AC2 = ② 分析器稳健（计数 ==
分析器字面用例数 + fixture）· AC3 = ① 命名债零残留 · AC4 = ③ 预算口径（= ADR-085 D1–D4 · 含登记
**载体路径**）· AC5 = ⑤ CI 三条原因逐条结论（Debug 9 条 TIMEOUT / examples-runtime 30 s /
address-map guard 20 违规）· AC6 = 零回归（每个被改护栏的 `--self-test` 绿）· AC7 = 治理面 +
遗留清扫。

## 4. Capabilities (能力面)

`roadmap-bookkeeping-consistency`（ADDED：锚点护栏 MUST fail-closed）· `example-assertion-quality`
（ADDED：逐用例扫描 MUST 对 raw string 稳健且计数一致）· `example-runtime-coverage`（⚠️ **MODIFIED
待办**：其现有 Scenario 的「超时**记为失败**」与 ADR-085 D1 的标题**字面相反** ⇒ ⇒ 措辞 MUST 由
本 change 的 spec delta 同步 = ADR-085 **V12** ⇒ ⇒ MODIFIED MUST 逐字完整重述该 Requirement
（指南规则 3）⇒ ⇒ **实施期**写）。

## 5. Impact (影响面)

**只动护栏 / 登记面 / CI 配置** ⇒ 产品行为零变更 ⇒ ⇒ 判据语义 MUST NOT 被放松（ADR-085 D3）⇒ ⇒
「优化用例」⇒ ⇒ **期望值 / 观察窗要重算** ⇒ ⇒ 工作量落在判据作者身上 ⇒ ⇒ 收口时 MUST 实跑
「变异仍必红」+ 逐条核「判据强度未降」。

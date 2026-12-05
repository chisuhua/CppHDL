---
name: guard-tmpdir-and-archive-preflight-2026-12
priority: P2
source: >-
  change `ci-runtime-u2404-2026-12` 验收时发现：① 守卫脚本的 `${TMPDIR:-/tmp/opencode}`
  默认值在 runner 上会 `mktemp` 失败（verifier 报告 §F）② 归档后才生效的护栏
  `verify_public_api_visibility.sh` R1 在归档那一刻才第一次被检查（同批 CI 红一次）
phase: phase-6
category: tooling
type: feature
状态: draft
状态依据: >-
  2026-12-05 由 builder 代登记（**未过 planner 的 metis 轮**）。触发 = 同一批验收里
  「环境默认值」与「归档后才生效的判据」各咬了一次 ⇒ 两次都是可避免的往返
created_at: 2026-12-05
evidence: probe:scripts/verify_flat_rtl_emit.sh
---

# Improvement: 守卫脚本的环境默认值 + 归档前预检

- **Date drafted**: 2026-12-05
- **Drafted by**: builder（代 planner 登记 · 待 planner 走 metis）
- **Status**: 📝 **draft**
- **来源**: change `ci-runtime-u2404-2026-12` 的验收（`.rddf/reviews/ci-runtime-u2404-2026-12-verify.md`
  §F/§G + 归档后 CI run `47488901459` 红）

## 1. Why (背景与动机)

**① 环境默认值（可移植性）**

- `scripts/` 里 **46 处** 出现 `/tmp/opencode`，其中多处是
  `mktemp -d "${TMPDIR:-/tmp/opencode}/<name>.XXXXXX"`（`verify_flat_rtl_emit.sh:68`、
  `verify_guard_reachability.sh:83`、`verify_examples_rtl_sim_coverage.sh:183`、
  `verify_input_port_additions.sh:113` …）。
- `/tmp/opencode` 是**开发机**的临时目录约定（`~/.config/opencode/AGENTS.md`），
  CI runner 上不存在 ⇒ `mktemp` 直接失败。
- 为什么 `build-and-test` 一直没炸：同 job 里 `verify_address_map_single_truth.sh:72-73`
  会 `mkdir -p /tmp/opencode` 当**副作用** ⇒ **隐藏的顺序耦合**（换个 job / 换个顺序就炸）。
  实证：`nightly-verilator` 没有这个先行者 ⇒ `Verify flat RTL emit products` exit 2。
- 本次的处置是 **CI 层兜底**（`ci.yml` 顶层 `TMPDIR: /tmp`）⇒ 脚本**自身仍然脆**：
  任何不经 `ci.yml` 的调用（本地新机器、别的 CI、容器）照样失败。
- 另有**硬编码**形态不受 `TMPDIR` 保护：`verify_chlib_naming_honesty.sh:97`
  写 `/tmp/opencode/chlib_naming_honesty.fails` ⇒ 该护栏一旦进 `nightly-verilator` 就红。

**② 归档前预检（流程机械化）**

- `verify_public_api_visibility.sh` 的 **R1** 要求「**已归档** change 的某个 `.md` 里有非空
  `## 用户可见变更` 段」。它只扫 `openspec/changes/archive/**` ⇒ **归档前恒绿**。
- 实证：change 归档（`91265702`）后 CI 立刻红（run `47488901459`，两腿都红），
  修法只是补一段文档（`a73b2a9e`）⇒ 一次**完全可避免**的往返（~18 min + 一轮人工定位）。
- 根因不是「忘了写」，而是**判据的生效时机**在归档之后，而归档前没有对应预检。

## 2. What Changes (变更范围)

**① 脚本侧（逐个审，不批量 sed）**

- 把 `mktemp -d "${TMPDIR:-/tmp/opencode}/..."` 的默认基目录改为 `${TMPDIR:-/tmp}`
  （或在 `mktemp` 前 `mkdir -p` 基目录）—— **逐个脚本**判断语义：
  有些变量是 `WORK_ROOT`（父目录语义）而不是 `mktemp` 的父目录，不能一把梭。
- `verify_chlib_naming_honesty.sh:97` 的硬编码路径改走同一变量。
- 保留 `/tmp/opencode` 作为**显式**可选值（`RDDF_TMP_BASE` 之类），但**不再作默认**。

**② 归档前预检**

- 在 `docs/developer_guide/openspec-specs-guide.md` 的归档 checklist 里加一条
  「归档后必跑 `scripts/verify_public_api_visibility.sh`」；**更根本**的做法 =
  把该检查并进一个 `archive-preflight` 入口（与 `verify_openspec_delta.sh` 同级），
  使「缺 `## 用户可见变更`」在**归档前**就红。

## 3. Acceptance (验收标准)

- [ ] **AC1** `grep -rn 'TMPDIR:-/tmp/opencode' scripts/` == **0**（逐个替换，语义不变）
- [ ] **AC2** 在「`TMPDIR` 未设 **且** `/tmp/opencode` 不存在」的环境下，受影响的每个脚本
      都能正常创建临时目录（可判据：`env -i PATH=… unshare` 或容器里跑一遍；至少覆盖
      `verify_flat_rtl_emit` / `verify_guard_reachability` / `verify_examples_rtl_sim`）
- [ ] **AC3** `verify_chlib_naming_honesty.sh` 不再硬编码 `/tmp/opencode`
- [ ] **AC4** 存在归档前预检（脚本或 checklist 条目 + 机械判据），能在**归档前**发现
      「缺 `## 用户可见变更`」；且有**判别力自证**（投毒 ⇒ 必红 ⇒ 还原复绿）
- [ ] **AC5** 既有护栏（`scripts/verify_*.sh` 全量 + `--self-test`）不回归

## 4. Capabilities (能力面)

- `guard-runtime-portability`：守卫脚本不依赖调用方的临时目录约定
- `archive-preflight`：归档前的机械门（与归档后的 R1 互补，不是替代）

## 5. Impact (影响面)

- **改动面**：`scripts/**`（临时目录基目录）+ 一份开发者指南；**零产品代码 / 零测试源**
- **风险**：低 —— 只改默认基目录，路径语义不变；`/tmp` 在 Linux 上恒可写
- **收益**：消除「换个 job/机器就炸」的隐藏顺序耦合；把一次 ~18 min 的 CI 往返前移到本地
- **不做的话**：`ci.yml` 的 `TMPDIR` 兜底会一直掩盖脚本的脆弱性（本次就是这样被掩盖的）

---
name: rv32i-tcm-slave-cache-port-cleanup-2026-12
priority: P1
source: C-B5a 的 design.md §9.1 R1/R2/R3（库层既有缺陷 · 改路径前后同型）
phase: phase-6
category: framework
type: feature
状态依据: 立项于 2026-12-03（用户指令「对剩余任务进行立项」）⇒ ⇒ **未开工**；change = `openspec/changes/rv32i-tcm-slave-cache-port-cleanup-2026-12/`
状态: "✅ **已完成并归档**（2026-12-05 归档） · 原记录：proposed"
created_at: 2026-12-03
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: TCM 从口与 D-L1 的**死端口 / 并发窗口**收口

- **Date drafted**: 2026-12-03
- **Drafted by**: planner（build agent 代执行）
- **Status**: 🟡 **已立项 · 未开工**（roadmap **C-B8**）
- **来源**: C-B5a 归档时登记的库层残差 R1/R2/R3（`design.md §9.1`）

## 1. Why (背景与动机)

三条的共同形状 = **「契约面上存在、语义上不存在」**：

- **R1（行为缺陷）**：`TcmAxiSlave` 的 AR/W 并发窗口 ⇒ 一笔 AR 落在「AW 已握手、W beat 未到」的
  窗口 ⇒ `r_active` 置位 ⇒ 后续 W beat 被 `!r_active` 门控**全部丢弃** ⇒ **从口永久卡死**（无报错）
  ⇒ ⚠️ C-B5a 的 U7 在 SoC 端到端**测不到** ⇒ ⇒ MUST 用**库层级构造**来测。
- **R2（死输入）**：`tcm_ready` 声明了但**零读取点** ⇒ 「装载期 AXI 写被背压」这个机制**不成立**。
- **R3（死端口）**：`DCacheSync` 的 `b_resp`/`b_valid`/`b_ready`（write-through ⇒ B 在核边界被丢弃）。

⇒ ⇒ 这正是 Zero-Debt「死代码不留」的判定面，且 R2/R3 属**公开 API** ⇒ ⇒ MUST 走移除登记。

## 2. What Changes (变更范围)

R1 修复（推荐 `ar_ready` 补 `!w_active` ⇒ 保单端口语义）+ **库层级**回归判据 + 变异必红 ·
R2/R3 **移除** + 移除登记 + 机械探针 + CHANGELOG + 棘轮锚点重算 ⇒ ⇒ 登记形态**沿用 C-B5a a3 批的
先例**（`public-api-surface.md` + `public-api-removals.tsv` + `verify_public_api_visibility.sh` 两锚点）。

## 3. Acceptance (验收标准)

AC1 = 库层级用例构造「AW 已握手 · W beat 未到」窗口并发 AR ⇒ ⇒ W beat **不丢** + 从口**不死锁**
· AC2 = 还原缺陷形态 MUST 转红 ⇒ ⇒ 还原 + 重建 ⇒ 复绿 · AC3/R2 = 移除 + 登记 + 探针 + 锚点重算
· AC4/R3 = 同上 + **核端口面 MUST 逐字不变（117）** · AC5 = 零回归（既有判据逐字仍绿 + 双后端锚点
逐字不变）· AC6 = 治理面 + 遗留清扫。

## 4. Capabilities (能力面)

`axi-slave-conformance`（ADDED：MUST NOT 在写数据在途时接受读地址 + 端口面 MUST NOT 存在无效果的
输入）· `rv32i-dcache-timing`（ADDED：write-through 的 D-L1 MUST NOT 暴露永不兑现的写响应通道 +
**核端口面逐字不变**）。

## 5. Impact (影响面)

**核端口面 117 不变**（B 通道在核边界被丢弃 ⇒ 不是核端口）· mini 线零回归 · 下游若连了
`tcm_ready` ⇒ ⇒ 删除是**零行为变化**（它当前无效果）⇒ ⇒ 迁移指引 MUST 写进 CHANGELOG。

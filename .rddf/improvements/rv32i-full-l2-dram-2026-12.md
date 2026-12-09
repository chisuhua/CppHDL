---
name: rv32i-full-l2-dram-2026-12
priority: P1
source: C-B5a 归档（2026-12-03）后的残余①（C-B5b = L2 + DRAM · 用户裁决 2026-12-02）
phase: phase-6
category: framework
type: feature
状态依据: 立项于 2026-12-03（用户指令「对剩余任务进行立项」）⇒ ⇒ **未开工**；change = `openspec/changes/rv32i-full-l2-dram-2026-12/`
状态: "✅ **已完成并归档**（2026-12-07 归档） · 原记录：proposed"
created_at: 2026-12-03
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: full 线把 **L2 + DRAM** 接到 SoC 级互连（= C-B5b）

- **Date drafted**: 2026-12-03
- **Drafted by**: planner（build agent 代执行）
- **Status**: ✅ **已归档（2026-12-07 · roadmap C-B6）** ⇒ `openspec/changes/archive/2026-12-07-rv32i-full-l2-dram-2026-12/`（b1–b4 四批 · 验收轮次 3 PASS（builder 自查）· spec +5）
- **来源**: C-B5a 归档后的残余① + 用户 2026-12-02 裁决（「C-B5 拆两批 · C-B5b = L2 + DRAM · L2 =
  write-through · DRAM = 可编程数组」）

## 1. Why (背景与动机)

C-B5a 已把 full 互连 + 窗口表落位，但 **s2 / s3 仍是 tie 0 的预留口** ⇒ ⇒ 「可换内存」只到
**挂点**、没有真设备 ⇒ ⇒ full 线与 mini 线的差别仍只剩「TCM vs TCM」⇒ ⇒ ADR-078 **D5**（多级缓存
· L2 置于 SoC 层 + DRAM）只完成**前半**。

⇒ 本 improvement 的价值 = 把「**核纯化**换来的能力」（换内存只改 SoC 侧）真正兑现。

## 2. What Changes (变更范围)

库层地址表扩 **L2 段 / DRAM 段**（单一真相）· SoC 级 **L2**（互连 s2 · write-through · 无 dirty
line ⇒ 不需要一致性协议）· SoC 级 **DRAM**（互连 s3 · 可编程数组）· 窗口表扩段（段下标 == 从口下标
⇒ 既有段下标 MUST NOT 移动）· **核零改动**（硬前提）。

## 3. Acceptance (验收标准)

AC0 = **Q1 的裁决归属 architect**（DRAM 初值装载通道 ⇒ 若触碰 ADR-077 D3 / ADR-084 Q0 ⇒ 交
architect）· AC1 地址表单一真相（既有段逐字不变）· AC2 窗口表段下标 == 从口下标 · AC3 L2
write-through（写必达下一级 + 无 dirty 位）· AC4 DRAM 可编程（装载值读回同值 + 未装载处读回确定值）
· AC5 路由（s2/s3 + 未映射仍 DECERR + ID 回显）· AC6 等价性（既有判据逐字未变 + 新期望值手推）
· AC7 mini 零回归 · AC8 治理面 + 遗留清扫。

## 4. Capabilities (能力面)

新增/修改的 capability：`rv32i-full-memory-bus`（ADDED：L2/DRAM 挂点 + write-through + 地址段派生）
· `axi-interconnect-routing`（ADDED：扩段时段下标不得移动 + 「在表里但无设备」≠ DECERR）。

## 5. Impact (影响面)

**核零改动**（端口面 117 不变）· SoC 根端口面仍 9 · mini 线零回归 · ADR-078 **D5** 的后半闭合 ⇒ ⇒
**残余**：C-B5b 闭合后，ADR-078 D11 的 addendum 已由 A1 闭（目标 = I-TCM 锁死）。

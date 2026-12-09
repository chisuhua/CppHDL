---
name: rv32i-full-interconnect-parity-2026-12
priority: P1
source: C-B5a 归档（2026-12-03）后的残余③（互连路由在 Verilog 侧无判据）
phase: phase-6
category: framework
type: feature
状态依据: 立项于 2026-12-03（用户指令「对剩余任务进行立项」）⇒ ⇒ **未开工**；change = `openspec/changes/rv32i-full-interconnect-parity-2026-12/`
状态: "✅ **已完成并归档**（2026-12-06 归档） · 原记录：proposed"
created_at: 2026-12-03
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: full 互连路由的**产物面**等价判据

- **Date drafted**: 2026-12-03
- **Drafted by**: planner（build agent 代执行）
- **Status**: 🟡 **已立项 · 未开工**（roadmap **C-B7**）
- **来源**: C-B5a 归档时的已知判据缺口（「互连路由在 Verilog 侧是否等价 = 目前无判据」· 登记于母
  improvement 残余③ + 决策请求 §6）⇒ ⇒ full 线 `VERILATOR_E2E_TOTAL=0` · dual parity = 0

## 1. Why (背景与动机)

C-B5a 把「地址落到哪个从口」变成**产品行为**，并给了**互连层**判据（U1–U6 · test-only 探针 +
**仅解释器后端**）⇒ ⇒ 产物侧**零对照**。而仓内纪律明确：**「两后端一致」不能当正确性证据**
（同源 C++ ⇒ 同构缺陷两后端一致地错）⇒ ⇒ 本 improvement 不是去补一个 parity「证明正确」，而是把
**产物面的路由行为也纳入判据**（可观测 + 可手推 + 可变异转红）。

⚠️ 缺口须先**重新界定**（否则重复造已有物）：库层互连件**已有**双后端覆盖 ⇒ ⇒ 本批只做
**装配层 + 产物级**两层。

## 2. What Changes (变更范围)

三层覆盖盘点（库层 / 装配层 / 产物级）· 给装配层路由加**产物面**判据（逐拍等价 + **手推绝对期望**）
· 变异自证（窗口表 base 错开 / 段序错位 ⇒ 必红）· 层次化产物形态同样覆盖（若 Q2 选「两者都要」）。

## 3. Acceptance (验收标准)

AC0 = **Q1 的裁决归属 architect**（可观测手段 ⇒ 若需加根端口观测口 ⇒ 触 ADR-077 D3）· AC1 缺口
盘点（**MUST NOT** 新建与库层同型用例）· AC2 可观测性（**MUST NOT** 改根端口面 9 · 依据 =
ADR-077 dated addendum）· AC3 产物面逐拍等价（一命中 + 一未映射）· AC4 手推期望（禁以 parity 当
证据）· AC5 判别力（变异必红）· AC6 零回归 · AC7 治理面（锚点重算）。

## 4. Capabilities (能力面)

`dual-backend-test-coverage`（ADDED：full 线的互连路由 MUST 有双后端等价判据 + 库层已有覆盖时 MUST
NOT 重复造）· `axi-interconnect-routing`（ADDED：路由判据 MUST 覆盖未映射语义且与已映射可判别）。

## 5. Impact (影响面)

**只加判据** ⇒ 产品面零变更 ⇒ 迁移 = 无 ⇒ 唯一可观测变化 = 双后端覆盖登记（锚点会变 ⇒ ⇒ CHANGELOG）。
⚠️ 判据 MUST NOT 依赖 ADR-077 残余项（full 线 SoC 根的 `kind` 归属待裁决）⇒ ⇒ 只依赖**窗口表语义**。

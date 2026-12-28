---
id: objective-interconnect-sequence-gate
status: active
created: 2026-12-28
last_revised: 2026-12-28
review_by: 2027-03-28
owner: rdd-planner
priority: P1
manual_deps: []
supersedes: null
theme: ADR-101 V9 顺序门控载体：ch-stream → fabric V6 绿 → legacy 移除 change → noc 集成验收
---

# Objective: objective-interconnect-sequence-gate

## 1. 驱动诊断（Why now）
ADR-101 §5 **V9 顺序门控**要求门控落 `.rddf/roadmap/objectives/` 或 change 依赖声明；至 2026-12-28 实测该目录
4 个文件对 `fabric` / `legacy` / `V6` **0 命中** ⇒ 门控只留在 fabric 自身归档的 `design.md` ⇒
**legacy 移除侧尚无对应 change 依赖声明** ⇒ V9 未满足（见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`
§7.4 / §8.2）。本 objective 即该门控在 `.rddf/roadmap/objectives/` 的载体。

## 2. 目标愿景 + 完成判据
- **门控链（顺序 · 任一前序未满足 ⇒ 后序不得开工）**：
  `ch-stream`（ADR-100 已签批）→ `fabric`（**V6 绿**）→ legacy 移除 change → `noc`
  （**ADR-102 签批后**；⚠ 2026-12-26 订正：`fabric V6 绿` + `legacy 移除` 是 **noc 集成验收**前置，
  router 单元实现前置仅 = ADR-102 签批）。
- **完成判据（done-when）**：
  - [x] `ch-stream`：ADR-100 Accepted（2026-12-25）· change `stream-component-library-2026-12` 已归档
  - [x] `fabric`：change `fabric-assembly-layer` 已归档 · **V6 证据表**落 `openspec/changes/archive/2026-12-27-fabric-assembly-layer/design.md`
        的 `## V6 证据表` 小节 + `.rddf/reviews/fabric-assembly-layer-verify.md`（M1–M6 变异自证）
  - [ ] legacy 移除 change：**未立项**（ADR-094 §7 G5 就绪矩阵 · 复审目标日 2027-06-30）
  - [x] `noc`（router 单元实现）：change `noc-routing-layer` 已归档（ADR-102 签批后开工）
  - [ ] noc 集成验收：前置 = `fabric V6 绿`（已满足）+ `legacy 移除`（未完成）⇒ 未开始
- **Go / No-Go**：未勾项全满足 ⇒ 转 `completed`；任一前序未满足而启动后序 ⇒ 违序（回退至前序，不得开工）。
  ⚠️ 各环前置以 §2 的 2026-12-26 订正映射为准（router 单元实现仅看 ADR-102 签批；`fabric V6 绿` + `legacy 移除` 仅门控 noc 集成验收）。

## 3. 架构依据
- ADR-101 `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` §5 V9（顺序门控）· V6/V7 · §2.4
- ADR-102 `docs/adr/ADR-102-noc-routing-layer.md` §1.1 dated 修订（V9 降为集成验收门）· V14（门控与夹具）
- ADR-094 `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md` §7 G5（就绪矩阵 / 移除窗口 · 复审目标日 2027-06-30）
- `openspec/changes/archive/2026-12-27-fabric-assembly-layer/design.md` `## V6 证据表` · `.rddf/reviews/fabric-assembly-layer-verify.md`

## 5. 反例
- 不要在 `legacy 移除 change` 立项前把 noc 集成验收当作前置已满足
- 不要把「本 ADR 三类继任者验证通过」写成「ADR-094 §7 G5 四行全部就绪」（G5 只有 #4 对应 ADR-101）
- 不要以「顺序门控」为名追加实现义务（继任者/行为判据分别在 ADR-101 V6/V7 · ADR-102 · ADR-094 §7）

## 9. 目标依赖与 Decision Gate
### 9.1 前置 objective 依赖
无（本 objective 自身即门控载体）

### 9.2 Go / No-Go Decision Gate
- **Go 判据**：§2 未勾项全部满足 ⇒ 转 `completed`
- **No-Go 判据**：任一前序未满足而启动后序 ⇒ 停后序并回前序
- ⚠️ 各环前置以 §2 的 2026-12-26 订正映射为准（router 单元实现仅看 ADR-102 签批；`fabric V6 绿` + `legacy 移除` 仅门控 noc 集成验收）

### 9.3 跨 objective 影响
无（独立门控载体；不替换 ADR-101 V6/V7 或 ADR-094 §7 G5 的就绪判据）

## 10. next_sprint_candidates
- 按 ADR-094 §7 G5 就绪矩阵逐行检查并立项 `legacy 移除 change`（复审目标日 2027-06-30）
- fabric PacketChannel 批次回填 noc 本地口 ⇄ fabric 集成验收判据（ADR-102 V14）

## 11. 跟踪台账（append-only）
| Sprint | kind | 内容 | Decision/调整 | 原因 |
|--------|------|------|---------------|------|
| sprint-2026-12 | sprint-review | objective 创建（ADR-101 V9 门控载体落地 · 2026-12-28 治理批） | 激活 | V9 的「门控落 `.rddf/roadmap/objectives/`」缺口（`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §8.2） |

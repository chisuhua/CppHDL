# Proposal: 主 spec `axi-interconnect-routing` 的适用对象补 `AxiLiteCrossbar`

> **载体型 change**（`skip_specs: true` ⇒ **零 Requirement 改动**）· 通道 =
> `docs/developer_guide/openspec-specs-guide.md` §「`## Purpose` 的修改通道（**只能归档后手工写**）」
> （先例 = `ADR-072` §6 ⑨ + commit `1952ba5` · change `openspec-purpose-placeholders-2026-11`）
> **母 change**：`axi-interconnect-window-overlap-guard-2026-11`（已归档于
> `openspec/changes/archive/2026-11-30-axi-interconnect-window-overlap-guard-2026-11/`）
> **follow-up 登记**：`.rddf/checks/openspec-spec-debt.tsv` 的 `obs O8`（capability
> `axi-interconnect-routing` · owner = planner · trigger = 母 change 归档后）

## Why

**主 spec 的「适用对象」只列了两个互连组件，漏掉了第三个 —— `AxiLiteCrossbar`（既有遗漏）。**

1. **事实**：`openspec/specs/axi-interconnect-routing/spec.md` 的 `## Purpose` 写「适用对象：
   `AxiInterconnect4x4` · `AxiLiteMatrix2x2`」⇒ ⇒ **`AxiLiteCrossbar`（AXI4-Lite N×M 互联，
   SoC 层已实际使用）不在规范的适用对象内**。
2. **为什么是缺陷而不是无害**：该 capability 现在管辖**窗口表两两不重叠**等**编译期契约**
   （母 change 归档后新增 4 条 Requirement）⇒ ⇒ 若规范不把 `AxiLiteCrossbar` 写进适用对象，
   下游读规范会以为「这些契约只管 4×4 与 2×2」⇒ ⇒ **恰好漏掉最需要被规范管住的那个组件**
   （它有 8 个窗口、可带 `kErr` 档、窗口数最多 ⇒ 重叠面最大）。
3. **既有遗漏的证据**：`include/axi4/AGENTS.md` 的「互连层」契约同样只列 2 个组件 ⇒ ⇒
   母 change 已在**项目文档**侧补齐（`AxiLiteCrossbar` 已登记），**只剩主 spec 侧未补**。

## What Changes

- **只改主 spec 的 `## Purpose` 的「适用对象」列表**：追加
  `include/axi4/axi_lite_crossbar.h` 的 `AxiLiteCrossbar`（AXI4-Lite，N×M）一行。
- ⚠️ **不碰任何 Requirement**（本载体 change 声明 `skip_specs: true` ⇒ 归档零 spec 合并）
  ⇒ ⇒ 母 change 的 4 条 ADDED Requirement（窗口表两两不重叠 / 溢出安全判定 /
  不依赖窗口顺序优先级 / 重叠表编译期拒收）**逐字保留**。
- ⚠️ **不改 `## Purpose` 的其它段落**（协议语义契约描述 / 与既有 capability 的分工 /
  本 capability 的由来）⇒ ⇒ 本载体是**单行补齐**，不是散文重写。

## 验收标准

- [ ] **AC1**：主 spec `axi-interconnect-routing` 的 `## Purpose` 的「适用对象」列表**含**
      `AxiLiteCrossbar`（机械判：`grep -c 'AxiLiteCrossbar' openspec/specs/axi-interconnect-routing/spec.md` ≥ 1）
      ⇒ ⇒ 与 `include/axi4/AGENTS.md` 的适用对象**逐项一致**（三组件）。
- [ ] **AC2**：**零 Requirement 改动** ⇒ 归档前后 `openspec validate --specs` 的 requirement 数
      **不变**（母 change 归档后 = **16**）⇒ ⇒ `openspec list --specs` 中
      `axi-interconnect-routing` 仍为 16 条。
- [ ] **AC3**：`openspec validate --specs` **exit 0**（无新增 failed）；`scripts/verify_openspec_purpose.sh`
      exit 0（Purpose **非**占位符）；`scripts/verify_openspec_delta.sh` 全绿。

## 用户可见变更

- **主 spec `axi-interconnect-routing` 的「适用对象」新增 `AxiLiteCrossbar`（AXI4-Lite，N×M）**
  ⇒ ⇒ 规范面从「2 个互连组件」扩到「3 个」⇒ ⇒ 该组件**同受**本 capability 的窗口表契约
  （两两不重叠 / 溢出安全 / 编译期拒收）管辖。
- ⚠️ **对下游**：**零代码变更、零行为变更** ⇒ 下游既有用法**不受影响**；本项只是把**规范面**
  与**实现面**对齐（此前规范漏列 ⇒ 读规范者会漏判约束范围）。
- ⚠️ **归口**：母 change `axi-interconnect-window-overlap-guard-2026-11` 的 **AC7②** follow-up
  （登记 = `.rddf/checks/openspec-spec-debt.tsv` 的 `obs O8`）⇒ 本载体是它的**关闭动作**。

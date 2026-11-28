---
name: rv32i-i-l1-ready-semantics-correction-2026-11
priority: P1
phase: phase-6
category: cpu
type: docfix
状态: implemented
状态依据: 2026-11-29 归档（change `rv32i-i-l1-ready-semantics-correction-2026-11` → `openspec/changes/archive/2026-11-29-…`）· 五处载体同批订正 · 验收 AC1–AC6 通过（`.rddf/reviews/rv32i-i-l1-ready-semantics-correction-2026-11-verify.md`）
进度: '**2026-11-29 立项**（ADR-079 的硬前置 AC-13）⇒ **未开工**；五处同批订正，其中 1 处走 openspec delta、1
  处走已签批 ADR 的 dated 订正段、2 处改代码头注释、1 处改 AGENTS 行'
主题: 已知功能缺口清零
依赖: ADR-079（Accepted 2026-11-29 · AC-13）· ADR-078（§7.1）· 归档 change 2026-11-29-rv32i-i-l1-axi-full-2026-11
来源: ADR-079 事实⑬ / oracle 第 1 轮 B1 / critic 第 1 轮 B1（`ready` 口径的订正范围漏三处）· planner 逐处核对
生成时间: 2026-11-29
evidence: probe:include/cpu/cache/i_cache_sync.h
roadmap_ref:
  project_id: 已知功能缺口清零
  phase: phase-6
---

# Improvement: `ready` 语义口径的**五处订正**（X-1 · 以实现为准）

**主题**: 已知功能缺口清零

---

## 架构依据

### 1.1 实现事实（**唯一真相**）

`ICacheSync` 的 `ready` = **「数据此刻可用」**，且 `ready` 与 `data` **同拍**：

| 路径 | 拍序 |
|---|---|
| hit | 请求拍 T 发起 `sread` ⇒ 数据在 **T+1**（1 拍 `sread`），`ready` 与 `data` **同拍** |
| miss | 请求拍 N ⇒ 4 beat burst ⇒ `fill_done_r`（**寄存器**）在 N+4 完成、N+5 起为高 ⇒ 数据在 **T+N**（N ≥ 5）|

统一表述：**请求拍 T ⇒ 数据在 T+1（hit）/ T+N（miss，N ≥ 5）**；`ready` 高那拍**就是**数据有效拍。
⇒ ⇒ 取指侧**不需要**额外的对齐寄存器（PC 只在数据被取走那拍前进 ⇒ 天然同拍）。

证据：`include/cpu/cache/i_cache_sync.h:275,284,288`（`fill_done_r->next = fill_complete` ⇒ 完成后的**下一拍**才为高）。

### 1.2 五处与实现**相反**的规范性文本（可逐条核对）

| # | 载体 | 现文本（错） | 订正后 |
|---|---|---|---|
| ① | capability `rv32i-i-l1-timing` **Req 3** | 「就绪为高 ⇒ 数据在**下一拍**可用」 | 「`ready` 高那拍**即**数据有效拍；请求拍 T ⇒ 数据 T+1（hit）/ T+N（miss）」 |
| ② | 归档 change `2026-11-29-rv32i-i-l1-axi-full-2026-11` 的 `design.md` §5.2 | 「N+4 `ready` · N+5 `data`」（错 1 拍）| **只加 dated 订正段**（不改历史正文）|
| ③ | 已签批 **ADR-078 §7.1** | 「`ready` 仍是 I 侧语义（『请求已被接受』⇒ 数据**下一拍**到）」 | **dated 订正段**（实现形态，不是决策 ⇒ 不需取代流程）|
| ④ | `include/cpu/cache/i_cache_sync.h` 头注释 `:37-41` / `:80` | hit / miss 两句**互斥**（一句说同拍、一句说下一拍）| 统一为「`ready` = 数据此刻可用 · 与 `data` 同拍」|
| ⑤ | `include/cpu/AGENTS.md` 的 KEY FILES 行 | 同 ① 的口径 | 同 ① |

### 1.3 为什么这是**缺陷**而不是「文档小瑕疵」

`ready` 的口径直接决定三件事：① 取指侧**是否需要**对齐寄存器（错口径 ⇒ 多插一拍 ⇒ pc 与指令**错开一个字**）；② 逐拍 golden 的拍表（错口径 ⇒ 期望值全错）；③ ADR-048 的 R-3（`fetch_pc_reg` 对齐）在变延迟下是否成立。
⇒ ⇒ 五处中的任何一处留着，后续会话都会读到**与实现相反**的权威文本 ⇒ ⇒ 必须**同批**订正（ADR-079 AC-13）。

---

## 范围

### ✅ In Scope

1. `openspec/specs/rv32i-i-l1-timing/spec.md` 的 **Req 3**（**走 change delta**，MUST NOT 直接改主 spec）。
2. 归档 change `2026-11-29-rv32i-i-l1-axi-full-2026-11` 的 `design.md` **只加 dated 订正段**（不改历史正文）。
3. `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` **§7.1 的 dated 订正段**（实现形态，不涉决策）。
4. `include/cpu/cache/i_cache_sync.h` 头注释 `:37-41` / `:80`。
5. `include/cpu/AGENTS.md` 的 KEY FILES 行（同口径）。

### ❌ Out of Scope

- **不改** `i_cache_sync.h` 的**实现**（实现是对的；本项只订正描述）。
- **不改** ADR-078 的任何**决策**（D1/D2/D3/D4/D8/D11/D13）；若未来发现某条**决策**也建在同一错口径上 ⇒ 停下走**取代/修订流程**（不是 dated 订正）。
- **不改** `cpu-cache-subsystem` 的地址稳定性 Requirement（那是 ADR-079 D4 的独立条，落 b2）。

---

## Why

S4c-1a 的验收（AC1–AC8）**全部通过**，但把 `ready` 的拍序写成了「`ready`@N+4 / `data`@N+5」——即认为 `ready` 比 `data` **早一拍**。实现里 `fill_done_r` 是寄存器，`ready` 与 `data` **同拍**。
⇒ ⇒ 错口径已经被抄进 5 个载体（含 **2 个已签批**的：capability 的 Req 3、ADR-078 §7.1），并且 S4c-1b 的取指 fork 若按错口径实现，会**多插一个对齐寄存器** ⇒ pc 与指令错开 ⇒ 取指链**从第一拍就错**。
⇒ ⇒ 本项的「收益」不是文档整齐，而是**移除一个会把 b1 引向错误实现的陷阱**。

---

## What Changes

| # | 文件 / 对象 | 动作 | 判据 |
|---|---|---|---|
| ① | `openspec/changes/<change>/specs/rv32i-i-l1-timing/spec.md`（delta）| **MODIFIED** Req 3 | `openspec validate --strict` 通过 · 归档后主 spec 的 Req 3 文本 == 新口径 |
| ② | `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md` | **追加 dated 订正段** | 原文不动 · 订正段点名 §5.2 的 `ready`/`data` 拍序错误 |
| ③ | `docs/adr/ADR-078-…md` §7.1 | **追加 dated 订正段** | Status 行不动 · 决策条目不动 · 只订正「实现形态」的拍序描述 |
| ④ | `include/cpu/cache/i_cache_sync.h:37-41,80` | **改注释** | 无「下一拍」类表述 · 与实现一致 |
| ⑤ | `include/cpu/AGENTS.md` KEY FILES 行 | **改文本** | 同 ④ |

---

## Acceptance

- [ ] **AC-X1-1 五处同批落地**：上表 ①–⑤ **全部**改完（缺任一 ⇒ 判未完成 · 因为「以实现为准」要求**单一真相**）
- [ ] **AC-X1-2 无残留错口径**：`grep -rn "数据在下一拍\|下一拍可用\|N+4.*ready.*N+5" openspec/specs/ docs/adr/ docs/ include/ AGENTS.md` ⇒ **零命中**（dated 订正段若必须引用旧文本 ⇒ 用引号包裹并标注「（原文，已订正）」⇒ 该形态允许，但 MUST 逐条列出）
- [ ] **AC-X1-3 实现零改动**：`git diff include/cpu/cache/i_cache_sync.h` 只含**注释行**（无逻辑行改动）
- [ ] **AC-X1-4 口径自洽**：新 Req 3 的表述与 `i_cache_sync.h` 的 hit/miss 两条路径**逐条对得上**（hit = T+1 · miss = T+N，N ≥ 5）
- [ ] **AC-X1-5 前置顺序**：本 change MUST **先于** `rv32i-full-fetch-bus-2026-11` 的 b1 新 capability 落地（否则把未决口径固化）
- [ ] **AC-X1-6 归档门**：`scripts/verify_openspec_delta.sh` 通过（archive 前的实际门）· 归档后主 spec 不含旧口径

---

## Capabilities

| capability | 动作 | 说明 |
|---|---|---|
| `rv32i-i-l1-timing` | **MODIFIED** | Req 3 的 `ready`/`data` 拍序口径订正（**语义不变，只订正描述**）|
| `rv32i-full-fetch-timing` | **不动** | 由 `rv32i-full-fetch-bus-2026-11` 新建（本项只做它的**前置**）|

---

## Impact

- **对实现**：**零行为变化**（只改注释 / 文档 / spec 文本）。
- **对后续批次**：b1 的逐拍 golden 与 ADR-048 的 R-3 论证**都依赖本项** ⇒ 未订正就开 b1 ⇒ 期望值会按错口径写。
- **对已签批 ADR**：ADR-078 §7.1 只做 **dated 订正**（实现形态）；**决策条目不动** ⇒ 不需取代流程。
- **风险**：① 订正段若把旧文本原样复制 ⇒ 会让 grep 型判据失效 ⇒ AC-X1-2 已用「引号 + 标注」的例外口径处理；② 若同一 patch 顺手改 ADR-078 的决策文本 ⇒ 越权 ⇒ 禁止。

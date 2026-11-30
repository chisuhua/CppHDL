# proposal · I-L1 的 `ready` 语义口径**五处同批订正**（X-1）

> **Change**：`rv32i-i-l1-ready-semantics-correction-2026-11`
> **母 improvement**：`.rddf/improvements/rv32i-i-l1-ready-semantics-correction-2026-11.md`
> **架构依据**：`docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md`（**Accepted** 2026-11-29 · 事实⑤/⑬ · **AC-13**）
> **零产品代码改动**（只改注释 / 文档 / spec 文本）· **零端口变更** · **零新增 CTest 条目**
> **下游**：`rv32i-full-fetch-bus-2026-11` 的 b1 **硬前置**（未订正就开 b1 ⇒ 期望值按错口径写）

---

## Why

`ICacheSync` 的实现里 `ready` = 「**数据此刻可用**」，且 `ready` 与 `data` **同拍**：

- hit：地址在拍 T 呈现（且保持） ⇒ 数据在 **T+1**；`ready` 在 **T+1** 为高（与 `data` 同拍）
- miss：`fill_done_r` 是**寄存器** ⇒ 填充完成拍 N+4 之后，`ready` 与 `data` 在 **N+5 同拍**

证据：`include/cpu/cache/i_cache_sync.h:275,284,288`（`ready <<= select(hit, true, fill_done_r)` 与
`data <<= select(hit, hit_word, miss_data_r)` 由**同一组**组合信号驱动）。

但仓内有 **五处**规范性文本把它写成「`ready` = 请求已被接受 ⇒ 数据**下一拍**到」：

| # | 载体 | 现文本 |
|---|---|---|
| ① | capability `rv32i-i-l1-timing` Req 3 | 「就绪为高 · 数据在**下一拍**可用」 |
| ② | 归档 change `2026-11-29-rv32i-i-l1-axi-full-2026-11` 的 `design.md` §5.2 | 「N+4 `ready` · N+5 `data`」 |
| ③ | 已签批 **ADR-078 §7.1** | 「`ready` 仍是 I 侧语义（『请求已被接受』⇒ 数据**下一拍**到）」 |
| ④ | `include/cpu/cache/i_cache_sync.h` 头注释 `:37-41` / `:80` / `:278-281` | hit / miss 两句**互斥** |
| ⑤ | `include/cpu/AGENTS.md` KEY FILES 行（I-Cache） | 「`ready` = 请求已被接受（**非**组合 ready）」 |

**为什么这是缺陷而不是措辞瑕疵**：错口径直接决定三件事 —— ① 取指侧**是否需要**额外的对齐寄存器
（按错口径会多插一拍 ⇒ PC 与指令**错开一个字**）；② 逐拍 golden 的拍表（错口径 ⇒ 期望值全错）；
③ ADR-048 的 `fetch_pc_reg` 对齐在变延迟下是否成立。五处任留一处 ⇒ 后续会话都读到**与实现相反**的权威文本。

---

## What Changes

### IN

| # | 文件 / 对象 | 动作 | 说明 |
|---|---|---|---|
| **C1** | `openspec/changes/rv32i-i-l1-ready-semantics-correction-2026-11/specs/rv32i-i-l1-timing/spec.md` | **MODIFIED** Req 2 + Req 3 | 走 delta（**不**直接改主 spec）；归档后主 spec 的 Req 2 / Req 3 即为新口径 |
| **C2** | `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md` | **追加 dated 订正段** | 历史正文**不动**（归档件不改写）；订正段点名 §5.2 的拍序与「`ready` 与 `data` 同拍」 |
| **C3** | `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` §7.1 | **追加 dated 订正段** | 属**实现形态**（不是决策）⇒ 不触 Status 行、不动 D11 |
| **C4** | `include/cpu/cache/i_cache_sync.h`（`:37-41`、`:80`、`:278-281` 三处注释块）| **改注释** | 只改注释行 ⇒ 实现零改动 |
| **C5** | `include/cpu/AGENTS.md` 的 KEY FILES 行（I-Cache）| **改文本** | 与 C4 同口径；行数计数（`**30 headers, NNNN lines**`）MUST 复核 |

### OUT

| # | 不做 | 归属 |
|---|---|---|
| O1 | 改 `i_cache_sync.h` 的**实现**（实现是对的）| — |
| O2 | 改 ADR-078 的任何**决策**（D1/D2/D3/D4/D8/D11/D13）| 若发现决策建在错口径上 ⇒ 走**取代/修订流程** |
| O3 | `cpu-cache-subsystem` 的「地址稳定性」Requirement | ADR-079 D4 · 落 `rv32i-full-fetch-bus-2026-11` 的 b2 |
| O4 | `rv32i-i-l1-timing` 的**适用对象收窄**（full 线）| 同上（b1 的 AC-S4c1b-12）|

---

## 验收标准

> 逐条对应 improvement 的 **AC-X1-1..6**。

- [ ] **AC1 五处同批落地**：C1–C5 **全部**改完（缺任一 ⇒ 判未完成；「以实现为准」要求**单一真相**）
- [ ] **AC2 无残留错口径**：`grep -rn "请求已被接受" openspec/specs docs/adr include AGENTS.md` 的每条命中
      MUST 属于下列三类之一（逐条列出并标注类别）：
      ① dated 订正段的**原文引用**（ADR-078 §7.2 / 归档 `design.md` §7）；
      ② **否定式**引用（形如 `不是「请求已被接受 ⇒ …」`，用于警示旧口径）；
      ③ **主 spec 的旧文本** —— **仅归档前允许**（delta 未合并；归档后 MUST 归零，见 AC6）
- [ ] **AC3 实现零改动**：`git diff include/cpu/cache/i_cache_sync.h` 只含**注释**（含声明行的**行尾注释**）——
      核对法：`git diff -U0 … | grep -E '^[+-]' | grep -vE '^(\+\+\+|---)' | grep -vE '^[+-][[:space:]]*(\*|//)'`
      ⇒ 允许的唯一残留是「声明行 + 行尾注释」的等价改写（**代码 token 逐字不变**，逐行列出）
- [ ] **AC4 口径自洽**：新 Req 3 与 `i_cache_sync.h` 的 hit / miss 两条路径**逐条对得上**
      （hit ⇒ T+1 · miss ⇒ T+N，N ≥ 5 · `ready` 与 `data` 同拍）
- [ ] **AC5 前置顺序**：本 change 的 delta **先于** `rv32i-full-fetch-bus-2026-11` b1 的新 capability
- [ ] **AC6 归档门**：`scripts/verify_openspec_delta.sh` 通过 · `openspec validate --strict` 通过 ·
      归档后主 spec 不含旧口径

---

## 风险

| 风险 | 缓解 |
|---|---|
| dated 订正段**原样复制**旧文本 ⇒ grep 型判据失效 | AC2 的「引号 + 标注」例外口径；订正段逐条点名载体 |
| 顺手改 ADR-078 的**决策**文本 ⇒ 越权 | OUT O2：只动 §7.1 的**实现形态**描述 |
| 改注释时误改逻辑行 | AC3 用 `git diff` 逐行核对（只允许注释行） |

---

## 用户可见变更

**无。** 本 change 自述「**零产品代码改动**（只改注释 / 文档 / spec 文本）· **零端口变更** ·
**零新增 CTest 条目**」⇒ ⇒ 公开符号面与运行期行为**均不变**（`ready` 语义的**口径澄清**，
不是实现变更）。

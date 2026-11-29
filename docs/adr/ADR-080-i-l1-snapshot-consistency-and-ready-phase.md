# ADR-080 —— I-L1 的**快照一致性**与 `ready`/`data` 相位（判定组合 · 输出寄存）

- **Status**: **Accepted**（**rev.4** · 2026-11-29 · 决策面 = **D1–D4**（rev.4 只做**三处 dated 订正**：D5/R2 的「IF/ID 装载拍」措辞 ⇒ 按 ADR-079 rev.4 的**拍约定**改为「T+1→T+2 的沿 ⇒ T+2 可观测」· D5/R1 ② 的**指针断链**（原指向无 `design.md` 的 X-1 归档 ⇒ 改指 S4c-1a 归档的 `design.md:82-91`）③ D3 的**时态**（「D2′/D3-R-3 需重推」⇒ ✅ 已在 `ADR-079` rev.4 完成重推）⇒ **D1–D4 的决策内容不变**）—— 审稿链：oracle 第 1 轮 REJECT（5 条）→ oracle 第 2 轮 APPROVE（提出形态 ε）→ critic 第 1 轮 REJECT（3 BLOCKER + 5 SHOULD_FIX + 2 NIT）→ critic **复审** APPROVE_WITH_CONDITIONS（**0 BLOCKER** · 4 SF + 2 NIT 全闭）⇒ ⇒ 四轮**文本侧** finding 全部闭 ⇒ **转 `Accepted`（用户 2026-11-29 裁决）**；**未闭项**（不属本 ADR 决策面）：**AC-6**（`fill_done_r` 去留 + AR 抑制重算 ⇒ 落 b1 的 `design.md`）· **D5 的 R1**（X-1 的五处载体编辑 ⇒ 随实现修复（b1）同批落地）；**R2/R3 已闭**（✅ `ADR-079` rev.4 已于 2026-11-29 落地）；审稿记录 = `.rddf/reviews/ADR-080-i-l1-snapshot-consistency-and-ready-phase.md`）
- **Date**: 2026-11-29
- **Author**: architect 角色（build agent）
- **Parent**: **ADR-041**（Sync/Async 变体拆分 · `Sync` = **数据 1 拍**）· **ADR-079**（full 线取指链 · Accepted）
- **关联**: ADR-048（取指 skid · `fetch_pc_reg` 在本决策下**重新承重**）· ADR-046（库层归属）· ADR-078（双产品线）
- **关联 change**: `backlog: rv32i-full-fetch-bus-2026-11`（b1 的 P0 前置；**尚未立项** ⇒ AC 映射待回填）
- **审稿记录**: `.rddf/reviews/ADR-080-i-l1-snapshot-consistency-and-ready-phase.md`
- **取代关系**: **不取代**任何 ADR；本篇只定 I-L1 的**读口快照**与**输出相位**（= 决策 D1–D4）；D5 是**修订束载体**（决策点在 D3 与 ADR-079 自身的重推）

---

## 1. 背景与问题

### 1.1 实测事实（可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | **I-L1 用 `sread` 判 `hit`**：`tag`/`valid` 来自 1 拍寄存器读，而比较操作数 `tag` 取**当拍** `addr` ⇒ 两个**不同快照**相比 | `include/cpu/cache/i_cache_sync.h:159-169` |
| ② | **`tag = addr[31:11]`（2 KB 区）· `index = addr[10:4]`** ⇒ **相邻 line 的 `tag` 恒相等**，只有 `index` 变 | `ICacheConfig`（`INDEX_BITS=7` / `OFFSET_BITS=4`） |
| ③ | 🔴 **跨 line 边界首字必假命中**（`addr` 由 `ch_reg` 驱动实测）：`ic.addr=0x1010`（未缓存的新 line）那拍 `hit=1` · `ready=1` · `data=0xaaaa0000`（**上一条 line** 的字）；下一拍才 `miss=1` + 发 AR | ADR-079 **§7.1**（逐拍表） |
| ④ | 同 line 内每拍换地址**仍正确**（`index`/`tag` 不变 ⇒ 两快照恰好相等） | 同上 |
| ⑤ | **D 侧的相位 = `ready` 组合（T）· `data` 寄存（T+1）**：`ready <<= select(is_read, hit \| fill_complete, …)` 是**组合**；`rdata_reg` 才寄存，且 fill 完成拍优先装 `target_now` ⇒ ⇒ **hit 与 miss 两条路径同相位（`data` = `ready` + 1）** | `include/cpu/cache/d_cache_sync.h:320-322,326-329` |
| ⑥ | **`ch_mem` 的两种读口在 RTL 里是两种电路**：`aread` ⇒ `assign proxy = mem[addr];`（组合，**不可映射 BRAM**）；`sread` ⇒ `always_ff`（1 拍，**可映射 BRAM**） | `src/codegen_verilog.cpp:1804+,1838-1888` · `openspec/specs/mem-read-timing/spec.md:88-96` |
| ⑦ | ⚠️ **`cpu-cache-subsystem` 的「Sync 变体 hit-path SHALL use `sread` for tag/data/valid」条款已被 D 侧违反**（D 的 `tag`/`valid`/line 用 `aread`）⇒ 该条款**当前与实现不符** | `openspec/specs/cpu-cache-subsystem/spec.md:180-186` vs `d_cache_sync.h:164-180` |
| ⑧ | ⚠️ **`Async` 变体被明文禁止用于 RV32I imem**；`verilator-rv32i-e2e` 要求 imem `sread`（针对**fixture 的 imem 与可观测取指延迟**）；`i_cache_async.h:22` 自陈「RV32I imem 应该用 ICacheSync」 | `cpu-cache-subsystem:195` · `verilator-rv32i-e2e:43,95-103,219` · `i_cache_async.h:22` |
| ⑨ | **`ICacheAsync` 的 AXI 侧仍是旧的 5 根简化握手**且读路径只取 `bits<31,0>` ⇒ 无 burst、无 `r_last`、**「假 line」未修** | `include/cpu/cache/i_cache_async.h:62-66,117` |
| ⑩ | ⚠️ **X-1 选错了「以实现为准」的对象**：已归档的五处订正把 `ready` 写成「数据此刻可用（同拍）」—— 那是**有 bug 的实现**的观测 | `openspec/changes/archive/2026-11-29-rv32i-i-l1-ready-semantics-correction-2026-11/` |
| ⑪ | ⚠️ **组合读在两后端同拍同值**（**修正本篇 rev.2 的错误前提**）：Verilog 的连续赋值在同一时间步内反映 `always_ff` 非阻塞更新后的 `mem` 内容 ⇒ 与解释器（沿后 `eval_combinational()` 再求值一次）**一致** ⇒ ⇒ **不存在「fill 完成拍两后端读值不同」的分歧** ⇒ 判定 MUST NOT 依赖后端行为，只能靠**显式门控** | `src/codegen_verilog.cpp:1856-1857` · 根 `AGENTS.md` T6 |

### 1.2 问题与真正的分水岭

分水岭**不是** `sread`/`aread`，而是 **`ready` 是「对当前地址**组合**成立」还是「**寄存后**才成立」**：

- **`ready` 组合** ⇒ 地址拍 T 就能判 hit/miss ⇒ **同拍反压** ⇒ 命中时 **1 指令/拍**（miss 时冻结地址）。
- **`ready` 寄存** ⇒ 结果 T+1 才可见 ⇒ 按 ADR-079 D2′「未完成前不呈现新地址」⇒ **2 拍/次 = 0.5 指令/拍**；要回到 1 拍只能**投机**呈现下一地址，而 miss 检测晚一拍 ⇒ 要杀指令、且 `ar_addr` 取**当拍** `addr` ⇒ **AR 会发给错误的行**。

⇒ ⇒ 目标形态必须让 **`ready` 对当拍 `addr` 组合成立**（hit 与 miss **同相位**），同时**大阵列仍留在 `sread`**（BRAM）。

---

## 2. 决策

> **决策面 = D1–D4**（I-L1 的读口快照与输出相位）；**D5 是修订束载体**（决策点在 D3 与 ADR-079 自身的重推）；**D6 是随决策产生的契约面清单**。

### D1 —— **判定读口 = `tag`/`valid` 用 `aread`（组合，与当拍 `addr` 同快照）；`line` 保持 `sread`**

- `tag`/`valid` 的读 **MUST** 用 `aread` ⇒ 与**当拍 `addr`** 同一快照 ⇒ 相邻 line 的 `tag` 恒等**不再**导致假命中（事实①②③）。
- `line`（128 bit × 2 路 × 128 组）**MUST** 保持 `sread` ⇒ 大阵列**仍可映射 BRAM**（事实⑥）⇒ 只让 21 bit 的 `tag`/`valid` 走组合读。
- ⚠️ **fill 完成拍（F）的决策 MUST 只来自 fill 路径**：该拍的 `hit` 判定 **MUST NOT** 参与 `ready`/`data` 的决定 ⇒ ⇒ 命中路径在该拍**被屏蔽**（⇒ 判定**后端无关**，不依赖事实⑪ 的读值可见性）。
- ⚠️ **F 拍的 `miss` 输出取值 MUST 显式规定**（建议 = 1，或与该拍的 `ready` 同源）⇒ 否则该拍的 `miss` 随「新 `valid` 是否可见」而漂移 ⇒ 留给 capability delta 一个空白。
- ⚠️ **承重前提（可观测性前提）**：本设计的判定面 **MUST** 建立在「`addr` 由**寄存器**驱动」之上 ⇒ ⇒ **任何 TB 直接驱动 `addr` 的用例 MUST NOT 作为判据**（沿前值 == 沿后值 ⇒ 恒绿；ADR-079 §7.1 的 T2 教训）。

### D2 —— **`lane` MUST 与被取的那条 line 同源；`data` MUST 是「接受拍锁存」**

- `lane`（`addr[3:2]`）**MUST** 取**被采样那条 line 的地址**的 lane ⇒ **禁**用当拍 `addr` 在行锁存之后再选 lane（否则复现同型 bug）。
- `data` 输出 **MUST** 是**接受拍锁存**的值 ⇒ **禁**活 mux（现状 `io().data <<= select(hit, hit_word, miss_data_r)`（`i_cache_sync.h:295`）依赖当拍 `hit` ⇒ addr 在下一拍变化时会吐出**新请求**的字）。

### D3 —— **相位 = `ready` 组合（T）· `data` 寄存（T+1）· hit 与 miss 同相位**

- `ready` **MUST** 对**当拍 `addr`** 组合成立 ⇒ 同拍反压（miss 时冻结地址）⇒ 命中时 **1 指令/拍**。
- `data` **MUST** 在 T+1 有效 ⇒ 消费者在 T+1 取 T 的指令 ⇒ **PC 的对齐靠 `fetch_pc_reg`（pc_lag）**（ADR-048 既有结构）⇒ **ADR-079 D3/R-3 的结论 ✅ 已于 2026-11-29 在 `ADR-079` rev.4 完成重推**。
- ⚠️ **两条路径 MUST 同相位**：hit 路径 `data`@T+1；miss 路径的 `ready` **MUST 取组合的 `fill_complete`**（**不是** `fill_done_r`）⇒ `data`@F+1 ⇒ ⇒ **恒有 `data` = `ready` + 1**（D 侧同相位，事实⑤）。
- ⇒ ⇒ **`ready` 的语义 = 「请求已被接受 · 数据在下一拍」**（**不是**「数据此刻可用」）⇒ X-1 的五处订正**反转**（见 D5）。

### D4 —— **反向不变式（禁形态清单）**

- **禁**「`hit` 的比较操作数与被采样值**不同快照**」⇒ 比较用的 `tag` 与 `tag_mem` 的读值 MUST 来自**同一拍、同一地址**。
- **禁**「`lane` 与 line 不同源」（D2）。
- **禁**「`data` 活 mux」（D2）。
- **禁**「`ready` 寄存后才成立」⇒ 那是 2 拍/次（§1.2）。
- **禁**「fill 完成拍由 `aread` 的 `hit` 决定 `ready`/`data`」（D1 末条）。

### D5 —— **修订束载体**（决策点在 D3 与 ADR-079 自身的重推；**本篇不代改**）

| # | 载体（file:line） | 需要的动作 |
|---|---|---|
| **R1** | X-1 的五处：`openspec/specs/rv32i-i-l1-timing/spec.md:56-58,70-87`（Req 2/3）· 归档 `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md:82-91`（S4c-1a 的 §5.2 拍序表 —— ⚠️ **该指针原先误指向 X-1 归档（其无 `design.md`）· 2026-11-29 订正**；其拍序 N+4 完成 ⇒ N+5 数据**已与 ε 一致** ⇒ 只需补「`ready` = 请求被接受」的措辞，**无须改拍序**）· `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md:272-273` · `include/cpu/cache/i_cache_sync.h:37-41,80,278-296` · `include/cpu/AGENTS.md:75` | 改回「`ready` = 请求已被接受 ⇒ 数据下一拍」⇒ **与实现修复同批** |
| **R2** | **ADR-079 D2′**（`docs/adr/ADR-079-…md:99`「`ready` 高那拍 = 数据有效拍 = 指令被取走拍」）| 改写为：「T 拍 `ready`=1 = **该请求被接受**；指令在 **T+1 到达**（PC 在 T 推进 · **IF/ID 在 T+1→T+2 的沿装载 ⇒ T+2 拍可观测** ⇒ 配 `fetch_pc_reg`）」⇒ ✅ **已由 `ADR-079` rev.4 落地（2026-11-29）**。⚠️ **同日 dated 订正**：原措辞「IF/ID 在 **T+1** 装载」与 `ADR-079` rev.4 的**拍约定**（沿 / 拍 / 可观测拍）差一拍 —— ε 下 T+1 沿只能装到**旧** `data` ⇒ ⇒ 本行按 ADR-079 rev.4 的约定改为「T+1→T+2 的沿 ⇒ **T+2 可观测**」 |
| **R3** | **ADR-079 D3/R-3**（`:110`「对齐靠 PC 冻结 ⇒ 不需要额外的 PC 延迟寄存器」—— **原句**，已作废）| ✅ **已由 `ADR-079` rev.4 落地（2026-11-29）** ⇒ 重推为「对齐靠 `fetch_pc_reg`（ADR-048 既有）」 |

⇒ **R2/R3 已由 `ADR-079` rev.4 落地（2026-11-29）**；**R1 的五处载体编辑**随实现修复（b1）同批落地 ⇒ ⇒ **本 ADR 只登记**（不代改 ADR-079 的决策面）。

### D6 —— **契约面清单（快照口径 · 随决策产生）**

| 载体 | 需要的动作（**快照口径**，不按端口类型一刀切）|
|---|---|
| `cpu-cache-subsystem` Sync Scenario（`:180-186`）| 改写为**快照口径**：「hit 判定的比较操作数 MUST 来自**同一拍、同一地址快照**；数据读口 MAY 用 `sread`/`aread`，但 MUST 与 `lane` 同源」⇒ **I 侧合规形态** = 判定 `aread` + line `sread`；**D 侧合规形态** = 判定 `aread` + line `aread`（现状即合规）⇒ ⇒ 该条款当前**对 D 为假**（事实⑦），本次是**订正**而非「为 I-L1 开特例」；「pc_lag naturally aligned」句同步订正 |
| `rv32i-i-l1-timing`（`:20` + Req 2/3）| 「命中延迟 1 拍 `sread`」与 Req 3 的相位表述同步订正（与 R1 同批）|
| `mem-read-timing` | **不改**（`sread` 的 1 拍语义不变）⇒ 只需确认「内部判定组合读不改变 `sread` 语义」 |
| `verilator-rv32i-e2e` | **不改**（该条针对 fixture 的 imem 与**可观测**取指延迟；本决策下 I-L1 的**数据**仍是 `sread` ⇒ 可观测延迟不变）⇒ 须在 delta 说明里写明这层区分 |
| ADR-041 变体轴措辞 · ADR-078 §7.1 · `include/cpu/AGENTS.md` KEY FILES · 根 `AGENTS.md` 的 imem-`sread` 红线 | dated 订正（措辞层）|

⚠️ **同批协调**：`cpu-cache-subsystem` 的 **Sync Scenario**（本表行1）与 ADR-079 **AC-8** 的「地址稳定性 Requirement」落在**同一份 spec** ⇒ ⇒ **MUST 同一 delta、同批落地**；顺序依赖 = 先 R1/R2/R3 的口径确定，再写该 delta。

---

## 3. 选项对比表

| # | 选项 | 结论 | 理由 |
|---|---|---|---|
| ① | **α：全 `sread`**（`addr`/`tag`/`lane` 收敛到同一快照）| ❌ 拒（**兜底**）| **在 D2′「未完成前不呈现新地址」协议下** = **2 拍/次（0.5 指令/拍）**；要回 1 拍须投机 ⇒ 要杀指令 + 地址锁存 ⇒ 复杂度不低于 ε 且把「假命中」族缺陷的暴露面扩大；⚠️ 该否决是**范围相对**的（若取指不是瓶颈，或另配 line buffer 解耦 SRAM，则可接受）⇒ 登记为**兜底形态** |
| ② | **γ：全 `aread` + 寄存 `ready`/`data`** | ❌ 拒 | 与 ① 同为 2 拍/次，却多付「整行组合读（**非 BRAM**）+ sread→aread 的系统性 delta」⇒ **被 ① 支配** |
| ③ | **δ：改用 `ICacheAsync`（0 拍全组合）** | ❌ 拒 | 撞三条签批文本（事实⑧）· 整行组合读**非 BRAM**（事实⑥）· 工作量 = 把 S4c-1a 在 async 变体上重做（事实⑨）|
| ④ | **ε：判定 `aread` + `line` `sread` + `lane` 同源 + `ready` 组合 + `data` 接受拍锁存** | ✅ **采用** | 唯一同时满足「假命中消除 / **1 指令/拍** / **大阵列仍可 BRAM** / 保住 Sync 身份」的形态；契约面为**窄口径快照条款**（D6）|
| ⑤ | **维持现状 + 消费侧每 line 边界停一拍** | ❌ 拒 | 把 cache 的缺陷外化成每个消费者的义务；且每 4 条指令停 1 拍（≈25% 取指带宽）|

### 3.1 回滚路径

- **触发条件（ε 判失败的实测信号）**：① AC-2 的流式相位判据在**合规实现**上仍红 ⇒ 说明「`ready` 组合 + `data` 接受拍锁存」在某条路径上不可实现；② BRAM 映射在 ε 下仍不成立（`line` 的 `sread` 在综合侧退化为寄存器阵列）。
- **回滚动作**：回到选项 ①（α：全 `sread` + 快照收敛）⇒ **同时**回滚 D5 的 R1/R2/R3（X-1 不反转 ⇒ `ready`/`data` 同拍；D2′ 回到「ready 高那拍 = 数据有效拍」；**R-3 回到 ADR-079 原文**「对齐靠 PC 冻结 ⇒ 不需要额外 PC 延迟寄存器」）。
- **回滚成本**：实现侧 = 判定读口换回 `sread` + 比较操作数寄存（改动面**小于** ε）；契约侧 = R1 的五处**不必**再反转（X-1 已归档的文本反而保留）⇒ ⇒ **回滚的契约成本低于采纳 ε**；代价 = **吞吐 0.5 指令/拍**（在 D2′ 协议下）。

---

## 4. 后果 / 代价

### 4.1 正面

- **跨 line 边界假命中消除**；取指不再「在每条 line 的首字静默取错」。
- **命中吞吐 1 指令/拍**（`ready` 组合 ⇒ 同拍反压 ⇒ miss 时冻结地址，无投机）。
- **大阵列仍 `sread`** ⇒ BRAM 可映射性不变（只让 21 bit 的 `tag`/`valid` 走组合读）。

### 4.2 负面 / 代价

- **X-1 反转**（R1）：已归档的五处订正**再来一次**（必须与实现修复同批）。
- **ADR-079 D2′ 与 D3/R-3 重推**（R2/R3）⇒ 走 ADR-079 的修订流程。
- **契约面 delta**（D6）+ ADR-041 / ADR-078 / 两处 `AGENTS.md` 的 dated 订正。
- **组合读的小面积代价**：`tag`/`valid` 走 `aread` ⇒ 21 bit × 128 组 × 2 路的组合 mux（远小于整行）。

### 4.3 风险

| 风险 | 缓解 |
|---|---|
| **只改 spec 不改实现** ⇒ 文档与实现再次不一致 | D5：R1/R2/R3 同批；b1 的 AC 必须同时含「实现按 D1–D3 改」与「口径订正」 |
| 修实现时把 `lane` 滞后 / `data` 留成活 mux ⇒ 同型 bug 复现 | D2 + D4 禁形态清单 + AC-2 的流式判据 |
| **miss 路径与 hit 路径相位错开**（`ready` 取 `fill_done_r` ⇒ `data` = `ready` + 0）| D3 的同相位条款 + AC-5（两路径同相位的逐拍断言）|
| fill 完成拍由 `aread` 的 `hit` 决定 ⇒ 判定依赖读值可见性 | D1 末条（该拍屏蔽命中路径）+ D4 末条 |
| `fill_done_r` 的角色变化（组合 `ready` 下是否冗余 / AR 抑制如何重算）| **MUST 在 b1 的 `design.md` 里裁决**（AC-6）|

---

## 5. Verification（可勾选验收判据 · **前瞻**）

| # | 判据 | 可执行性 | 载体 |
|---|---|---|---|
| **AC-1** | **跨 line 边界假命中必红**：`addr` 由 `ch_reg` 驱动（**禁** TB 直驱 ⇒ T2 恒绿），从未缓存的 line 首字起测 ⇒ 该拍 MUST `hit=0` / `miss=1` / `ready=0` | ① | b1 的取指链用例（形态抄 ADR-079 §7.1）|
| **AC-2** | **流式相位判据**（动态；唯一能同时判掉活 mux / `lane` 滞后 / 混合形态的一条）：**每拍换不同地址** ⇒ T 拍 `ready == hit(A_T)`；T+1 拍 `data == word(A_T)`；且 T+1 的 `addr != A_T`（否则活 mux 与 `lane` 滞后都被掩盖 ⇒ 恒绿）| ① | 同上（双后端）|
| **AC-3** | **同源判据（静态可机判 + 动态兜底）**：静态 = I-L1 的 `tag`/`valid` 读口 **MUST NOT** 出现 `sread`（源码级断言）· `data` 的寄存器装载值 MUST 与 `hit` 由**同一 line + 同一 `lane`** 派生；**MUST** 以 AC-2 作动态兜底（静态判据在 CppHDL 里本质弱）| ①（静态弱 ⇒ 靠 AC-2）| 护栏或代码评审 + AC-2 |
| **AC-4** | **口径订正闭合**（R1/R2/R3 + D6 的 delta 清单同批）；残留 grep 不得再有「数据此刻可用 / 与 data 同拍」的**旧**表述（除「`data` 与 `ready` 在 T+1 同拍」这类**新**表述）| ① | change 的 delta + dated 段 |
| **AC-5** | **两路径同相位 + fill 边界**：hit 路径与 miss 路径在**各自 `ready`=1 的拍**上 MUST 满足 `data` = `ready` + 1（逐拍断言两条路径各一次）；fill 完成拍 F 的 `ready` MUST 由 **fill 路径**给出（**MUST NOT** 由 `aread` 的 `hit` 决定）；`ar_valid` 不得重复发 | ① | b1 的取指链用例（双后端）|
| **AC-6** | **`fill_done_r` 的去留已裁决**（保留 / 删除 / 改语义）+ AR 抑制（`!fill_done_r`）如何重算，已写进 b1 的 `design.md` | ③（缺前置：b1 的 `design.md`）| b1 `design.md` |

> ⚠️ **顺序**：**实现修复（D1–D3）与口径订正（R1/R2/R3 + D6）MUST 同批**；b1 的取指组件**不得**在 ADR-079 的重推落盘前写死 pc 对齐方案。

---

## 6. 边界与不变量（**不是决策**）

- **不改** ADR-041 的变体轴（Sync = **数据** 1 拍 · Async = 0 拍）；本篇只改 I-L1 的**判定读口**（`tag`/`valid`）与**输出相位**。
- **不改** D 侧任何实现 ⇒ ⇒ D6 行1 的措辞 MUST 是**快照口径**（对 I / D 两侧各自给出合规形态），**不得**写成对 D 为假的端口口径。
- **不改** ADR-079 的 D1 / D2 / D4 / D5（fork 落点 · 三态停顿语义 · 契约载体 · 拓扑）⇒ **D2′ 与 D3/R-3 ✅ 已重推**（`ADR-079` rev.4 · 2026-11-29 · D5）。
- **不做**：多 outstanding 取指 · 写通道 · 0 拍 I-L1（选项③已拒）· line buffer（须叠在已修好的 `hit` 之上 ⇒ 属 b1 的取指组件，不属本篇）。

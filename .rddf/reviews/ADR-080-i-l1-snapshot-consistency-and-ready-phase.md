# 审稿记录 · ADR-080（I-L1 的快照一致性与 `ready`/`data` 相位）

- **对象**：`docs/adr/ADR-080-i-l1-snapshot-consistency-and-ready-phase.md`
- **审稿角色**：oracle（2 轮）+ critic（arch 档，1 轮）
- **背景**：ADR-079 §7.1 的实测推翻了其事实 ⑬′ ⇒ 暴露「I-L1 跨 line 边界首字必假命中」⇒ 需要一个新的决策（相位与快照），并连带 X-1 的口径反转与 ADR-079 D2′/D3-R-3 的重推。

---

## 一、oracle 第 1 轮（REJECT · 2026-11-29）

| # | 严重度 | 结论 | 处置（rev.2） |
|---|---|---|---|
| **O1** | BLOCKER | **§1.2 的二分法是假的**：「`ready` 与 `data` 同拍 ⇒ 必然 0 拍全组合」不成立 —— 存在第三形态（`aread` 判 hit + `ready`/`data` **一起寄存**）⇒ 选项表缺一档 | ✅ §1.2 换成真正的分水岭（**`ready` 组合 vs 寄存** ⇒ 1 指令/拍 vs 0.5 指令/拍）；§3 补第三形态（γ）并给出否决理由 |
| **O2** | BLOCKER | **B1 还推翻 ADR-079 D2′**（`:99`「`ready` 高那拍 = 数据有效拍 = 指令被取走拍」），§6 的「不改 D2′」**自相矛盾** | ✅ §6 改为「**D2′ 与 D3/R-3 需重推**」；D5 把三者写成**同一修订束** |
| **O3** | SHOULD_FIX | 漏 **`lane` 快照约束**（只锁存整行、`lane` 仍取当拍 `addr` ⇒ 同型 bug 复现） | ✅ D2 第一条 + D4 禁形态清单 |
| **O4** | SHOULD_FIX | 漏 **「禁活 mux」**（现状 `io().data <<= select(hit, hit_word, miss_data_r)` 依赖当拍 `hit`） | ✅ D2 第二条 + D4 |
| **O5** | SHOULD_FIX | 漏 **已签批 capability 的 sread 义务**（`cpu-cache-subsystem:180-186` 等）⇒ B1 直接违反 | ✅ D6 的 delta 清单（6 类载体）+ §3 选项表逐条重判 |
| **O6** | SHOULD_FIX | AC 判别力不足（AC-2 会被「addr 不变」掩盖；AC-3 只查静态形态） | ✅ AC-2 改为**流式**（每拍不同地址 + 断言 T+1 `addr != A_T`）；AC-3 明写「静态弱 ⇒ 以 AC-2 动态兜底」 |
| **O7** | SHOULD_FIX | 缺 **fill 完成边界**的逐拍判据 + `fill_done_r` 去留未裁 | ✅ D1 的「读写同拍不变量」（两后端语义不同）· AC-5（边界逐拍）· AC-6（`fill_done_r` 去留落 b1 的 `design.md`） |
| **O8** | NIT | D4「X-1 选错了对象」的措辞过强 | ✅ 改为「**以实现为准的对象选错了**（实现有 bug ⇒ 文档原文本描述的才是意图语义）」，并在 §1.1 事实⑩ 记录 |

---

## 二、oracle 第 2 轮（APPROVE + 提出 ε · 2026-11-29）

| # | 内容 | 处置（rev.2） |
|---|---|---|
| **E1** | **D 侧相位 = β**（`ready` 组合于 T + `data` 寄存于 T+1），**不是** γ ⇒ 「与 D 同相位」支持的是本篇采用的形态 | ✅ §1.1 事实⑤ 按 `d_cache_sync.h:320-322,326-329` 改写；§3 选项④ 的理由改为「与 D 同相位」 |
| **E2** | **δ 不是零 delta**：撞 `cpu-cache-subsystem:195`（Async SHALL NOT for RV32I imem）· `verilator-rv32i-e2e`（imem MUST sread）· `i_cache_async.h:22` | ✅ §1.1 事实⑧⑨ + §3 选项③ 的否决理由 |
| **E3** | **γ 被 α 支配**（同 2 拍/次，却多付整行 `aread` 非 BRAM + 系统性 delta） | ✅ §3 选项② |
| **E4** | **α 不是零代价**：按 D2′ **2 拍/次 = 0.5 指令/拍**；投机取址会让 `ar_addr` 发给错误的行 | ✅ §3 选项①（登记为**兜底**形态，明写吞吐代价）|
| **E5** | **BRAM 阻断机理**：`aread` ⇒ `assign proxy = mem[addr];`（组合）· `sread` ⇒ `always_ff` ⇒ 整行组合读不可映射 BRAM | ✅ §1.1 事实⑥ + §3 选项②③ 的否决理由 |
| **E6** | **ε（第四形态）**：判定 `aread` + `line` `sread` + `lane` 同源 + `ready` 组合 + `data` 寄存 ⇒ 唯一同时满足「假命中消除 / 1 指令/拍 / 大阵列 BRAM / 保住 Sync 身份」 | ✅ **采纳为 §2 的决策**（D1–D3）|
| **E7** | line buffer 是第五形态，但**不能取代 cache 侧读口修复** ⇒ 不属本篇 | ✅ §6「不做 line buffer（须叠在已修好的 `hit` 之上 ⇒ 属 b1）」 |

---

## 三、critic 第 1 轮（arch 档 · 2026-11-29 · 判定 **REJECT** · mergeable: no）· 逐条状态

| # | 严重度 | 一句话结论 | 状态 | 处置（rev.3）|
|---|---|---|---|---|
| **B1** | BLOCKER | **ε 的相位在 hit 路径成立、miss 路径不成立** —— D3 定 `ready` 组合(T)/`data` 寄存(T+1)，但 D1 的 miss 路径 `ready` 取 `fill_done_r` ⇒ `data` = `ready` + 0 ⇒ 两条路径**相对拍数不同** ⇒ 消费侧无法用单一规则取数 | ✅ **已改** | D3 新增「**hit 与 miss 同相位**（`data` = `ready` + 1）」· miss 的 `ready` **MUST 取组合 `fill_complete`**（非 `fill_done_r`）· D1 新增「fill 完成拍决策 MUST 只来自 fill 路径」· D4 第 5 条 · AC-5 改为「两路径同相位 + fill 边界」 |
| **B2** | BLOCKER | **D1 的「两后端语义不同」前提不成立** ⇒ AC-5 不可验收（合规实现在 fill 完成拍两后端都会看到 `hit=1` ⇒ 会被 AC-5 判红）| ✅ **已改** | 事实**⑪ 新增**（标注「修正 rev.2 的错误前提」：Verilog 连续赋值在同一时间步内反映 NBA 后的 `mem` ⇒ 与解释器一致）· D1 的规则改述为「该拍屏蔽命中路径 ⇒ **判定后端无关**」· AC-5 去掉不可验收的措辞 |
| **B3** | BLOCKER | **D6 行1 的 delta 措辞与 §6「不改 D 侧」互斥**（写成「data 读口用 `sread`」对 D 为假）| ✅ **已改** | D6 行1 改**快照口径**（「比较操作数 MUST 来自同一拍、同一地址快照；数据读口 MAY `sread`/`aread`，但 MUST 与 `lane` 同源」）+ 显式给出 **I / D 两侧各自的合规形态** · §6 同步 |
| **S1** | SHOULD_FIX | 一篇承载两个独立决策点（D5 是第二类决策）| ✅ **已改** | §2 导语区分「决策面 = D1–D4 / D5 = 修订束载体 / D6 = 契约面清单」；D5 标题与「不代改」声明 |
| **S2** | SHOULD_FIX | 回滚路径过薄 | ✅ **已改** | 新增 **§3.1 回滚路径**（触发条件 / 回滚动作 / 成本对比）|
| **S3** | SHOULD_FIX | 选项①的「0.5 指令/拍」只在非投机消费侧成立（ADR-079 §7.1 的变体①就是投机 + pc_lag）| ✅ **已改** | 选项① 补「**在 D2′ 协议下**」限定 + 投机变体的代价 + 「范围相对」的标注 |
| **S4** | SHOULD_FIX | 两处 delta 落在同一份 spec，未写同批协调 | ✅ **已改** | D6 末尾增「⚠️ 同批协调 + 顺序依赖」 |
| **S5** | SHOULD_FIX | 「`addr` 由寄存器驱动」只出现在 AC-1，未升格为承重前提 | ✅ **已改** | **D1 新增承重前提**（判定面 MUST 建立在寄存器驱动地址上；TB 直驱 `addr` 的用例 MUST NOT 作判据）|
| **S6** | SHOULD_FIX | ADR-079 §7.1 与 ADR-080 状态不一致；过程日志混入决策文档 | ✅ **已改** | §7.1 与 Status 未决项② **回指 ADR-080**；探针路径/逐拍读数/被推翻清单 **外移**为审稿记录指针 |
| **N1** | NIT | 五处载体缺 file:line | ✅ **已改** | D5 的 R1 行逐条给出 file:line |
| **N2** | NIT | AC-3 自陈静态弱 | ✅ **已改** | AC-3 改为「静态可机判（`tag`/`valid` 读口 MUST NOT 出现 `sread`）+ AC-2 动态兜底」 |

---

## 三之二、critic **复审轮**（arch 档 · 2026-11-29 · 判定 **APPROVE_WITH_CONDITIONS** · mergeable: yes · 0 BLOCKER）

| # | 严重度 | 一句话结论 | 状态 | 处置 |
|---|---|---|---|---|
| B1 / B2 / B3（上一轮）| BLOCKER | ✅ **真闭合**（critic 逐条核验：D3 同相位 + D1 fill 拍门控 + D4 第 5 条 + AC-5 改写；事实⑪ 与代码事实相符；D6 快照口径 + I/D 双形态）| ✅ **已闭合** | — |
| **SF-1** | SHOULD_FIX | **D5/R1 的第二处载体指向不存在的文件**（X-1 归档无 `design.md`）⇒ 修订束少一处 | ✅ **已改** | R1 改指 S4c-1a 归档 `design.md:82-91`（§5.2 拍序表）· 并标注「其拍序**已与 ε 一致** ⇒ 只需补措辞、无须改拍序」；ADR-078 范围补 `:274` |
| **SF-2** | SHOULD_FIX | §3.1 回滚路径里 R3 的表述与回滚前提互斥（同拍 ⇒ 不需要 PC 延迟寄存器）| ✅ **已改** | 改为「R-3 回到 ADR-079 原文」|
| **SF-3** | SHOULD_FIX | ADR-079 事实⑬′ 与本轮的 Status/§7.1 状态不一致 | ✅ **已改** | 事实⑬′ 末句回指 ADR-080（形态 ε）|
| **SF-4** | NIT 级 | D1 的 fill 拍屏蔽条款未规定该拍 `miss` 的取值 | ✅ **已改** | D1 补「F 拍的 `miss` MUST 显式规定（建议 = 1 或与 `ready` 同源）」|
| **NIT-1** | NIT | AC-5 的「恒」应限定在 `ready`=1 的拍 | ✅ **已改** | AC-5 已限定 |
| **NIT-2** | NIT | ADR-079 §7.1 末条自述「逐拍表/被推翻清单不留在本文档」但实际仍在 | ✅ **已改** | 自述改为「**仅探针路径**外移；『实测/被推翻/根因』三段是**决策依据**」|

---

## 四、结论

- **审稿链**：oracle 第 1 轮（REJECT · 5 条）→ oracle 第 2 轮（APPROVE · 提出形态 ε）→ critic 第 1 轮（REJECT · 3 BLOCKER + 5 SF + 2 NIT）→ critic **复审**（**APPROVE_WITH_CONDITIONS** · 0 BLOCKER · 4 SF + 2 NIT 全闭）。
- **ADR 状态 = `Accepted`**（rev.3 · 2026-11-29 · 用户裁决）：决策面 **D1–D4** 已闭 ⇒ 四轮（oracle ×2 + critic ×2）文本侧 finding 全部闭环。
- **未闭项（不属本 ADR 决策面）**：**AC-6**（`fill_done_r` 去留 + AR 抑制重算 ⇒ 落 b1 的 `design.md`）· **R1/R2/R3** 的实际落地（走 ADR-079 的修订流程）· **S6 的实测**（= b1 的 P0）。
- **顺序（已写入 ADR-080 §5）**：R1/R2/R3 口径确定 → 再写 `cpu-cache-subsystem` delta（与 ADR-079 AC-8 同 delta）→ b1 的取指组件方可写死 pc 对齐方案。

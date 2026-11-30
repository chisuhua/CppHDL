# 审稿报告 · ADR-084（D-4′：I-TCM 从口共享形态 · **Draft 草案**）

> **对象**：`docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**Status: Draft** · 172 行）
> **性质**：ADR-079 **AC-12** 的「三件套**草案**」（裁决 + 影响面清单 + 修订工具）⇒ 交付物是**材料**，不是决策。
> **用户指令**：2026-11-30「先由 architect 出三件套草案再裁」
> **审稿链（本轮）**：oracle 1 轮（**REJECT**）→ critic 1 轮（**APPROVE_WITH_CONDITIONS · 0 BLOCKER · mergeable: yes**）
> **预算**：本 ADR 首次审稿轮 = 1 oracle + 1 critic，均在预算内。

---

## 0. 意图检查点的处置（oracle 调用前）

- **意图陈述**：产出「用户不读代码即可裁决」的三件套草案；**范围边界** = 不裁决（Status 必须 Draft）·
  不改任何已签批 ADR · 不实施 · 产物在 `arch_paths`（`docs/adr`）内。
- **无需 metis**：歧义是「DMA 源/目标 / 并发需求」这类**只有用户知道**的产品意图 ⇒ 已转成 §5 的 Q0–Q4
  （不是让 subagent 猜）。
- **审查域**：`其他审查`（未触治理面）。

---

## 1. oracle 第 1 轮 —— **判定: REJECT**

| # | finding（摘要） | 处置 | 状态 |
|---|---|---|---|
| ① | **A 的「完全并发」是错的**：`TcmAxiSlave` 单 outstanding（`r_active`/`w_active` 各一份）⇒ ID 在内存侧无路由对象 | 事实 ⑤ + §2 A 行改「❌ 仍串行；= B + 2 端口 + 无路由对象的 ID 逻辑」 | **已闭合** |
| ② | **漏 `tcm_axi_slave.h` 的 B 保持缺陷**：`bvalid` 单拍脉冲 vs `AxiDma.bready` 晚一拍 ⇒ **DMA 写 I-TCM 必然死锁**（D11 路径从未跑通） | 事实 ⑧⑨ + §3「共性必修」+ §7.2 + **V7** | **已闭合** |
| ③ | **Q3 缺依据**：`reg_length` 32 位 ⇒ 单笔 ≤ 4 GiB；仓内**无总线超时** | Q3 改为「仲裁粒度 + 停摆上界」 | **已闭合** |
| ④ | **缺 Q0**（DMA 源/目标） | 新增 Q0（并给出 5 / 7 通道账） | **已闭合** |
| ⑤ | **影响面漏 12 类**（B 保持测试 · `rst_n`/`COMPONENTS_W_RST_N` · parity & e2e 锚点 · `public-api-surface` · port-naming · input-port-additions · ADR-079 AC-12 收口 · ADR-078 D12 · `ch_layer` 产物面 …） | §3 改为「共性必修 + 按路径差异」两张表（18 类） | **已闭合** |
| ⑥ | **§4 应走 ADR-071 式部分取代**，不另立 ADR-085 | §4 重写（头部注记 + ADR-078 §2.11 版本化注记 + §7.4 dated + ADR-079 §7.x addendum） | **已闭合** |
| ⑦ | **事实 ④ 过强**（`AxiInterconnect4x4` 可复用） | 事实 ④ 精确化 + 新增候选 **E** | **已闭合** |

oracle 的建议中「必须先修 `TcmAxiSlave` 才谈 D11 任何形态」已被画成**硬前置**（§1.3 / §3 / §7.2 / V7）。

## 2. critic 第 1 轮 —— **APPROVE_WITH_CONDITIONS · 0 BLOCKER · mergeable: yes · scope_exceeded: false**

契约面核查（critic 自述）：与已签批 ADR 无冲突（只新增 Draft）· 候选 A–E 齐备 · **未把「未决」写成「已决」**
（`Status: Draft` + 列名「供裁决参考，非已决」+ §5「我的推荐」+ §7.1 越权声明）。

| SHOULD_FIX / NITS | 处置 | 状态 |
|---|---|---|
| S1 **E 与取代范围自相矛盾**（E 走 full 互连，而 §4 写「保留 = 不经 full 互连」）| 取代范围**按路径参数化**：元数据 + §4 两处同时改（E ⇒ 该句一并失效；C ⇒ 完整取代）| **已闭合** |
| S2 **事实 ⑦ 机制与可达性均不成立** | ⚠️ **经我亲自复核确认 critic 正确**：`tcm_wr_valid = w_active & w_fire & !r_active`（`:162`）⇒ 读写互斥，「读拿到写地址」**不可达**。已重写为**真实形态**：`w_ready = w_active` 恒收 W beat 但 `tcm_write` 不拉高 ⇒ **写 beat 静默丢失**（并登记其可达条件与 DMA 暂不触发的原因）| **已闭合** |
| S3 **V8 判据测错对象**（写根本没进 TCM ⇒ 断言平凡通过）| V8 改为「逐拍核 `tcm_write` 脉冲数 == beat 数 · 内存终值 == 手推」，并显式注明**不是**「读是否被污染」| **已闭合** |
| S4 **共性必修漏 capability 载体**（`axi-slave-conformance` 只有 Lite slave 的 BREADY 保持 Requirement）| §3 共性必修补 `openspec/specs/axi-slave-conformance/spec.md` 行 | **已闭合** |
| N1 E 列「CTEST_TOTAL = 0」与 V2/V6 矛盾 | 改 **≥ +1**（串行不变量探针是新测试）+ E 行标「可行性待实测」| **已闭合** |
| N2 头部缺 `取代关系` | 已加（标注**计划** · 范围随裁决路径参数化）| **已闭合** |
| N3 Q0「三通道 vs 五通道」措辞易混 | Q0 改为 5 / 7 通道的显式分解 | **已闭合** |

---

## 3. 状态与残余

| 项 | 值 |
|---|---|
| ADR-084 Status | **Draft**（**未裁决 · 未实施**；非「完成」状态 —— 依 §ADR 完成的标志，Draft 不能标已决）|
| 正文行数 | **172 行**（< 250）|
| 机械证据 | `verify_docs_links.sh` PASS（ADR 属 L2 不扫）· `verify_arch_ledger_residuals.sh` PASS |
| 待用户裁决 | **Q0 → Q1 → Q2 → Q3 → Q4**（§5；Q0 未答则 Q1–Q4 不成立）|
| 裁决后 | 转 `Proposed`/`Accepted` 并按 §4 写 D11 部分取代（ADR-078 §2.11 注记 + §7.4 dated）+ ADR-079 §7.x addendum |
| 尚未实测的两条（如实登记） | ① **E 的可行性**（`AxiInterconnect4x4` 的 `Map` 能否表达 2 master → 1 slave）② fact ⑦ 的真实故障形态（critic 的复核建议：W burst 中撤销 `awvalid` 后启 AR，逐拍核写入完整性）|

---

## 4. 裁决（2026-11-30 · 用户）与收口

| 项 | 裁决 |
|---|---|
| **Q0** DMA 源/目标 | 目标 = I-TCM · **源在外部** ⇒ mux = 5 通道（fetch AR/R + DMA AW/W/B）|
| **Q1** 是否必须 DMA 写 I-TCM | **是** ⇒ C 不可行 |
| **Q2** 是否需要并发 | **不需要** ⇒ B（ID 路径对内存侧无收益）|
| **Q3** 仲裁粒度 / 停摆上界 | **每 burst 切换 · fetch 停摆 ≤ 1 burst**（仓内无总线超时 ⇒ 靠 burst 长度保证）|
| **Q4** 是否接受先修 slave | **接受** ⇒ 升级为 **D3 硬前置批** |
| **结论** | **D1 = B（共口 + 2:1 单事务串行 mux）** |

**收口动作（architect · 已执行）**：
1. `ADR-084` 转 **Accepted**（决策面 D1–D3；A/C/E 标「未采纳」并留理由；Q0–Q4 转「裁决记录」）。
2. `ADR-078 §2.11 D11` 处加**版本化注记**（部分取代：失效 = 「1 master × 1 slave」论证；保留 = 「DMA 目标 = I-TCM」+「不经 full 互连」）。
3. `ADR-078 §7.4` 新增 **dated 订正**（实现形态；不改 §2 决策文本）。
4. `ADR-079 §7.2` 新增 **dated addendum**：AC-12 / N5 **闭环**（并登记「端口面仍 11 根」）。
5. ADR-084 §4 改写为「已执行」，并删去「E 的 tie-off 可行性待实测」（随未采纳作废）。

**残余（跨角色）**：
- **planner**：roadmap 的 C-B1 状态回填（未裁 → **已裁 = B**）+ C-B3/C-B4 的前置更新；
  另需为 **D3（`TcmAxiSlave` B 保持修复 + `axi-slave-conformance` spec 扩展）** 立项（它现在是 C-B3 的**硬前置**）。
- **builder**：实施按 **D3 → mux/装配** 顺序；V1–V8 的判据在 change 内落实。

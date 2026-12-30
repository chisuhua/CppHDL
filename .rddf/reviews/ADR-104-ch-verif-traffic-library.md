# ADR-104 审稿记录 —— canonical MemMapped 测试流量库（`include/ch-verif/`）

- **产物**：`docs/adr/ADR-104-ch-verif-traffic-library.md`（Status = **Proposed**，待用户签批）
- **契约详文**：`docs/architecture/ch-verif-traffic-library-contract.md`
- **来源请求单**（材料 · 非决策记录）：`.rddf/reviews/ch-verif-traffic-library-design-2026-12.md`
- **审稿轮次**：oracle **2 轮**（第 1 轮 + 1 次复审）→ critic **1 轮**（arch 档）= 本 ADR 的全部额度
- **最终结论**：critic `APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER** · 3 SHOULD_FIX + 2 NITS **已全部收编**
- **誊写人**：architect（build agent 主会话）· 誊写日期 2026-12-30

---

## 0. 意图检查点处置记录（oracle 调用前的闸门）

| 项 | 处置 |
|---|---|
| 意图是否已定 | ✅ 已定。意图陈述由**用户 5 项裁决**（2026-12-30）直接给定：三件套形态 / 落点 `include/ch-verif/` / 首版无随机化 / 只做 canonical 层 / `ch-*` 口径用「具名例外行」；范围边界（不改硬件 IP 行为 · 不改 canonical 端口束 · 不改 `MemMappedCore` · 不做协议层 · 覆盖率机制不入本 ADR · 不动存量测试 · 不写实现代码）亦由用户给定 |
| 是否存在 ≥2 种合理解读 | ❌ 否（用户已逐项裁决，4 处曾需裁决的分歧均已闭合） |
| 是否调用 metis | ❌ 未调用 —— 意图由用户权威给定（metis 的「隐藏意图」是模型猜测，**不构成**决策依据）；可枚举的歧义 / slop / 边界情况由两轮 oracle 枚举并已闭合 |
| 是否问用户 | ✅ 是 —— 两次（① 形态/落点/随机化/协议层四选；② `ch-*` 口径「具名例外行 vs 全局扩义」）⇒ 用户均已裁决并写入 ADR 元数据「用户裁决记录」 |
| 判定行状态 | oracle 第 1 轮：`判定: REJECT`（7 BLOCKER + 2 SHOULD_FIX + 1 NITS）；oracle 复审轮：`判定: REJECT`（余 F1–F4 为**契约详文行级错误**，F5/F6/F7/N1 已闭合）；critic：`APPROVE_WITH_CONDITIONS` + `mergeable: yes`（**无** `判定:` 行 —— critic 的裁决信号是 `mergeable` + BLOCKER 数） |

---

## 1. oracle 第 1 轮（`判定: REJECT`）

**根因**：用户四项裁决技术成立，但草案存在四处**契约错位**：① 把 `ch-dev` 的「合计单 outstanding」与 L2 的 W skid 当成 canonical 全局规则，且缺「谁拥有 `tick()`」的时钟调度模型；② 把 `ch-dev` RAM 私有的 4B / 错误码语义硬塞进通用 Responder，又与「库内无业务语义」自相矛盾；③ 混淆「TB 外部存储激励源」与「抄 DUT 内部实现的 shadow」，未钉死观测点，允许读回 BFM 自己刚写入的输入槽位造成恒绿；④ Amends 漏掉被实质修订的已签批 ADR 本体，护栏照抄 `ch-dev` 模板会误伤 V7 自身测试，V1–V10 多条判据可假绿或必红。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **F1** D6 三约定互斥 / `id` 不能作配对键 / W-before-AW 指引死锁 / 缺时钟所有权 | BLOCKER | **D5 重写**为「单调度器 + 非阻塞句柄内核 + 读/写两条 FIFO 记分板」：一拍微步（驱动 → `eval_combinational` → **沿前**采样 → **仅调度器** `tick()` → 用沿前快照更新）；句柄式内核 + 阻塞式便利包装；顺序契约 = ADR-092 的**按方向单 outstanding、按方向按序**；`id` 只作**逐笔断言**不作 map 键；写通道两 `valid` **各自**等各自 `ready`；超时上界 + 抛异常；`last` 位置/总拍数断言 + 逐拍 `resp`/`corrupt` 序列；复位契约 | ADR §2.5 · 契约 §1 / §3.2 / §3.3 |
| **F2** 角色闭合只覆盖点对点 + 绑内部驱动口 + `rst_n` 无人负责 + V1 术语错 | BLOCKER | D2 增：**同实例 Driver+Responder 并发**与 **≥2 Driver 争用**为必需能力；绑定三硬规则（`num_srcs()==0` + node id 在 `data_map()` + 失败 `throw std::logic_error` 非 `assert`；构造时初始化本角色驱动的 `ch_in` 叶；`rst_n` 与 `direct_*` 归场景 harness；**只绑未连接边界口**）；V1 改为「端口束**对象类型**不可互换」+ compile-fail TU | ADR §2.2 · §4.3 · V1 / V2 / V7 · 契约 §2.1–§2.4 |
| **F3** Responder 硬编码 `ch-dev` 私有语义 + 两载体 + 字节道公式缺失 | BLOCKER | D3 改为「TB 参数化字节存储 + canonical 协议机制；**错误由场景注入**」⇒ 库内无 `ch-dev` 语义常量；补 `byte_addr(k,i) = (beat_addr(k) & ~(SW-1)) + i`；错误码**分层**（Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay`） | ADR §2.3 · §1.2 ⑨⑩ · V4 / V7 · 契约 §4.1–§4.5 / §9 |
| **F4** 白名单/黑名单混用 + 照抄 ch-dev 护栏判 V7 红 + `.d` 闭包 + CI 可达性 | BLOCKER | 三判据按本库形态重写：**C1** 库源码**正向白名单**（只扫 `include/ch-verif/**`，测试 `.cpp` 不纳入）· **C2** 生产面反向禁令 · **C3** 纯库 `.d` 闭包（专设 target，CI 先 build 且断言 `.d` 非空）；V10 加「目标名不得含子串 `ch_dev`」 | ADR §2.3 · V10 · 契约 §7 |
| **F5** shadow 所有权错 + 恒绿漏洞 + 误杀预装载图案判据 | BLOCKER | D4 改为**双白名单**：期望来源（手推字面量 / 预装载图案 / 协议不变量；禁 training、禁库内复刻 DUT 状态机）+ **观测点**（只能取 DUT 拥有的端口；严禁读回 BFM 自驱 `ch_in`）；按方向分归属 | ADR §2.4 · V8 / V9 · 契约 §5 |
| **F6** Amends 漏 ADR-098 D6 / ADR-101 D5 + 登记口径写错 + `FABRIC_DENY` 定性 + 根 AGENTS 余量 | BLOCKER | Amends 扩为 4 项（后扩 5 项）；登记口径改「按三态判定结果」且被聚合头引用的子头**不登记**（R5）；**根 AGENTS 799 B 预算纪律**写入 §4.2 / V11；V11 补 5 个漏跑护栏 + 2-TU ODR 新目标 | ADR Amends 表 · §2.1 · §4.2 · V9 / V11 · 契约 §7 |
| **F7** 一文档一决策 + D4 降级 + 术语混称 + D2 残留 | SHOULD_FIX | `.verif` 降为 §2.6 非目标，否决理由改正（IR 无运行期变量/读值槽/地址索引存储 + `.verif` 两执行后端一致性成本；**明说扫描期展开可行、字面量不兼容不是理由**）；术语拆分「`.verif` 两执行后端」vs「Simulator 双后端」；删 `.rddf/checks/` 残留；写入「不动存量测试」 | ADR §2.6 · §3 表 19–20 行 |
| **F8** 位宽静态边界 | SHOULD_FIX | D2 加 `static_assert(DW == 8*SW && SW <= 8 && AW <= 64 && IDW <= 64)` + 负例 TU | ADR §2.2 · 契约 §8 |
| **N1** 事实描述失准（AXI-Lite 夹具反压、行号、锚点行号） | NITS | 事实 ⑫ 改为「只等 `bvalid`/`rvalid`、**不等**请求通道 ready ⇒ 不容忍请求通道反压」；事实 ⑬ 行号补 `211-264`；事实 ⑱ 锚点改 `:42` | ADR §1.2 ⑫ ⑬ ⑱ |

## 2. oracle 复审轮（`判定: REJECT`）

**判定摘要**：F5 / F6 / F7 / N1 **已闭合**；F8 主体闭合（附 1 条 AC 索引 SHOULD_FIX）；**F1–F4 为部分闭合**，其中 F2 / F3 / F4 各含 1 条**落在已声明闭合落点内的修订回归**（= 我新写的契约详文的行级错误），非决策问题。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **F2 回归** 契约 §2.1 把 Responder 的三个 `*_ready` 列错方向；§2.3 对 `ch_out` 调 `set_input_value` 会编译失败 | BLOCKER | 按 `mem_mapped.h:174-206,230-262` **逐叶重写**两张表 + 拆成 Driver/Responder 两张初始化表 + 加方向相反告警 | 契约 §2.1 / §2.3；**机械核验**：`MasterPorts` = 20 `ch_in` / 13 `ch_out`、`SlavePorts` = 13 `ch_in` / 20 `ch_out`，字段名逐字对上 |
| **F3 回归** 契约 §4.4 把 **bridge** 列为「`len=1` → `len+1` 拍 `SlaveErr`」；cache `up` 漏「窗口内」限定 | BLOCKER | 改为**四行逐载体表**：RAM / RegBlock（`SlaveErr` 多拍）· cache `up`（**窗口内**才 `SlaveErr`；窗口外 P7 1:1 透传不校验 `len`）· **bridge**（`fabric` 是主端面**不能用 Driver**；CPU 侧非法帧**本地消费** ⇒ `opcode_err` 单拍脉冲 + 下游请求计数不增 + 无 `r_out` 响应 ⇒ 既非 `SlaveErr` 拍也必超时） | 契约 §4.4 · ADR V7⑤ · 依据 `mem_bridge.h:188,268,278,380-384,421-428,442-446` + `ch-cache/AGENTS.md:57-58,73` |
| **F4 回归** C1 正向白名单**漏标准库头豁免** ⇒ `<vector>`/`<stdexcept>` 全判红，与 D2 的 `throw std::logic_error`、D5 的逐拍 `std::vector` 收集**直接互斥** | BLOCKER | C1 增「系统 / 标准库头 `#include <...>` 一律豁免」+ `--self-test` 正例（合法 `<vector>`/`<stdexcept>` 不误报）；C3 点明按路径段 `CMakeFiles/<target>.dir/` 精确匹配 | ADR §2.3 · V10 · 契约 §7 |
| **F1 残留** 两阶段方法名未定义 + `driver.step()`「推进一拍」与 H1 矛盾 + 调度器缺退出语义 | SHOULD_FIX | 拆为 `drive_phase()` / `update_phase(snapshot)` + `step_once()` / `run_until(done, max_cycles)`（**完成 ⇒ 正常返回**；到界未完成 ⇒ 异常） | 契约 §1 / §3.1 |
| **F8 附项** 位宽负例 TU 只在风险表，未进 V 编号 | SHOULD_FIX | 负例 TU 挂进 **V1**（4 类各 ≥1 compile-fail TU + 边界合法正例对照）；契约 §8 同步 | ADR V1 · 契约 §8 |

## 3. critic 第 1 轮（arch 档 · `APPROVE_WITH_CONDITIONS` · 0 BLOCKER）

**结论要点**：D1–D5 与 4 项 Amends 逐条比对 **ADR-092 / ADR-098 / ADR-101 后无冲突** —— 「具名例外行」正是 ADR-101 D5 `:168`「分类登记承担语义」机制自身的形态，**与原意相容、不弱化原不变量**；ADR-098 D6 开口**必须且方式恰当**（沿用 ADR-099 Amends ⑦ 在案判例）；`FABRIC_DENY` 定性与脚本实际能力一致。契约详文端口面经**独立抽验**（`mem_mapped.h:174-206` = 20/13）。V1–V12 **未见恒绿判据**。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **S1** 同文副本遗漏（ADR-104 §1.2 ⑳ 自列 3 处，Amends 只覆盖 1 处 + 源头） | SHOULD_FIX | Amends 增 **⑤** 覆盖 `docs/architecture/generic-interconnect-architecture.md` §10 库族分类表；**并显式留档**「刻意不同步须留痕」：`include/interconnect/fabric/AGENTS.md:7`（陈述装配层自身不用 `ch-` 前缀）经核**无需修订**；§4.2 连带义务补「同文副本同步」 | ADR Amends 表 ⑤ + 副本处置留档 · §4.2 |
| **S2** V9 第二条「仓内无 training 路径」为散文判据（实施者声明即可平凡满足） | SHOULD_FIX | V9 改写为**可审计形态**：① 逐场景登记期望来源（∈ 手推字面量 / 预装载图案 / 协议不变量）② **期望容器的赋值右值不得引用 `get_port_value` 的返回值**（grep 可核）③ 场景显式列出属 DUT 输出侧的观测端口 | ADR V9 |
| **S3** Status 行超载（承载整轮审稿史） | SHOULD_FIX | Status 收敛为「**Proposed**（双审完成 · 0 BLOCKER · 待用户签批）」；审稿史移入本文件 | ADR Status 行 + 本文件 |
| **N1** 根 AGENTS「只原地改数字」与「变更靠注释行登记」惯例有张力 | NITS | §4.2 增「**变更记录落点** = `.rddf/checks/`（`guard-reachability.md` 或 `ch-verif` 库级台账）留一行」 | ADR §4.2 |
| **N2** V6 的 grep 判据未配投毒自证 | NITS | V6 增反向判据「注入业务魔数后该 grep 判据**必红**」 | ADR V6 |

---

## 4. 未覆盖项与后续（交回主会话）

| # | 项 | 归属 |
|---|---|---|
| ① | **用户签批**（Status `Proposed` → `Accepted`） | 用户 |
| ② | **change 立项**（关联 change 仍为 `backlog: ch-verif-traffic-library-2026-12` 占位；AC 编号待回填） | planner（**architect 不创建 openspec change**） |
| ③ | V9 的可审计形态细化（登记面载体 + grep 判据落点） | planner 在 change AC 中收口 |
| ④ | Amends ①②③⑤ 的 dated 段落回写 + `include/AGENTS.md` 分类表与 `STRUCTURE` 目录树同步 + `generic-interconnect-architecture.md` §10 同步 | builder（实施轮） |
| ⑤ | 本 ADR 未写入**任何代码**；实现全部留给后续 change | builder（实施轮） |

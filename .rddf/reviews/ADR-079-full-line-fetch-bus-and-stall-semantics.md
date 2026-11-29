# ADR-079 审稿记录 —— full 线取指链的形态与反压语义

- **对象**：`docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md`（**Status = Draft**）
- **审稿链**（§审查配对 architect 行）：**oracle（先行 · 对抗式）→ critic（arch 档）**
- **轮次**：oracle **第 1 轮**（完成 · 产出 5 BLOCKER / 4 SHOULD_FIX / 1 组 NIT）⇒ **critic 尚未开始**（oracle 判定「当前 ADR 不足以进入 critic 轮」）
- **审查预算**：ADR 级 = oracle 1 轮 + critic 1 轮（BLOCKER 闭合后允许 **1 次复审**）⇒ **oracle 额度已用 1/1**（复审走 critic 轮）
- **判定**：**REJECT（待返工）** —— 5 条 BLOCKER 未闭 ⇒ ADR **不得**转 `Accepted` ⇒ **不得**进 critic 轮

---

## 一、oracle 第 1 轮 findings · 逐条状态

| # | 严重度 | 一句话结论 | 状态 | 处置 / 落点 |
|---|---|---|---|---|
| **B1** | BLOCKER | 承重前提「事实 ⑤（`ready` 与 `data` 天然错 1 拍）」**与实现相反** ⇒ 实现两条路径都 **`ready` 与 `data` 同拍** ⇒ 且**已签批 capability `rv32i-i-l1-timing` Req 3 与实现不一致**（Req 3 写「数据在下一拍可用」）⇒ ⇒ 全线的对齐契约 / K-1 / R-3 / AC-5 都建在错误前提上 | ✅ **已改 ADR**（事实⑤/事实⑬ 改写 + K-1 删「对齐寄存器」+ R-3 理由改写）⚠️ **能力面缺口未闭** | ① **ADR 侧**：事实⑤ 改为「`ready` = **数据此刻可用**（观测拍）· 请求拍 T ⇒ 数据在 T+1（hit）/ T+N（miss）」；**删除**「取指侧必须自己插对齐寄存器」（在正确口径下**多插一拍会把 pc 与指令错开一个字**）⇒ R-3 的**结论保留**（不需额外 PC 延迟寄存器）但**理由改写**为「**对齐靠 PC 冻结天然成立**（PC 只在指令被取走时前进 ⇒ 冻结期间 PC 不动 ⇒ 数据返回拍与 PC 同拍）⇒ ⇒ 不需要额外的 PC 延迟寄存器」（= ADR rev.1 现文表述 · N3 订正）。② **能力面缺口**：本 ADR 的**硬前置** = `rv32i-i-l1-timing` Req 3 与归档 change `design.md` §5.2 的**口径订正**（实现为准）⇒ **走 openspec delta 的独立缺陷单**（planner 侧，不在本 ADR 内改写） |
| **B2** | BLOCKER | D2 的「`valid` 清零」是**无条件 kill** ⇒ 与 hazard `stall` 同拍时**丢指令**（ADR-048 缺陷 A 同型）⇒ kill 站点族与优先级未定义充分 | ✅ **已改 ADR** | D2 改写为**三态表**（hold / bubble / kill，引用仓内先例 `id_stage.h:55-64` 的 `freeze`=保持 / `stall`=装气泡 / `flush`=kill）：`fetch_stall & !hazard_stall` ⇒ 清 valid；`fetch_stall & hazard_stall` ⇒ **保持** valid（不杀）；`flush`/`trap_flush` ⇒ kill（优先级最高）⇒ 并写死「skid 排空 MUST 与 IF/ID 实际装载同拍原子 ⇒ fetch_stall 期间 MUST NOT 排空」|
| **B3** | BLOCKER | D2 **完全没有定义「取指请求-接受」两相协议** ⇒ 按 ADR 字面实现会**每两条指令跳一条**（PC 跳过 A+4） | ✅ **已改 ADR** | 新增 **D2′（请求-接受两相协议）**：请求拍 T 呈现地址并冻结 PC ⇒ `ready` 高的那一拍 = 数据有效拍 = 指令被取走拍 ⇒ 之后才推进 PC / 呈现下一地址；`req` MUST 保持到 `ar_valid & ar_ready`（K-3 精确化：**整个 outstanding 期间**撤 `req` ⇒ AR 被撤回）⇒ outstanding ≤ 1（I-L1 同时只有 1 个 AR）⇒ 对齐推导见 D3/R-3 |
| **B4** | BLOCKER | D1「落点 = IP 级」与 **ADR-046 D1/D2**（「可复用微架构组件 MUST 住 `include/cpu/`」）冲突；且四条理由**两条不成立**（理由① 引错条款 + 被上级 ADR 自反；理由② example-only 债方向反了）⇒ ⇒ 落点裁决**未被证成** | ✅ **已改 ADR** | D1 重写：① 引用换成 **ADR-046 D1/D2**（D1 = 权威归属地 `include/cpu/`（唯一）· D2 表 = 流水线数据通路组件 → `include/cpu/pipeline/`）⇒ ⇒ **落库层才是合规选项** ⇒ ⇒ **D1 的落点改为「库层 `include/cpu/pipeline/`」**（选项 ③ 升为**采用**）② 删除被证伪的理由①②③ ④ 理由④ 补「复制 pipeline 顶层实现」这一被忽略的对象（ADR-077 D1 约束的是 **SoC 根**）⇒ ⇒ 代价改写为「库层出现**只被 full 线消费**的组件 ⇒ 需 per-line 标记 + per-line 护栏分组 + ADR-046 D1 措辞的 dated 订正（把「唯一权威」补成「mini 线微架构的唯一权威」+ 例外登记）」|
| **B5** | BLOCKER | 「模块类型名 = 产物级契约名」**已被 ADR-077 D2 / capability 现行文本取代**（明文**非契约**）⇒ ADR 事实② 的推理链失效 ⇒ 且 full 线 fork 的模块名与 capability Scenario 正面冲突 | ✅ **已改 ADR** | ① 事实② 改引 ADR-077 D2 + capability `rtl-hierarchical-output` 现行文本（Requirement「模块类型名**不是**契约」）② 「换不动」的真正依据改为「**mini 产物的 module 集 / 端口表 MUST 不变**（ADR-078 AC6/AC15）」③ **模块类型名裁决 = 沿用 `IfStage`**（两线产物是不同文件 ⇒ **零 spec delta** ⇒ capability Scenario 天然满足）⇒ 并登记「若未来改名 ⇒ 须同批收窄 Scenario + 登记 full 线 module 集（**禁**从 `ch_layer` 调用点派生期望 ⇒ 否则恒绿）」|
| **B6** | SHOULD_FIX | §5 多条判据**出生即绿 / 恒绿 / 不可执行**；且 AC 映射有误（AC-2 恒绿 ⇒ ADR-078 AC15 **未被满足**） | ✅ **已改 ADR** | §5 逐条标注**可执行性三分类**（有判别力 / 恒绿 / 不可执行）⇒ 恒绿项**如实登记为未覆盖**；AC-1 钉基线（`merge-base(main)`）并标注「本条单独无判别力」；AC-2 改为「**源 ↔ 产物交叉** + **独立于本批的冻结基线**」并**显式承认** ADR-078 AC15 未被本 ADR 满足（另立基线批）；AC-5 的源改为**已订正**的拍序表 + 钉死**周期观测口径**；AC-6 补前置（full 线地址映射未裁 ⇒ 本条**不可执行**，下沉 change）；AC-7 下沉 change；AC-9 删 C5 的 per-line 声称（C5 只判 `include/cpu/AGENTS.md` 与磁盘一致）；AC-11 补 tsv 目标行数（14 → 15）并订正「两行 `grouped_when=S4c-1`」的表述（实为 2 行 `=S4c-1` + 3 行 `S4c-1 起`）|
| **B7** | SHOULD_FIX | 「fork 差异白名单护栏」在两份文件各自演化后**可被同仓绕过**；缺「共享件修复未同步」的判别力 | ✅ **已改 ADR** | AC-3 补白名单**四要素**（锚定标记 + 期望条数 + 理由 + 失效条件）⇒ diff 基线 = **共享件的当前内容** ⇒ `--self-test` 投毒**必须含**「共享件加一行**白名单类**改动而 fork 未同步 ⇒ **必红**」（这才是 N5 的判别力来源）|
| **B8** | SHOULD_FIX | D5 把「fetch 与 DMA 是否共从口」留作未裁，但「结论仍成立」**越过未裁边界**；下游后果未登记 | ✅ **已改 ADR** | D5 改为「**共口 ⇒ 需 ID ⇒ 影响面登记**（I-L1 端口面 **11 → 13** · ADR-078 §7.1 的实现形态 · capability）⇒ ⇒ 这不是「措辞订正」级别」；AC-12 从「dated 订正措辞」升格为「**共口裁决 + 影响面清单 + dated 订正**」三件套，并写入**共口判据**（共口 ⇒ 需 `AxiInterconnect4x4` ⇒ 提前触发 S4c-3 ⇒ 与 ADR-078 D11「不经 full 互连」冲突 ⇒ ⇒ 共口 ⇒ D11 须同步复议）|
| **B9** | NIT | 事实表 4 处措辞不准（其中 1 处会被实施者直接踩） | ✅ **已改 ADR** | 事实⑫ 改为「**IP 级 `examples/riscv-full/` 零构建接线**（无 `CMakeLists.txt`）⇒ 零护栏覆盖的死代码面」（**不**说「full 线零 ctest target」—— `riscv-full-soc` 已有 target）· 事实⑤ 见 B1 · 事实⑨ 加限定「**协议层同型 ≠ `ready` 语义层同型**」· 事实⑦ 措辞放宽到「**整个 outstanding 期间**撤 `req` ⇒ AR 未握手即被撤回」|
| **O-1** | — | oracle 指出的**未被否掉的更优选项**：**pipeline 顶层模板参数化**（可消除 1.2k 行复制 ⇒ 直接消解 N1/N5）—— 但 ADR-078 D14 机制① 的否决理由（「改 `IfStage` 的模块名 ⇒ mini 产物变」）在 `ch_layer<IfStage>{"if_stage","IfStage"}`（**模块名显式给出**）下**不自动成立** | ⏸ **登记为待裁**（**不**在本 ADR 内重开 D14）| ⇒ 已登记为**用户裁决点 D-6** + 需一条 **builder 侧实测**（模板参数化是否保持 mini 产物逐字节不变）⇒ ⇒ 裁决输入缺「实测事实」⇒ ⇒ 已向用户提出 |
| **O-2** | — | oracle 指出选项 ⑥（复用 `io().stall`）的**结论正确但理由漏了 `freeze` 先例** | ✅ **已改 ADR** | §3 选项⑥ 的理由补 `freeze` 先例（`id_stage.h:55-64` / `rv32i_pipeline.h:955-957`「冻结 ≠ 气泡」已是本仓**已裁决形态**）⇒ ⇒ 它是 D2 的**加强论据** |
| **O-3** | — | 「混合落点」（fetch 组件入库层 + pipeline 顶层留 example）**不推荐** | ✅ 已登记 | §3 增一行（O-3）：不推荐（真触发 example-only 登记债 + 模糊「共享件零 diff」边界）⇒ 若要落库层，**两个都落** |

## 二、oracle 提起的**独立缺陷单 / 独立任务**（不在本 ADR 内）

| # | 事项 | 归属 | 状态 |
|---|---|---|---|
| **X-1** | **`ready` 语义口径不一致**：实现（`i_cache_sync.h:275,284` ⇒ 两条路径 `ready` 与 `data` **同拍**）vs 已签批 capability `rv32i-i-l1-timing` **Req 3**（「数据在下一拍可用」）vs 归档 change `design.md` §5.2（「N+4 ready / N+5 data」）vs `i_cache_sync.h` 头注释（自相矛盾）⇒ ⇒ **本 ADR 的硬前置** | **planner**（openspec delta 订正 capability + 归档件 dated 订正段）| ⏸ 待立 |
| **X-2** | `examples/riscv-full/` **无 `CMakeLists.txt`** ⇒ 零构建接线 ⇒ 零护栏覆盖的死代码面 ⇒ 须在 b1 落地前登记为已知缺口 | planner / builder | ⏸ 待立 |
| **X-3** | 护栏侧准备（b2 前置）：C1/C4/C6 按 `examples/riscv-full/src` 分组（C5 **无 per-line 维度** ⇒ 只登记不改）· `verify_riscv_soc_core_ports.sh` 加 `--line` + per-line 端口表（期望**禁**从 `ch_layer` 调用点派生）· 新护栏 `verify_full_fetch_isolation.sh` 的 AC-2/AC-3 + 投毒 | builder | ⏸ 待立 |

## 三、待用户裁决（oracle 新暴露 + ADR 原有）

| # | 问题 | 缺的输入 |
|---|---|---|
| **D-1'** | 落点（已由 oracle 收窄为「库层 `include/cpu/pipeline/`」为合规选项）⇒ ⇒ 剩余：**是否接受**库层落点 + **per-line 标记** + ADR-046 D1 措辞的 dated 订正？| 用户确认（技术结论已在 ADR D1 给出）|
| **D-6**（新） | **pipeline 顶层模板参数化**（vs 复制 1.2k 行）—— ADR-078 D14 机制① 的否决理由在「模块名显式给出」下**不自动成立** | **builder 侧实测事实**（模板参数化是否保持 mini 产物逐字节不变）+ 用户裁决 |
| **D-4'** | fetch / DMA **是否共从口**（⇒ 决定 I-L1 是否需 ID ⇒ 决定 ADR-078 §7.1 的实现形态是否要 dated 订正 + 是否与 D11 冲突）| 用户裁决（形态）|

## 三之二、critic 第 1 轮（arch 档 · 2026-11-29 · 判定 **REJECT** · mergeable: no）· 逐条状态

| # | 严重度 | 一句话结论 | 状态 | 处置 / 落点 |
|---|---|---|---|---|
| **B1** | BLOCKER | `ready` 口径的**订正范围漏了 ADR-078 §7.1 与两处人读载体** ⇒ 「以实现为准」只订正了一半 ⇒ 仓内仍留三处与实现相反的**规范性文本** | ✅ **已改 ADR**（rev.2）| 事实⑬ 扩为**五处**清单（capability Req 3 / 归档 design.md §5.2 / **ADR-078 §7.1** / `i_cache_sync.h` 头注释 `:37-41`·`:80` / `include/cpu/AGENTS.md` KEY FILES 行）⇒ **AC-13 同步扩为「五处同批订正」** |
| **B2** | BLOCKER | D2′ 决定修正「miss 期间保持 `addr`」契约，但该契约的**机器可读载体 `cpu-cache-subsystem`** 不在 D4/AC 的订正范围内 ⇒ full 线实现必然违反现行 Requirement | ✅ **已改 ADR**（rev.2）| D4 增列「`cpu-cache-subsystem` 的『地址稳定性』Requirement MUST 改写为『**outstanding 期间**保持 `addr` 不变』」⇒ 并入 **AC-8**（载体改为**三份 delta**：修 + 改 + 新建）⇒ §6 增「三份 delta MUST 同批落地」|
| **B3** | BLOCKER | D2 三态表要求 DA3 第④ 站点变成**条件式** kill，但 ADR 未写出新 select 形态 ⇒ 「朴素实现（四处各加 `fetch_stall`）」直接违反三态表行 2 | ✅ **已改 ADR**（rev.2）| D2 增「新 select 形态（承重）」：站点① `if_id_update_en` MUST 含 `!fetch_stall` · 站点④ 内层 kill 集改为 **`… | (fetch_stall & !hazard_stall)`**（**条件式**，非 `fetch_stall`）· 站点②③「**skid 排空不由此门控**」（排空 = 装 skid，不是装流上）⇒ 排空条件 MUST 独立表达 |
| **S1** | SHOULD_FIX | D1 理由②「登记债为零」与仓内事实相反 —— 库层落点在这条轴上**多出**一笔登记债 | ✅ **已改 ADR** | D1 理由② 改写为「**库层落点新增一笔登记债**（fork 顶层头的消费者在 example 侧 ⇒ 库侧消费者 == 0 ⇒ MUST 登记 + `EXPECTED_EXEMPT_HEADERS` 锚点 +1）· example 侧落点才天然零债」+ 先例（共享 pipeline 顶层**已在**登记表）|
| **S2** | SHOULD_FIX | 选项②误述 ADR-046 D1（「新增 example 专属件类别」—— 该类别**已存在**）| ✅ **已改 ADR** | D1 理由① 改引 **ADR-046 D2 表**（pipeline 顶层 = 流水线数据通路组件 ⇒ 落库层）· 删除「类别需新增」句 · 改述为「D1 的 MUST 只约束『可复用的』组件 ⇒ 落 example 侧须落进 D1 第 2 类『example 专属件』（**已存在**）⇒ 只需措辞 dated 订正」|
| **S3** | SHOULD_FIX | 「模块类型名沿用 ⇒ 零 spec delta ⇒ Scenario 天然满足」缺**承重前提**，且引用的 module 数错误（capability 写 **8** 不是 7）| ✅ **已改 ADR** | D1 补两条硬约束（① 保持与共享顶层相同的 **7 个 `ch_layer` 成员 + 同一批类型名** ② 新增取指组件 **MUST inline**（否则产物 = 9 个 module ⇒ 撞「MUST 含 8 个 module」））⇒ 并入 AC-9 / AC-11 · 「7 个 module」订正为「8 个 module」|
| **S4** | SHOULD_FIX | 未区分「产物 module 类型名」与「**C++ 类名**」⇒ 同名 ⇒ ODR 冲突 | ✅ **已改 ADR** | D1 写明「沿用」**仅指产物 module 类型名**；**C++ 类名 MUST 不同**（护栏 `scripts/verify_header_odr.sh`）|
| **S5** | SHOULD_FIX | D2′「接受相 ⇒ 该拍才推进 PC」与 D2 行 4「hazard_stall ⇒ PC 冻结」同拍无优先级 ⇒ 二义直接决定 skid 内容是否为唯一副本 | ✅ **已改 ADR** | D2 增「**推进 PC = `ready` 高 ∧ ¬`hazard_stall`**（hazard 冻结**优先于**取指推进）」|
| **S6** | SHOULD_FIX | 事实⑤遗漏 `hit`/`miss` 的**一拍地址错位** ⇒ 跨 line 边界即使已缓存也必发一次 AR ⇒ I-L1 的 hit 路径在流式取指下**实际不可达** | ⏸ **降级为 b1 的 P0 实测任务**（按 critic 建议：实测前**不得**写成期望值）| 事实表新增 **⑬′**（标 ⏳ 待实测 + 推演依据 + 探针定义）⇒ **AC-5 增形态⑤**「跨 line 边界的『多一次 AR + 停顿』⇒ 实测前 MUST 作为**待确认形态**列出，**禁**写成期望值」⇒ D4 边界范围随之待实测后定 |
| **S7** | SHOULD_FIX | AC-2 承认「AC15 未被满足 ⇒ 另立基线批」，但该批**无归属、无时序** | ✅ **已改 ADR** | §6 增「**冻结基线批 MUST 落在 b1 之前或同批**（否则 D14 的保护面在 b1 期间无护栏）⇒ 该批**不**属 b2」+ AC-2 载体写明责任批次 |
| **S8** | SHOULD_FIX | AC-12 的修订工具错配 —— ADR-078 **D11 是决策**，不能用 dated 订正改 | ✅ **已改 ADR** | AC-12 拆两半：**§7.1 = 实现形态 ⇒ dated 订正**；**D11 = 决策 ⇒ MUST 走取代/修订流程** |
| **N1** | NIT | 头注释的 hit/miss 互斥句未列入 AC-13 | ✅ **已合并进 B1** | AC-13 清单含 `i_cache_sync.h:37-41`/`:80` + `include/cpu/AGENTS.md` KEY FILES 行 |
| **N2** | NIT | 「下沉 change」的条目（AC-6/AC-7）未进入可回填义务清单 | ✅ **已改 ADR** | §5 增「**回填义务**：AC-6/AC-7 的下沉条目 MUST 回填进 b1/b2 的 AC 映射表 ⇒ 否则永久不可执行」|
| **N3** | NIT | 审稿记录的 R-3 处置措辞与 ADR 现文不一致 | ✅ **已订正**（本文件 §一 B1 行）| 措辞对齐 ADR rev.1 现文 |

## 三之三、critic **复审轮**（arch 档 · 2026-11-29 · 判定 **REJECT（1 BLOCKER · 上一轮 3 BLOCKER 已闭）** · mergeable: no）· 逐条状态

> **复审范围**：只验上一轮 B1/B2/B3 的闭合 + 本轮新增 diff（**不全文重审**）。

| # | 严重度 | 一句话结论 | 状态 | 处置 / 落点 |
|---|---|---|---|---|
| B1/B2/B3（上一轮）| BLOCKER | ✅ **真闭合**（critic 逐条核验：五处载体齐 / D4 末条 + 三份 delta + §6 / 新 select 形态三要素）| ✅ **已闭合**（不重开）| — |
| S1–S8 / N1–N3（上一轮）| SHOULD_FIX / NIT | ✅ **8/8 + 3/3 落文本**（逐条核对到位，**无改偏**）| ✅ **已闭合** | — |
| **B4** | BLOCKER | **§3 选项表与 D1 理由② 自相矛盾**：§3 仍留着「登记债为零 / 同为零」的**旧表述**（rev.2 已被证伪）⇒ ⇒ 实施方按 §3 就不登记 ⇒ ⇒ b1 必撞 `verify_example_only_headers` R4 | ✅ **已改 ADR**（rev.3 · **自验**，见下注）| §3 选项② 改为「登记债轴：**库层 = +1 笔**（登记表 + 锚点 39 → 40）· **example 侧 = 0 笔** ⇒ 该轴**不支持**选项②」· 选项③ 改为「**登记债 = 1 笔**」· **N3′** 代价表补「example-only 登记债 = 1 笔（b1 落地前 MUST 同批完成）」 |
| **S9** | SHOULD_FIX | D2「新 select 形态」把 ADR-048 DA3 的站点②/③ **标反**（DA3：② = `skid_valid` **清空**条件 `:334` · ③ = `skid` **填充排除**条件 `:316`）+ 括注术语与实现相反（「排空 = 装 skid」实为「**排空 = 把 skid 的内容装进 IF/ID**」；「装 skid」= 填充）| ✅ **已改 ADR**（rev.3）| 站点标注改正 + 括注改为「排空 = 把 skid 的内容装进 IF/ID（不是『装 skid』；『装 skid』= 填充 · `:309-320`）」 |
| **S10** | SHOULD_FIX | D2「排空条件 MUST 独立表达」欠规格：未给排空路径的 `valid` 规则 ⇒ 照字面实现会把排空进来的指令标成无效（D2 表行 2 明令禁止的后果）| ✅ **已改 ADR**（rev.3）| D2 增「**排空路径的 `valid` 规则（承重）**」（排空拍 ⇒ IF/ID 装 `skid_instr`/`skid_pc` 且 **`valid` MUST 置 1**，**不取** `instr_ready` ⇒ 排空路径与流上路径的 `valid` 赋值**分离**）⇒ 三态表**补一行**「skid 非空 ∧ 排空」（PC 冻结 · `valid` = 1 · skid 清空）⇒ 并注明「**b1 的 design.md MUST 先写死该形态**，再进 AC-4 的逐拍 golden」 |
| **N4** | NIT | 事实⑥「顺序取指下 `miss` 几乎恒高」与事实⑬′ 的机制冲突（实际只在**跨 line 边界**那一拍为高）| ✅ **已改 ADR**（rev.3）| 事实⑥ 改为「`miss` 是**自由运行**信号（**不携带请求信息**）⇒ 推进判据只能是 `ready`」（操作结论不变，只订正措辞）|

> ⚠️ **rev.3 的验证状态**：critic **复审额度已用尽**（第 1 轮 + 复审 = 2/2）⇒ ⇒ **B4/S9/S10/N4 的闭合为 architect 自验**（纯文字改动 · 已逐条比对 critic 的建议文本）⇒ ⇒ **未经 critic 第 3 轮复验** ⇒ ⇒ 转 `Accepted` 的**最后一步需用户裁决**（接受自验 / 授权第 3 轮 critic = 突破「2 轮」上限）。
> ⚠️ critic 指出的**待 verifier 实跑项**：`scripts/verify_example_only_headers.sh`（确认库层落点未登记 ⇒ R4 必红 · 登记后转绿 · 锚点 39 → 40）⇒ ⇒ 交 verifier。

## 四、结论

- **ADR 状态 = `Accepted`**（rev.3 · 2026-11-29；决策面 = D1–D5）；**oracle 第 1 轮**（5 BLOCKER）· **critic 第 1 轮**（3 BLOCKER + 8 SF + 3 NIT）· **critic 复审轮**（确认上一轮全闭 + 新增 1 BLOCKER B4 + S9/S10 + N4）⇒ ⇒ **三轮的文本侧 finding 全部闭**（B4/S9/S10/N4 为 **rev.3 自验**）。
- **转 `Accepted` 的授权**：复审额度 **2/2 已用** ⇒ 按「第 3 轮起须用户明确批准」的纪律，**用户于 2026-11-29 明确裁决接受 rev.3 的自验闭合**（选项 A），未开 critic 第 3 轮。
- **审稿预算**：oracle **1/1 已用**（不重跑）· critic **第 1 轮 + 复审 = 2/2 已用** ⇒ ⇒ **未开第 3 轮**（用户裁决接受自验闭合）。
- **未决项（均不属本 ADR 的决策面）**：① **D-6**（fork 实现方式 = **b1 的 P0 实测二选一** · 不改变 D1 落点）② **D-4′**（fetch / DMA 共口 = **b2 前置**裁决 · AC-12 的输入）③ **X-1**（`ready` 口径五处订正 = AC-13 · **实施前置**）④ **S6**（`hit` 滞后一拍 ⇒ b1 的 P0 实测 · AC-5 形态⑤ 禁写期望值）。
- **待 verifier 实跑项**：`scripts/verify_example_only_headers.sh` —— 确认「fork 顶层头在 `include/cpu/pipeline/` 且消费者在 example 侧」时必红（R4）、登记后转绿、`EXPECTED_EXEMPT_HEADERS` 锚点 39 → 40 同步。

---

## 五、b1 的 P0-2 实测记录（2026-11-29 · 事实⑬′ 复测 · 过程日志）

> **本节是过程日志**（探针 · 逐拍表 · 被推翻的判断）⇒ 按 ADR 的纪律**不进决策文档正文** ⇒
> ADR-079 的 §7.1 只保留「被推翻 ⇒ 替换结论」并回指本记录与 ADR-080 的审稿记录。

### 5.1 两次探针（结论相反 ⇒ 第一次的读数作废）

| 探针 | 驱动方式 | 结果 | 判定 |
|---|---|---|---|
| **①** | TB 直接 `set_input_value(addr)` 后 `tick()` | `hit` 恒 1 · `data` 与当拍地址一致 · 跨边界不多发 AR | ❌ **作废**：受「仿真时序陷阱 **T2**」限制（沿前值 == 沿后值 ⇒ 0-cycle 与 1-cycle **不可判别**）|
| **②** | `addr` 经 `ch_reg` 驱动（等价 PC 寄存器 ⇒ 沿前值 ≠ 沿后值）| 见 5.2 | ✅ **有效** |

### 5.2 有效探针的逐拍表（先填 line `0x1000` = `0xAAAA0000..3`，再推进到**未缓存**的 `0x1010`）

| 拍 | `ic.addr` | hit | miss | ready | data | ar_valid | ar_addr |
|---|---|---|---|---|---|---|---|
| 3 | `0x100c` | 1 | 0 | 1 | `0xaaaa0003` | 0 | `0x1000` |
| **4** | `0x1010` | **1** | 0 | **1** | **`0xaaaa0000`**（旧 line 的字）| 0 | `0x1010` |
| 5 | `0x1014` | 0 | 1 | 0 | `0xaaaa0000` | 1 | `0x1010` |

⇒ **新 line 的首字拿到上一条 line 的字，且 `ready=1`（不停顿、零报错）**；AR **晚一拍**才发。

### 5.3 根因与被推翻的判断

- **根因**：`tag = addr[31:11]`（2 KB 区）· `index = addr[10:4]` ⇒ **相邻 line 的 `tag` 恒相等**；
  `hit` 比较「沿上采样的 `tag(index(addr(T-1)))`」×「当拍 `tag(addr(T))`」⇒ 跨 line 时相等 ⇒ **假命中**；
  `data` 取旧 index 的 line、`lane` 取新地址 ⇒ **混两拍快照**。
- **被推翻**：「地址刚变更那拍必判 miss」与「hit 在流式取指下不可达」两条**均不成立**（同 line 内 hit 正常）。
- **替换结论**：顺序取指（PC+4）在每个 **line 边界首字必然取错**且不触发反压 ⇒ 这是 b1 的**前置**，不是拍表细节。

### 5.4 后续

- **新决策已由 `ADR-080` 裁定 = 形态 ε**（判定 `aread` + `line` `sread` + `lane` 同源 + `ready` 组合 + `data` 接受拍锁存）。
- **探针源码**暂存仓外（`/tmp/opencode/s6b_probe.cpp`）⇒ **MUST** 在 b1 落成正式用例 + 投毒（还原 T2 读数形态 ⇒ 必红）。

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
| **B1** | BLOCKER | 承重前提「事实 ⑤（`ready` 与 `data` 天然错 1 拍）」**与实现相反** ⇒ 实现两条路径都 **`ready` 与 `data` 同拍** ⇒ 且**已签批 capability `rv32i-i-l1-timing` Req 3 与实现不一致**（Req 3 写「数据在下一拍可用」）⇒ ⇒ 全线的对齐契约 / K-1 / R-3 / AC-5 都建在错误前提上 | ✅ **已改 ADR**（事实⑤/事实⑬ 改写 + K-1 删「对齐寄存器」+ R-3 理由改写）⚠️ **能力面缺口未闭** | ① **ADR 侧**：事实⑤ 改为「`ready` = **数据此刻可用**（观测拍）· 请求拍 T ⇒ 数据在 T+1（hit）/ T+N（miss）」；**删除**「取指侧必须自己插对齐寄存器」（在正确口径下**多插一拍会把 pc 与指令错开一个字**）⇒ R-3 的**结论保留**（不需额外 PC 延迟寄存器）但**理由改写**为「PC 冻结 + 既有 1 拍 `fetch_pc_reg` ⇒ 天然对齐」。② **能力面缺口**：本 ADR 的**硬前置** = `rv32i-i-l1-timing` Req 3 与归档 change `design.md` §5.2 的**口径订正**（实现为准）⇒ **走 openspec delta 的独立缺陷单**（planner 侧，不在本 ADR 内改写） |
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

## 四、结论

- **ADR 状态保持 `Draft`**；oracle 的 5 条 BLOCKER 已在 **ADR 文本侧**闭合（见上表「✅ 已改 ADR」），但 **B1 的能力面缺口（X-1）** 与 **D-6/D-4' 的裁决输入** 仍是 **critic 轮的前置** ⇒ ⇒ **critic 暂缓**（oracle 明确：当前状态不足以进 critic 轮）。
- **审稿预算**：oracle 1/1 已用；critic 0/1 待前置闭完后启动；BLOCKER 闭合后允许 **1 次复审**（只验闭合）。

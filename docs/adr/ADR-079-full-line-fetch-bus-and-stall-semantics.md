# ADR-079 —— full 线取指链的形态与反压语义（fork 边界 · 局部 `fetch_stall` · ADR-048 变延迟重推导）

- **Status**: **Accepted**（**rev.4** · 2026-11-29 · 决策面 = **D1–D5**（rev.4 只改 D2′ 的接受相 / D3 的 R-1·R-3 / D2 站点③ 与三态表 / AC-4·AC-5 观测口径 / AC-7 / AC-13 ⇒ **D1 / D2 的三态语义 / D4 / D5 不变**）—— 审稿链：oracle 第 1 轮 REJECT（5 BLOCKER）→ critic 第 1 轮 REJECT（3 BLOCKER + 8 SHOULD_FIX + 3 NIT）→ critic **复审**（确认上一轮全闭 · 新增 1 BLOCKER B4 + S9/S10 + N4）⇒ 三轮 finding 全部闭环；**rev.3 的末次修正为 architect 自验，经用户 2026-11-29 明确裁决接受**；**rev.4 = critic 第 3 轮 + 定点复核**（用户逐次批准超预算）⇒ **APPROVE_WITH_CONDITIONS（`mergeable: yes`）**。**未决项均不属本 ADR 的决策面**：① `ready` 口径缺陷单 **X-1**（= AC-13 · **实施前置**）② **S6 已实测**（2026-11-29 · b1 的 P0-2 ⇒ 原推演**不成立**，但实测发现**跨 line 边界首字必假命中** ⇒ **该新决策已在 `ADR-080` 裁定 = 形态 ε**（本 ADR 的 **D2′ 与 D3/R-3 随之重推 ⇒ ✅ rev.4 已落地** · 见 **§7.1** 与 `ADR-080` §2 D5））③ **D-6**（fork 实现方式 = b1 的 P0 实测二选一 · 不改变 D1 落点）④ **D-4′**（fetch / DMA 共口 = **b2 前置**裁决 · AC-12 的输入）。审稿记录 = `.rddf/reviews/ADR-079-full-line-fetch-bus-and-stall-semantics.md`）
- **Date**: 2026-11-29（rev.1 = oracle 返工 · rev.2 = critic 返工 · rev.3 = critic 复审返工 ⇒ **转 `Accepted`** · **rev.4 = 按 `ADR-080` 形态 ε 重写 D2′/D3（critic REJECT → 定点复核 APPROVE_WITH_CONDITIONS）**）
- **Author**: architect 角色（build agent）
- **Parent**: **ADR-078**（`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` · **Accepted**）—— 本 ADR **不取代**它，只**细化**其 §2.3（D3 共享边界）与 §2.14（D14 取指接口 fork）的**未裁子项**
- **关联 change**: `backlog: rv32i-full-fetch-bus-2026-11`（**尚未立项** ⇒ AC 映射待回填）
- **同源上级**: ADR-046（唯一权威 · D1/D2）· ADR-048（取指 skid buffer）· ADR-070（成层）· ADR-077（两级顶层 · D2 模块类型名非契约）

---

## 1. 背景与问题

**双产品线**已由 ADR-078 裁定；S4c-0（空壳 + 元护栏）与 **S4c-1a**（I-L1 的 AXI4-full 读通道 + 修「假 line」）已闭。**S4c-1b** 要把 full 线的**取指链**建起来。

### 1.1 实测事实（可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | **mini 取指零反压**：`instr_ready` 接的是 `InstrTCM.ready`（**恒 true**）⇒ 取指没有「等待」语义 | `examples/riscv-mini/src/rv32i_core_top.h:208-209` · `include/cpu/pipeline/rv32i_tcm.h:73` |
| ② | **共享 pipeline 顶层硬编码取指组件**：`ch_layer<IfStage> if_stage{"if_stage","IfStage"}` ⇒ ⇒ **换不动**（C++ 类型硬编码）⇒ ⇒ 想换取指组件 ⇒ 必须 fork **顶层**。⚠️「模块类型名 = 产物级契约名」**已被取代**（ADR-077 D2 + capability 现行文本：模块类型名**不是**契约）⇒ ⇒ 「换不动」的真正依据 = **mini 产物的 module 集 / 端口表 MUST 不变**（ADR-078 AC6/AC15）| `include/cpu/pipeline/rv32i_pipeline.h:154` · ADR-077 `:32,78-88` · `openspec/specs/rtl-hierarchical-output/spec.md:718-744` |
| ③ | **取指边界 = pipeline 顶层的 IO**：`io().instr_addr`（出）/ `io().instr_data`（入）/ `io().instr_ready`（入）三根直连 `if_stage` | `include/cpu/pipeline/rv32i_pipeline.h:487-489` |
| ④ | **共享 `IfStage` 在 `instr_ready=0` 时不是「停顿」而是「丢弃」**：`instr_ready` 只出现在 2 处（skid 填充门控 `:315` · `if_id_valid_reg` 取值 `:385`）⇒ `pc_update_en`（`:184-190`）与 `if_id_update_en`（`:264-274`）**都不含**它 ⇒ ⇒ 拉低 `instr_ready` ⇒ **PC 继续前进 + IF/ID 继续装载 + `valid` 变 0 ⇒ 指令被丢掉** | `include/cpu/pipeline/stages/if_stage.h:57,184-190,264-274,315,385` |
| ⑤ | ⚠️ **I-L1 的 `ready` = 「数据此刻可用」（观测拍）**：`ready` 与 `data` 在**两条路径上都同拍** ⇒ 命中路径 `hit` 来自 1 拍 `sread` ⇒ 请求拍 T ⇒ 数据在 **T+1**；miss 路径 `fill_done_r`（寄存器）⇒ fill 完成拍 N+4 ⇒ 数据在 **N+5** ⇒ ⇒ **统一表述 = 「请求拍 T ⇒ 数据在 T+1（hit）/ T+N（miss，N ≥ 5）」** ⇒ ⇒ **取指侧不需要额外的「对齐寄存器」** | `include/cpu/cache/i_cache_sync.h:275,284,288`（`fill_done_r->next = fill_complete` ⇒ 完成后的**下一拍**才为高 · `ready` 与 `data` 同拍）| ⚠️ **re-date（2026-11-29）**：本行描述的是**当前实现**（**尚未按 `ADR-080` 形态 ε 修**）⇒ **不是权威**；权威口径 = `ADR-080` D1–D3。
| ⑥ | **`miss` 不被 `req` 门控**（`miss = !hit`，`hit` 来自每拍都发起的 `sread`）⇒ ⇒ 它是**自由运行**信号（**不携带请求信息**）⇒ ⇒ 推进判据**只能**是 `ready`，**不能**是 `miss`（⚠️ 它在顺序流式取指下的占空比由事实⑬′ 决定 ≈ 跨 line 边界那一拍）| `include/cpu/cache/i_cache_sync.h:153-163,285` | ⚠️ **re-date（2026-11-29）**：描述的是**当前实现**（尚未按 ε 修）⇒ 权威口径 = `ADR-080` D1–D3。
| ⑦ | ⚠️ **`req` 必须在整个 outstanding 期间保持高**：`ar_valid = miss & req & !fill_active & !fill_done_r` ⇒ **任何时候**撤 `req` ⇒ `ar_valid` 立即拉低 ⇒ **AR 未握手即被撤回**（零报错）| `include/cpu/cache/i_cache_sync.h:205,213` |
| ⑧ | **`fill_done_r` 会吞掉下一次 miss 的 AR 一拍** ⇒ 第二次及以后的 miss 拍数 **≠** 第一次 | `include/cpu/cache/i_cache_sync.h:213`（注释自陈）|
| ⑨ | **D 侧已有同型范式**：`DCacheSync → AXI4 full → TcmAxiSlave → DataTCM`（核内实例化 `dslave` + `ar_id` tie 0）⇒ ⇒ full 线取指可沿用这条**协议层**范式（零新协议）。⚠️ **限定**：D 侧是 **D-L1**（组合 `ready` + 读写 5 通道），I 侧是 **`ICacheSync`**（寄存器 `ready` + 只读 11 通道）⇒ ⇒ **协议层同型 ≠ `ready` 语义层同型** | `examples/riscv-mini/src/rv32i_core_top.h:186,312-318` |
| ⑩ | **ADR-048 的三条前提依赖「imem = 1 拍 `sread`」**：skid 深度 1（前提：停顿已冻结 PC ⇒ 在途至多一条）· `primed`（前提：**解释器**的同步读端口在复位期照常采样 ⇒ 复位后首拍幻影装载）· `fetch_pc_reg` 单拍对齐 | `include/cpu/pipeline/stages/if_stage.h:252,280-298,358-399` · ADR-048 §1.3.3 / §8 |
| ⑪ | **护栏扫描面不含 full 线**：C1/C4 只扫 `include/cpu/**` × `examples/riscv-mini/src/**`；V4 只扫 `examples/riscv-soc/src` ⇒ ⇒ `examples/riscv-full/src/**` **两个护栏都看不见** ⇒ ⇒ 「basename 独立 / 禁复制微架构」在 full 线侧**目前无机械判据** | `scripts/verify_no_duplicate_rv32i_headers.sh:129-130` · `scripts/verify_riscv_soc_core_ports.sh:118-134` |
| ⑫ | ⚠️ **IP 级 `examples/riscv-full/` 零构建接线**（**无** `CMakeLists.txt`；该目录只有 `README.md` + `.rddf-line.yaml`）⇒ ⇒ 在那里新建的头 = **零护栏覆盖的死代码面**。⚠️ **不**是「full 线零 ctest target」—— `examples/riscv-full-soc` 已有 target | `examples/CMakeLists.txt:125-133` · `examples/riscv-full-soc/CMakeLists.txt:30` |
| ⑬ | ⚠️ **`ready` 语义**五处**不一致（本 ADR 的硬前置缺陷 · 缺陷记载）**：**实现** = 「数据此刻可用」（事实⑤）vs ① 已签批 capability `rv32i-i-l1-timing` **Req 3**（「就绪为高 · 数据在**下一拍**可用」）② 归档 change `design.md` §5.2（「N+4 `ready` · N+5 `data`」）③ **已签批 ADR-078 §7.1**（「`ready` 仍是 I 侧语义（「请求已被接受」⇒ 数据**下一拍**到）」）④ `i_cache_sync.h` **头注释** `:37-41` / `:80`（hit/miss 两句**互斥**）⑤ `include/cpu/AGENTS.md` KEY FILES 行（同口径）⇒ ⇒ **以实现为准** ⇒ ⇒ **五处**须同批订正（**独立缺陷单 X-1**）| `openspec/specs/rv32i-i-l1-timing/spec.md:63-81` · `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md:82-91` · `docs/adr/ADR-078-...md:272-273` · `include/cpu/cache/i_cache_sync.h:37-41,80` · `include/cpu/AGENTS.md` | ⚠️ **re-date（2026-11-29）**：本行描述的是**旧实现**（尚未按 ε 修）⇒ 权威口径 = `ADR-080` D1–D3 + D5/R1（**X-1 的五处载体编辑归属已移交**）。
| ⑬′ | ❌ **原推演不成立 · 但实测发现更严重的事实（2026-11-29 · b1 的 P0-2 · 详见 §7.1）**：① 用 **TB 直接驱动 `addr`** 的探针受「仿真时序陷阱 T2」限制（沿前值 == 沿后值）⇒ **不可判别**，其「hit 恒 1」**不是证据**；② 改用 **`ch_reg` 驱动 `addr`**（等价 PC 寄存器）后实测：**每个 line 边界的首字必然假命中** —— `ready=1`、`data` 是**上一条 line** 的字、零报错；AR 要**晚一拍**才发（下一拍才 `miss`）⇒ ⇒ 顺序取指（PC+4）**必然**踩中。**根因**：`tag = addr[31:11]`（2 KB 区）· `index = addr[10:4]` ⇒ 相邻 line 的 **tag 恒相等**，而 `hit` 比较「沿上采样的 `tag(index(addr(T-1)))`」× 「当拍 `tag(addr(T))」⇒ 同区即相等 ⇒ 假命中；`data` 取旧 index 的 line、`lane` 取新地址 ⇒ 混用两拍快照。⇒ ⇒ **D1–D5 不变**，但 **D2′ 不足以保证正确**（照它做照样假命中）⇒ ⇒ 须新增一项**待裁决**决策（cache 侧对齐 vs 消费侧边界停拍 · 见 §7.1 末条）；**AC-8 的 `cpu-cache-subsystem` delta MUST 等该决策落定**| §7.1（含逐拍表与三个可执行判据形态）· `include/cpu/cache/i_cache_sync.h:142-180,291-296` |
| ⑭ | **ADR-046 的归属规则**：**D1** = 权威归属地 = `include/cpu/`（唯一）·「任何**可复用的 RV32I 微架构组件**（… stage 组件 …）MUST 位于 `include/cpu/` 之下」；**D2** 表 = 「流水线数据通路组件 → `include/cpu/pipeline/`」⇒ ⇒ **流水线顶层 fork 落库层才是合规选项** ⇒ ⇒ 落 example 侧须给 ADR-046 开洞（dated addendum） | `docs/adr/ADR-046-rv32i-canonical-home.md:144-167` |
| ⑮ | **ADR-077 D1 的禁复制条款约束的是 SoC 根 / example 侧装配层**（「新增的 SoC 根只做装配，MUST NOT 复制任何微架构实现」· dated 追记「微架构组件仍 MUST 住 `include/cpu/`」）⇒ ⇒ 与 D1 的库层落点**相容**；但**复制 pipeline 顶层实现**这件事本身须在 N1 明确登记 | `docs/adr/ADR-077-two-level-tops-and-soc-composition.md:16,54-57` |

### 1.2 问题

ADR-078 的 D3/D14 已把「**怎么改**」裁死（fork 独立取指变体 · 共享 `IfStage` 一字不改），但**没裁**：

1. **fork 落到哪里**（库层 `include/cpu/pipeline/` ⇒ 受 ADR-046 D1/D2 约束 · 还是 example 侧 ⇒ 须给 ADR-046 开洞）；
2. **fork 怎么实现**（**复制** pipeline 顶层 ≈1.2k 行 · 还是**模板参数化** ⇒ 后者被 ADR-078 D14 机制① 否决，但该否决的**理由**（「改 `IfStage` 的模块名 ⇒ mini 产物变」）在 `ch_layer<IfStage>{"if_stage","IfStage"}`（**模块名显式给出**）下**不自动成立** ⇒ ⇒ **须先实测**）；
3. **取指停顿语义**（事实④ ⇒ 共享件的语义是「丢弃」，**不是**「停顿」）+ **请求-接受两相协议**；
4. **ADR-048 的三条前提在变延迟下逐条失效**（事实⑩）⇒ ⇒ 必须**重新推导**；
5. **契约落在哪个 capability**（组件级 `rv32i-i-l1-timing` 装不下流水线侧契约 —— 其 Req 3 已**要求存在**「流水线侧的取指契约」）；
6. **`ready` 口径的文档缺陷**（事实⑬）⇒ ⇒ 本 ADR 的**硬前置**。

⇒ ⇒ 前四项**互相耦合**（落点决定护栏面；停顿语义决定 ADR-048 的重推导边界；契约载体决定 change 的 delta 路由）⇒ ⇒ **同属一个决策**，故合为一篇 ADR。

---

## 2. 决策

> **一个决策、五项 facet**：full 线取指链 = ① fork 落点 ② fork 实现方式（待实测）③ 局部 `fetch_stall` + 请求-接受两相协议 ④ ADR-048 变延迟重推导 ⑤ 契约载体。

### D1 —— **fork 落点 = 库层 `include/cpu/pipeline/`（合规选项）· per-line 标记 + 独立 basename**

- **落库层的三条依据**：① **ADR-046 D2 表**（事实⑭）——「**流水线数据通路组件 → `include/cpu/pipeline/`**」⇒ ⇒ pipeline 顶层 fork **按字面 MUST 在库层**；**D1 的 MUST 只约束「可复用的」微架构组件** ⇒ ⇒ 落 example 侧须落进 D1 第 2 类「**example 专属件**」（该类别**已存在** ⇒ 只需 ADR-046 D1 的**措辞** dated 订正，不需要新增类别）⇒ ⇒ **库层是默认**；
  ② ⚠️ **库层落点新增一笔登记债**：`verify_example_only_headers` 的违规判据 = 「`include/**` 下的头**库侧消费者 == 0**」（库侧 = 消费者在 `include/**` / `src/**`）⇒ ⇒ **fork 顶层的消费者在 example 侧 ⇒ 库侧消费者 == 0 ⇒ MUST 登记** + `EXPECTED_EXEMPT_HEADERS` 锚点 **+1**（落 example 侧则**天然零债**）⇒ ⇒ 先例 = 共享 pipeline 顶层 `include/cpu/pipeline/rv32i_pipeline.h` **已在**该登记表 ⇒ ⇒ **库层 pipeline 顶层是已存在形态**，不是新形态；
  ③ **basename 独立**（ADR-078 D13 / C1）：库层内另起 basename（`rv32i_full_pipeline.h` / `full_if_stage.h`）⇒ ⇒ 与共享件命名空间共存但可区分 ⇒ ⇒ **落点与 basename 独立性正交**（此条**不构成差异**）。
- **代价（必须登记）**：库层出现**只被 full 线消费**的组件 ⇒ ⇒ ① 「库层 = 共享层」的语义张力 ⇒ ⇒ 缓解 = **per-line 标记**（头注释 + 登记面）+ **per-line 护栏分组**（C1/C4/C6 按 marker 分组）；② ADR-046 D1 的「唯一权威」措辞需 **dated 订正**（补成「mini 线微架构的唯一权威」+ 例外登记）；③ **复制 pipeline 顶层实现**（N1）本身须登记（ADR-077 D1 约束的是 SoC 根 ⇒ 不冲突，但**事实⑮** 要求明写）。
- **产物 module 类型名 = 沿用 `IfStage`**（事实② ⇒ 模块类型名**非契约** · ADR-077 D2）⇒ ⇒ ⚠️ 「沿用」**仅指产物 module 类型名**；**C++ 类名 MUST 不同**（否则两个 `riscv::IfStage` 定义 ⇒ **ODR 冲突** ⇒ 护栏 `scripts/verify_header_odr.sh`）。
  ⇒ ⇒ 「**零 spec delta**」的**承重前提**是两条硬约束（⇒ 并入 AC-9 / AC-11）：
  ① full 线 fork **MUST 保持与共享 pipeline 顶层相同的 7 个 `ch_layer` 成员与同一批类型名**；
  ② full 线新增的取指组件 **MUST inline**（否则产物 = **9** 个 module ⇒ 与 capability Scenario「MUST 含 **8** 个 module（7 stage + 顶层 `top`）」正面冲突）。
  ⇒ ⇒ 满足这两条 ⇒ capability `rtl-hierarchical-output` 的 Scenario（发射 **RV32I 顶层** ⇒ MUST 含 8 个 module）**天然满足** ⇒ ⇒ **零 spec delta**；⚠️ 若未来改名 ⇒ MUST 同批**收窄该 Scenario + 登记 full 线 module 集**，且**禁**从 `ch_layer` 调用点派生期望（否则「漏一个声明」与期望同变 ⇒ 恒绿）。

### D2 —— **取指停顿语义 = 局部 `fetch_stall`（三态：hold / bubble / kill）**

- **不**复用 `io().stall`：`stall` 的既有语义 =「装气泡（ID/EX 清空）」⇒ ⇒ 取指未就绪只需**冻结 IF** ⇒ ⇒ 复用会把 ID/EX 也气泡化 ⇒ ⇒ 停顿拍数 ≠ 取指等待拍数 ⇒ ⇒ 手推表变复杂。⚠️ **仓内已有第三态先例** `freeze`（`id_stage.h:55-64`「`freeze` 与 `stall` 是两种不同语义」· `rv32i_pipeline.h:955-957`「ID/EX 用 `freeze`（保持）而不是 `stall`（装气泡）」）⇒ ⇒ 「冻结 ≠ 气泡」在本仓是**已裁决过的形态** ⇒ ⇒ D2 是**第四种语义**（IF 级局部冻结）的**新增**，但形态上有先例。
- **三态表**（引用 ADR-048 §8 DA3 的**四 kill 站点**清单 `if_stage.h:269,316,334,395`）：

| 条件 | IF/ID 装载 | `if_id_valid_reg` | PC | skid |
|---|---|---|---|---|
| `fetch_stall & !hazard_stall` | **不装** | **清零**（本拍无有效指令）| **冻结** | **填（按 §D2 站点③ 的 `advance_d1` 判据）**（⚠️ mini 期该行 `io().stall=0` ⇒ **从不填**；ε 下 **miss 窗首拍必填** —— 否则该字既不被 IF/ID 装（站点①）也不会重取（PC 已越过）⇒ **静默丢指令**）|
| `fetch_stall & hazard_stall` | **不装** | **保持**（不杀！⇒ 否则指令既未进 ID/EX 又不再有效 ⇒ 永久丢失 = ADR-048 缺陷 A 同型）| **冻结** | **填（按 §D2 站点③ 的 `advance_d1` 判据）**（同上；`fetch_stall` 与 `hazard_stall` 同拍 ⇒ IF/ID 装不进 ⇒ 仍由 `advance_d1` 决定）|
| `flush` / `trap_flush`（优先级最高）| 不装 | **kill**（清零）| 重定向 | 清空 |
| `hazard_stall`（无 fetch_stall）| 不装 | 保持（既有语义）| 冻结（既有）| **填（按 §D2 站点③ 的 `advance_d1` 判据）**（⚠️ 原写「填（既有）」= mini 的 `io().stall & io().instr_ready` ⇒ 其 `instr_ready` **恒 1** ⇒ miss 窗口内的 hazard stall 会把**陈旧字**装进 skid ⇒ 与新判据矛盾 ⇒ **已改**）|
| **skid 非空 ∧ 排空**（`skid_valid` ∧ 排空条件）| **装 `skid_instr` / `skid_pc`**（**排空路径**）| **置 1**（**不取** `instr_ready` ⇒ 见「排空路径的 `valid` 规则」）| 冻结（既有）| **清空**（排空 ⇒ `skid_valid` → 0）|

- ⚠️ **新 select 形态（承重 · 不可用「四处各加一个 `fetch_stall`」的朴素实现）**：
  - **站点①（`if_id_update_en`）**：MUST 含 `!fetch_stall`（`fetch_stall` 期间 IF/ID **不得**装载流上指令）；
  - **站点④（`if_id_valid_reg` 的内层 kill 集）**：内层 kill 集由 `flush|flush_d1|trap_flush|trap_flush_d1|!primed`
    改为 **`… | (fetch_stall & !hazard_stall)`** ⇒ ⇒ **条件式 kill**（⚠️ **不是** `fetch_stall`）⇒ ⇒
    `fetch_stall & hazard_stall` ⇒ **保持 valid**（不杀 ⇒ 否则指令既未进 ID/EX 又不再有效 ⇒ 永久丢失 = ADR-048 缺陷 A 同型）；
  - ⚠️ **站点②（`skid_valid` 的**清空**条件 · `if_stage.h:334`）与站点③（`skid` 的**填充**条件 · `:316`）**：**skid 排空不由此门控** —— 排空 = **把 skid 的内容装进 IF/ID**（不是「装 skid」；「装 skid」= 填充 · `:309-320`）⇒ ⇒
    `skid_drain_en = if_id_update_en & skid_valid` 的形态**必须显式排除**「站点① 的 `!fetch_stall`」对排空的连带影响
    （⇒ 否则 `fetch_stall` 期间无法排空 ⇒ skid 内容滞留 ⇒ 与 D3/R-1 的「在途至多一条」前提冲突）⇒ ⇒ 排空条件 MUST 独立表达。
  - 🔴 **站点③ 的填充判据 MUST 写成**完整合取**（rev.4 · 承重）：mini 的填充条件 = `io().stall & io().instr_ready & !skid_valid & !(flush…)`（`if_stage.h:309-320`），
    而 mini 的 `instr_ready` **恒 1** ⇒ 该条件等价于「上一拍 PC 推进过」⇒ ⇒ ε 下 `(data(X), fetch_pc_reg(X))` 这一对**只在 `advance_d1` 的拍同源** ⇒ ⇒
    ```
    skid_fill_en(X) = (hazard_stall(X) ∨ fetch_stall(X))      // 当前拍 IF/ID 装不进
                    ∧  advance_d1(X)                          // 到达的这一对是新鲜的（同源）
                    ∧  ¬skid_valid(X)
                    ∧  ¬(flush(X) ∨ flush_d1(X) ∨ trap_flush(X) ∨ trap_flush_d1(X))
    ```
    ⇒ ⚠️ **缺一不可**：只写 `advance_d1` ⇒ 少了「当前拍 IF/ID 装不进」门 ⇒ 该装不装也装 ⇒ **重复装载**；保留 mini 的 `io().stall` 单项 ⇒ 在 `fetch_stall & !hazard_stall` 行 `io().stall = 0` ⇒ 上表两行**永不成立**。
  - 🔴 **可达反例（每次 line 边界都命中 · 非边角）**：X-1 拍 hit 且 accept ⇒ PC 越过 A；X 拍新地址 miss ⇒ `fetch_stall(X)=1` ⇒ IF/ID 不装（站点①）⇒ 而 **A 的字恰在 X 拍到达**（ε：`data` = `ready`+1）⇒ A 已被 PC 越过 ⇒ **不会重取** ⇒ ⇒ **该字永久丢失**（指令流静默缺一条）⇒ ⇒ A 的字**必须**在 X 拍被 skid 接住 ⇒ ⇒ 上面的完整合取是**必需**的。
  - ⚠️ **`fetch_stall` 的驱动源（本 ADR 钉死 · 承重前提）**：此前**未定义** ⇒ 现规定：**`fetch_stall` ≡ 「本拍请求未被 accept」= ¬`ready`**（full 线 fork 内，取指组件的 `instr_ready` 取自 I-L1 的 `ready`）⇒ ⇒ 填充判据依赖它 ⇒ ⇒ **MUST 在 b1 的 `design.md` 里复核该定义**。
  - ⚠️ **`ready_d1` 的归属（用户 2026-11-29 裁决）**：与 `fetch_pc_reg` **同放在 fork 的取指组件（IfStage fork）内** ⇒ 同一处接线 ⇒ ⇒ **不新增 I-L1 端口**（不加 `data_valid` 口 ⇒ 不触发 ADR-078 的端口面 / 共口影响面）⇒ ⇒ **AC-3 白名单**按**枚举式四要素**登记（条目 ①②③ · 期望条数 ≥ 2 · 理由 · 失效条件）⇒ 枚举原文见 `.rddf/reviews/ADR-079-full-line-fetch-bus-and-stall-semantics.md` §6.6-7。
  - ⚠️ **排空路径的 `valid` 规则（承重）**：`if_id_valid_reg` 的外层 select 赋值取 **`io().instr_ready`** ⇒ ⇒ 若排空拍走同一条 select ⇒ `fetch_stall` 时 `instr_ready = 0` ⇒ ⇒ **排空进来的指令被写 `valid = 0`** ⇒ ⇒ 静默丢指令（ADR-048 缺陷 A 同型）⇒ ⇒
    **排空路径 MUST 与流上路径的 `valid` 赋值分离**：排空拍（`skid_valid` ∧ 排空）⇒ IF/ID 装 `skid_instr` / `skid_pc` 且 **`valid` MUST 置 1**（**不取** `instr_ready`）⇒ ⇒ **b1 的 design.md MUST 先写死这条形态**，再进 AC-4 的逐拍 golden（否则 AC-4 的「valid 保持（不丢指令）」在排空拍上**不可判**）。
- **推进优先级（消除二义）**：**推进 PC = `ready` 高 ∧ ¬`hazard_stall`**（hazard 冻结**优先于**取指推进）⇒ ⇒
  否则「PC 在 take 拍前进」与「PC 冻结」两种读法分别导致「skid 内容非唯一 ⇒ 丢指令」与「取指不前进」。

### D2′ —— **取指请求-接受两相协议（新增 · 承重）**

| 相 | 内容 |
|---|---|
| **请求相** | 呈现地址（PC = A）+ 断言 `req`；**outstanding ≤ 1**（I-L1 同时只有 1 个 AR ⇒ 事实⑬ 的前提）⇒ ⇒ 请求未完成前**不呈现新地址**（⇒ 修正既有「miss 期间保持 `addr`」契约：流式取指下它**不可满足** ⇒ 事实⑥）|
| **判定相（T）** | `ready` 高 ⇒ **accept**（本请求被 cache 接受）⇒ ⇒ **advance**（= `ready` ∧ ¬`hazard_stall`）⇒ ⇒ **该拍才推进 PC / 呈现下一地址**（`A_{T+1}` 在 T+1 呈现）。hit ⇒ 数据在 **T+1**；miss ⇒ 冻结地址继续等；**miss 路径**：fill 完成拍 **F** 的 `ready`=1（fill 路径）⇒ accept ⇒ `data`@F+1 ⇒ ⇒ **恒有 `data` = `ready` + 1**（hit 与 miss **同相位**）|
| **到达相（T+1）** | `A_T` 的指令**在 T+1 到达** ⇒ ⇒ IF/ID 在 **T+1→T+2 的沿**装载（`A_T` 的指令 + `A_T` 的 PC，后者经 `fetch_pc_reg`）⇒ ⇒ **该拍（T+2）可观测** |

- `req` MUST 保持到 `ar_valid & ar_ready`（事实⑦ ⇒ **整个 outstanding 期间**撤 `req` ⇒ AR 被撤回）⇒ ⇒ 与 AXI「VALID 不得等 READY」**不冲突**（`ar_valid` 不依赖 `ar_ready`；被撤回的是**上游的 `req`**）。
- ⚠️ **术语三分（消除「被接受」的三义 · rev.4）**：**accept** = 本拍请求被 cache 接受（`ready` 高）· **advance** = PC 推进（`ready` ∧ ¬`hazard_stall`）· **`advance_d1`** = 上一拍发生 advance（`ready_d1` ∧ ¬`stall_d1`）⇒ ⇒ 全文一律用 `advance_d1`（**禁**再写含混的「上一拍被接受」）。
  ⚠️ **`¬stall_d1` 的承重理由**：上一拍若 PC **冻结**（hazard stall）⇒ 地址**自我重复** ⇒ 到达的那条**会被重取** ⇒ 若此时把它装进 skid ⇒ **双装** ⇒ ⇒ 必须排除「上一拍 PC 冻结」的拍。
- ⚠️ **拍约定（全篇统一 · rev.4）**：「**T**」= 一个**沿后稳定的拍**；「**沿 T→T+1**」= T 拍结束时的那个沿；「**可观测拍**」= 该信号在沿后稳定可读的那一拍 ⇒ ⇒ IF/ID 在 **T+1→T+2 的沿**装载 ⇒ **T+2 拍可观测**（⇒ ⚠️ `ADR-080` D5/R2 的「IF/ID 在 T+1 装载」措辞**已 dated 订正**为同一约定）。
- ⚠️ **三相是「每请求」的事件描述，跨请求同拍重叠**：T+1 拍 = `A_T` 到达 ∥ `A_{T+1}` 请求 ∥ `A_{T+1}` 判定 ⇒ ⇒ **hit 路径仍是 1 指令/拍** ⇒ ⇒ **禁**读成「三个串行拍」。
- **对齐（rev.4 改写）**：现文「PC 冻结 ⇒ 数据返回拍与 PC 天然同拍 ⇒ **不需要额外对齐寄存器**」**作废** ⇒ ε 的 `data` = `ready` + 1 ⇒ 数据与其**请求拍**的 PC 相差 1 拍 ⇒ ⇒ **对齐靠 `fetch_pc_reg`（1 拍 PC 延迟寄存器）**（ADR-048 既有结构 · **同一件东西、同一处接线**：`fetch_pc_reg->next = pc_reg`）。

### D3 —— **ADR-048 在变延迟下的重推导（三条前提逐条替换）**

| ADR-048 前提 | 变延迟下的失效 | **本 ADR 的替换** |
|---|---|---|
| **R-1** skid 深度 = 1（前提：停顿已冻结 PC ⇒ 在途至多一条）| D2 引入 PC 冻结 ⇒ **前提恢复**；且 outstanding ≤ 1 ⇒ 一次只可能多出 1 条在途指令 | **skid 深度仍 = 1**；前提 = ADR-048 D4 **原文**「**落在 PC 之后的在途数据至多一条**」**＋ 其自带的三条承重前提**（装配只接 EX 级检测 / 停顿保持拍与排空拍 EX 是气泡 / 排空优先同拍互斥）＋ PC 冻结（`ready` 低 ∨ hazard）＋ **AXI outstanding ≤ 1**。<br>⚠️ D4 的前两条属 **hazard 侧**，**不覆盖** ε 新增的 `fetch_stall` 填充事件 ⇒ ε 下的逐拍论证（MUST 写进 b1 的逐拍表）：① **accept 拍 F 的排空先于 F+1 的新到达** ⇒ 深度 1 足够；② 若 F 拍被 hazard 冻结 ⇒ 地址**自我重复** ⇒ 该条**会被重取** ⇒ **不丢**（这也是 `¬stall_d1` 的**唯一**依据）；③ 「在途指令 ≤ 1」只在 **AXI 层**成立 ⇒ 取指链层同拍有 **2 条**已提交未入 IF/ID（到达的那条 + 刚提交的那条）—— **与 mini 相同** |
| **R-2** `primed`（复位后首拍幻影装载 ⇒ 只门控 `valid`）| 成因是「**解释器**的同步读端口在复位期照常采样」⇒ **AXI burst 侧无此行为** ⇒ 幻影装载**不存在** | **保留 `primed`**（成本 = 1 个寄存器 + 1 条判据）—— 理由 = 「复位后首拍不装 IF/ID」的**保守语义**与具体成因**解耦** ⇒ ⇒ full 线 fork 有**独立于实现**的判据载体 |
| **R-3** `fetch_pc_reg` 单拍对齐（PC 推迟一拍与 1 拍 `sread` 对齐）| hit = 1 拍 / miss = N 拍 ⇒ 固定延迟对齐**不成立** | **承重方式与 ADR-048 同构**（同一寄存器 · 同一处接线）⇒ 机制**不变**，**理由**换从句 + 多一条 **ε 专属前提**：配对**只在 `advance_d1` 的拍成立** ⇒ ⇒ skid 填充判据须用 `advance_d1`（见 D2 站点③）⇒ ⇒ 对齐靠 `fetch_pc_reg`（**1 拍 PC 延迟寄存器**）—— ⚠️ 原文「**不需要额外的 PC 延迟寄存器**」**作废** |

### D4 —— **契约载体 = 新建 capability `rv32i-full-fetch-timing`（组件级 capability 不扩张）**

- 既有 `rv32i-i-l1-timing` 管**组件内**语义（fill / lane / `ready`）；其 Req 3 明写「该语义 MUST 与**流水线侧的取指契约**一致」⇒ ⇒ 流水线侧契约**必须有载体** ⇒ ⇒ **新建**。
- 既有 `rv32i-i-l1-timing` 的**适用对象收窄为 full 线**（mini 线不实例化 I-L1 —— 该组件当前**零生产消费者**）。
- ⚠️ **同批 MUST 改写 `cpu-cache-subsystem` 的「`miss` 期间的地址稳定性」Requirement**（当前文本：「调用方 MUST 在 `miss` 期间保持 `addr` 不变」）⇒ ⇒ 改为「**outstanding 期间**保持 `addr` 不变」（**+ 重定向例外**：`miss` / outstanding 窗内 `flush` / `trap` 会重定向 PC ⇒ 该窗内 `addr` 会变 ⇒ 见 §6「能力面」③）⇒ ⇒ 否则 full 线按 D2′ 推进 PC 时**必然违反**现行 Requirement ⇒ ⇒ 归档后主 spec 会留下一条与实现矛盾的 Requirement（**该 Requirement 同时覆盖 I-L1**）⇒ ⇒ 并入 **AC-8**。
- ⚠️ **顺序依赖**：既有 Req 3 的**措辞**与实现不一致（事实⑬）⇒ ⇒ **先订正 Req 3（X-1）**，再落新 capability ⇒ ⇒ 否则会把未决口径固化。
- 新 capability 的**已知边界**必须登记：**从设备读写互斥 ⇒ 取指 miss 延迟无上界**（`TcmAxiSlave` 的 `ar_ready <<= !r_active & !aw_valid`）⇒ ⇒ 「停顿拍数手推可对账」只在**无并发写**场景成立 ⇒ ⇒ 逐拍 golden **必须显式声明「本场景无写事务」**。

### D5 —— **参考拓扑 = 核内实例化 `TcmAxiSlave`（用户 2026-11-29 裁决）· 共口问题登记影响面**

`full fetch component → ICacheSync → AXI4 full（11 根读通道）→ TcmAxiSlave（核内）→ I-TCM` ⇒ ⇒ 与 mini 的 D 侧**同型**（事实⑨）⇒ ⇒ 零新协议 ⇒ ⇒ S4c-3 落地时**替换从设备**即可，取指侧契约不变。
⚠️ **共口问题（fetch master 与未来的 DMA master 是否同一从口）尚未裁** ⇒ ⇒ **共口 ⇒ 需 ID**（AXI4-full 的 ID 用于把不同 master 的响应区分开）⇒ ⇒ **影响面登记**：I-L1 端口面 **11 → 13 根**（`ar_id` / `r_id`）· ADR-078 §7.1 的**实现形态**（11 根 / 无 ID）· capability `rv32i-i-l1-timing` 的端口面描述 ⇒ ⇒ 这**不是**「措辞订正」级别 ⇒ ⇒ **共口裁决 + 影响面清单 + dated 订正**三件套（AC-12）。
⚠️ **共口 ⇒ 需 `AxiInterconnect4x4`（多 master）⇒ ⇒ 提前触发 S4c-3 ⇒ ⇒ 与 ADR-078 D11「DMA 数据面不经 full 互连」冲突 ⇒ ⇒ 共口 ⇒ D11 须同步复议。

---

## 3. 选项对比表

| # | 选项 | 结论 | 理由 |
|---|---|---|---|
| ① | **只 fork 取指组件 + 共享 pipeline 顶层** | ❌ **不成立** | 共享顶层硬编码 `ch_layer<IfStage>`（事实②）⇒ 换不动 ⇒ 除非改共享顶层 ⇒ ⇒ 改 mini 产物 module 集/端口表 ⇒ ⇒ 违反 ADR-078 D3 / AC6 / AC15（⚠️ 理由已从「模块名是契约」改为「**mini 产物面 MUST 不变**」—— 前者已被 ADR-077 D2 取代）|
| ② | **fork 取指组件 + fork pipeline 顶层 · 落 example 侧** | ❌ 拒（**代价更高**）| 须**给 ADR-046 开洞**（事实⑭：流水线数据通路组件 MUST 住 `include/cpu/pipeline/`）⇒ ⇒ 给上游已签批 ADR 开洞的成本高于落库层 ⇒ ⇒ 收益侧：**basename 独立**与落点**正交**（不构成差异）⇒ ⚠️ **登记债轴**：**库层 = +1 笔**（登记表 + `EXPECTED_EXEMPT_HEADERS` 39 → 40）· **example 侧 = 0 笔** ⇒ ⇒ 该轴**不支持**选项②（方向与选项③ 相反）|
| ③ | **fork 取指组件 + fork pipeline 顶层 · 落库层 `include/cpu/pipeline/`**（**D1**）| ✅ **采用** | 唯一**天然满足** ADR-046 D1/D2 的落点；basename 可独立 ⇒ ⇒ 代价 = ① **登记债 = 1 笔**（`verify_example_only_headers` 登记表 +1 + `EXPECTED_EXEMPT_HEADERS` 39 → 40 · 见 D1 理由②）② per-line 标记 ③ per-line 护栏分组 ④ ADR-046 D1 措辞 dated 订正 ⑤ 库层「共享层」语义张力（已登记）|
| ④ | **改共享 `IfStage`：加 `fetch_stall` 端口**（D14 已裁拒）| ❌ 拒 | 改共享件的端口面 ⇒ mini 产物端口表变 ⇒ ⇒ D14 已裁 + AC15/AC16 要求「集合相等 / 零 diff」⇒ ⇒ **不可回退**；⚠️ 依据不止「端口表变」，还有 ADR-048/ADR-071 已确立的「未驱动端口被层次化发射器判红 ⇒『可选输入』不成立」|
| ⑤ | **改共享 `IfStage`：内部模式开关**（D14 已裁拒）| ❌ 拒 | 同上（「可选输入」不成立）|
| ⑥ | **停顿语义：复用 `io().stall`（气泡）** | ❌ 拒 | `stall` 语义 = 装气泡（ID/EX 清空）⇒ 取指未就绪只需**冻结 IF** ⇒ ⇒ 复用会把 ID/EX 也气泡化 ⇒ 停顿拍数 ≠ 取指等待拍数。⚠️ **仓内第三态先例** `freeze`（保持）证明「冻结 ≠ 气泡」已被裁决过 ⇒ ⇒ 它是 D2 的**加强论据**而非反论据 |
| ⑦ | **停顿语义：局部 `fetch_stall` + 三态表 + 两相协议（D2/D2′）** | ✅ **采用** | 反压源是取指 ⇒ 局部化；PC 冻结 ⇒ R-1/R-3 的前提恢复；流水线可排空 ⇒ 停顿拍数 = miss 拍数（可手推）|
| ⑧ | **契约：扩写 `rv32i-i-l1-timing`** | ❌ 拒 | 组件级 capability 装不下流水线侧契约（其 Req 3 自己要求存在「流水线侧的取指契约」）⇒ ⇒ 新建（**且先订正 Req 3 的口径**，事实⑬）|
| ⑨ | **从设备：核内 `TcmAxiSlave`（D5）** | ✅ **采用**（用户 2026-11-29 裁决）| 与 D 侧**协议层**同型 ⇒ 零新协议 ⇒ S4c-3 只需换从设备；⚠️ 代价 = miss 延迟**无上界**（读写互斥）⇒ 登记为已知边界 + 「golden 必须声明无并发写」|
| ⑩ | **fork 实现：复制 pipeline 顶层（≈1.2k 行）** | ⏸ **b1 的 P0 实测项（D-6）** —— **不构成未决决策**（两种实现均满足 D1 / AC-3；实测结果只决定 b1 采用哪一种）| ADR-078 D14 机制① 否决了「pipeline 加模板参数」，理由是「改 `IfStage` 的模块名 ⇒ mini 产物变」；⚠️ 但 `ch_layer<IfStage>{"if_stage","IfStage"}` 的**模块名是显式给出的** ⇒ ⇒ 该否决理由**不自动成立** ⇒ ⇒ **须 builder 侧实测**「模板参数化是否保持 mini 产物逐字节不变」⇒ ⇒ 若成立 ⇒ 复制方案（N1/N5）可消除 |
| ⑪ | **混合落点**（fetch 组件入库层 + pipeline 顶层留 example）| ❌ 不推荐 | 真触发 example-only 登记债 + 模糊「共享件零 diff」的边界 ⇒ ⇒ 若要落库层，**两个都落** |

---

## 4. 后果 / 代价

### 4.1 正面

| # | 后果 |
|---|---|
| P1 | full 线第一次有**可跑、可验**的取指链 ⇒ S4c-2（DMA boot）与 S4c-3（full 互连 / L2）有了地基 |
| P2 | mini 线**零行为变化**（共享 `IfStage` / 共享 pipeline 顶层 / mini 核顶层 `src-diff == 0`）⇒ 53 端口契约表与 C6 快照不动 |
| P3 | ADR-048 的**三条前提**由「隐含假设」升级为**显式推导**（D3）⇒ full 线不再带着「1 拍取指」的假设进 RTL |
| P4 | fork 的腐化风险由「人工同步」降为「**机器可判**」（差异白名单护栏，AC-3）⇒ ADR-078 N5 的代价**有界** |
| P5 | 护栏扫描面按 marker 分组（S4c-1 到期义务）⇒ 两条线**都**进入机械判据面（顺带闭合事实⑪ 的盲区）|

### 4.2 负面 / 代价

| # | 代价 | 缓解 |
|---|---|---|
| N1 | **pipeline 顶层复制**（≈1.2k 行）⇒ 共享件的流水线修复**不自动惠及** full 线（ADR-078 N5）| 差异白名单护栏（AC-3：锚定标记 + 期望条数 + 理由 + 失效条件）⇒ + ⚠️ 若 D-6 裁决为模板参数化 ⇒ **本条消失** |
| N2 | **两线行为分叉**（**预期**，非缺陷）| 「两线取指停顿拍数不同」变成**可观测判据**（AC-6）⇒ 分叉被记录而非隐藏 |
| N3 | **护栏与登记面扩张**：扫描面按 marker 分组（2 脚本）+ `product_line_scope.tsv` 行数 + 新护栏 + `ci.yml` + 根 AGENTS 索引 + 5 个 CI 锚点重算 | 分批（b1 取指 fork / b2 核+顶层）⇒ 每批护栏面可枚举 |
| N3′ | **example-only 登记债 = 1 笔**：fork 顶层头落 `include/cpu/pipeline/` 而其消费者在 example 侧 ⇒ 库侧消费者 == 0 ⇒ MUST 登记进 `.rddf/checks/example-only-headers.tsv` ⇒ 且 `EXPECTED_EXEMPT_HEADERS` 锚点 **39 → 40**（先例：共享 pipeline 顶层 `include/cpu/pipeline/rv32i_pipeline.h` 已在该登记表）⇒ ⇒ **b1 落地前 MUST 同批完成**（否则 `verify_example_only_headers` R4 必红）| b1 同批登记 + 锚点同步（**交 verifier 实跑确认**）|
| N4 | **`TcmAxiSlave` 读写互斥 ⇒ 取指 miss 延迟无上界** | 登记为 capability 已知边界；逐拍 golden **显式声明「无并发写」** |
| N5 | ADR-078 §7.1「单主场景所以无 ID」的**理由文本**在本拓扑下失效；若**共口** ⇒ 结论亦失效 ⇒ I-L1 端口面 **11 → 13** | AC-12 三件套（共口裁决 + 影响面清单 + dated 订正）|
| N6 | ADR-048 的 **`primed`** 在 full 线成为「保守保留」⇒ 存在**冗余寄存器** | 成本 1 个寄存器 + 1 条判据；换来「不依赖解释器复位期采样行为」的独立判据载体 |
| N7 | **库层出现只被 full 线消费的组件** ⇒ 「库层 = 共享层」语义张力 + ADR-046 D1 的「唯一权威」措辞需 dated 订正 | per-line 标记 + per-line 护栏分组 + ADR-046 D1 dated 订正 |
| N8 | **能力面缺陷单 X-1**（`ready` 口径三方不一致）⇒ ⇒ 本 ADR 的**硬前置**，且是**已归档 capability** 的订正 ⇒ ⇒ ⚠️ **编辑归属已移交 `ADR-080` D5/R1**（本 ADR 不再重复编辑该批载体） | 走 openspec delta（独立缺陷单）+ 归档件**只加 dated 订正段**（不改历史）|

### 4.3 风险

| # | 风险 | 缓解 |
|---|---|---|
| R1 | **用 `miss` 判推进**（事实⑥）⇒ 流式取指下**永不前进** | D2′ 推进判据 = `ready` + 判别性探针（连续 3 个不同地址 ⇒ `ar_addr` 序列 == PC 序列）|
| R2 | **outstanding 期间撤 `req`**（事实⑦）⇒ AR 被撤回 | D2′ 契约 + 探针（`ar_ready` 延迟 3 拍 ⇒ `ar_valid` 连续 3 拍高）|
| R3 | **`fill_done_r` 吞一拍**（事实⑧）⇒ 第二次 miss 拍数不同 | golden MUST 覆盖连续两次不同 line 的 miss |
| R4 | **`fetch_stall` 与 hazard `stall` 同拍 ⇒ 误清 valid ⇒ 丢指令**（ADR-048 缺陷 A 同型）| D2 三态表（同拍 ⇒ **保持** valid）|
| R5 | fork 复制 ⇒ **长期腐化** | 差异白名单护栏（AC-3，diff 基线 = 共享件**当前**内容）|
| R6 | full 线文件落在**护栏扫描面之外**（事实⑪⑫）⇒ 死代码 | b2 批把「进入构建 + 扫描面分组」列为**必做** |

---

## 5. Verification（可勾选验收判据 · **前瞻**）

> ⚠️ 本章是**决策的前瞻判据**，不是实测日志。实施批次的 AC 由对应 openspec change 承接并回填映射。
> ⚠️ **可执行性三分类**逐条标注：**① 有判别力** / **② 恒绿（出生即绿或无判别力）** / **③ 不可执行（缺前置）** ⇒ ②③ **如实登记为未覆盖**（本仓纪律：护栏 MUST 有正反两面）。

| # | 判据 | 可执行性 | 载体 |
|---|---|---|---|
| **AC-1** | 共享 `IfStage` / 共享 pipeline 顶层 / mini 核顶层 **`src-diff == 0`**（对 `merge-base(main)` 的 diff 为空）⇒ ⚠️ **本条单独无判别力**（源码不变 ≠ 产物不变）⇒ 真正的回归面 = AC-2 + ctest + 层次化 R1–R8 | ② | `git diff <merge-base(main)>` · `tests/test_rv32i_pipeline_behavior.cpp` |
| **AC-2** | 共享件**端口集合等式**：**源 ↔ 产物交叉**（共享 `IfStage` 的 `__io` 端口集 == mini 层次化产物里 `module IfStage` 的端口表）⇒ **只能抓发射器漂移**，**抓不到**「有人给共享 `IfStage` 加端口」（两侧同动）⇒ ⚠️ **ADR-078 AC15（「快照护栏判集合相等 / 零 diff」）未被本 ADR 满足** ⇒ ⇒ 需**另立基线批**（独立于本批的**冻结基线**）⇒ ⚠️ **该基线批 MUST 落在 b1 之前或同批**（否则 D14 的保护面在 b1 期间**无护栏** ⇒ 见 §6）| ③（前半 ① / 结论 ③）| 新护栏 `scripts/verify_full_fetch_isolation.sh`（**冻结基线批**：MUST 在 b1 之前或同批）|
| **AC-3** | **fork 差异白名单**：full 线 pipeline 顶层 与 共享 pipeline 顶层 的差异**仅限白名单 hunk** ⇒ 白名单 **四要素**（锚定标记 + 期望条数 + 理由 + 失效条件）⇒ diff 基线 = **共享件的当前内容** ⇒ ⚠️ **白名单变更 MUST 走 dated ADR** ⇒ 投毒 MUST 含「共享件加一行**白名单类**改动而 fork 未同步 ⇒ **必红**」 | ① | 同上护栏 + `--self-test` |
| **AC-4** | **取指真反压（三态）**：miss 期间 `fetch_stall` ⇒ PC 冻结 + IF/ID 不装 + skid 不填；**且** `fetch_stall & hazard_stall` 同拍 ⇒ valid **保持**（不丢指令）⇒ **不丢 PC**（共享 `IfStage` 在此语义下是「丢弃」）| ①（依赖 D2/D2′ 已定义 ⇒ 现**可执行**）| full 线逐拍 golden |
| **AC-5** | **逐拍 golden（手推）**：期望值由**已订正**的拍序表（事实⑬ 的 X-1 缺陷单订正后）+ 本 ADR 的 D2′/D3 派生 ⇒ 落成逐拍表（周期 / `ar_valid` / `ar_addr` / 4 beat / `ready` / `miss` / `if_id_valid` / `pc` / 退休数）⇒ **禁从实现反推** ⇒ ⚠️ **必须先钉周期观测口径**（周期 T = 第 T 个沿后的稳定状态；组合信号在周期 T 内的值 = 沿前值）⇒ MUST 覆盖 **① 连续两次不同 line 的 miss**（事实⑧）**② `ar_ready` 延迟 3 拍**（事实⑦）**③ 连续 3 个不同地址**（事实⑥）**④ 场景显式声明「无并发写」**（N4）**⑤ 跨 line 边界的形态**（事实⑬′ · ❌ **已实测 2026-11-29**：**边界首字必假命中**（`ready=1` 但 `data` 是上一条 line 的字）· AR 晚一拍 ⇒ 旧「多一次 AR + 停顿」**不成立**）⇒ 判据 MUST 覆盖**该假命中**，且 **MUST NOT** 用「TB 直接驱动 `addr`」的探针（受 T2 限制 ⇒ **恒绿**）；可执行形态三选一或组合见 §7.1| ①（**前置**：X-1 已归档 ⇒ 源表已订正；⑤ 的判据形态见 §7.1）| full 线测试文件 + `.rddf/checks/examples-rtl-expectations.md` 的 full 线小节| ①（**前置已闭**：X-1 已归档（`2026-11-29-rv32i-i-l1-ready-semantics-correction-2026-11`）⇒ 源表已订正；⑤ 已实测 ⇒ 见 §7.1）| full 线测试文件 + `.rddf/checks/examples-rtl-expectations.md` 的 full 线小节 |
| **AC-6** | **两线行为分叉可观测**：同一固件在 mini / full 两线的取指**停顿拍数不同**（full 在 miss 期间 `if_id_valid=0` 且 PC 冻结 · mini 的 `instr_ready` 恒 1）⇒ 差异**手推**且可观测 | ③（**前置**：full 线的**地址映射**与固件装载路径未裁 ⇒ 本条**不可执行**，下沉 change）| （下沉 change）|
| **AC-7** | **ADR-048 三条前提的替换落地**：skid 深度 = 1（前提 = PC 冻结 + 单 outstanding）· `primed` 保留 · 对齐靠 **`fetch_pc_reg`（1 拍 PC 延迟寄存器）· 与 ADR-048 是同一件东西**⇒ 三条各有**可执行**判据（第三条的判据 MUST 写成**条件式**：仅在 **`advance_d1` 的拍**断言 **`data(X)` 与 `pc(X-1)` 同源** —— ⚠️ miss 窗口内 `data` 是陈旧字 ⇒ 无条件断言为假；⚠️ 须用**寄存器驱动**的 `addr`，受 T2 限制 ⇒ TB 直驱恒绿） | ③（判据**下沉 change** —— 本 ADR 只给推导，不给用例）| （下沉 change）|
| **AC-8** | **契约载体**：新建 capability `rv32i-full-fetch-timing`（流水线侧取指契约 + **已知边界**：从设备读写互斥 ⇒ miss 延迟无上界）⇒ 且 `rv32i-i-l1-timing` 的**适用对象收窄为 full 线** ⇒ 两者**不**互相改写语义 ⇒ **且 `cpu-cache-subsystem` 的「地址稳定性」Requirement MUST 改写为「outstanding 期间保持 `addr` 不变」**（D4 末条）| ①（**前置**：X-1 先订正 Req 3 ⇒ 顺序依赖）| `openspec/specs/**`（经 change delta · **三份 delta**：`rv32i-i-l1-timing` 修 + `cpu-cache-subsystem` 改 + 新建）|
| **AC-9** | **护栏扫描面按 marker 分组**：`verify_no_duplicate_rv32i_headers` 的 **C1/C4/C6** 覆盖 full 线（⇒ basename 独立 / 死头 / 端口表三条判据在 full 线**有机械判据**）。⚠️ **C5 无 per-line 维度**（只判 `include/cpu/AGENTS.md` 与磁盘一致）⇒ ⇒ **只登记、不改** | ① | 两个脚本 + `--self-test` 投毒 |
| **AC-10** | **full 线进入构建面**：`examples/riscv-full/` 有 `CMakeLists.txt` + `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)` ⇒ full 线**不**是零护栏覆盖的死代码（事实⑫）| ① | `scripts/verify_product_lines.sh` C3 |
| **AC-11** | **公开面与登记**：full 线的核 / pipeline 顶层 / 端口表**登记**（`public-api-surface.md` + `examples/riscv-full/AGENTS.md` 行表）⇒ 且 `scripts/product_line_scope.tsv` 行数 **14 → 15**（现值 14 = 12 sh + 2 py）⇒ 且其 **2 行 `grouped_when = S4c-1` + 3 行 `S4c-1 起`** 结清 | ① | 登记面 + 元护栏 |
| **AC-12** | **共口三件套**：**共口裁决**（fetch / DMA 是否同一从口）⇒ + **影响面清单**（若共口：I-L1 端口面 11 → 13 · ADR-078 §7.1 实现形态 · capability 描述）⇒ + **修订工具**分两半：⚠️ **§7.1 属「实现形态」⇒ dated 订正**；⚠️ **ADR-078 D11 属「决策」⇒ MUST 走取代/修订流程（不是 dated 订正）** ⇒ ⇒ 若共口 ⇒ D11 须复议 | ①（**前置**：D-4′ 用户裁决）| 用户裁决 + dated 订正（§7.1）/ **取代流程**（D11）|
| **AC-13** | **口径缺陷单闭合（X-1 · 五处同批订正）**：`ready` 口径**以 ADR-080 形态 ε 为准**（`ready` = 请求已被接受 ⇒ 数据下一拍）⇒ MUST 同批订正 **①** capability `rv32i-i-l1-timing` **Req 3**（openspec delta）**②** 归档 change `design.md` §5.2（**只加 dated 订正段**，不改历史）**③** **已签批 ADR-078 §7.1 的 `ready` 句**（dated 订正段）**④** `include/cpu/cache/i_cache_sync.h` **头注释** `:37-41` / `:80`（hit/miss 两句互斥）**⑤** `include/cpu/AGENTS.md` **KEY FILES 行**（同口径）⇒ ⇒ 订正后 `ready` 有**单一真相** ⇒ ⇒ ⚠️ **五处载体的编辑归属已移交 `ADR-080` D5/R1**（本 ADR 不再重复编辑同一批载体）⇒ ⇒ ⚠️ 本 ADR 的 **AC 映射行**与 **N8**（「X-1 = 本 ADR 的硬前置」）同步改指 `ADR-080` D5/R1 | ①（**本 ADR 的硬前置**）| openspec delta + 归档件 dated 段 + ADR-078 dated 段 + 2 处人读载体 |

> ⚠️ **回填义务**：AC-6 / AC-7 的**下沉条目**（full 线地址映射 / ADR-048 三条替换的用例）MUST 回填进 **b1 / b2 的 AC 映射表** ⇒ ⇒ 否则这两条**永久不可执行**。

> ⚠️ **AC-4 / AC-5 的观测口径（rev.4 · 锚 + 逐列偏移 · hit / miss 两套）** —— 逐拍 golden MUST 用它作读法：
>
> | 路径 | 锚 | `ready`/`miss` | `data` | `if_id_valid`/`pc` |
> |---|---|---|---|---|
> | **hit** | **地址呈现拍 T** | **T**（组合判定 ⇒ 相对地址拍**提前 1 拍**）| **T+1** | **T+2**（IF/ID 在 T+1→T+2 的沿装载 ⇒ T+2 可观测）|
> | **miss** | **接受拍 F**（fill 完成拍）· 冻结窗 = **[T, F]** | **F** | **F+1** | **F+2** |
>
> ⇒ ⇒ **MUST NOT** 把 `if_id_valid` 记在判定拍（那是**少一拍**的错位）⇒ ⇒ 相对「接受拍」的偏移与 mini 一致 ⇒ ⇒ 变的只有 `ready` 那一列相对**地址呈现拍**提前 1 拍。
>
> ⚠️ **本表优先于 AC-4 行的粗体表述**：**miss 冻结窗 [T, F] 的首拍 T** 是 **skid 填充拍**（`advance_d1` 的拍 ⇒ 按 §D2 站点③ 必填）⇒ ⇒ AC-4 行的「skid 不填」**只适用于稳态拍** ⇒ ⇒ b1 的逐拍 golden MUST 以本表 + 站点③ 为准。
### AC 映射

| 本 ADR 判据 | 对应 change AC（**待立项后回填**）| 对应 ADR-078 AC |
|---|---|---|
| AC-1 / AC-2 / AC-3 | `rv32i-full-fetch-bus-2026-11`（b1）| AC15 / AC16（⚠️ AC15 的「快照」部分**未被满足** ⇒ 另立基线批）|
| AC-4 / AC-5 / AC-7 | 同上（b1）| —（新增）|
| AC-6 / AC-8 / AC-13（**载体编辑归属 ⇒ `ADR-080` D5/R1**）| 同上（b1）| —（新增）|
| AC-9 / AC-10 / AC-11 / AC-12 | 同上（b2）| AC4 / AC3 / AC13 / §7.1 |

---

## 6. 边界与不变量（**不是决策**）

- **不改**：`include/cpu/pipeline/stages/if_stage.h` · `include/cpu/pipeline/rv32i_pipeline.h` · `examples/riscv-mini/src/**` · `examples/riscv-soc/**` ⇒ ⇒ mini 线**零行为变化**。
- **不改** ADR-078 的 D1 / D2 / D3 / D4 / D8 / D11 / D13 的**结论**；本 ADR 只**细化** D3 / D14 的未裁子项；⚠️ 若 D-6 裁决为模板参数化 ⇒ ⇒ **D14 机制① 的否决理由需 dated 订正**（本 ADR **不**自行重开 D14 ⇒ ⇒ 须用户裁决后单独处理）。
- **不改** ADR-048 的**结论**（skid 深度 1 / `primed` / `fetch_pc_reg`）；本 ADR 只**改写其前提**（变延迟）⇒ ⇒ 若未来支持多 outstanding ⇒ R-1 须**重新**裁决。
- **不改** ADR-046 D1 的**结论**（`include/cpu/` 是唯一权威）；只补**措辞**（mini 线微架构的唯一权威 + full 线 fork 的例外登记）⇒ dated 订正。
- **不做**：多 outstanding 取指 · 取指写通道 · ID 通道（ADR-078 §7.1，⚠️ **共口裁决后可能反转** ⇒ 见 AC-12）· 产物字节级 golden 基线（仓内无基线 ⇒ 同一次构建比两次 ⇒ 恒绿 ⇒ 零判别力 ⇒ **如实登记为未覆盖**）。
- **分批**：AC-1..AC-8 + AC-13 落 **b1（取指 fork + 契约 + 判据）**；AC-9..AC-12 落 **b2（核装配 + 两级顶层 + 产物面 + per-line 护栏化）**。
- ⚠️ **落盘顺序（rev.4 · 承重）**：本 ADR 的 rev.4（口径）**MUST** 先于 b1 的 `design.md` 落盘 ⇒ ⇒ b1 的取指组件**不得**在 rev.4 落盘前写死 pc 对齐方案（= `ADR-080` §5 的顺序依赖）。
- **冻结基线批（AC-2 的载体）**：MUST 落在 **b1 之前或同批** ⇒ ⇒ 否则 ADR-078 **AC15** 的保护面（D14 的保护面）在 b1 期间**无护栏** ⇒ ⇒ 该批**不**属 b2。
- **能力面（rev.4 · 三处限定）**：① **`cpu-cache-subsystem` 的 delta MUST 与 `ADR-080` D6 同 delta、同批落地**（同一份 spec ⇒ 两篇 MUST NOT 各写一版）；② 新 capability `rv32i-full-fetch-timing` 的口径 **MUST 逐字引 `ADR-080` D3**（`ready` = 请求已被接受 · `data` = `ready` + 1 · 判别力载体照 ADR-080 的 AC 清单）⇒ 避免二次漂；③ `cpu-cache-subsystem` 的「地址稳定性」Requirement MUST 带**「重定向」例外**（miss / outstanding 窗内 flush/trap 会重定向 PC ⇒ 该窗内 `addr` 会变 ⇒ 无例外的 Requirement **与实现必然冲突**）。
- **能力面**：本 ADR 涉及 **三份** spec delta —— `rv32i-i-l1-timing`（**修** Req 3 口径 + 收窄适用对象）· `cpu-cache-subsystem`（**改**「地址稳定性」Requirement 为「outstanding 期间」）· `rv32i-full-fetch-timing`（**新建**）⇒ ⇒ 三者 MUST 同批落地（口径未修即新建 ⇒ 会把未决语义固化）。

---

## 7. 订正记录（**dated** · 不改决策）

### 7.1 2026-11-29 · b1 的 P0-2 —— 事实⑬′ 复测：原推演不成立，但**跨 line 边界必假命中**（实测）

- **可靠性**：只有「`addr` 由 `ch_reg` 驱动」的探针（沿前值 ≠ 沿后值）可判别；**TB 直接驱动 `addr`** 受「仿真时序陷阱 **T2**」限制 ⇒ 其「`hit` 恒 1」读数**已作废**。
- **实测**（填 line `0x1000` = `0xAAAA0000..3`，再推进到**未缓存**的 `0x1010`）：拍 4 `ic.addr=0x1010` ⇒ **`hit=1` · `ready=1` · `data=0xaaaa0000`（旧 line 的字）**；拍 5 才 `miss=1` + `ar_valid=1`（**AR 晚一拍**）。
- **根因**：`tag = addr[31:11]`（2 KB 区）· `index = addr[10:4]` ⇒ **相邻 line 的 tag 恒相等**；`hit` 比较「沿上采样的 `tag(index(addr(T-1)))`」×「当拍 `tag(addr(T))`」⇒ 假命中；`data` 取旧 index 的 line、`lane` 取新地址 ⇒ **混两拍快照**。
- **被推翻**：「地址刚变更那拍必判 miss」「hit 在流式取指下不可达」两条**不成立**（同 line 内 hit 正常）；**替换结论**：顺序取指在每个 **line 边界首字必然取错且不触发反压**（零报错）。
- **对决策**：**D1–D5 不变**，但 **D2′ 不足**（严格遵守「`ready` 高那拍才推进 PC」仍会假命中）⇒ ⇒ **该新决策已由 `ADR-080`（I-L1 的快照一致性与 `ready`/`data` 相位）裁定 = 形态 ε**（判定 `aread` + `line` `sread` + `lane` 同源 + `ready` 组合 + `data` 接受拍锁存）⇒ ⇒ **本 ADR 的 D2′ 与 D3/R-3 随之需重推**（走本 ADR 的修订流程；`ADR-080` §2 D5 已登记该修订束）。
- **D4 文本不足（须升级）**：「`miss` 期间」与计划中的「**outstanding 期间**」都覆盖不到 **hit 路径**（hit 无 outstanding）⇒ 真正的不变量 =「**采样拍与呈现拍之间 line 编号（`tag`+`index`）不变**」。
  ⚠️ **dated 订正（2026-11-29 · rev.4）**：该「快照口径」的不变量**归 `ADR-080` D6**（同一份 `cpu-cache-subsystem` Requirement 的**唯一**编辑面）⇒ ⇒ 本 ADR 的 **D4** 只保留「**outstanding 期间保持 `addr` 不变**」（ε 下仍成立：PC 在 outstanding 窗内冻结）⇒ ⇒ **两篇 MUST NOT 各写一版同一 Requirement**。
- **AC-5 ⑤ 的可执行形态**（**禁**用 TB 直接驱动 `addr` —— 受 T2 限制 ⇒ 恒绿）：(a) **寄存器驱动 `addr`**（或装配 `IfStage → ICacheSync`）· (b) **差分双跑**（合规者退休序列 == 手推；变异者 MUST 退休出**上一条 line 的字**）· (c) **不变量检查**（`index(addr_d1) == index(addr)` ∧ `data == word(line(addr_d1), lane(addr))`）。
- **探针的载体**：**探针路径**属过程日志 ⇒ 已外移到 `.rddf/reviews/ADR-079-full-line-fetch-bus-and-stall-semantics.md` §5（两次探针为何结论相反、逐拍表与被推翻判断的清单）；本节保留的「实测 / 被推翻 / 根因」三段是**决策依据**（不是流水）⇒ ⇒ **MUST** 在 b1 落成正式用例 + 投毒（还原 T2 读数形态 ⇒ 必红）。

### 7.2 2026-11-30 · D-4′ 已裁（ADR-084 = B）⇒ **AC-12 / N5 闭环**

- **裁决**：**共口 + 2:1 单事务串行 mux**（I-L1 读 AR/R + DMA 写 AW/W/B · 5 通道 · 每 burst 切换 ·
  fetch 停摆 ≤ 1 burst）· 用户 2026-11-30 拍板。
- **AC-12 三件套的落点**：① 裁决 = ADR-084 D1；② 影响面清单 = ADR-084 §3（18 类载体）；③ 修订工具 =
  ADR-084 §4 —— **ADR-078 §2.11 D11 已加版本化注记**（部分取代）+ **§7.4 dated 订正**已落。
- **N5 的处置**：本条（§7.1 / 140 行）「共口 ⇒ I-L1 端口面 11 → 13」的**条件分支不成立**
  （Q2 = 不需要并发 ⇒ 无 ID）⇒ ⇒ **端口面仍 11 根**。
- ⚠️ **新发现的硬前置**（归 ADR-084 D3，不属本条决策面）：`TcmAxiSlave.bvalid` 单拍脉冲 ⇒
  DMA 写会**死锁** ⇒ MUST 先修（含 `axi-slave-conformance` 的 full-slave Requirement）。

### 7.3 2026-12-05 · 事实 ⑨ 的「D 侧读写 **5** 通道」已过期（dated 订正 · **不改决策**）

- **前值**：事实 ⑨（§1.2 · 第 28 行）写「D 侧是 D-L1（组合 `ready` + 读写 **5 通道**）」。
- **后值**：自 change `rv32i-tcm-slave-cache-port-cleanup-2026-12` 的 **c2 批**（commit `c5f87ac5`）起，
  `DCacheSync` 的 B 通道三根（`b_resp` / `b_valid` / `b_ready`）已**物理移除**（write-through ⇒ B 在核边界被丢弃）。
  ⇒ ⇒ D-L1 的 AXI 面 = **AR / R / AW / W 4 通道**（核 `d_*` 端口 **22 = 7 IN + 15 OUT**，无 B）。
- **不变**：本 ADR 的**论点**——「协议层同型 ≠ `ready` 语义层同型」——仍然成立；`ready` 口径仍以
  **ADR-080 形态 ε** 为唯一权威；D1–D5 **全部不变**。
- **证据**：`include/cpu/cache/d_cache_sync.h` 头注释（2026-12-03 · c2 批）· `examples/riscv-full/AGENTS.md`
  的 117 端口表（`d_*` 段）· commit `c5f87ac5`。

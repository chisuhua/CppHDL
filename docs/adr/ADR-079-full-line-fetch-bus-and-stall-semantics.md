# ADR-079 —— full 线取指链的形态与反压语义（fork 边界 · 局部 `fetch_stall` · ADR-048 变延迟重推导）

- **Status**: **Draft**（oracle 第 1 轮 REJECT · 5 BLOCKER 已在本文本侧闭合 · **critic 暂缓** ⇒ 前置 = ① `ready` 口径缺陷单（X-1）② D-6 / D-4′ 裁决；审稿记录 = `.rddf/reviews/ADR-079-full-line-fetch-bus-and-stall-semantics.md`）
- **Date**: 2026-11-29（rev.1 = oracle 返工）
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
| ⑤ | ⚠️ **I-L1 的 `ready` = 「数据此刻可用」（观测拍）**：`ready` 与 `data` 在**两条路径上都同拍** ⇒ 命中路径 `hit` 来自 1 拍 `sread` ⇒ 请求拍 T ⇒ 数据在 **T+1**；miss 路径 `fill_done_r`（寄存器）⇒ fill 完成拍 N+4 ⇒ 数据在 **N+5** ⇒ ⇒ **统一表述 = 「请求拍 T ⇒ 数据在 T+1（hit）/ T+N（miss，N ≥ 5）」** ⇒ ⇒ **取指侧不需要额外的「对齐寄存器」** | `include/cpu/cache/i_cache_sync.h:275,284,288`（`fill_done_r->next = fill_complete` ⇒ 完成后的**下一拍**才为高 · `ready` 与 `data` 同拍）|
| ⑥ | **`miss` 不被 `req` 门控**（`miss = !hit`，`hit` 来自每拍都发起的 `sread`）⇒ 顺序取指下 `miss` 几乎恒高 ⇒ ⇒ 推进判据**只能**是 `ready`，**不能**是 `miss` | `include/cpu/cache/i_cache_sync.h:153-163,285` |
| ⑦ | ⚠️ **`req` 必须在整个 outstanding 期间保持高**：`ar_valid = miss & req & !fill_active & !fill_done_r` ⇒ **任何时候**撤 `req` ⇒ `ar_valid` 立即拉低 ⇒ **AR 未握手即被撤回**（零报错）| `include/cpu/cache/i_cache_sync.h:205,213` |
| ⑧ | **`fill_done_r` 会吞掉下一次 miss 的 AR 一拍** ⇒ 第二次及以后的 miss 拍数 **≠** 第一次 | `include/cpu/cache/i_cache_sync.h:213`（注释自陈）|
| ⑨ | **D 侧已有同型范式**：`DCacheSync → AXI4 full → TcmAxiSlave → DataTCM`（核内实例化 `dslave` + `ar_id` tie 0）⇒ ⇒ full 线取指可沿用这条**协议层**范式（零新协议）。⚠️ **限定**：D 侧是 **D-L1**（组合 `ready` + 读写 5 通道），I 侧是 **`ICacheSync`**（寄存器 `ready` + 只读 11 通道）⇒ ⇒ **协议层同型 ≠ `ready` 语义层同型** | `examples/riscv-mini/src/rv32i_core_top.h:186,312-318` |
| ⑩ | **ADR-048 的三条前提依赖「imem = 1 拍 `sread`」**：skid 深度 1（前提：停顿已冻结 PC ⇒ 在途至多一条）· `primed`（前提：**解释器**的同步读端口在复位期照常采样 ⇒ 复位后首拍幻影装载）· `fetch_pc_reg` 单拍对齐 | `include/cpu/pipeline/stages/if_stage.h:252,280-298,358-399` · ADR-048 §1.3.3 / §8 |
| ⑪ | **护栏扫描面不含 full 线**：C1/C4 只扫 `include/cpu/**` × `examples/riscv-mini/src/**`；V4 只扫 `examples/riscv-soc/src` ⇒ ⇒ `examples/riscv-full/src/**` **两个护栏都看不见** ⇒ ⇒ 「basename 独立 / 禁复制微架构」在 full 线侧**目前无机械判据** | `scripts/verify_no_duplicate_rv32i_headers.sh:129-130` · `scripts/verify_riscv_soc_core_ports.sh:118-134` |
| ⑫ | ⚠️ **IP 级 `examples/riscv-full/` 零构建接线**（**无** `CMakeLists.txt`；该目录只有 `README.md` + `.rddf-line.yaml`）⇒ ⇒ 在那里新建的头 = **零护栏覆盖的死代码面**。⚠️ **不**是「full 线零 ctest target」—— `examples/riscv-full-soc` 已有 target | `examples/CMakeLists.txt:125-133` · `examples/riscv-full-soc/CMakeLists.txt:30` |
| ⑬ | ⚠️ **`ready` 语义三方不一致（本 ADR 的硬前置缺陷）**：实现 = 「数据此刻可用」（事实⑤）vs 已签批 capability `rv32i-i-l1-timing` **Req 3**（「就绪为高 · 数据在**下一拍**可用」）vs 归档 change `design.md` §5.2（「N+4 `ready` · N+5 `data`」）⇒ ⇒ **以实现为准**，能力面须走 openspec delta 订正（**独立缺陷单 X-1**）| `openspec/specs/rv32i-i-l1-timing/spec.md:63-81` · `openspec/changes/archive/2026-11-29-rv32i-i-l1-axi-full-2026-11/design.md:82-91` |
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

- **落库层的三条依据**：① **ADR-046 D1/D2**（事实⑭）——「可复用的 RV32I 微架构组件 MUST 位于 `include/cpu/`」+「流水线数据通路组件 → `include/cpu/pipeline/`」⇒ ⇒ pipeline 顶层 fork **按字面 MUST 在库层** ⇒ ⇒ 落 example 侧须**给 ADR-046 开洞**（dated addendum：新增「example 专属件」类别）—— ⚠️ 这是**给上游已签批 ADR 开洞** ⇒ ⇒ **成本更高** ⇒ ⇒ 库层是**默认**；
  ② **登记债为零**：`verify_example_only_headers` 的判据是「`include/**` 下的头**库侧消费者 == 0**」⇒ ⇒ 组件与其消费者**同住库层 ⇒ 零债**（落 example 侧则根本不进 `include/**` ⇒ 同样零债 ⇒ ⇒ 此条**不构成差异**）；
  ③ **basename 独立**（ADR-078 D13 / C1）：库层内另起 basename（`rv32i_full_pipeline.h` / `full_if_stage.h`）⇒ ⇒ 与共享件命名空间共存但可区分 ⇒ ⇒ **落点与 basename 独立性正交**（此条**不构成差异**）。
- **代价（必须登记）**：库层出现**只被 full 线消费**的组件 ⇒ ⇒ ① 「库层 = 共享层」的语义张力 ⇒ ⇒ 缓解 = **per-line 标记**（头注释 + 登记面）+ **per-line 护栏分组**（C1/C4/C6 按 marker 分组）；② ADR-046 D1 的「唯一权威」措辞需 **dated 订正**（补成「mini 线微架构的唯一权威」+ 例外登记）；③ **复制 pipeline 顶层实现**（N1）本身须登记（ADR-077 D1 约束的是 SoC 根 ⇒ 不冲突，但**事实⑮** 要求明写）。
- **模块类型名 = 沿用 `IfStage`**（事实② ⇒ 模块类型名**非契约** · ADR-077 D2）⇒ ⇒ 两线产物是不同文件 ⇒ ⇒ **零 spec delta** ⇒ ⇒ capability `rtl-hierarchical-output` 的「产物含 7 个 module」Scenario **天然满足**（作用域 = RV32I 顶层 = mini 线）⇒ ⇒ ⚠️ 若未来改名 ⇒ MUST 同批**收窄该 Scenario + 登记 full 线 module 集**，且**禁**从 `ch_layer` 调用点派生期望（否则「漏一个声明」与期望同变 ⇒ 恒绿）。

### D2 —— **取指停顿语义 = 局部 `fetch_stall`（三态：hold / bubble / kill）**

- **不**复用 `io().stall`：`stall` 的既有语义 =「装气泡（ID/EX 清空）」⇒ ⇒ 取指未就绪只需**冻结 IF** ⇒ ⇒ 复用会把 ID/EX 也气泡化 ⇒ ⇒ 停顿拍数 ≠ 取指等待拍数 ⇒ ⇒ 手推表变复杂。⚠️ **仓内已有第三态先例** `freeze`（`id_stage.h:55-64`「`freeze` 与 `stall` 是两种不同语义」· `rv32i_pipeline.h:955-957`「ID/EX 用 `freeze`（保持）而不是 `stall`（装气泡）」）⇒ ⇒ 「冻结 ≠ 气泡」在本仓是**已裁决过的形态** ⇒ ⇒ D2 是**第四种语义**（IF 级局部冻结）的**新增**，但形态上有先例。
- **三态表**（引用 ADR-048 §8 DA3 的**四 kill 站点**清单 `if_stage.h:269,316,334,395`）：

| 条件 | IF/ID 装载 | `if_id_valid_reg` | PC | skid |
|---|---|---|---|---|
| `fetch_stall & !hazard_stall` | **不装** | **清零**（本拍无有效指令）| **冻结** | **不填** |
| `fetch_stall & hazard_stall` | **不装** | **保持**（不杀！⇒ 否则指令既未进 ID/EX 又不再有效 ⇒ 永久丢失 = ADR-048 缺陷 A 同型）| **冻结** | **不填** |
| `flush` / `trap_flush`（优先级最高）| 不装 | **kill**（清零）| 重定向 | 清空 |
| `hazard_stall`（无 fetch_stall）| 不装 | 保持（既有语义）| 冻结（既有）| **填**（既有）|

- **skid 排空纪律**：`skid_drain_en = if_id_update_en & skid_valid` ⇒ ⇒ **`fetch_stall` 期间 MUST NOT 排空**（排空 = 装载 ⇒ 与「不装」冲突）⇒ ⇒ 排空条件 MUST 显式排除 `fetch_stall`。

### D2′ —— **取指请求-接受两相协议（新增 · 承重）**

| 相 | 内容 |
|---|---|
| **请求相** | 呈现地址（PC = A）+ 断言 `req`；**outstanding ≤ 1**（I-L1 同时只有 1 个 AR ⇒ 事实⑬ 的前提）⇒ ⇒ 请求未完成前**不呈现新地址**（⇒ 修正既有「miss 期间保持 `addr`」契约：流式取指下它**不可满足** ⇒ 事实⑥）|
| **接受相** | `ready` 为高的那一拍 = **数据有效拍**（事实⑤）= 指令被取走拍 ⇒ ⇒ 该拍**才**推进 PC / 呈现下一地址 |

- `req` MUST 保持到 `ar_valid & ar_ready`（事实⑦ ⇒ **整个 outstanding 期间**撤 `req` ⇒ AR 被撤回）⇒ ⇒ 与 AXI「VALID 不得等 READY」**不冲突**（`ar_valid` 不依赖 `ar_ready`；被撤回的是**上游的 `req`**）。
- **对齐**：PC 冻结 ⇒ 数据返回拍与 PC **天然同拍** ⇒ ⇒ **不需要额外对齐寄存器**（事实⑤ ⇒ 删掉「取指侧必须自己插对齐」）。

### D3 —— **ADR-048 在变延迟下的重推导（三条前提逐条替换）**

| ADR-048 前提 | 变延迟下的失效 | **本 ADR 的替换** |
|---|---|---|
| **R-1** skid 深度 = 1（前提：停顿已冻结 PC ⇒ 在途至多一条）| D2 引入 PC 冻结 ⇒ **前提恢复**；且 outstanding ≤ 1 ⇒ 一次只可能多出 1 条在途指令 | **skid 深度仍 = 1**（前提改写为「PC 冻结 + 单 outstanding」）⇒ **ADR-048 的 skid 结构不变** |
| **R-2** `primed`（复位后首拍幻影装载 ⇒ 只门控 `valid`）| 成因是「**解释器**的同步读端口在复位期照常采样」⇒ **AXI burst 侧无此行为** ⇒ 幻影装载**不存在** | **保留 `primed`**（成本 = 1 个寄存器 + 1 条判据）—— 理由 = 「复位后首拍不装 IF/ID」的**保守语义**与具体成因**解耦** ⇒ ⇒ full 线 fork 有**独立于实现**的判据载体 |
| **R-3** `fetch_pc_reg` 单拍对齐（PC 推迟一拍与 1 拍 `sread` 对齐）| hit = 1 拍 / miss = N 拍 ⇒ 固定延迟对齐**不成立** | **对齐靠 PC 冻结天然成立**：PC 只在指令**被取走**（D2′ 接受相）时前进 ⇒ ⇒ 冻结期间 PC 不动 ⇒ ⇒ 数据返回拍与 PC **同拍** ⇒ ⇒ **不需要额外的 PC 延迟寄存器**；⚠️ 承重前提 = PC 推进 MUST 与「指令被取走」**同拍**（= D2′ 的推进判据）|

### D4 —— **契约载体 = 新建 capability `rv32i-full-fetch-timing`（组件级 capability 不扩张）**

- 既有 `rv32i-i-l1-timing` 管**组件内**语义（fill / lane / `ready`）；其 Req 3 明写「该语义 MUST 与**流水线侧的取指契约**一致」⇒ ⇒ 流水线侧契约**必须有载体** ⇒ ⇒ **新建**。
- 既有 `rv32i-i-l1-timing` 的**适用对象收窄为 full 线**（mini 线不实例化 I-L1 —— 该组件当前**零生产消费者**）。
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
| ② | **fork 取指组件 + fork pipeline 顶层 · 落 example 侧** | ❌ 拒（**代价更高**）| 须**给 ADR-046 开洞**（事实⑭：流水线数据通路组件 MUST 住 `include/cpu/pipeline/`）⇒ ⇒ 给上游已签批 ADR 开洞的成本高于落库层 ⇒ ⇒ 收益（basename 独立 / 登记债）**两条都不构成差异**（正交 / 同为零）|
| ③ | **fork 取指组件 + fork pipeline 顶层 · 落库层 `include/cpu/pipeline/`**（**D1**）| ✅ **采用** | 唯一**天然满足** ADR-046 D1/D2 的落点；登记债为零；basename 可独立 ⇒ ⇒ 代价 = per-line 标记 + per-line 护栏分组 + ADR-046 D1 措辞 dated 订正 + 库层「共享层」语义张力（已登记）|
| ④ | **改共享 `IfStage`：加 `fetch_stall` 端口**（D14 已裁拒）| ❌ 拒 | 改共享件的端口面 ⇒ mini 产物端口表变 ⇒ ⇒ D14 已裁 + AC15/AC16 要求「集合相等 / 零 diff」⇒ ⇒ **不可回退**；⚠️ 依据不止「端口表变」，还有 ADR-048/ADR-071 已确立的「未驱动端口被层次化发射器判红 ⇒『可选输入』不成立」|
| ⑤ | **改共享 `IfStage`：内部模式开关**（D14 已裁拒）| ❌ 拒 | 同上（「可选输入」不成立）|
| ⑥ | **停顿语义：复用 `io().stall`（气泡）** | ❌ 拒 | `stall` 语义 = 装气泡（ID/EX 清空）⇒ 取指未就绪只需**冻结 IF** ⇒ ⇒ 复用会把 ID/EX 也气泡化 ⇒ 停顿拍数 ≠ 取指等待拍数。⚠️ **仓内第三态先例** `freeze`（保持）证明「冻结 ≠ 气泡」已被裁决过 ⇒ ⇒ 它是 D2 的**加强论据**而非反论据 |
| ⑦ | **停顿语义：局部 `fetch_stall` + 三态表 + 两相协议（D2/D2′）** | ✅ **采用** | 反压源是取指 ⇒ 局部化；PC 冻结 ⇒ R-1/R-3 的前提恢复；流水线可排空 ⇒ 停顿拍数 = miss 拍数（可手推）|
| ⑧ | **契约：扩写 `rv32i-i-l1-timing`** | ❌ 拒 | 组件级 capability 装不下流水线侧契约（其 Req 3 自己要求存在「流水线侧的取指契约」）⇒ ⇒ 新建（**且先订正 Req 3 的口径**，事实⑬）|
| ⑨ | **从设备：核内 `TcmAxiSlave`（D5）** | ✅ **采用**（用户 2026-11-29 裁决）| 与 D 侧**协议层**同型 ⇒ 零新协议 ⇒ S4c-3 只需换从设备；⚠️ 代价 = miss 延迟**无上界**（读写互斥）⇒ 登记为已知边界 + 「golden 必须声明无并发写」|
| ⑩ | **fork 实现：复制 pipeline 顶层（≈1.2k 行）** | ⏸ **待裁（D-6）** | ADR-078 D14 机制① 否决了「pipeline 加模板参数」，理由是「改 `IfStage` 的模块名 ⇒ mini 产物变」；⚠️ 但 `ch_layer<IfStage>{"if_stage","IfStage"}` 的**模块名是显式给出的** ⇒ ⇒ 该否决理由**不自动成立** ⇒ ⇒ **须 builder 侧实测**「模板参数化是否保持 mini 产物逐字节不变」⇒ ⇒ 若成立 ⇒ 复制方案（N1/N5）可消除 |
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
| N4 | **`TcmAxiSlave` 读写互斥 ⇒ 取指 miss 延迟无上界** | 登记为 capability 已知边界；逐拍 golden **显式声明「无并发写」** |
| N5 | ADR-078 §7.1「单主场景所以无 ID」的**理由文本**在本拓扑下失效；若**共口** ⇒ 结论亦失效 ⇒ I-L1 端口面 **11 → 13** | AC-12 三件套（共口裁决 + 影响面清单 + dated 订正）|
| N6 | ADR-048 的 **`primed`** 在 full 线成为「保守保留」⇒ 存在**冗余寄存器** | 成本 1 个寄存器 + 1 条判据；换来「不依赖解释器复位期采样行为」的独立判据载体 |
| N7 | **库层出现只被 full 线消费的组件** ⇒ 「库层 = 共享层」语义张力 + ADR-046 D1 的「唯一权威」措辞需 dated 订正 | per-line 标记 + per-line 护栏分组 + ADR-046 D1 dated 订正 |
| N8 | **能力面缺陷单 X-1**（`ready` 口径三方不一致）⇒ ⇒ 本 ADR 的**硬前置**，且是**已归档 capability** 的订正 | 走 openspec delta（独立缺陷单）+ 归档件**只加 dated 订正段**（不改历史）|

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
| **AC-2** | 共享件**端口集合等式**：**源 ↔ 产物交叉**（共享 `IfStage` 的 `__io` 端口集 == mini 层次化产物里 `module IfStage` 的端口表）⇒ **只能抓发射器漂移**，**抓不到**「有人给共享 `IfStage` 加端口」（两侧同动）⇒ ⚠️ **ADR-078 AC15（「快照护栏判集合相等 / 零 diff」）未被本 ADR 满足** ⇒ ⇒ 需**另立基线批**（独立于本批的**冻结基线**）| ③（前半 ① / 结论 ③）| 新护栏 `scripts/verify_full_fetch_isolation.sh`（另立基线批）|
| **AC-3** | **fork 差异白名单**：full 线 pipeline 顶层 与 共享 pipeline 顶层 的差异**仅限白名单 hunk** ⇒ 白名单 **四要素**（锚定标记 + 期望条数 + 理由 + 失效条件）⇒ diff 基线 = **共享件的当前内容** ⇒ ⚠️ **白名单变更 MUST 走 dated ADR** ⇒ 投毒 MUST 含「共享件加一行**白名单类**改动而 fork 未同步 ⇒ **必红**」 | ① | 同上护栏 + `--self-test` |
| **AC-4** | **取指真反压（三态）**：miss 期间 `fetch_stall` ⇒ PC 冻结 + IF/ID 不装 + skid 不填；**且** `fetch_stall & hazard_stall` 同拍 ⇒ valid **保持**（不丢指令）⇒ **不丢 PC**（共享 `IfStage` 在此语义下是「丢弃」）| ①（依赖 D2/D2′ 已定义 ⇒ 现**可执行**）| full 线逐拍 golden |
| **AC-5** | **逐拍 golden（手推）**：期望值由**已订正**的拍序表（事实⑬ 的 X-1 缺陷单订正后）+ 本 ADR 的 D2′/D3 派生 ⇒ 落成逐拍表（周期 / `ar_valid` / `ar_addr` / 4 beat / `ready` / `miss` / `if_id_valid` / `pc` / 退休数）⇒ **禁从实现反推** ⇒ ⚠️ **必须先钉周期观测口径**（周期 T = 第 T 个沿后的稳定状态；组合信号在周期 T 内的值 = 沿前值）⇒ MUST 覆盖 **① 连续两次不同 line 的 miss**（事实⑧）**② `ar_ready` 延迟 3 拍**（事实⑦）**③ 连续 3 个不同地址**（事实⑥）**④ 场景显式声明「无并发写」**（N4）| ①（**前置**：X-1 订正 ⇒ 否则源表错）| full 线测试文件 + `.rddf/checks/examples-rtl-expectations.md` 的 full 线小节 |
| **AC-6** | **两线行为分叉可观测**：同一固件在 mini / full 两线的取指**停顿拍数不同**（full 在 miss 期间 `if_id_valid=0` 且 PC 冻结 · mini 的 `instr_ready` 恒 1）⇒ 差异**手推**且可观测 | ③（**前置**：full 线的**地址映射**与固件装载路径未裁 ⇒ 本条**不可执行**，下沉 change）| （下沉 change）|
| **AC-7** | **ADR-048 三条前提的替换落地**：skid 深度 = 1（前提 = PC 冻结 + 单 outstanding）· `primed` 保留 · 对齐靠 PC 冻结（无额外 PC 延迟寄存器）⇒ 三条各有**可执行**判据 | ③（判据**下沉 change** —— 本 ADR 只给推导，不给用例）| （下沉 change）|
| **AC-8** | **契约载体**：新建 capability `rv32i-full-fetch-timing`（流水线侧取指契约 + **已知边界**：从设备读写互斥 ⇒ miss 延迟无上界）⇒ 且 `rv32i-i-l1-timing` 的**适用对象收窄为 full 线** ⇒ 两者**不**互相改写语义 | ①（**前置**：X-1 先订正 Req 3 ⇒ 顺序依赖）| `openspec/specs/**`（经 change delta）|
| **AC-9** | **护栏扫描面按 marker 分组**：`verify_no_duplicate_rv32i_headers` 的 **C1/C4/C6** 覆盖 full 线（⇒ basename 独立 / 死头 / 端口表三条判据在 full 线**有机械判据**）。⚠️ **C5 无 per-line 维度**（只判 `include/cpu/AGENTS.md` 与磁盘一致）⇒ ⇒ **只登记、不改** | ① | 两个脚本 + `--self-test` 投毒 |
| **AC-10** | **full 线进入构建面**：`examples/riscv-full/` 有 `CMakeLists.txt` + `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)` ⇒ full 线**不**是零护栏覆盖的死代码（事实⑫）| ① | `scripts/verify_product_lines.sh` C3 |
| **AC-11** | **公开面与登记**：full 线的核 / pipeline 顶层 / 端口表**登记**（`public-api-surface.md` + `examples/riscv-full/AGENTS.md` 行表）⇒ 且 `scripts/product_line_scope.tsv` 行数 **14 → 15**（现值 14 = 12 sh + 2 py）⇒ 且其 **2 行 `grouped_when = S4c-1` + 3 行 `S4c-1 起`** 结清 | ① | 登记面 + 元护栏 |
| **AC-12** | **共口三件套**：**共口裁决**（fetch / DMA 是否同一从口）⇒ + **影响面清单**（若共口：I-L1 端口面 11 → 13 · ADR-078 §7.1 实现形态 · capability 描述）⇒ + **dated 订正**（ADR-078 §7.1 与 ADR-046 D1 措辞）⇒ ⚠️ 若共口 ⇒ 与 ADR-078 **D11** 冲突 ⇒ ⇒ D11 须同步复议 | ①（**前置**：D-4′ 用户裁决）| 用户裁决 + ADR dated 订正 |
| **AC-13** | **口径缺陷单闭合（X-1）**：`rv32i-i-l1-timing` Req 3 与归档 change `design.md` §5.2 的 `ready` 口径**订正为「以实现为准」** ⇒ 且归档件**只加 dated 订正段**（不改历史）| ①（**本 ADR 的硬前置**）| openspec delta + 归档件 dated 段 |

### AC 映射

| 本 ADR 判据 | 对应 change AC（**待立项后回填**）| 对应 ADR-078 AC |
|---|---|---|
| AC-1 / AC-2 / AC-3 | `rv32i-full-fetch-bus-2026-11`（b1）| AC15 / AC16（⚠️ AC15 的「快照」部分**未被满足** ⇒ 另立基线批）|
| AC-4 / AC-5 / AC-7 | 同上（b1）| —（新增）|
| AC-6 / AC-8 / AC-13 | 同上（b1）| —（新增）|
| AC-9 / AC-10 / AC-11 / AC-12 | 同上（b2）| AC4 / AC3 / AC13 / §7.1 |

---

## 6. 边界与不变量（**不是决策**）

- **不改**：`include/cpu/pipeline/stages/if_stage.h` · `include/cpu/pipeline/rv32i_pipeline.h` · `examples/riscv-mini/src/**` · `examples/riscv-soc/**` ⇒ ⇒ mini 线**零行为变化**。
- **不改** ADR-078 的 D1 / D2 / D3 / D4 / D8 / D11 / D13 的**结论**；本 ADR 只**细化** D3 / D14 的未裁子项；⚠️ 若 D-6 裁决为模板参数化 ⇒ ⇒ **D14 机制① 的否决理由需 dated 订正**（本 ADR **不**自行重开 D14 ⇒ ⇒ 须用户裁决后单独处理）。
- **不改** ADR-048 的**结论**（skid 深度 1 / `primed` / `fetch_pc_reg`）；本 ADR 只**改写其前提**（变延迟）⇒ ⇒ 若未来支持多 outstanding ⇒ R-1 须**重新**裁决。
- **不改** ADR-046 D1 的**结论**（`include/cpu/` 是唯一权威）；只补**措辞**（mini 线微架构的唯一权威 + full 线 fork 的例外登记）⇒ dated 订正。
- **不做**：多 outstanding 取指 · 取指写通道 · ID 通道（ADR-078 §7.1，⚠️ **共口裁决后可能反转** ⇒ 见 AC-12）· 产物字节级 golden 基线（仓内无基线 ⇒ 同一次构建比两次 ⇒ 恒绿 ⇒ 零判别力 ⇒ **如实登记为未覆盖**）。
- **分批**：AC-1..AC-8 + AC-13 落 **b1（取指 fork + 契约 + 判据）**；AC-9..AC-12 落 **b2（核装配 + 两级顶层 + 产物面 + per-line 护栏化）**。

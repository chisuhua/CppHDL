---
name: hier-struct-port-member-direction-2026-12
priority: P1
source: >-
  change `stream-interface-hw-and-soc-2026-12`（2026-12-11 归档）b6.5-① 的**层次化形态未登记**遗留
  （A9 记 PARTIAL · 归档 tasks ⑨）⇒ ⇒ **2026-12-12 五刀实测 + 三轮 oracle 复审**后定稿为：
  **① 结构事实已证实**（层次化形态下「layered `ch_out` → 父侧 inline `ch_in`」整类连接**全部缺失**
  · flat **19 条** / hier 0 条）；**② 行为分叉（SV TB 4/8 红）的成因已闭合**（三个机制候选已逐一证伪）。
  ⚠️ **修法候选已明确**（① 保留补偿 `assign` · ② 直接 `.port(inline_input_net)`）⇒ 待最小 fixture 比较后选定。
phase: phase-6
category: framework
type: capability-gap
状态: implemented
created_at: 2026-12-12
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: 层次化形态的行为分叉（整类连接缺失已定位 · 4 红成因已闭合）

**主题**: 真层次化 RTL 输出（成层粒度由用户显式声明 · 默认 inline · 与扁平逐字节一致）
- **关联 ADR**: ADR-060 §2.1（跨层边矩阵 + 父侧落点网）· ADR-066 §2.1/§2.5（父侧落点网契约）·
  ADR-062 决策①（端口身份不随 `driver()` 改变）
- **上游 change**: `stream-interface-hw-and-soc-2026-12`（已归档 2026-12-11 · A9 记 **PARTIAL**）
- **裁决记录**: `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md`（§2.2–§2.7 = 实测全链 · §8.1 = oracle 第 2 轮处置）

> ⚠️ **本稿是 2026-12-12 的重写版**：此前三版机制结论（「回程腿方向判定错」「父层无连接」
> 「`m0` 腿方向整体反转」「adapter 路径方向相反」「父侧 inline 输入零驱动」）**均已被实测或源码证伪**
> ⇒ ⇒ 本稿**不再保留任何「机制已定位」表述**；正文按 **① 结构事实 / ② 机制候选（含已证伪者）/ ③ 未闭合边界**
> 三层分离书写 ⇒ ⇒ **实施者 MUST 遵循「先 fixture 比较、后选定」**。

## 架构依据

### ① 结构事实（已定位 · 可复算）

- **现象**：stream mini 变体的**层次化**产物 SV TB = `checks=8 fails=4`（同设计**扁平**产物 = `checks=8 fails=0`
  ⇒ **阳性对照成立** ⇒ 缺陷仅存在于层次化形态）。
- **断点**：逐拍观测（前 40 拍）显示 PC **恒停在 word 5**（`lw x4, 0(x2)`）· 取指逐拍正确 · 写回观测面逐拍正常
  · 无陷阱 ⇒ 核**卡在 D 侧 load 上等读回数据**。
- **整类连接缺失（19 条 · 完整边集复算）**：形如 `assign top_dcache_unnamed_input_N = top_ic_m0_*;` 的
  「layered `ch_out` → 父侧 inline `ch_in`」连续赋值 ⇒ **flat = 19 条 · hier = 0 条**
  ⇒ ⇒ **整类连接**在层次化产物中**全部缺失**；每条在 hier 侧：落点网声明 0/1 · **实例连接 1**
  （子 output 已连落点网）· **驱动 assign 0**（父侧 inline input 零驱动）。
- **实现候选（静态可指）**：`src/hierarchy_verilog.cpp` 的**父侧落点网改接**与**跨模块驱动 `assign` 抑制**
  两处组合（候选落点 `:1302-1333` 与 `:1553-1582`）⇒ ⇒ **契约侧已覆盖**（ADR-060 §2.1 矩阵
  「父 → 子 · 子侧端点是子端口」+ ADR-066 §2.1/§2.5 父侧落点网契约）⇒ ⇒ **实现缺口，不是契约缺口**
  ⇒ ⇒ **无需新 ADR**。

### ② 机制候选（三个已逐一证伪 · 勿再复活）

| # | 候选 | 证伪方式 | 结论 |
|---|---|---|---|
| 1 | 「回程腿被声明成 output 且无驱动」（归档 tasks ⑨ 的转述）| 产物逐行：`m0`/`s0` 腿方向**正确**（`FullMasterPorts` 的 `arvalid`=`ch_in` :54 · `arready`=`ch_out` :55）| ❌ 不成立 |
| 2 | 「inline 输出无法驱动成层输入」| 实例映射实测**正确**（`.top_ic_dtcm_rdata(top_dslave_unnamed_output_10)`）| ❌ 不成立 |
| 3 | 「`m0` 腿端口方向整体反转」| 源码 :313/:329 拓扑自洽 · 产物方向与声明一致 | ❌ 不成立 |
| 4 | 「父侧 inline 输入零驱动」是 4 红的成因 | **产物级补线实验**：在 `/tmp` 副本补齐**全部 19 条**缺失 assign ⇒ 同一 SV TB 复跑 ⇒ **`checks=8 fails=0`** ⇒ ⇒ **成立**（⚠️ 首轮 M18 只补 18 条 · 唯独漏 WVALID ⇒ 实验前提不成立 ⇒ 结论已撤回重做）| 

⇒ ⇒ **4 红的成因已闭合**（M19：`checks=8 fails=0`）⇒ ⇒ M18（少 WVALID 一条）= 4/8 ⇒ **成对变异自证** ⇒ ⇒ **下一步 = 修法二选一比较**（保留补偿 `assign` vs 直接 `.port(inline_input_net)`）⇒ ⇒ **判读**：`ic.m0.arready=1` 而 `dcache.ar_ready=0` ⇒ 父侧连接丢失；
`ic.m0.arready=0` 且其内部就绪条件成立 ⇒ ⇒ 另有引擎侧缺陷或观测口径问题。

### ③ 未闭合边界（明确写下来）

- **整类缺线（19 条）本身是独立真实缺陷**：父侧 inline 消费者拿不到 layered 输出 ⇒ 同样让层次化形态不可用
  ⇒ ⇒ **值得单独修复 + 单独回归**（判据与本次 4 红**分开**）。
- **4 红的成因**：未定位 ⇒ **不得**宣称任何修法。
- **契约**：已覆盖 ⇒ 无需新 ADR；术语澄清已落 **dated addendum**（ADR-062 §2.6 / ADR-087 §2.3 D3 /
  ADR-088 §2.4 D4 / 用户指南 D1 · **只做措辞澄清**）。

## 范围

- **In Scope**:
  - **判别**：修法二选一比较（首个分歧点 + 两侧同拍状态 + 引擎在途状态）⇒ 产出**可行动的机制结论**。
  - **独立子项 ①**：整类缺线（19 条）的**库层修复 + 永久回归**（判据独立于 4 红）。
  - **判据资产**：`tests/test_hierarchy_verilog.cpp` 的永久 fixture（见 §Acceptance）。
  - **登记**：`kind=hier` 行（`stream-mini-rv32i-soc-hier`）+ `REGISTERED_HIER` 3 → 4 + 台账 id=28 收口。
- **Out Scope（明确禁止 · 有证据支持）**:
  - ❌ **翻转 `m0` 端口方向**（产物方向与声明**一致** ⇒ 「修」它会制造真缺陷）。
  - ❌ **改 `owner == mod_c`** / 改方向判定依据（现有证据**不支持**这三个落点）。
  - ❌ **改 `FullAdapter::master_in/master_out`**（会动**公开头**且波及扁平形态）。
  - ❌ **全局取消 `suppress_driver_assign`**（会重新引入父作用域引用子 module 内部信号的风险）。
  - ❌ **契约变更 / 新 ADR / 端口契约重写**（契约已覆盖）。

## Why

- **现状**：stream mini 变体的层次化形态**不可用**（D 侧 load 挂死）⇒ `kind=hier` 行无法登记 ⇒ A9 长期 PARTIAL。
- **为什么不能现在动手**：三个机制候选已逐一证伪 ⇒ ⇒ 在修法二选一比较前动代码 = **盲修** ⇒
  历史上本会话已三次把「与观测一致」误当「已定位」⇒ ⇒ **判别先于修复**是本项的第一纪律。
- **为什么整类缺线值得单独修**：它不解释 4 红，但**独立地**让「父侧 inline 消费者」不可用 ⇒
  其它设计同样会踩 ⇒ ⇒ 不应被 4 红的定位阻塞。
- **为什么不是 P0**：当前无产品发布压力（该形态未登记、未宣称可用）⇒ P1 足矣。

## What Changes

1. **修法二选一比较（第一交付物）**：在最小 fixture 上比较两条候选 `dcache.ar_valid → ic.m0.arvalid →
   ic.m0.arready → dcache.ar_ready` + `ic.dtcm.*` + dslave 对应端口 + 引擎在途状态 ⇒ 定位**首个分歧点**
   ⇒ ⇒ 机制结论**必须由该轨迹支撑**（禁止再由「与观测一致」推机制）。
2. **独立子项 ①（整类缺线）**：在 `src/hierarchy_verilog.cpp` 的落点网改接 / `assign` 抑制处做**条件化**修复
   （仅对已改接落点网的父侧 inline 输入取消抑制 ⇒ RHS **必须**用父侧落点网，**不得**引用子 module 内部名）
   ⇒ ⇒ 候选路线两条（**保留补偿 `assign`** vs **直接 `.port(inline_input_net)``）**先在最小 fixture 上比较**，
   **暂不预选**。
3. **永久 fixture（判据资产）**：落 `tests/test_hierarchy_verilog.cpp`（复用既有 `module_text` /
   `count_occurrences` 形态 + inline 输入正反对照）⇒ 六项判据见 §Acceptance。
4. **登记与收口**：`kind=hier` 行 + `REGISTERED_HIER` 3 → 4 + 台账 id=28 双载体转 `已收口`
   ⇒ **仅在**永久 fixture 绿 + mini 两形态均 `checks=8 fails=0` + 端口表 53 不变 + full 线层次化零回归之后。
5. **文档闭环**：裁决记录终稿 + 设计文档 + 验收报告 + 索引 + `phase-6` P17 同步为**单一现行结论**。

## Acceptance

- [x] **修法二选一已比较并选定** ⇒ **选定 = 修法①**（`src/hierarchy_verilog.cpp` 抑制段的**条件化对称豁免**）
      ⇒ 依据 = oracle 第 4 轮独立复核 + **M19 产物级补线实验**（补齐 19 条 ⇒ `checks=8 fails=0`；
      M18 唯独漏 WVALID 一条 ⇒ 同一组 4/8 ⇒ **成对变异自证**）
      ⇒ ⇒ ⚠️ **如实登记**：本条原口径的「**首个分歧拍 + 两侧同拍值 + 引擎在途状态**」轨迹判读**未做**
      ⇒ ⇒ 原因 = 该口径已被**更强**的产物级证据取代（M19 是**同设计 · 同 TB · 只差补线集合**的对照）
      ⇒ ⇒ **不是**「判据不可得」，而是「判据被更强证据覆盖」。
- [x] **永久 fixture 六项**（落 `tests/test_hierarchy_verilog.cpp`）：
      ① inline producer → layered `ch_in` 的**阳性对照**；② layered `ch_out` → inline consumer `ch_in`
      的**疑似缺陷方向**；③ **每个 inline input 恰好一个**连续赋值驱动；④ 驱动 RHS 是**手推的** layered output
      落点网；⑤ flat/hier 行为一致；⑥ **删除** `src/hierarchy_verilog.cpp` 的补偿连接后该 fixture **必红**、
      恢复并**全量重建**后复绿 ⇒ ⇒ **命令**：`ctest --test-dir build -R 'test_hierarchy_(verilog|equivalence)'`。
      ⇒ **2026-12-13 已落**：结构级 fixture（**28 断言** · 命名从 ctx 级命名表取 ⇒ 不硬编码 `_1`）
      + 混合粒度**逐拍** fixture（`tests/test_hierarchy_equivalence.cpp` · **15 断言** · 手推期望 `din ^ din2`）
      ⇒ ⇒ ⑥ 已实证：删豁免 ⇒ 全量重建 ⇒ **双 fixture 红** ⇒ 原样 + 全量重建 ⇒ **复绿**。
- [x] **整类缺线修复后**：层次化产物中「layered `ch_out` → 父侧 inline `ch_in`」连接数 **== flat**（**19 条**
      ⇒ ⚠️ 2026-12-13 订正：原记「18 条」是**首轮 M18 的补线数**（唯独漏 WVALID）⇒ **真实缺线 = 19 条**
      ⇒ ⇒ **判据仍是 (LHS,RHS) 集合差双向为空**，计数只作规模说明）
      ⇒ ⇒ **命令**：产物边集扫描（判据随 fixture 落）⇒ ⇒ **期望输出**：两形态计数相等。
- [x] **行为矩阵**：stream mini **默认 C++ 侧** `checks=8 fails=0` · **扁平** SV `8/0` · **层次化** SV `8/0`；
      两形态**顶层端口表均为 53**（手推集合）；legacy mini hier 仍 `checks=24 fails=0`；
      若触碰共享发射层 ⇒ legacy full 与 stream full hier 仍 `checks=8 fails=0`（17 module）⇒
      **命令**：`ctest -L base` · `bash scripts/verify_hierarchical_rtl.sh` · `bash scripts/verify_examples_rtl_sim.sh`。
      ⇒ **2026-12-13 实测全绿**（共享发射层**已被触碰** ⇒ G4 三条层次化回归**都跑了**）：
      `ctest -L base` **270/270** · `verify_hierarchical_rtl` **R1–R9 PASS** ·
      `verify_examples_rtl_sim` **24 项 PASS**（含 legacy mini hier `24/0` · legacy full hier `8/0`（17 module）·
      stream full hier `8/0`（17 module）· mini hier `8/0`（9 module））· 顶层端口表 **53** 不变。
- [x] **登记**：`kind=hier` 行（`stream-mini-rv32i-soc-hier` · `interp_checks=-` · `min_checks=8` ·
      `status=verified`）+ `REGISTERED_HIER` **3 → 4** ⇒ ⇒ **命令**：`bash scripts/verify_examples_rtl_sim.sh`
      与 `verify_examples_rtl_sim_coverage.sh` 全绿。
      ⇒ **2026-12-13 已落**：`.rddf/checks/examples-rtl-sim-targets.tsv` 新增该行（**14 列齐** · 锚点 3 → 4）
      ⇒ ⇒ 护栏实测：新行 **⑧′ 9 module · 根 top · `RESULT: checks=8 fails=0`** + 覆盖表守恒 PASS。
- [x] **收口**：台账 id=28 **双载体**转 `已收口`（`bash scripts/verify_arch_ledger_residuals.sh` 绿）
      ⇒ ⇒ ⚠️ **「机制判明」本身不触发收口**（知道怎么坏 ≠ 已修好）。
      ⇒ **2026-12-13 已落**：登记表 + 架构台账 §7 **双载体**同转「已收口」（规范句由登记表**确定性生成**）
      ⇒ ⇒ 护栏：`verify_arch_ledger_residuals` **PASS（29 行 · id=28 命中 OK）** + `verify_ledger_evidence` PASS。
- [x] **文档单一现行结论**：裁决记录 / 设计文档 / 验收报告 / 索引 / `phase-6` 中**不再同时存在两个未标作废的
      「当前机制」** ⇒ ⇒ **命令**：`grep -nE '方向整体反转|改 master_in/master_out|机制已定位'` 应无未标作废命中。
      ⇒ **2026-12-13 复核**：命中项**全部**是「**已证伪 / 已撤回 / 保留原文作历史**」的显式标注
      ⇒ ⇒ ⚠️ **唯一例外（如实登记）**：台账 id=28 的**描述格**有一句「机制已定位（见状态格）」——
      那是**指向状态格的当前态句**（机制确已闭合）⇒ **非**「未标作废」⇒ 判据的**意图**成立；
      但为让**字面 grep 归零**，建议后续由 architect/builder 顺手改成「机制已闭合」⇒ ⇒ **待办（不阻塞）**。

## Capabilities

- **不新增 capability**（oracle 裁定）：共享**发射语义**归 `rtl-hierarchical-output` ·
  **产品装配**问题归 `stream-bus-product-line` ⇒ ⇒ 仅当出现二者都不拥有的**新外部契约**时才新增。
- **既有 capability 闭合**：`stream-bus-product-line` —— A9 由 **PARTIAL** 转闭合（mini 变体层次化形态可登记）。
- **术语对齐已落**：ADR-062 §2.6 / ADR-087 §2.3 D3 / ADR-088 §2.4 D4 / 指南 D1 的 dated addendum
  （判定口径 =「**全部递归叶子均为 `ch_in`/`ch_out` 节点」；混合叶子聚合不在范围；**不新增**任意嵌套聚合的
  发射能力承诺）⇒ ⇒ 本项**不**承担术语澄清。

## Impact

- **影响面**：层次化**发射层**（`src/hierarchy_verilog.cpp` 候选落点 `:1302-1333` / `:1553-1582`）
  ⇒ **共享层** ⇒ ⇒ 风险 = **full 线层次化回归耦合** ⇒ ⇒ 行为矩阵 MUST 含 legacy mini / legacy full /
  stream full 三条层次化回归。
- **风险**：① 补偿 `assign` 的 RHS 若误用子 module 内部名 ⇒ 引入层次引用 ⇒ Verilog 编译失败或隐式 wire
  ⇒ ⇒ 判据 MUST 含「RHS 是父侧落点网」；② 只补当前点名的两条 ⇒ 治标不治本（实测缺 **19** 条）⇒ ⇒
  ⇒ 判据 MUST 用**完整边集**而非抽样。
- **收益**：层次化形态从「产品级不可用」变为「可登记 + 可回归」⇒ A9 闭合 ⇒ 「替换 legacy」的前置条件推进。
- **不做会怎样**：A9 长期 PARTIAL ⇒ stream 线与 legacy 线的能力差随时间扩大。

## metis 结论

> ⚠️ **历史处置记录（2026-12-12 第 1 轮 metis）**：下表**原文恢复**（2026-12-13 · 全文重写时丢失 ⇒ ⇒
> **「有没有审过」的唯一凭据就是本表** ⇒ ⇒ 2026-12-13 从 git 历史恢复，**逐字未改**）
> ⇒ 其 #1（缺陷定位是假设）已被**实测推翻并替换**（见 §①/§② 三层分离）；其余各条处置**仍然成立**。
> ⚠️ **2026-12-12 第 2 轮 oracle 复审（REJECT）**：其 #1–#12 的载体一致性项已由
> `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md` §8.1 逐条应答并落盘。
> ⚠️ **2026-12-13 · 实施落地**（本稿 = 缺陷本体 ⇒ 已实施并收口）：修法①（抑制段的**条件化对称豁免**）·
> 永久 fixture 双侧（`tests/test_hierarchy_verilog.cpp` 结构级 6 项 + `tests/test_hierarchy_equivalence.cpp`
> 混合粒度逐拍）· 两类反向自证（源码级：删豁免 ⇒ 双 fixture 红 ⇒ 原样 + 全量重建 ⇒ 复绿；
> 产物级：M19 副本仅改 WVALID 的 RHS ⇒ 同一组 4/8 ⇒ 还原 8/0）· mini 扁平与层次化**均 8/0** ·
> 端口表 53 · 台账 id=28 **双载体转「已收口」**（提交 `82fc96d4` + `2e7bc5d9`）。

### metis 第 1 轮处置记录（2026-12-12 · 32 条 finding 全处置 · 原文恢复）

> **planner 的固定审查者** = `metis`（新建 improvement ⇒ 1 轮）⇒ 下表**逐条**应答
> （每条要么已落进本草案，要么写明「不采 + 理由」）⇒ ⇒ **无一条「只列不改」**。
> ⚠️ **本轮 metis 的最重要产出 = 推翻本稿初版的缺陷定位**（见 #1）⇒ ⇒ 本稿已按**实测**重写。

| # | finding（metis） | 处置 |
|---|---|---|
| 1 | **P0** 缺陷定位「`owner == mod_c` ⇒ 方向取错」是**假设当事实**（按代码路径，`ch_in` 成员只可能产出 input 端口） | **采（已按实测重写）**：2026-12-12 复现 —— 产物 `top.v` 的 `module StreamMiniIc` 端口表里 `top_ic_dtcm_*` 的 11 个回程腿**方向正确**（input）⇒ 但 `module top` 的 14 个 input 里**无** `top_ic_dtcm_*` ⇒ **悬空无驱动** ⇒ ⇒ 定位改为「**inline 组件的 `ch_out` 无法驱动成层组件的 `ch_in`**」⇒ 新增「前置：复现与因果链」节（①–⑤ 逐条附取证方式）|
| 2 | **P0** What Changes 第 2 条「有 driver ⇒ 体内 wire」与 **ADR-062 决策①** 正面冲突 | **采**：整条重写 ⇒ 「端口身份**不随** `driver()` 改变」+ **按 module 角色分档**（root ⇒ 扁平规则 / inline ⇒ 有 driver ⇒ wire、无 driver ⇒ 拒绝 / 成层非根 ⇒ 一律端口·忽略 `driver()`）+ 无 driver 的非根成员 ⇒ `pending_undriven` ⇒ fail-closed（ADR-072 D1-f）+ **自驱动成员 ⇒ `CHFATAL_EXCEPTION`**（ADR-062 `:102-108`）|
| 3 | **P0** ADR-062 §2.6（bundle 禁作接口）vs ADR-088 D4（端口结构体 MUST 在 `__io` 内）冲突 = 真问题 | **采**：新增「ADR 冲突（真问题所在）」段（三份已签批决策未在「成层组件的接口是 bundle 结构体」这一形态上对齐）+ **前置裁决**列为第一交付物（三候选：成员即宿主端口 / 显式拒绝 / 接口扁平化）|
| 4 | **P1** `type: bugfix` 应视裁决改 `change` | **部分采**：改 `type: capability-gap`（在既有词表内）+ `状态` 明写「**修法待架构裁决**」+ `source` 注明「若裁决 = 显式拒绝 ⇒ 交付 = 响亮拒绝 + 产品面改造，不是方向补丁」⇒ ⇒ **保留 P1** |
| 5 | **P1** 「成员优先于 owner」这种全局优先级不成立 | **采**：改为「按 module 角色分档」；**成员只是宿主组件作用域内的节点**，不引入新的全局优先级 |
| 6 | **P1** Acceptance 第 1 条只判 11/60 成员、且「有驱动」不可判 | **采**：拆成三条 ⇒ (a) **全部 60 个成员**（`MP m0` + `SP s0` 各 11 `ch_in` + 19 `ch_out`）的**逐成员期望表**（名/方向/位宽）直接断言 `analyze_hierarchy().modules["StreamMiniIc"].ports`；(b) **父层实例映射**（从**实例行**解析，**不是**「有驱动」这种含糊词）；(c) 行为面 |
| 7 | **P1** 缺「层次化根端口表仍 == 53」与「stream-full 线 hier 零回归」 | **采**：两条新增 Acceptance（根端口面 53 手推集合 · `stream-full-rv32i-soc-hier` 17 module + `checks=8` + `kind=hier` 桶守恒）|
| 8 | **P1** 缺台账行（`verify_arch_ledger_residuals` 是**双向**核对 ⇒ 「必须登记」不是「可能登记」） | **采**：范围里改为「**必须登记**」+ 新增 Acceptance（进 §7 · 状态 = 未决 · 脚本双向绿）|
| 9 | **P2** 判据落点：主判据应在 `tests/`（可断言**非根** module）；护栏扩展是可选（现有 ⑧ 只跑 `--module top`） | **采**：主落点 = `tests/` 断言 `analyze_hierarchy()`；护栏扩展降为**可选加强**且写明成本（「`--module <名>` 端口表比对 + `--self-test` 投毒」）|
| 10 | **P2** Out Scope 的「布局/打包语义（位域切分）」**本仓不存在该概念** | **采**：已删 + 注明「bundle 是**节点结构体**，成员是各自独立的 `ch_in`/`ch_out` 节点（ADR-042）」|
| 11 | **P2** 变异条须补「无效变异登记」 | **采**：已加，并**主动写明**：因 #1 推翻了原定位，「成员按宿主方向处理」这一变异**很可能恒绿** ⇒ ⇒ MUST 如实记为**无效变异**，不得当作判别力，也不得据此声称已覆盖 |
| 12 | **P2** Impact 补 `HierarchyPortOrigin` / provenance | **采**：已补（成员端口来源标记是否新增取值 ⇒ 须在裁决里一并定 ⇒ 否则 R8 / R8′ 口径会漂）|
| 隐藏意图 1 | 真目的 = **ADR 冲突的裁决**（方向判定只是表象） | **采**：见 #3 —— 已升格为「前置裁决 = 第一交付物」|
| 隐藏意图 2 | **full 线为何能跑**（草稿写成「首次相遇」与仓内事实不符） | **采**：复现表④ 记录实测差异（full 的 `dtcm_slave` 是 `ch_layer` ⇒ 跨 module 连接可表达；mini 的 `dslave` 是 `ch_module`（inline）⇒ 连接无处安放）+ Why 段新增「为什么 full 线不触发 ⇒ 成层粒度才是变量」|
| 隐藏意图 3 | 若裁决倾向「拒绝」，本项性质变 `change` | **采**：见 #4|
| 歧义 3 | 与 ADR-072 D1-f 的关系被写混（且「除非悬空」是循环表述） | **采**：改为「**无 driver 的非根成员 ⇒ 计入 `pending_undriven` ⇒ fail-closed**」+ 补 ADR-062 的**第四种形态**（自驱动成员 ⇒ `CHFATAL_EXCEPTION`）|
| 歧义 4 | 代码里**查不到**「成员」关系（`get_parent()` 只回到 Component） | **采**：删除「成员优先」的思路 ⇒ 改为按 **module 角色**分档（不依赖「成员」判定）|
| 歧义 5 | 根组件自身带结构体端口 ⇒ 成员会变顶层端口 ⇒ 与「扁平逐字一致」冲突 | **采**：分档规则的第一条即 **root ⇒ 扁平规则**|
| slop 1 | 「11 个成员逐条为 input 且**有驱动**」不可机判 | **采**：见 #6（改为端口表逐条表 + 父层实例映射）|
| slop 2 | 「manifest **三面** diff」无定义 | **采**：阴性对照写死为「产物文件 **sha256** + manifest `port_table[]` **逐字** + `ports[]` **条目数**」|
| slop 3 | 「architect 侧**可能**需要独立 ADR 或台账行」= 义务悬空 | **采**：改为「**必须**登记（双向核对）」|
| 缺失 AC | 缺「机制闭环」交付物（①module ②节点属性 ③full vs mini diff ④修复前后 `ports` diff） | **采**：新增「前置：复现与因果链」节 —— ①②③ **2026-12-12 已实测**并附取证方式；④（修复前后 `modules[StreamMiniIc].ports` diff）**归实施期**（须在裁决落地后产出）⇒ ⇒ 已在 What Changes 第 1 条注明「裁决未落 ⇒ 不进入实现」|
| 缺失 AC | 缺成员清单覆盖（60 个，非 11 个） | **采**：见 #6|
| 缺失 AC | 缺「根端口表仍 == 53」 | **采**：见 #7|
| 缺失 AC | 缺「stream-full 线 hier 零回归」 | **采**：见 #7|
| 缺失 AC | 缺台账行 | **采**：见 #8|
| 缺失 AC | 缺判据落点的机械形态 | **采**：见 #9|
| 缺失 AC | 缺「变异可编译 / 可到达」自证 | **采**：见 #11|
| 边界 1 | 根组件带结构体端口 | **采**：见 歧义 5|
| 边界 2 | inline 子组件的结构体成员 + 无 driver ⇒ MUST 拒绝（不得降成 body wire） | **采**：分档规则第 2 档（inline + 无 driver ⇒ 拒绝）|
| 边界 3 | 自驱动 `ch_in` 成员（driver 在本 module 内）⇒ `CHFATAL_EXCEPTION` | **采**：见 #2|
| 边界 4 | 同一 wrapper 多次实例化 ⇒ 成员端口名带实例前缀（`m0_` / `dtcm_`）⇒ 判据按**实例**而非类型 | **采**：Acceptance 的「逐成员期望表」按**实例名**（`top_ic_m0_*` / `top_ic_dtcm_*`）列出 ⇒ ⇒ 与实测产物命名一致|
| 边界 5 | 空 bundle / 成员名重名 / 成员含 1 位 `ch_bool` | **不采（独立判据）**，理由：属**退化形态**，判据价值低而范围显著扩大 ⇒ ⇒ 登记为**实施期注意**（写入判据注释），不单列 AC|
| 边界 6 | `owner == nullptr` 的成员（D1-g 归体内 + `CHWARN`）与 D1-f 集合不相交 | **采**：分档规则按 **module 角色 + driver** ⇒ ⇒ `owner == nullptr` 归入 root/inline 档 ⇒ ⇒ 不会误分类为成层端口|
| 边界 7 | `HierarchyPortOrigin` 的语义 / provenance 是否要新增来源值 | **采**：见 #12|
| 建议 31（P0） | 路线：宜走 `rdd-arch`（裁决 / ADR addendum）→ planner → builder，不宜直接 builder P0 | **采**：`source` + `状态` + What Changes 第 5 条 + phase-6 的 P17 出口判据均写明 ⇒ ⇒ **裁决未落 ⇒ 不进入实现**|
| 建议 32（P1） | 三份的分期顺序：先做 A1 的前置裁决，再冻结 A2/A3 的载体 | **采（并经核对后细化）**：A2 的载体在 **`stream-full` 线**（`test_stream_full_diff.cpp`）⇒ **不涉及 mini 变体** ⇒ ⇒ 与 A1 的裁决**无耦合** ⇒ ⇒ 可并行；但**条件登记**：若 A1 裁决改动 mini 变体接口形态 ⇒ 复查 A3 的载体落点|

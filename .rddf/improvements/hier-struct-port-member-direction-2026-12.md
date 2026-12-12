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
状态: "draft · 机制已闭合（2026-12-12 · M19 补线实验）· 待实施（修法二选一待比较）"
created_at: 2026-12-12
evidence: unmeasured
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

- **整类缺线（18 条）本身是独立真实缺陷**：父侧 inline 消费者拿不到 layered 输出 ⇒ 同样让层次化形态不可用
  ⇒ ⇒ **值得单独修复 + 单独回归**（判据与本次 4 红**分开**）。
- **4 红的成因**：未定位 ⇒ **不得**宣称任何修法。
- **契约**：已覆盖 ⇒ 无需新 ADR；术语澄清已落 **dated addendum**（ADR-062 §2.6 / ADR-087 §2.3 D3 /
  ADR-088 §2.4 D4 / 用户指南 D1 · **只做措辞澄清**）。

## 范围

- **In Scope**:
  - **判别**：修法二选一比较（首个分歧点 + 两侧同拍状态 + 引擎在途状态）⇒ 产出**可行动的机制结论**。
  - **独立子项 ①**：整类缺线（18 条）的**库层修复 + 永久回归**（判据独立于 4 红）。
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

- [ ] **修法二选一已比较并选定**（最小 fixture，可复算）⇒ 记录：首个分歧拍 + 两侧同拍值 + 引擎在途状态 ⇒
      **期望输出**：机制结论与该轨迹一致（禁止再由「与观测一致」推机制）⇒
      **变异方向**：把轨迹判读条件改写（`ic.m0.arready=1` / `=0` 两分支）⇒ 判读结论 MUST 随之改变。
- [ ] **永久 fixture 六项**（落 `tests/test_hierarchy_verilog.cpp`）：
      ① inline producer → layered `ch_in` 的**阳性对照**；② layered `ch_out` → inline consumer `ch_in`
      的**疑似缺陷方向**；③ **每个 inline input 恰好一个**连续赋值驱动；④ 驱动 RHS 是**手推的** layered output
      落点网；⑤ flat/hier 行为一致；⑥ **删除** `src/hierarchy_verilog.cpp` 的补偿连接后该 fixture **必红**、
      恢复并**全量重建**后复绿 ⇒ ⇒ **命令**：`ctest --test-dir build -R 'test_hierarchy_(verilog|equivalence)'`。
- [ ] **整类缺线修复后**：层次化产物中「layered `ch_out` → 父侧 inline `ch_in`」连接数 **== flat**（18 条）
      ⇒ ⇒ **命令**：产物边集扫描（判据随 fixture 落）⇒ ⇒ **期望输出**：两形态计数相等。
- [ ] **行为矩阵**：stream mini **默认 C++ 侧** `checks=8 fails=0` · **扁平** SV `8/0` · **层次化** SV `8/0`；
      两形态**顶层端口表均为 53**（手推集合）；legacy mini hier 仍 `checks=24 fails=0`；
      若触碰共享发射层 ⇒ legacy full 与 stream full hier 仍 `checks=8 fails=0`（17 module）⇒
      **命令**：`ctest -L base` · `bash scripts/verify_hierarchical_rtl.sh` · `bash scripts/verify_examples_rtl_sim.sh`。
- [ ] **登记**：`kind=hier` 行（`stream-mini-rv32i-soc-hier` · `interp_checks=-` · `min_checks=8` ·
      `status=verified`）+ `REGISTERED_HIER` **3 → 4** ⇒ ⇒ **命令**：`bash scripts/verify_examples_rtl_sim.sh`
      与 `verify_examples_rtl_sim_coverage.sh` 全绿。
- [ ] **收口**：台账 id=28 **双载体**转 `已收口`（`bash scripts/verify_arch_ledger_residuals.sh` 绿）
      ⇒ ⇒ ⚠️ **「机制判明」本身不触发收口**（知道怎么坏 ≠ 已修好）。
- [ ] **文档单一现行结论**：裁决记录 / 设计文档 / 验收报告 / 索引 / `phase-6` 中**不再同时存在两个未标作废的
      「当前机制」** ⇒ ⇒ **命令**：`grep -nE '方向整体反转|改 master_in/master_out|机制已定位'` 应无未标作废命中。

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
  ⇒ ⇒ 判据 MUST 含「RHS 是父侧落点网」；② 只补当前点名的两条 ⇒ 治标不治本（实测缺 18 条）⇒ ⇒
  ⇒ 判据 MUST 用**完整边集**而非抽样。
- **收益**：层次化形态从「产品级不可用」变为「可登记 + 可回归」⇒ A9 闭合 ⇒ 「替换 legacy」的前置条件推进。
- **不做会怎样**：A9 长期 PARTIAL ⇒ stream 线与 legacy 线的能力差随时间扩大。

## metis 结论

> ⚠️ **历史处置记录（2026-12-12 第 1 轮 metis）**：保留原文作历史 ⇒ 其 #1（缺陷定位是假设）已被
> **实测推翻并替换**（见 §①/§② 三层分离）；其余各条处置**仍然成立**。
> ⚠️ **2026-12-12 第 2 轮 oracle 复审（REJECT）**：其 #1–#12 的载体一致性项已由
> `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md` §8.1 逐条应答并落盘。

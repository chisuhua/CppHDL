---
name: hier-struct-port-member-direction-2026-12
priority: P1
source: >-
  change `stream-interface-hw-and-soc-2026-12`（2026-12-11 归档）b6.5-① 实测暴露的**库层缺口**
  （A9 记 PARTIAL · 归档 tasks ⑨）—— **2026-12-12 planner 实测复现并定位**（见 §「前置：复现与因果链」）：
  **inline 组件的 `ch_out` 无法驱动成层组件的 `ch_in`** ⇒ mini 变体 `StreamMiniIc` 的
  `SP s0`（dtcm 腿）**11 个回程成员悬空无驱动** ⇒ D 侧读回断 ⇒ 层次化形态无法登记。
  ⚠️ **修法待架构裁决**（三个候选见 §What Changes）⇒ 若裁决 = 显式拒绝，本项交付 =
  **响亮拒绝 + 产品面改造**，不是方向补丁。
phase: phase-6
category: framework
type: capability-gap
状态: "draft · planner 起草（2026-12-12）· metis 第 1 轮已处置 · 待架构裁决"
created_at: 2026-12-12
evidence: unmeasured
---

# Improvement: 层次化形态下**成层组件 master 腿的端口方向被整体反转**（实现缺口 · 非契约缺口）

**主题**: 真层次化 RTL 输出（成层粒度由用户显式声明 · 默认 inline · 与扁平逐字节一致）
- **关联 ADR**: ADR-060（层次化端口策略与模块复用）· ADR-062 §2.6（单元接口类型化）·
  ADR-072 D1-f（悬空后代输入 fail-closed）· ADR-088 D4（端口结构体 MUST 在 `__io` 内）
- **上游 change**: `stream-interface-hw-and-soc-2026-12`（已归档 2026-12-11 · A9 记 **PARTIAL**）

> ⚠️ **本稿的初版定位已被实测推翻**（2026-12-12）：初版写「缺陷位置 =
> `src/hierarchy_analysis.cpp` 的 `owner == mod_c` 判据 ⇒ 结构体端口成员方向取错」。
> **实测证明该定位不成立**（见下）⇒ ⇒ 本稿已按实测重写。**教训**：上游 tasks ⑨ 的
> 「被声明成 output 且无驱动」是**二手转述**，planner MUST 先复现再落笔。

## 架构依据

- **ADR 冲突（真问题所在）**：
  - **ADR-088 D4**：stream 产品线的 wrapper **端口结构体 MUST 在 `__io` 内**（禁内联）
    （`docs/adr/ADR-088-stream-bus-product-line.md`）。
  - **ADR-062 §2.6**：**bundle 禁止作单元接口**（成员不是端口）
    （`docs/adr/ADR-062-hierarchical-unit-interface-typing.md`）。
  - **ADR-060 §2.1**：对 bundle 成员跨层给的是「**合成隐式端口**」而非「宿主端口」。
  ⇒ ⇒ 三份已签批决策在「**成层组件的接口是 bundle 结构体**」这一形态上**未对齐** ⇒
  ⇒ 本项的**真正交付物是裁决**，不是补丁。
- **缺陷位置（2026-12-12 第五刀·三角核对后定稿）**：**父侧 inline 输入在层次化产物中零驱动** ——
  ⚠️ **此前两版机制结论均已被证伪并撤回**：① 「`m0` 腿方向整体反转」（第三刀′）② 「adapter 两条路径方向
  相反」（第四刀）⇒ ⇒ **方向本身无缺陷**：`FullMasterPorts` 的 `arvalid` = **`ch_in`**（← `dcache.ar_valid`，
  源码 :313）· `arready` = **`ch_out`**（→ `dcache.ar_ready`，:329）⇒ 产物 `input`/`output` **正确**、拓扑自洽。
  ⇒ ⇒ 真实缺陷 = **层次化产物缺两条驱动**：`assign top_dcache_unnamed_input_8 = top_ic_m0_arready` 与
  `assign top_dslave_unnamed_input_10 = top_ic_dtcm_arvalid` 在 **flat 存在 · hier 不存在**（只剩声明与使用）
  ⇒ ⇒ 落点 = 层次化发射层的「**父侧落点网改接 + 跨模块驱动 `assign` 抑制**」组合 ⇒ ⇒ ⚠️ **机制仍未完全闭合**
  （须先做 §Acceptance 的 M1 两个判别实验）⇒ ⇒ **不得**翻转端口方向 / 不得改 `owner == mod_c` /
  不得改 `FullAdapter::master_in/master_out`（现有证据不支持这三个落点）。
  ⇒ emitter **忽略** `driver()`）⇒ ⇒ 「成层组件的 input 端口」与「父层能否表达这条连接」
  **是两个独立问题** ⇒ ⇒ **父层表达不了 ⇒ 端口悬空**。

## 前置：复现与因果链（2026-12-12 实测 · 本稿的证据基座）

| # | 事实 | 取证方式 |
|---|---|---|
| ① | `SP s0` 的 11 个回程成员在层次化产物里**方向正确**（是 `input`，**不是** output） | 产物 `top.v` 的 `module StreamMiniIc` 端口表：`input` 侧含 `top_ic_dtcm_awready` / `wready` / `bid` / `bresp` / `bvalid` / `arready` / `rdata` / `rid` / `rresp` / `rlast` / `rvalid`（11 个）⇒ **初版定位被推翻** |
| ② | 这 11 个端口**在父层 `top` 里没有任何连接**（既不是 top 的 input，也没有子模块连过来）⇒ **悬空无驱动** | `module top` 的 input 仅 **14** 个：`default_clock` / `default_reset` / `top_ext_rst` / `top_prog_{we,addr,data}` / `top_axil_{awready,wready,bresp,bvalid,arready,rdata,rresp,rvalid}` ⇒ **无** `top_ic_dtcm_*` ⇒ 悬空 |
| ③ | **驱动源是 inline 组件** ⇒ inline 的 `ch_out` **不可跨 module** 接到成层组件的 `ch_in` | `examples/stream-riscv-mini/src/stream_riscv_mini_top.h:172-175`：`ch_module<DCacheSync> dcache` · `ch_module<TcmAxiSlave> dslave`（**inline**）· `ch_layer<StreamMiniIc> ic`（**成层**）⇒ ⇒ `dslave.io().{rdata,rvalid,…}` ⇒ `ic.io().s0.{rdata,rvalid,…}` 这条连接**无处安放** |
| ④ | **full 线为何不触发**：它的 dtcm 从口是**成层**的 ⇒ 跨 module 连接可表达 | `examples/stream-full-soc/src/stream_full_soc_top.h:69-74`：`ch_layer<StreamFullIc> ic` · `ch_layer<SlaveT> dtcm_slave`（**成层**）⇒ ⇒ hier 产物 17 module · `checks=8 fails=0`（tsv `kind=hier` 行） |
| ⑤ | 症状闭环 | 层次化形态下 SV TB **4/8 红**（D 侧读回断 ⇒ `lw` 挂死）⇒ `kind=hier` 的 mini 变体行**无法登记** ⇒ `REGISTERED_HIER` 停在 **3** |

⇒ ⇒ **结论**：缺陷 = 「**inline 组件的输出驱动成层组件的输入**」这一连接形态在层次化产物里
**不可表达**；而 `MP` / `SP` bundle 结构体接口**把它固化成必须表达的连接** ⇒ ⇒
**这是接口形态与成层粒度的组合问题，不是方向判定 bug**。

## 范围

- **In Scope**:
  - **机制实现**：层次化**发射/分析层**对「成层组件 master 腿成员」的**端口方向判定**
    ⇒ ⇒ **已定位到代码行（2026-12-12 第四刀 · 只读定位）**：`include/axi4/stream_interconnect_full.h`
    的 `FullAdapter::master_in`（:49 · `=` 本地重绑定 ⇒ 请求侧 `ch_out` **无 driver**）与
    `master_out`（:90 · `<<=` 产生边 ⇒ 响应侧 `ch_in` **被内部驱动**）⇒ ⇒ 两路径方向与
    `FullMasterPorts` 的端口语义**相反** ⇒ ⇒ `m0` 腿整条翻转（`s0` 腿的 `slave_in`/`slave_out`
    恰好一致 ⇒ **s0 对 / m0 反**）⇒ ⇒ **根因假设 = 方向判定依据「是否被内部驱动」而非
    「端口声明身份」**（与 ADR-062 决策①「端口身份不随 `driver()` 改变」不一致 ⇒ 契约已覆盖、
    实现未兑现）⇒ ⇒ **修复面 = 方向判定本身**（不是 adapter：改 adapter 会动公开头且波及扁平形态）
    ⇒ ⇒ ⚠️ **落地前 MUST 先做区分实验**（§Acceptance 的 M1：临时切断 `m0` 响应端口的内部驱动 ⇒
    观察方向是否翻转 ⇒ 翻转 ⇒ 假设成立；不变 ⇒ 记 `INCONCLUSIVE`）。
  - **契约对齐**：⚠️ **契约侧已覆盖**（ADR-060 §2.1 矩阵「父 → 子 · 子侧端点是子端口 ⇒ 复用该
    `ch_in` 作为 input 端口」）⇒ ⇒ **实现缺口，不是契约缺口** ⇒ ⇒ **无需新 ADR**（术语澄清已落
    **dated addendum**：ADR-062 §2.6 / ADR-087 D3 / ADR-088 D4 / 指南 D1）。
  - **判据**：mini 变体层次化形态的产物面 + 行为面；full 线层次化零回归；根端口面不变。
  - **台账登记**：本项进 `.rddf/checks/arch-residual-registry.md` §7
    （`scripts/verify_arch_ledger_residuals.sh` **双向**核对 ⇒ 「必须登记」，不是「可能登记」）。
- **Out Scope**:
  - **扁平**形态的任何行为改动（扁平产物必须**逐字不变** ⇒ 阴性对照）。
  - legacy `examples/riscv-full-soc/` · `examples/riscv-mini/` 的行为改动。
  - bundle 的**位域打包**语义 —— ⚠️ **本仓不存在该概念**（bundle 是**节点结构体**，
    成员是各自独立的 `ch_in`/`ch_out` 节点 · ADR-042）⇒ 初版草稿的该条 Out Scope 已删。
  - ADR-062 / ADR-088 / ADR-060 的**决策内容修改** ⇒ 属 architect 域（`design_drift` 路由）。

## Why

- **现状**：stream mini 变体的层次化形态**不可用**（D 侧读回断 ⇒ SV TB 4/8 红）⇒
  `REGISTERED_HIER` 停在 3 ⇒ 层次化能力在 stream 产品线缺席。
- **真问题不是「少一个方向特判」**：实测证明方向判定**正确**；缺的是「**这条连接怎么表达**」
  的裁决 ⇒ ⇒ 若按初版思路去改 `owner == mod_c`，**改不到根因**（而且会撞上 ADR-062 决策①）。
- **为什么 full 线不触发**（⇒ 决定修法）：full 的从口是**成层**的 ⇒ 连接可表达 ⇒ ⇒
  **成层粒度**才是变量，不是「bundle vs 非 bundle」。
- **为什么现在做**：① 层次化是 phase-6 主线（`feat-hierarchical-rtl-output` 仍 `active`）
  ② stream 线与 legacy 线的能力差随时间扩大 ⇒ 「替换 legacy」的前置条件长期不成立
  ③ 上游 change 已按「扁平闭合 + 层次化显式登记」归档（A9 PARTIAL）⇒ 本项是其**承接项**。
- **为什么 P1**：产物**不可用**（不是「不够好」）+ 落点是库层核心 + 当前单点暴露
  （只有 mini 变体同时用「bundle 接口 + inline 从口」）。

## What Changes

1. **修复方向（已定 · 落点待定位）**：修正「成层组件 master 腿成员」的端口方向判定 ⇒ ⇒ 方向
   判定的**依据** MUST 与 ADR-062 决策①（端口身份**不随** `driver()` 改变）+ ADR-060 §2.1 矩阵一致 ⇒
   ⇒ ⇒ **实施侧第一步 = 定位到具体代码行**（`FullAdapter::master_in` 接线方向 × 分析层方向判定）⇒
   ⇒ ⇒ **定位结果 MUST 回写本稿**（修复载体 + 判据落点），**不得**在本稿阶段预写。
2. **机制实现（按裁决）**：端口表归属 + 发射 + 悬空 fail-closed。
   ⚠️ **按 module 角色分档**（**不**引入「成员优先于 owner」这种全局优先级）：
   - **root module** ⇒ 扁平规则（成员不额外成端口）；
   - **inline 子组件** ⇒ 有 driver ⇒ 体内 wire；无 driver ⇒ **拒绝**（ADR-072 D1-f）；
   - **成层非根 module** ⇒ 一律端口（**忽略** `driver()` · ADR-062 决策①）。
   ⇒ ⇒ **端口身份不随 `driver()` 改变**（`driver()` 只决定父层是实例连接还是体内 `assign`）。
3. **判据（主落点 = `tests/`）**：直接断言 `analyze_hierarchy()` 的
   `modules[<非根 module>].ports`（可断言**非根** module ⇒ **不依赖**护栏 ⑧ 只查 `top` 的限制）。
   ⇒ ⇒ **护栏扩展是可选加强**：若做，须新增「`--module <名>` 端口表比对 + `--self-test` 投毒」
   （现有 ⑧ 只跑 `--module top` ⇒ 覆盖不到子 module）。
4. **阴性对照**：legacy 两条线的**扁平**产物**逐字不变**（比对对象写死为
   **产物文件 sha256 + manifest `port_table[]` 逐字 + `ports[]` 条目数** —— ⚠️ 「三面 diff」
   在初版草稿里**未定义**，不可作为判据）。
5. **不并入已归档 change**：上游 change 已归档 ⇒ 本项**独立立项**；若裁决触及已签批 ADR 的
   决策内容 ⇒ 走 `design_drift` 路由交 **architect**（`rddf arch` 路线）。

## Acceptance

- [ ] **裁决落库**：三选一的边界句写入权威载体（ADR addendum 或设计文档），
      **与 ADR-062 §2.6 / ADR-088 D4 / ADR-060 §2.1 的口径逐字对齐**，
      且有**双向**机械核对（判据 = 边界句双向 grep + 裁决所引的 ADR 行号核对）。
- [ ] **M1 判别实验（实施前 MUST 先做 · 两个）**：
      **M1-a 最小双向 fixture**：① inline producer → layered `ch_in`（**阳性对照**）② layered `ch_out` →
      inline consumer `ch_in`（疑似缺陷）⇒ ⇒ 判据 = 端口方向 + **父层 inline 输入恰好一个驱动** + flat/hier 行为一致。
      **M1-b 同拍首个分歧轨迹**：`dcache.ar_valid → ic.m0.arvalid → ic.m0.arready → dcache.ar_ready`
      （同时记录 `ic.dtcm.arvalid/arready`、dslave 对应端口、引擎在途状态）⇒ ⇒ **判读**：`ic.m0.arready=1` 而
      `dcache.ar_ready=0` ⇒ **父侧连接丢失**；`ic.m0.arready=0` 且其内部就绪条件成立 ⇒ ⇒ **另有引擎侧缺陷或探针问题**。
      ⚠️ 任一实验**不成立 ⇒ 记 `INCONCLUSIVE`**，不得在其上写修复。
      ⚠️ **2026-12-12 实测结果**：M1-b 的**前置**（产物级补线实验）已跑 ⇒ **补齐全部 18 条缺失
      assign 后仍 `checks=8 fails=4`** ⇒ ⇒ 「父侧 inline 输入零驱动」**被证伪为本次 4 红的成因**
      ⇒ ⇒ 机制**仍未闭合** ⇒ ⇒ 下一步 = **首个分歧轨迹**；⇒ 且那 18 条缺线是**独立的真实缺陷**
      （父侧 inline 消费者拿不到 layered 输出）⇒ ⇒ **独立修复 + 独立回归**，判据与本次 4 红**分开**。
      〔旧条，保留作历史〕临时让 `m0` 腿**响应端口**不再被内部驱动 ⇒ ⇒ 重建 ⇒ ⇒
- [ ] **方向逐条对照（产物面）**：`ic` 的 `m0` 腿每个端口在产物 `module StreamMiniIc` 端口表里的
      **方向** == `FullMasterPorts` 声明的 `ch_in`/`ch_out` ⇒ ⇒ 判据形态 = 解析产物端口表并与
      **手推期望表**（成员名 + 方向 + 位宽）逐条比对 ⇒ ⇒ **命令**：
      `bash scripts/verify_examples_rtl_sim.sh` + 产物端口表解析（实施侧落脚本）⇒
      **期望输出**（⚠️ 已按三角核对改正）：`m0_arvalid` = **input**（`ch_in`）· `m0_arready` = **output**（`ch_out`）⇒
      **变异方向**：把 `m0` 腿方向判定改回错误形态 ⇒ 该判据 MUST 红。
- [ ] **父侧 inline 输入驱动守恒（产物面 · 新增）**：**每个父层 inline 输入在产物中恰好一个驱动**
      （层次化产物当前缺 `top_dcache_unnamed_input_8` / `top_dslave_unnamed_input_10` 两条 · flat 有）⇒ ⇒
      **命令**：产物驱动计数扫描（实施侧落脚本）⇒ ⇒ **期望输出**：层次化产物中计数 == 扁平产物中计数 ⇒ ⇒
      **变异方向**：删除 `src/codegen_verilog.cpp` 依赖的补偿连接 ⇒ 层次化用例必红、扁平对照不变。
- [ ] **同设计两形态对照（阳性对照 · 防「结构体一律不可用」的误判）**：同一 mini 变体，
      **扁平**产物 SV TB = `checks=8 fails=0` · **层次化**产物 SV TB = `checks=8 fails=0`
      ⇒ ⇒ **命令**：`tb_stream_riscv_mini --emit-rtl [--hierarchical]` + 独立 SV TB ⇒
      **期望输出**：两形态均 `RESULT: checks=8 fails=0`。
- [ ] **行为面**：独立 SV TB 在**层次化形态**下 `checks=8 fails=0`（与扁平形态同一组判据）。
- [ ] **根端口面不变**：层次化形态的**顶层端口表 == 53**（手推集合，与扁平**同集**）
      ⇒ ⇒ 防止「端口上移/下移到根」。
- [ ] **full 线层次化零回归**：`stream-full-rv32i-soc-hier` 行仍在 · module 数 **17** ·
      `checks=8 fails=0` · `kind=hier` 桶守恒（`REGISTERED_HIER` 3 → 4）。
- [ ] **既有语料零回归**：`tests/test_hierarchy_equivalence.cpp` 9 用例 / 414 断言全绿 +
      `scripts/verify_hierarchical_rtl.sh` R1–R8 全绿。
- [ ] **阴性对照**：legacy 两条线**扁平**产物 sha256 不变 + manifest `port_table[]` 逐字不变。
- [ ] **台账登记**：本项进 `.rddf/checks/arch-residual-registry.md` §7（状态 = 未决），
      `scripts/verify_arch_ledger_residuals.sh` **双向绿**。
- [ ] **变异自证**：判别性用例 MUST 有变异自证（还原**原始错误形态** ⇒ 必红 ⇒ 还原后复绿；
      ⚠️ 还原源码 MUST **重建** —— 二进制也是状态）。
      ⚠️ **无效变异 MUST 如实登记**：若「成员按宿主方向处理」这一变异**编译不过或恒绿**
      （初版定位已被实测推翻 ⇒ 该变异**很可能恒绿**）⇒ 如实记为**无效变异**，
      **不得**当作判别力缺口，也**不得**据此声称已覆盖。
- [ ] **不静默**：若裁决或实现过程中发现层次化端口策略（ADR-060/062）与该形态冲突
      ⇒ 登记为独立缺口交 architect，**不得**在本项内改 ADR 决策。

## Capabilities

- **既有 capability 扩面**：`rtl-hierarchical-output` —— 新增「**bundle 结构体接口的跨层驱动
  可表达性**」子面（当前 capability 未覆盖该形态 ⇒ 缺口在此显式化）。
- **既有 capability 闭合**：`stream-bus-product-line` —— A9 由 **PARTIAL** 转闭合
  （mini 变体层次化形态可登记 ⇒ 扁平 + 层次化双形态闭合）。
- **不新增 capability**（oracle 裁定）：共享的**发射语义**归 `rtl-hierarchical-output` ·
  **产品装配**问题归 `stream-bus-product-line` ⇒ ⇒ 仅当出现二者都不拥有的**新外部契约**时才新增。
- **术语对齐已落**：ADR-062 §2.6 / ADR-087 D3 / ADR-088 D4 / 指南 D1 的 **dated addendum**
  （「递归叶子是否 `ch_in`/`ch_out` 节点」为唯一判定口径）⇒ ⇒ 本项**不**再承担术语澄清。

## Impact

- **影响面**：层次化**发射/分析层**（**库层核心**；⚠️ 具体文件/代码行待实施侧首步定位 ⇒ **不预写**）
  ⇒ 影响所有成层组件的端口表与发射。
- **风险**：① 改端口归属可能波及既有成层组件 ⇒ 承重判据 = 「既有语料零回归」+
  「扁平产物 sha256 不变」+「根端口面 53 不变」+「full 线 hier 零回归」，四者**缺一不可**；
  ② 若裁决 = 拒绝 ⇒ **产品面改造**（mini 变体接口形态变化）⇒ 成本高于补丁。
- **provenance 口径**：成员端口的来源标记（`HierarchyPortOrigin`）是否新增取值
  （否则仍标 `Self`）⇒ 须在裁决里一并定 ⇒ 否则 R8 / R8′ 的端口表口径会漂。
- **收益**：① stream 产品线具备层次化形态（`REGISTERED_HIER` 3 → 4）② 层次化能力从
  「扁平之外的未验证分支」升级为「产品级可用」③ **bundle 接口 + 成层粒度**这条组合的
  语义被裁决写死 ⇒ 后续产品线不再重复踩。
- **不做会怎样**：A9 长期 PARTIAL ⇒ stream 线与 legacy 线的能力差随时间扩大 ⇒
  「替换 legacy」的前置条件长期不成立。

## metis 结论

> **planner 的固定审查者** = `metis`（新建 improvement ⇒ 1 轮）⇒ 下表**逐条**应答
> （每条要么已落进本草案，要么写明「不采 + 理由」）⇒ ⇒ **无一条「只列不改」**。
> ⚠️ **本轮 metis 的最重要产出 = 推翻本稿初版的缺陷定位**（见 #1）⇒ ⇒ 本稿已按**实测**重写。

### metis 第 1 轮处置记录（2026-12-12 · 32 条 finding 全处置）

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
| 边界 6 | `owner == nullptr` 的成员（D1-g 归体内 + `CHWARN`）与 D1-f 集合不相交 | **采**：分档规则按 **module 角色 + driver** ⇒ ⇒ `owner == nullptr` 归入 root/inline 档 ⇒ 不会误分类为成层端口|
| 边界 7 | `HierarchyPortOrigin` 的语义 / provenance 是否要新增来源值 | **采**：见 #12|
| 建议 31（P0） | 路线：宜走 `rdd-arch`（裁决 / ADR addendum）→ planner → builder，不宜直接 builder P0 | **采**：`source` + `状态` + What Changes 第 5 条 + phase-6 的 P17 出口判据均写明 ⇒ ⇒ **裁决未落 ⇒ 不进入实现**|
| 建议 32（P1） | 三份的分期顺序：先做 A1 的前置裁决，再冻结 A2/A3 的载体 | **采（并经核对后细化）**：A2 的载体在 **`stream-full` 线**（`test_stream_full_diff.cpp`）⇒ **不涉及 mini 变体** ⇒ ⇒ 与 A1 的裁决**无耦合** ⇒ ⇒ 可并行；但**条件登记**：若 A1 裁决改动 mini 变体接口形态 ⇒ 复查 A3 的载体落点|

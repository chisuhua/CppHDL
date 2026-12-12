---
name: stream-soc-integration-gate-2026-12
priority: P1
source: >-
  A1 缺陷实测教训（2026-12-12 · change `stream-interface-hw-and-soc-2026-12` 归档后）：
  ① **IP 级单测全绿**而缺陷出在 **SoC 装配层**（`dcache`/`dslave` inline × `ic` 成层 ⇒ 跨层连接）
  ② 缺陷**只在层次化形态暴露**（同设计 扁平 `8/0` · 层次化 `4/8`）③ 缺陷是**整类**（19 条）而非单点
  ⇒ ⇒ 「先建完所有 IP 的 stream 接口版本、各自单测通过、再组装 SoC」对装配类与层次化类缺陷**结构性失明**
  ⇒ ⇒ 改为**逐 IP 增量验收（vertical slice）+ 固定四门 + 成本闸门**。
  路径规划 = `.rddf/roadmap/stream-soc-integration-track-2026-12.md`（本提案是其载体）。
phase: phase-6
category: axi4
type: process
状态: "draft · planner 起草（2026-12-12）· 待 metis 复核"
created_at: 2026-12-12
evidence: unmeasured
---

# Improvement: stream 产品线把 SoC 集成验收改为**逐 IP 增量过门**（四门 + 成本闸门）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **路径规划**: `.rddf/roadmap/stream-soc-integration-track-2026-12.md`（本提案是其**提案载体**）
- **关联**: ADR-088 · capability `stream-bus-product-line` · `rtl-hierarchical-output`（共享发射语义）
- **上游**: A1（`hier-struct-port-member-direction-2026-12` · 机制已闭合 · 待实施）

## 架构依据

- **A1 的三条实测事实**（详见裁决记录 §2.2–§2.8）：
  ① `StreamMiniIc` 的 **IP 级判据全绿**，缺陷却出在 **mini 变体的 SoC 装配**（inline × 成层的跨层连接）；
  ② 同设计 **扁平 `checks=8 fails=0`** · **层次化 `checks=8 fails=4`** ⇒ 缺陷只在层次化形态暴露；
  ③ 缺陷为「layered `ch_out` → 父侧 inline `ch_in`」**整类 19 条**缺失（`hierarchy_verilog.cpp` 三段组合）
  ⇒ ⇒ **IP 单测通过 ≠ SoC 装配正确**，且**对层次化类缺陷零覆盖**。
- **既有判据资产**（可复用，不必新造）：`scripts/verify_examples_rtl_sim.sh`（⑧ 顶层端口表 · ⑧′ 形态）·
  `scripts/verify_hierarchical_rtl.sh`（R1–R8）· `tests/test_hierarchy_verilog.cpp`（发射层语料）·
  `tests/test_hierarchy_equivalence.cpp`（逐拍等价）· `examples/stream-full-soc/tests/test_stream_full_diff.cpp`（双线差分）。
- **治理前提**：层次化形态的产物面**静态判据目前缺口**（默认 lint 不查 `UNDRIVEN` ⇒ 零驱动不可见）⇒ ⇒
  必须由**自建**判据覆盖 ⇒ ⇒ 这是本提案的**能力缺口**，不是流程偏好。
- ⚠️ **技术路线（写死 · 禁自研 Verilog 解析器）**：**先用 verilator** —— 封闭禁用清单
  （`DECLFILENAME` / `PINCONNECTEMPTY` / `UNUSEDSIGNAL`）+ **显式启用 `UNDRIVEN` 与 `MULTIDRIVEN`**
  ⇒ ⇒ 「声明了但无驱动」= `UNDRIVEN` · 「一根 wire 两条驱动」= `MULTIDRIVEN` ⇒ ⇒ 成本比自研解析器低一个量级，
  且**独立于发射器**（解析器与发射器共享底座 ⇒ 同源互证 ⇒ 恰是 AGENTS「两后端一致不是正确性证据」的坑）。
  ⇒ ⇒ **仅当实测误报率 > 0 且无法收敛时**，才回落自研脚本（⇒ 且必须登记误报清单）。

### 2.1 既有语料与新判据的分工（**不重复发明**）

| 判据类型 | 载体 | 理由 |
|---|---|---|
| 文本 / 结构（端口表 · 驱动守恒 · 集合差）| `tests/test_hierarchy_verilog.cpp`（既有发射层语料与写法）| 文本测试**判不了行为** ⇒ 不塞行为判据 |
| **行为 / 逐拍**（混合粒度：层内 inline 子消费层外 layered 输出）| `tests/test_hierarchy_equivalence.cpp`（新增混合粒度 DUT）| 现有用例全是**全局粒度**模式（`RespectDeclarations` / `ForceInline` / `ForceLayer`）⇒ **本形态缺席**（= A1 的盲区形态）|
| 新 DUT 是否进 `tests/hier_corpus_registry.md` | **必须给结论**（进 / 不进 + 理由）| 语料登记有守恒判据 ⇒ 不能悬空 |

## 范围

- **In Scope**:
  - **per-IP 门 = G1 / G2 / G3**：G1 IP 级（stream 接口版本 + 双后端单测 · 判据**手推**）·
    G2 装配级（SoC 级端到端终值等式）· G3 产物面**两形态**（驱动守恒 + (LHS,RHS) 集合差双向为空 +
    顶层端口表 == **机器可读**手推期望表）。
  - **跨切面回归门 = G4**（**触发条件是 diff，不是「哪个 IP」** ⇒ 单列，不与 per-IP 门并列）。
  - **N/A 规则（每门必带）**：① G2 在**无独立 SoC 层**的 IP 级单元（`stream-riscv-mini` 顶层即核本身）⇒ N/A
    ② G3 在**全 inline**（退化为「hier ≡ flat 逐字节相等」）· **结构体端口 IP**（`rtl-hierarchical-output` 的
    「接口类型白名单」与「matrix-out 响亮拒绝」⇒ 该形态可能根本出不了层次化产物）· **持 `ch_mem` 的 IP**
    （跨模块 `ch_mem` 被 R5 拒绝）⇒ ⇒ N/A 或**登记豁免**（须带 `reason` + `return_condition`，复用落选表模式）。
  - **成本闸门**：按变更面决定必跑集合（§范围外「不做」第 2 条的反面）——避免门因太贵而被绕过。
  - **判据资产**：`tests/test_hierarchy_verilog.cpp` 的 **fanout fixture**（复用 `MixLeaf` 作 producer +
    双输入 inline consumer ⇒ 一份覆盖 `unnamed_input` 与 `unnamed_input_1` 两种命名 + 多消费者扇出 +
    单连接不变式）· 产品面投毒 `drop_dtcm_wvalid`（只删一条 ⇒ 编译成功且转同一组 4/8）。
  - **逐 IP 接入登记**：`kind=target` / `kind=hier` 行 + 期望源节 + 锚点（`REGISTERED_TARGETS` /
    `REGISTERED_HIER`）。
- **Out Scope**:
  - ❌ **不改任何已签批 ADR**（本次缺陷契约已覆盖 ⇒ **无需新 ADR**）。
  - ❌ **不新增 capability**（共享发射语义归 `rtl-hierarchical-output` · 产品装配归 `stream-bus-product-line`）。
  - ❌ **不把「交付门变更」当既成事实**（层次化形态升为**交付硬门**属决策 ⇒ **待用户 / architect 批准**）。
  - ❌ 不重写 A1 的缺陷本体（A1 独立实施；本提案是其**验收制度**）。
  - ❌ 不引入「全建完再组装」或「边建边接」的**任一极端**为唯一模式 ⇒ 取**逐 IP 增量 + 固定门 + 成本闸门**。

## Why

- **现状**：stream 产品线的 SoC 集成没有**逐 IP 的门**⇒ 缺陷可在「IP 单测全绿」的状态下潜伏到产品面
  （本次即潜伏到归档之后，A9 记 PARTIAL 挂了两周）⇒ ⇒ 能力差距随时间扩大。
- **为什么不是「全部建完再组装」**：装配类与层次化类缺陷**只能在装配/产物面暴露**⇒ 等全部建完 = 把这些缺陷
  **批量堆到最后**⇒ 返工面最大。
- **为什么不是「随便边建边接」**：无门 ⇒ 每次接入的验收口径漂移 ⇒ 缺陷仍会在归档后暴露 ⇒ ⇒ 必须**固定门 + 成本闸门**。
- **为什么现在做**：A1 已把「IP 单测不够」这条教训**用实测证明**⇒ 再不固化，下一个 IP 接入会重演。

## What Changes

1. **每个 IP 接入 SoC 时逐个过 G1→G4**（判据形态见 §Acceptance）⇒ 接入完成即登记。
2. **G3 的判据落成脚本**：驱动守恒（每个父层 inline input **恰好一个**驱动 · 用**不限 RHS** 的 LHS 扫描，
   避免「错误 RHS 的第二条驱动」逃逸）+ 边集 **集合差**双向为空（过滤口径覆盖 `unnamed_input` **与**
   `unnamed_input_N`）⇒ ⇒ 判据可复算、可投毒。
3. **成本闸门**：只改 IP 内部逻辑 ⇒ G1+G2；改 `__io` / 接线 / 跨层连接形态 ⇒ +G3 全量；改**共享发射层**
   ⇒ +G4 全量（legacy mini / legacy full / stream full 三条层次化回归）。
4. **变异自证（两层）**：① fixture 内**内存**删一条边 ⇒ 集合差恰为该单元素（对 `unnamed_input_1` 再重复一次
   ⇒ 两个正则分支都有判别力）② 源码级：取消补偿豁免 ⇒ **全量重建** ⇒ fixture 必红 ⇒ 还原复绿。
5. **产品面投毒**：`verify_examples_rtl_sim.sh --self-test` 增 `drop_dtcm_wvalid`（只删
   `assign top_dslave_unnamed_input = top_ic_dtcm_wvalid;` ⇒ 期望编译成功且 SV TB 转**同一组 4/8**）。

## Acceptance

- [ ] **fanout fixture 绿**（落 `tests/test_hierarchy_verilog.cpp` · **只加 TEST_CASE** ⇒ 不新增源/target ⇒
      `CTEST_TOTAL` 等锚点不变）：① `unnamed_input` 与 `unnamed_input_1` 两种命名都被覆盖
      ② **同一 layered output 的多消费者扇出** ③ 每个 inline input **恰好一个**驱动
      ④ 驱动 RHS 是**手推的** layered output 落点网 ⑤ 两形态 `(consumer, producer)` **集合差双向为空**
      ⑥ 两个根输出的手推行为均等于输入 ⇒ ⇒ **命令**：`ctest --test-dir build -R test_hierarchy_verilog`。
- [ ] **反向变异（内存层）**：删 `assign top_consumer_unnamed_input = top_producer_unnamed_output;`
      ⇒ 集合差恰为该**单元素**；对 `_1` 重复一次 ⇒ ⇒ 两个正则分支**都有**判别力。
- [ ] **反向变异（源码层）**：取消补偿豁免 ⇒ **全量重建** ⇒ fixture 必红 ⇒ 还原 + **全量重建** ⇒ 复绿
      ⇒ ⇒ **命令**：`cmake --build build -j$(nproc)` + `ctest -R 'test_hierarchy_(verilog|equivalence)'`。
- [ ] **产品面投毒**：`bash scripts/verify_examples_rtl_sim.sh --self-test` ⇒ `drop_dtcm_wvalid` 必红
      ⇒ ⇒ 期望：编译成功 + SV TB 转**同一组** `checks=8 fails=4`（不是别的红形态）。
- [ ] **门可复算**：G3 的驱动守恒 / 集合差判据以**脚本**形态提供（`scripts/` 下）⇒ ⇒ 日常增量跑**受影响子集**
      ⇒ ⇒ **命令**（脚本自身 `--self-test`）全绿。
- [ ] **逐 IP 接入登记**：下一个 stream 化 IP 接入时，四门判据**逐条可查**（命令 + 期望输出）·
      登记完备（`kind` 行 + 期望源节 + 锚点）⇒ ⇒ **命令**：`bash scripts/verify_examples_rtl_sim.sh`
      与 `verify_examples_rtl_sim_coverage.sh` 全绿。
- [ ] **交付门变更（待批准）**：层次化形态升为**交付硬门**的口径 ⇒ ⇒ **状态 = 待用户 / architect 批准**
      ⇒ ⇒ 未批准前**不得**在任何载体写成既成事实。

## Capabilities

- **不新增 capability**：共享**发射语义**归 `rtl-hierarchical-output` · **产品装配**归
  `stream-bus-product-line` ⇒ ⇒ 仅当出现二者都不拥有的**新外部契约**时才新增。
- **既有 capability 扩面**：`stream-bus-product-line` —— 把「逐 IP 增量验收 + 两形态产物面」写成该能力线的
  **交付纪律**（不改 Requirement 正文）。

## Impact

- **影响面**：**流程与判据资产**（护栏脚本 + 单测 fixture + 登记纪律）⇒ ⇒ **不改产品行为**；
  成本增量集中在「每次 IP 接入多跑 G3/G4」⇒ ⇒ 由**成本闸门**控制（见 §What Changes 第 3 条）。
- **风险**：① 门过重 ⇒ 被绕过 ⇒ **成本闸门** + 判据落脚本后日常跑子集；② 「整类」结论再靠计数 ⇒
  ⇒ 一律用 **(LHS,RHS) 集合差** + 过滤口径覆盖无编号信号；③ 交付门变更未批准 ⇒ ⇒ 明确标「待批准」。
- **收益**：装配类与层次化类缺陷**在接入当场**暴露（不再潜伏到归档后）⇒ A9 的 PARTIAL 状态有了**可执行的收口路径**；
  「逐 IP 接入完成即登记」使覆盖登记与产品交付进度**同一口径**。

## metis 结论

> ⚠️ **待落**：本提案为本批新起草 ⇒ planner 的固定审查者（metis）**第 1 轮**尚未执行
> ⇒ ⇒ 处置记录将在 metis 返回后写入本节（**不预写「已处置」**）。

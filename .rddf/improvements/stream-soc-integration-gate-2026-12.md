---
name: stream-soc-integration-gate-2026-12
priority: P1
source: >-
  A1 缺陷实测教训（2026-12-12 · change `stream-interface-hw-and-soc-2026-12` 归档后）：
  ① **IP 级单测全绿**而缺陷出在 **SoC 装配层**（`dcache`/`dslave` inline × `ic` 成层 ⇒ 跨层连接）
  ② 缺陷**只在层次化形态暴露**（同设计 扁平 `8/0` · 层次化 `4/8`）③ 缺陷是**整类**（不是单点）
  ⇒ ⇒ 「先建完所有 IP 的 stream 接口版本、各自单测通过、再组装 SoC」对装配类与层次化类缺陷**结构性失明**
  ⇒ ⇒ 改为**逐 IP 增量验收（vertical slice）+ 固定门 + 成本闸门**。
  路径规划 = `.rddf/roadmap/stream-soc-integration-track-2026-12.md`（本提案是其载体）。
phase: phase-6
category: axi4
type: process
状态: draft
created_at: 2026-12-12
evidence: unmeasured
---

# Improvement: stream 产品线把 SoC 集成验收改为**逐 IP 增量过门**（四门 + 成本闸门）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **路径规划**: `.rddf/roadmap/stream-soc-integration-track-2026-12.md`（本提案是其**提案载体**）
- **关联**: ADR-088 · capability `stream-bus-product-line` · `rtl-hierarchical-output`（共享发射语义）
- **上游**: A1（`hier-struct-port-member-direction-2026-12`）—— 机制已闭合（§2.8 · M19 补线实验）·
  **已实施并收口**（2026-12-13 · 修复 `82fc96d4` + 收口 `2e7bc5d9` · 台账 id=28「已收口」·
  mini 扁平与层次化**均 `checks=8 fails=0`**）⇒ ⇒ 本提案只继承其**验收制度**部分

## 架构依据

- **A1 的三条实测事实**（详见裁决记录 §2.2–§2.8；**三条本身不变** —— 它们是本轨道改制的**理由**）：
  ① `StreamMiniIc` 的 **IP 级判据全绿**，缺陷却出在 **mini 变体的 SoC 装配**（inline × 成层的跨层连接）；
  ② 同设计 **扁平 `checks=8 fails=0`** · **层次化 `checks=8 fails=4`** ⇒ 缺陷只在层次化形态暴露；
  ③ 缺陷是「layered `ch_out` → 父侧 inline `ch_in`」**整类缺失**（修复前 flat 有 · hier 无 ⇒ 逐条差集 = **19 条**；
  ⚠️ **计数不是判据** —— 判据永远是 **(LHS,RHS) 集合差**，计数只用于**人读规模**）
  ⇒ ⇒ **IP 单测通过 ≠ SoC 装配正确**，且**对层次化类缺陷零覆盖**。
- **既有判据资产**（可复用，不必新造）：`scripts/verify_examples_rtl_sim.sh`（⑧ 顶层端口表 · ⑧′ 形态）·
  `scripts/verify_hierarchical_rtl.sh`（R1–R8）· `tests/test_hierarchy_verilog.cpp`（发射层语料）·
  `tests/test_hierarchy_equivalence.cpp`（逐拍等价）· `examples/stream-full-soc/tests/test_stream_full_diff.cpp`（双线差分）。
- **治理前提**：层次化形态的产物面**静态判据目前缺口**（默认 lint 不查 `UNDRIVEN` ⇒ 零驱动不可见）⇒ ⇒
  必须由**自建**判据覆盖 ⇒ ⇒ 这是本提案的**能力缺口**，不是流程偏好。
- ⚠️ **技术路线（写死 · 禁自研 Verilog 解析器）**：**先用 verilator** ——
  ⇒ ⇒ **零驱动** = `-Wwarn-UNDRIVEN`（verilator 默认**关闭** ⇒ 必须**显式启用**）⇒ ⇒ 成本比自研解析器低一个量级，
  且**独立于发射器**（解析器与发射器共享底座 ⇒ 同源互证 ⇒ 恰是 AGENTS「两后端一致不是正确性证据」的坑）。
  ⇒ ⇒ **仅当实测误报率 > 0 且无法收敛时**，才回落自研脚本（⇒ 且必须登记误报清单）。
  ⚠️ **口径纪律（2026-12-13 · metis 第 1 轮订正）**：
  ① **删掉**「一根 wire 两条驱动 = `MULTIDRIVEN`」—— `MULTIDRIVEN` 判的是「同一信号来自**多个不同 clocking
  的 always 块**」，**不是**「一根 wire 两条连续 `assign`」⇒ ⇒ **双驱动 MUST 由脚本的多重集计数判**
  （`assign` 文本重复 ⇒ set 语义看不见 ⇒ ⇒ 判据用**多重集**）。
  ② 本 lint 调用与 `verify_hierarchical_rtl.sh` 的 **R1 分开**（R1 明文**禁** `-Wno-fatal` ⇒ R1/R1a **不动**）⇒ ⇒
  本门用 `-Wno-fatal -Werror-UNDRIVEN`（同时指定 ⇒ **比 R1 更强**：只有指定 code 影响退出码）⇒ ⇒ 独立调用。
  ③ **UNDRIVEN 的已知宽松面（如实登记）**：`public` 信号 / 单元素写入会被 verilator 视为「已驱动」⇒ ⇒
  本门**不覆盖**「被优化掉的消费者」⇒ ⇒ 那部分仍靠脚本的**驱动守恒**判据兜底 ⇒ ⇒ **两判据互补，不可互相替代**。

### 2.1 既有语料与新判据的分工（**不重复发明**）

| 判据类型 | 载体 | 理由 |
|---|---|---|
| 文本 / 结构（端口表 · 驱动守恒 · 集合差）| `tests/test_hierarchy_verilog.cpp`（既有发射层语料与写法）| 文本测试**判不了行为** ⇒ 不塞行为判据 |
| **行为 / 逐拍**（混合粒度：层内 inline 子消费层外 layered 输出）| `tests/test_hierarchy_equivalence.cpp`（既有混合粒度 DUT · A1 实施时已落）| 既有全局粒度用例判不了混合粒度形态（= A1 的盲区形态）|
| 新 DUT 是否进 `tests/hier_corpus_registry.md` | **必须给结论**（进 / 不进 + 理由）| 语料登记有守恒判据 ⇒ 不能悬空 |
| **产品级零驱动**（静态 · 秒级）| `scripts/verify_examples_rtl_sim.sh` 的**新检查字母**（不新建入口）| verilator `-Werror-UNDRIVEN` ⇒ 覆盖**产品规模**，而非只在单测语料里覆盖 |

### 2.2 本提案**现在**的直接受益者（**必须先解决 · metis 隐藏意图 4**）

- `.rddf/checks/stream-ip-inventory.tsv` 的结论 = **已接入挂载点全部「直连」· 当前无需任何 stream 版 IP**
  ⇒ ⇒ 「逐 IP 接入」这条线**现在没有对象**（人口为零）⇒ ⇒ ⇒ **本提案现在交付的不是「四门制度」，
  而是「**防复发**的机械判据」**（A1 这一类缺陷今后**当场**被抓住）+「**未来**新增挂载点时的登记纪律」。
- ⇒ ⇒ 四门（G1–G4）降级为 **P3 的叙述性清单**（执行时按 §2.1 的既有载体跑），**不是 P1 的交付物**
  ⇒ ⇒ 这也意味着 **P1 的价值独立于 P2（交付门变更）是否被批准**（见 §范围 Out Scope）。

## 范围

- **In Scope**:
  - **P1 的交付物 = 四件事**（**刻意做少** —— metis「AI slop 风险」第 1 条）：
    ① **产品级零驱动门**（`-Werror-UNDRIVEN` · 落 `verify_examples_rtl_sim.sh` 的**新检查字母** · 实现落
       `scripts/lib/*.py` 辅助 ⇒ ⇒ **不新建** `scripts/verify_*.sh` 入口 ⇒ ⇒ 免掉新入口的
       `verify_guard_reachability.sh`（双向 1:1）+ `ci.yml` + 可执行位 + `verify_runtime_budget_registry.sh`
       登记成本）；② **结构 fixture 补「多消费者扇出」**（A1 实施时已落的 fixture 覆盖 6 项中的 5 项 ⇒
       **缺 ② 多消费者扇出** 与 **⑥ 两个根输出的手推行为** ⇒ 后者独立成小步）；
       ③ **tsv 加 `return_condition` 列 + `a1_exposure` 列定义对齐 + 守恒 guard**
       （`verify_stream_ip_inventory.sh`：每个 `n/a` 必有 `reason` + `return_condition`；每个 `a1_exposure=yes`
       必有 G3 记录）④ **成本闸门的机械分类器**（§What Changes 第 3 条）。
  - **G3 的可机判定义（**必须先解决** · metis 建议 3）** —— 落 `verify_examples_rtl_sim.sh` 的新检查字母：
    - **consumer 集合来源 = 产物文本**（**模块作用域** ⇒ 扫 `module <name>` 段内，不扫全文）⇒ 且
      **期望条数来自手推表**（否则「两侧都空」⇒ 集合差恒绿 ⇒ **空集即红**）；
    - **「恰好一个驱动」= 多重集计数**（同 `(LHS,RHS)` 的重复 `assign` 在 set 语义下**不可见** ⇒ ⇒ 用计数）；
    - **集合差 = `(LHS,RHS)` 对集合** + **两侧非空** + **每个 consumer 在两侧都出现**（缺一 ⇒ 静默变空集）；
    - **RHS 规范化 = 叶网标识符集合**（表达式 `assign x = a & b;` / 拼接 `assign {a,b} = c;` /
      多赋值 `assign a=b, c=d;` / 带初值的声明式驱动 ⇒ ⇒ 扫描器**显式支持或响亮拒绝** ⇒ **禁静默漏计**）；
    - **consumer 名在产物中只属于一个 module**（同名网在多 module 声明 ⇒ 误判 ⇒ 必须断言唯一）。
  - **成本闸门 = 机械分类器（**必须先解决**）**：`git diff --name-only <base>` 的**路径 glob → 门集合** ⇒
    **未命中任何规则 ⇒ 全量（fail-closed）** ⇒ 且「**新增/删除** `ch_in`/`ch_out`」「改 `CH_HIERARCHY_LAYER`」
    「改 `ch_mem` 用法」**都算「跨层形态」**（只写「`__io` / 接线」过宽 ⇒ 会被绕过）⇒ ⇒ 分类器的**输出**
    MUST 进登记行（可复核）。
  - **「一个 IP 接入」的判定物（**必须先解决** · metis 歧义 1）**：**新挂载点** ⇒
    ① `stream-ip-inventory.tsv` **新增一行**（`mount_kind` / `port_match` / `a1_exposure` / `return_condition`）
    + ② SoC 顶层**新增 `ch_module`** + ③ 该行**进入覆盖表**（`kind=target` / `kind=hier` 行 + 期望源节 + 锚点）。
    ⇒ ⇒ **无此三者 ⇒ 不构成一次「接入」** ⇒ ⇒ 门因此**有触发点**。
  - **G3 拆两级（**必须先解决** · metis 建议 6）**：**G3a = 静态**（端口表 + 驱动守恒 + 集合差 +
    `-Werror-UNDRIVEN` lint ⇒ **秒级** ⇒ **任何触碰 stream 产品的改动都跑**）；**G3b = 两形态 TB 跑**
    （≈ 编译级 ⇒ 只在「改跨层形态 / 改共享发射层」时跑）⇒ ⇒ 成本闸门才守得住。
  - **四门（G1–G4）= P3 的叙述性清单**：G1 改为「**引用既有护栏**」（`verify_dual_backend_parity.sh` +
    `DUAL_BACKEND_PARITY_*` 锚点 ⇒ **不新建口径**）· G2 = 既有 SoC 级等式 · G3 = 上面两级 · G4 = 存量零回归。
- **Out Scope**:
  - ❌ **不改任何已签批 ADR**（本次缺陷契约已覆盖 ⇒ **无需新 ADR**）。
  - ❌ **不新增 capability**（共享发射语义归 `rtl-hierarchical-output` · 产品装配归 `stream-bus-product-line`）。
  - ❌ **不把「交付门变更」当既成事实**（层次化形态升为**交付硬门**属决策 ⇒ **待用户 / architect 批准**）
    ⇒ ⇒ **P1 的出口判据 MUST NOT 含任何交付门口径** ⇒ ⇒ **P2 被否时 P1 仍然成立**（**必须先解决**）。
  - ❌ **不新建 `scripts/verify_*.sh` 入口**（G3 落既有脚本的新检查字母 ⇒ 免掉入口登记成本）。
  - ❌ **不建「每产品一份手推期望表」这个第二真相源**（端口表期望**复用** R8′ 的「单独一处手推集」机制按期扩面）。
  - ❌ 不重写 A1 的缺陷本体（A1 **已实施并收口**；本提案是其**验收制度**）。
  - ❌ 不引入「全建完再组装」或「边建边接」的**任一极端**为唯一模式 ⇒ 取**逐 IP 增量 + 固定门 + 成本闸门**。

## Why

- **现状**：stream 产品线的 SoC 集成没有**逐 IP 的门**⇒ 缺陷可在「IP 单测全绿」的状态下潜伏到产品面
  （本次即潜伏到归档之后，A9 记 PARTIAL 挂了两周）⇒ ⇒ 能力差距随时间扩大。
- **为什么不是「全部建完再组装」**：装配类与层次化类缺陷**只能在装配/产物面暴露**⇒ 等全部建完 = 把这些缺陷
  **批量堆到最后**⇒ 返工面最大。
- **为什么不是「随便边建边接」**：无门 ⇒ 每次接入的验收口径漂移 ⇒ 缺陷仍会在归档后暴露 ⇒ ⇒ 必须**固定门 + 成本闸门**。
- **为什么现在做**：A1 已把「IP 单测不够」这条教训**用实测证明**⇒ 再不固化，下一个 IP 接入会重演。
- ⚠️ **为什么 P1 只做四件事（metis「防自己重犯计数当整类」的真正落点）**：A1 那一类缺陷的**判别**只需要
  ① 产品级零驱动 lint + ② 一条结构 fixture（集合差 + 多重集计数）⇒ ⇒ 门越多越容易被绕过 ⇒ ⇒
  **制度必须轻到能天天跑**（G3a 秒级）⇒ ⇒ 重门（G3b / G4）只留给「改跨层形态」。

## What Changes

1. **产品级零驱动门**：`verify_examples_rtl_sim.sh` 新增一个检查字母 ⇒ 发射层次化产物 ⇒
   `verilator --lint-only -Wno-fatal -Werror-UNDRIVEN` ⇒ **零 `UNDRIVEN`** ⇒ ⇒ 覆盖**产品规模**（A1 形态
   恰在此面：父侧 inline `logic` 声明了但无 `assign`）⇒ ⇒ 判据来自**verilator**（**独立于发射器**）。
2. **结构 fixture 补齐 + 脚本化**：① `tests/test_hierarchy_verilog.cpp` 的 fixture 补「**多消费者扇出**」
   （同一 layered output 被两个 inline consumer 消费 ⇒ 两个 consumer 各自**恰好一个**驱动 ⇒ 两侧集合差为空）
   ②「**两个根输出的手推行为**」**独立成小步**（可后置 · metis 建议 11）③ **驱动守恒 / 边集集合差**落
   `scripts/lib/*.py` 辅助 + `verify_examples_rtl_sim.sh` 的新检查字母 ⇒ ⇒ 判据**可复算、可投毒**。
3. **成本闸门 = 机械分类器**：`scripts/select_integration_gates.sh --diff-base <ref>`（或等价）输出「必跑门集合」
   ⇒ 规则 = **路径 glob → 门**（含「新增/删除 `ch_in`/`ch_out`」「改 `CH_HIERARCHY_LAYER`」「改 `ch_mem` 用法」
   ⇒ 算跨层形态」）⇒ **未命中 ⇒ 全量（fail-closed）** ⇒ 输出 MUST 进登记行。
4. **登记纪律**：tsv 加 `return_condition` 列 + 列定义与数据对齐 + `verify_stream_ip_inventory.sh`（双向）
   ⇒ ⇒ 「一个 IP 接入」的判定物（§范围 In Scope）可机判 ⇒ ⇒ 下一个 IP 接入时**逐条可查**。
5. **变异自证（**逐条件** · metis 建议 10）**：不复制「整段取消豁免」，而是**逐条投**：
   `src/hierarchy_verilog.cpp` 抑制段豁免的**三条条件**（① `type_input` 判定 · ② `landing_by_driver` 命中 ·
   ③ 落点网名 == 驱动端点名）各投一次 ⇒ 期望：①/③ 失效 ⇒ fixture 红（RHS 不是落点网 / 全局放行）；
   ② 失效 ⇒ 集合差红 ⇒ ⇒ 比「整段取消」**新增**判别力（单条件收窄的形态 A1 的 AC 未覆盖）。
6. **产品面投毒（**先测后写** · metis 建议 9）**：`verify_examples_rtl_sim.sh --self-test` 增
   `drop_dtcm_wvalid`（**符号从产物/名称表生成** ⇒ 不手写）⇒ 期望 = **编译成功 + 红因恰为 SV TB
   `fails=<首次实测值>`**（**首次实测后写死**；若实测 ≠ 4 ⇒ 写明原因）⇒ ⇒ 并登记该投毒的**增量墙钟**
   （冷 Verilator 编译 ⇒ `--self-test` 每轮都付 ⇒ ⇒ 否则拖慢整条 CI job）。

## 边界情况

| # | 边界 | 处置 |
|---|---|---|
| B1 | **零消费者设计**（该产品无父侧 inline input）⇒ 集合差与驱动守恒**双双空转且恒绿** | MUST 断言「期望消费者集合非空」⇒ 否则显式 N/A（带 `reason` + `return_condition`）|
| B2 | **consumer 名在两形态不同**（扁平侧不生成该网名 / 层次化侧带 module 前缀差异）⇒ 空集/误红 | 「名缺失即红」+ 名映射回退规则（**不得**静默变成空集）|
| B3 | **同名网在多 module 声明**（`StreamMiniIc` 内部也有 `unnamed_input`）⇒ 文本扫描误判 | 扫描 MUST **模块作用域**（A1 用例已用 `module_text(top)` ⇒ 脚本同款）+ 断言 consumer 名**只出现在一个 module** |
| B4 | **表达式 / 拼接 / 多赋值 / 带初值的声明式驱动** | 扫描器**显式支持或响亮拒绝** ⇒ **禁静默漏计** |
| B5 | **`unnamed_input_N` 的编号不稳定**（后缀来自同 module 内命名冲突去重 ⇒ 实例顺序/消费者数量变了编号就变）| fixture **不得硬编码 `_1`** ⇒ 从 `build_verilog_name_table` 取名 ⇒ 并断言「**至少一个**带数字后缀」|
| B6 | **同一 IP 多实例**（×N）⇒ 每条腿各有一份 inline input 与独立编号 | 门规则**按实例枚举** ⇒ **不按类型一次性判** |
| B7 | **全 inline 产品**（hier ≡ flat 逐字节）⇒ G3 应退化为「逐字节相同」且 ⑧′（≥2 module）会红 | G3 **子项** N/A 分支（端口表仍要）⇒ **不**走进 G3a/G3b |
| B8 | **IP 自身是根**（`stream-riscv-mini` 顶层即核）⇒ G2 无独立 SoC 层，**但它仍有 `a1_exposure=yes`** | G3 **不**随 G2 一起 N/A（草稿把两者并列 ⇒ 易误豁免）⇒ **必须分开写** |
| B9 | **`ch_mem` 跨模块（R5 拒绝）** vs **root 持 `ch_mem`（合法）** 是两种形态 | N/A 只适用**前者** |
| B10 | **投毒与将来的 lint 门抢红**（`drop_dtcm_wvalid` 同时触发 UNDRIVEN ⇒ 红因变成「lint 红」）| 期望 MUST 写**红因**并**固定检查顺序**（或拆两条投毒）|
| B11 | **`generated=no` 的产品行**（`tb_stream_riscv_mini` 两行 · TB 手写）| 「两形态同一份 TB」成立 ⇒ 但**不得**假设「改产物后 TB 仍对齐端口序」⇒ 投毒后 MUST **按名连线** ⇒ 脚本需断言 |

## Acceptance

- [ ] **产品级零驱动门绿**：`verify_examples_rtl_sim.sh` 新检查字母 ⇒ 层次化产物
      `verilator --lint-only -Wno-fatal -Werror-UNDRIVEN` ⇒ **零 `UNDRIVEN`** ⇒ ⇒ **命令**：脚本自身 `--self-test` 全绿。
      ⚠️ **口径**：与 R1 **分开**的独立调用（R1/R1a 不动）⇒ ⇒ 与 R1 的兼容 MUST 写进脚本头注释。
- [ ] **结构 fixture 绿**（落 `tests/test_hierarchy_verilog.cpp` · **只加 TEST_CASE** ⇒ 不新增源/target ⇒
      `CTEST_TOTAL` 等锚点**不变**）：① `unnamed_input` 与 `unnamed_input_1` 两种命名都被覆盖
      ② **同一 layered output 的多消费者扇出**（两个 consumer 各**恰好一个**驱动）
      ③ 每个 inline input **恰好一个**驱动（**多重集计数** ⇒ 重复 `assign` 可见）
      ④ 驱动 RHS 是**手推的** layered output 落点网 ⑤ 两形态 `(consumer, producer)` **集合差双向为空**
      **且两侧非空 + 每个 consumer 两侧都出现**（空集即红）⑥ **两个根输出**的手推行为均等于输入（**独立小步**）
      ⇒ ⇒ **命令**：`ctest --test-dir build -R test_hierarchy_verilog`。
- [ ] **反向变异（逐条件）**：豁免的三条条件（① `type_input` 判定 · ② 索引命中 · ③ 名字相等）**各投一次**
      ⇒ ⇒ 期望：①/③ ⇒ fixture 红（RHS 不是落点网 / 全局放行）；② ⇒ 集合差红
      ⇒ ⇒ **命令**：`cmake --build build -j$(nproc)` + `ctest -R 'test_hierarchy_(verilog|equivalence)'`。
- [ ] **产品面投毒（先测后写）**：`bash scripts/verify_examples_rtl_sim.sh --self-test` ⇒ `drop_dtcm_wvalid`
      ⇒ 期望 = **编译成功 + 红因恰为 SV TB `fails=<首次实测值>`**（首次实测后**写死**）⇒ ⇒ 并登记该投毒的**增量墙钟**。
- [ ] **成本闸门可机判**：`scripts/select_integration_gates.sh --diff-base <ref>`（或等价）输出「必跑门集合」
      ⇒ **未命中 ⇒ 全量（fail-closed）** ⇒ 且「新增/删除 `ch_in`/`ch_out`」「改 `CH_HIERARCHY_LAYER`」
      「改 `ch_mem` 用法」判为跨层形态 ⇒ ⇒ **命令**（脚本自身 `--self-test`）全绿。
- [ ] **N/A 载体与守恒**：tsv **加 `return_condition` 列** + **列定义与数据对齐** +
      `verify_stream_ip_inventory.sh`（双向：每个 `n/a` 必有 `reason` + `return_condition`；每个
      `a1_exposure=yes` 必有 G3 记录）⇒ ⇒ **命令**：新 guard 的 `--self-test` 全绿。
- [ ] **新检查的登记义务齐**：投毒点 + `ci.yml` 引用 + `guard-reachability.md` 双向 1:1 +（若新增入口）
      `runtime_budget` 登记 ⇒ ⇒ **命令**：`bash scripts/verify_guard_reachability.sh` 绿。
- [ ] **逐 IP 接入登记**：下一个 stream 化 IP 接入时，四门判据**逐条可查**（命令 + 期望输出）·
      登记完备（`kind` 行 + 期望源节 + 锚点）⇒ ⇒ **命令**：`bash scripts/verify_examples_rtl_sim.sh`
      与 `verify_examples_rtl_sim_coverage.sh` 全绿。
- [ ] **交付门变更（待批准）**：层次化形态升为**交付硬门**的口径 ⇒ ⇒ **状态 = 待用户 / architect 批准**
      ⇒ ⇒ 未批准前**不得**在任何载体写成既成事实 ⇒ ⇒ ⚠️ **本条不在 P1 的出口判据内**
      （**P2 被否时 P1 仍成立**）。

## Capabilities

- **不新增 capability**：共享**发射语义**归 `rtl-hierarchical-output` · **产品装配**归
  `stream-bus-product-line` ⇒ ⇒ 仅当出现二者都不拥有的**新外部契约**时才新增。
- ⚠️ **落点订正（**必须先解决** · metis 歧义 10）**：`openspec/specs/stream-bus-product-line/spec.md` 只有
  `## Purpose` + 5 个 `### Requirement:` ⇒ **没有「纪律段」** ⇒ ⇒ 「写成交付纪律（不改 Requirement 正文）」
  在结构上**无处安放** ⇒ ⇒ 改为：纪律落 **`.rddf/checks/stream-soc-integration-gates.md`**（机器可读的门定义
  + 命令 + N/A 规则）+ **`docs/developer_guide/`** 出人读版 ⇒ ⇒ spec **只在 P2 获批后**才动（走 change + MODIFIED）。

## Impact

- **影响面**：**流程与判据资产**（护栏脚本 + 单测 fixture + 登记纪律）⇒ ⇒ **不改产品行为**；
  成本增量集中在「每次 IP 接入多跑 G3a/G3b」⇒ ⇒ 由**成本闸门**（机械分类器）控制。
- **风险**：① 门过重 ⇒ 被绕过 ⇒ **成本闸门**（机械分类器 + fail-closed）+ G3a 秒级常跑；② 「整类」结论再靠计数
  ⇒ ⇒ 一律用 **(LHS,RHS) 集合差** + 多重集计数 + 过滤口径覆盖无编号信号；③ 交付门变更未批准 ⇒ ⇒ 明确标「待批准」
  且**不进 P1 的出口判据**；④ **UNDRIVEN 的宽松面**（`public` / 单元素写入）⇒ ⇒ 本门**不覆盖**「被优化掉的消费者」
  ⇒ ⇒ 靠驱动守恒兜底（两判据互补）⑤ **冷 Verilator 编译** ⇒ 投毒每轮都付 ⇒ ⇒ 须登记墙钟。
- **收益**：装配类与层次化类缺陷**在接入当场**暴露（不再潜伏到归档后）⇒ A9 的 PARTIAL 状态有了**可执行的收口路径**；
  「逐 IP 接入完成即登记」使覆盖登记与产品交付进度**同一口径**。

## metis 结论

> **planner 的固定审查者** = `metis`（新建 improvement ⇒ 1 轮）⇒ 下表**逐条**应答
> （每条要么已落进本草案，要么写明「不采 + 理由」）⇒ ⇒ **无一条「只列不改」**。
> ⚠️ **本轮 metis 的最重要产出 = 推翻本稿初版的两个前提**：
> ① 「交付一套四门制度」⇒ **过重**（6 个机制解 1 类缺陷）⇒ ⇒ 改为「**产品级零驱动 lint 门 + 结构 fixture
> + 登记纪律 + 成本分类器**」四件事（G3a 秒级常跑）⇒ 四门降为 P3 的叙述性清单；
> ② 「逐 IP 接入」**现在没有对象**（tsv 结论 = 零新增）⇒ ⇒ 本提案的**当前受益者**是「**防复发**」与
> 「**未来**新增挂载点的登记纪律」⇒ ⇒ 已写进 §2.2。

### metis 第 1 轮处置记录（2026-12-13 · 22 条 finding 全处置）

| # | finding（metis） | 优先级 | 处置（落点） |
|---|---|---|---|
| 1 | **真问题 = 归档前有机械动作抓住 A1 这类缺陷**，草稿交的是「一套制度」；A1 形态恰是 `-Wwarn-UNDRIVEN` 的检测面（默认关闭）⇒ 产品级 lint **秒级** ⇒ 门不必那么重 | **必须先解决** | **采**：§范围 In Scope 第 1 条（**P1 只做四件事**）· §Why 末条 · §2.2 ⇒ 四门降为 P3 叙述性清单 |
| 2 | 草稿标「待批准」但没写「P1 的价值独立于 P2 是否批准」 | **必须先解决** | **采**：§范围 Out Scope 第 3 条 + §Acceptance 末条（「本条**不在** P1 的出口判据内」）|
| 3 | 「防计数当整类」的意图退化成「要求手推」（手推不可机判）⇒ 真正可机判 = 判据从脚本出 + `--self-test` | 可后置 | **采（措辞）**：§范围 In Scope「G3 的可机判定义」⇒ 判据落 `scripts/lib/*.py` + 既有脚本新检查字母；「手推」只保留为**期望值来源** |
| 4 | 制度落地后**人口为零**（tsv = 已接入挂载点全部直连）⇒ 需写明「现在的直接受害者是谁」 | **必须先解决** | **采**：新增 §2.2（当前受益者 = 防复发 + 未来登记纪律）+ §范围 In Scope（注明 G1/G2 人口在**未来**出现）|
| 5 | 「一个 IP 接入」的**判定物未定义** ⇒ G1–G4 无触发点 | **必须先解决** | **采**：§范围 In Scope「『一个 IP 接入』的判定物」= tsv 新增一行 + SoC 顶层新增 `ch_module` + 该行进入覆盖表（三者缺一 ⇒ 不构成接入）|
| 6 | G2 在「部分装配」下是否可执行未论证 ⇒ 若 SoC 根必须全部腿接齐 ⇒ 收益主张不成立 | **必须先解决** | **部分采（并降级）**：G2 的可执行性依赖**装配里程碑**⇒ ⇒ 本提案**不**把 G2 当 P1 交付物（G2 留在 P3 清单）⇒ ⇒ 其「部分装配」口径**留待 P3 逐 IP 接入时**定义 ⇒ ⇒ 本轮**不写**未经验证的里程碑定义（避免又一次「与观测一致即当真」）|
| 7 | 草稿自相矛盾：行 24「A1 待实施」vs 已收口 | **必须先解决** | **采**：行 24 改「**已实施并收口**（`82fc96d4` + `2e7bc5d9` · 台账 id=28 · 两形态均 8/0）」|
| 8 | G3 与 G4 重叠（roadmap G3 ④ 就是 G4 的内容）| **必须先解决** | **采**：§范围 In Scope 四门条（G3 = **形态判据**两级 G3a/G3b · G4 = **跑存量**）⇒ roadmap 表同步拆开 |
| 9 | 「驱动守恒」的对象如何从产物识别未定（正则 vs 从 emitter 派生）⇒ 判别力/误报面不同 | **必须先解决** | **采**：§范围「G3 的可机判定义」⇒ consumer 集合来源 = **产物文本（模块作用域）** + **期望条数来自手推表**；并加「consumer 名**只属于一个 module**」断言 ⇒ ⇒ 不用 emitter 派生（`signal_map` 是 value-only · 无连接关系 ⇒ 派生不出驱动关系）|
| 10 | 「(LHS,RHS) 集合差」的 RHS 规范化未定（表达式 / 拼接 LHS）| **必须先解决** | **采**：同上位 ⇒ RHS 规范化 = **叶网标识符集合** + 表达式/拼接/多赋值/声明式驱动 **显式支持或响亮拒绝**（B4）|
| 11 | 「两形态命名同源」是未验证假设（产品规模未验）| **必须先解决** | **采**：§Acceptance 第 2 条（**每个 consumer 在两侧都出现** ⇒ 缺名即红）+ B2（名映射回退规则）|
| 12 | 「顶层端口表 == 机器可读手推期望表」无载体/权威（⑧ 比的是 manifest vs 产物 ⇒ 同源 ⇒ 非独立）| **必须先解决** | **采（改写）**：§范围 Out Scope「不建每产品一份手推期望表」+ §Capabilities（纪律落 `.rddf/checks/` + 人读版）⇒ ⇒ 端口表期望**复用 R8′ 机制按期扩面**（R8′ 才是独立手推）|
| 13 | N/A 里「结构体端口 IP ⇒ 可能出不了层次化产物」是**错的 N/A 理由**（现役 stream IP 就用结构体端口且成层发射成功）⇒ 会误豁免真形态 | **必须先解决** | **采**：§范围 N/A 改写为「**接口类型 ∈ 白名单外 ⇒ 发射器响亮拒绝（`ok=false`）⇒ G3 N/A + 登记 + 回填条件**」（**不再**用「结构体端口」当理由）|
| 14 | 「成本闸门」的分类不可机判（交给人判 = 自证）| **必须先解决** | **采**：§范围「成本闸门 = 机械分类器」+ §What Changes 第 3 条（路径 glob → 门 · 未命中 ⇒ 全量 · fail-closed · 输出进登记行）|
| 15 | Capabilities 段的落点不存在（spec 无纪律段）| **必须先解决** | **采**：§Capabilities「落点订正」（纪律落 `.rddf/checks/stream-soc-integration-gates.md` + `docs/developer_guide/` · spec 只在 P2 获批后动）|
| 16 | G1「判据手推」被列进「机械可判」列（手推是人判据）| 可后置 | **采**：roadmap 表「判据形态」列删「手推」二字（手推属**期望值来源**登记，不属机械判据）|
| 17 | 6 个机制解 1 类缺陷 ⇒ 给「只做 3 件事」的删减版 | **必须先解决** | **采**：§范围 In Scope 第 1 条 = **P1 只做四件事**（产品级零驱动门 / fixture 补多消费者扇出 / tsv 列 + 守恒 guard / 成本分类器）⇒ 四门降级 |
| 18 | G1 是既有义务的重述（parity + 锚点已由既有护栏守）⇒ 造成两套口径 | 可后置 | **采**：§范围四门条「G1 改为**引用既有护栏**」（`verify_dual_backend_parity.sh` + `DUAL_BACKEND_PARITY_*` 锚点）|
| 19 | 新建 `scripts/` 脚本 = 重复既有机制（发射/清单/临时目录/投毒框架）+ 付 guard-reachability + runtime-budget 登记成本 | **必须先解决** | **采**：§范围 In Scope 第 1 条 ① + §Out Scope「不新建 `scripts/verify_*.sh` 入口」⇒ G3 落 `verify_examples_rtl_sim.sh` 的**新检查字母** + 实现落 `scripts/lib/*.py` |
| 20 | 「机器可读手推期望表」每产品一份 = 第二个真相源 | **必须先解决** | **采**：同 #12 ⇒ §Out Scope「不建每产品一份手推期望表」+ 复用 R8′ 机制 |
| 21 | 「变异自证两层」的源码层 = A1 的 AC⑥ 原样复制 | 可后置 | **采（替换）**：§What Changes 第 5 条 = **逐条件变异**（豁免三条条件各投一次）⇒ 比「整段取消」**新增**判别力 |
| 22 | `drop_dtcm_wvalid` 的符号未核实 + 「恰好 4 红」是推测 | **必须先解决** | **采**：§What Changes 第 6 条 + §Acceptance「**先测后写**」（符号**从产物/名称表生成**；红因 = **首次实测后写死**；并登记增量墙钟）|
| — | **缺失 AC · 成本闸门的机械分类器**（未命中 ⇒ 全量 fail-closed + 输出进登记行）| **必须先解决** | **采**：§范围「成本闸门」+ §What Changes 第 3 条 + §Acceptance「成本闸门可机判」条 |
| — | **缺失 AC · 空集/名缺失的 fail-closed**（两侧都空 ⇒ 恒真）| **必须先解决** | **采**：§范围「G3 的可机判定义」（**两侧非空 + 每个 consumer 两侧都出现**）+ §Acceptance 第 2 条 ⑤ |
| — | **缺失 AC · 多重集而非集合**（重复 `assign` 在 set 语义下不可见）| **必须先解决** | **采**：同上位（「恰好一个驱动」= **多重集计数**）|
| — | **缺失 AC · verilator 口径**（与 R1 兼容 + `MULTIDRIVEN` 语义误用 + UNDRIVEN 宽松面）| **必须先解决** | **采**：§架构依据「口径纪律」三条（删 MULTIDRIVEN 误用 · 独立 lint 调用 `-Wno-fatal -Werror-UNDRIVEN` · 登记 UNDRIVEN 宽松面）|
| — | **缺失 AC · 新检查的登记义务**（投毒 / ci.yml / guard-reachability / runtime_budget）| **必须先解决** | **采**：§Acceptance「新检查的登记义务齐」条 |
| — | **缺失 AC · N/A 的载体与机器判据**（tsv **没有** `return_condition` 列）| **必须先解决** | **采**：§范围 In Scope 第 1 条 ③ + §What Changes 第 4 条 + §Acceptance「N/A 载体与守恒」条 |
| — | **缺失 AC · G3 的墙钟预算**（冷 Verilator 编译）| **必须先解决** | **采**：§Impact 风险 ④⑤ + §Acceptance「产品面投毒（先测后写）」条（登记增量墙钟）|
| — | **缺失 AC · 手推期望表的出处**（谁写 / 谁审 / 防「改期望表把门弄绿」）| 可后置 | **部分采**：本轮**只**复用 R8′ 的既有机制（RV32I 一条）⇒ ⇒ 「谁审」留待扩面时随 R8′ 扩面一并定义（**不**新建目录 ⇒ ⇒ 不产生第二个真相源）|
| — | **缺失 AC · 红了归谁修** | 可后置 | **部分采**：§Impact 风险条已给「门红了 ⇒ 按归属面修」（IP / wrapper / 发射层三分）⇒ ⇒ 责任矩阵随 P1 实施时补 |
| — | **边界 · 零消费者设计 / consumer 名两形态不同 / 同名网多 module / 表达式与拼接 / `unnamed_input_N` 编号不稳定 / 同 IP 多实例 / 全 inline / IP 自身是根 / `ch_mem` 两种形态 / 投毒与 lint 抢红 / `generated=no` 行**（11 条）| **必须先解决** | **采**：新增 §边界情况 B1–B11（逐条处置）⇒ 其中 B8（G3 **不**随 G2 一起 N/A）与 B5（**不得硬编码 `_1`**）为草稿原有口径的**实质修正** |
| — | **建议 11 · fanout fixture 的 ⑥「两个根输出的手推行为」**与「多消费者扇出」是两个判别点 | 可后置 | **采**：§Acceptance 第 2 条 ⑥ 标「**独立小步**」⇒ 不塞进同一 TEST_CASE（失败定位更难）|
| — | **建议 12 · 删 G1** | 可后置 | **采**：同 #18 ⇒ 改为「引用既有护栏 + 锚点」|
| — | **建议 1 · 字面数字订正**（「19 条」vs A1 文档的「18 条」· `ctest -L base（270）`· 「9 用例 / 414 断言」）| **必须先解决** | **采**：§架构依据第 ③ 条改「**逐条差集 = 19 条**」+ 注明「**计数不是判据**」⇒ ⇒ **A1 草稿的「18 条」同步订正**（planner 侧同批）· roadmap 的两个字面数字改为「**引用 AGENTS.md 锚点**」⇒ ⇒ 本提案**不再出现**字面计数（除规模说明）|

> ⚠️ **本轮之后的待办（**如实登记 · 不预写已处置**）**：
> ① 本次修订**改动幅度 ≥ 1/3** ⇒ 按 planner 的审查配对，**需 metis 第 2 轮复核** ⇒ ⇒
>    **本 improvement 的 metis 预算 1/1 已用** ⇒ ⇒ **需用户批准追加**后方可执行 ⇒ ⇒ 当前状态 = 「**待第 2 轮**」。
> ② §范围 In Scope 第 1 条的**四件事**尚未实施（P1 · builder）⇒ ⇒ 本提案的 `evidence:` 保持 `unmeasured`
>    （**未实测就是诚实值**）。

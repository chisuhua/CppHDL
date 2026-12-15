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
状态: implemented（2026-12-15 收口 · 原记录：partial）
状态依据: >-
  2026-12-15 planner 收口：P1 四件事（`a03eb5f1` + `26846bb3`）· P2（ADR-089 Accepted ·
  change `hier-delivery-evidence-2026-12` 已归档）· P3 ① 逐 IP 接入登记（人口为零已核 2026-12-14）
  ② 四门责任矩阵（`.rddf/checks/stream-soc-integration-gates.md`）③ A1 fixture 第二根输出
  （`cae5a339`）全部闭合 ⇒ 仅余「首次真实接入 stream IP」这一未来义务。
  P4 清单见 `.rddf/roadmap/stream-soc-integration-track-2026-12.md` §7。
残余: >-
  **仅余未来义务**：首次真实 stream IP 接入时按清单加行（当前人口为零）⇒ 无当前待办。
  P4（legacy 替换前置条件）清单已交付（track §7）且已关闭（2026-12-15 维持并行 · 长期备查 ·
  决策记录 `.rddf/reviews/p4-legacy-replacement-decision-2026-12-15.md`）。
evidence: probe:scripts/verify_examples_rtl_sim.sh
created_at: 2026-12-12
---

# Improvement: stream 产品线把 SoC 集成验收改为**逐 IP 增量过门**（四门 + 成本闸门）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **路径规划**: `.rddf/roadmap/stream-soc-integration-track-2026-12.md`（本提案是其**提案载体**）
- **关联**: ADR-088 · **ADR-089（Accepted · 2026-12-13 · 交付证据义务）** · capability `stream-bus-product-line` · `rtl-hierarchical-output`（共享发射语义）· `examples-rtl-sim-coverage`（交付证据的载体）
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
  ⇒ ⇒ **零驱动** = `-Wno-fatal -Wwarn-UNDRIVEN` + **扫日志** `%Warning-UNDRIVEN`
  （⚠️ **不是** `-Werror-UNDRIVEN` —— 见下「口径纪律 ④」的实测）⇒ ⇒ 成本比自研解析器低一个量级，
  且**独立于发射器**（解析器与发射器共享底座 ⇒ 同源互证 ⇒ 恰是 AGENTS「两后端一致不是正确性证据」的坑）。
  ⇒ ⇒ **仅当实测误报率 > 0 且无法收敛时**，才回落自研脚本（⇒ 且必须登记误报清单）。
  ⚠️ **口径纪律（2026-12-13 · metis 第 1 轮订正 + 第 2 轮补正 + P1 实测订正）**：
  ① **删掉**「一根 wire 两条驱动 = `MULTIDRIVEN`」—— `MULTIDRIVEN` 判的是「同一信号来自**多个不同 clocking
  的 always 块**」，**不是**「一根 wire 两条连续 `assign`」⇒ ⇒ **双驱动 MUST 由脚本的多重集计数判**
  （`assign` 文本重复 ⇒ set 语义看不见 ⇒ ⇒ 判据用**多重集**）。
  ② 本 lint 调用与 `verify_hierarchical_rtl.sh` 的 **R1 分开**（R1 明文**禁** `-Wno-fatal` ⇒ R1/R1a **不动**）⇒ ⇒
  本门是**独立**的一次 lint 调用（⇒ 不与 R1 的 flag 组合共用）。
  ③ **UNDRIVEN 的已知宽松面（如实登记）**：`public` 信号 / 单元素写入会被 verilator 视为「已驱动」⇒ ⇒
  本门**不覆盖**「被优化掉的消费者」⇒ ⇒ 那部分仍靠脚本的**驱动守恒**判据兜底 ⇒ ⇒ **两判据互补，不可互相替代**。
  ④ ⚠️ **P1 实测订正（2026-12-13 · verilator 5.048 · 本稿此前的说法是反的）**：
  · `-Wwarn-UNDRIVEN` ⇒ **会报**该告警（默认「告警即致命」⇒ `rc≠0`）
  · `-Werror-UNDRIVEN` ⇒ **抑制该告警**（既不报也不改 `rc`）⇒ ⇒ **用它做的门恒绿 = 假绿 ⇒ 禁用**
  · `-Wno-fatal` 之后 `rc` **不可用** ⇒ ⇒ **唯一可靠的判据 = 扫日志里 `%Warning-UNDRIVEN` 的条数**
  ⇒ ⇒ 该语义由 `scripts/lib/rtl_undriven_check.py --probe` **每次调用自证**（flag 语义探针）
  ⇒ ⇒ 若哪天 verilator 改了语义 ⇒ ⇒ 探针转红 ⇒ ⇒ 本门 MUST 改实现（fail-closed）。

### 2.1 既有语料与新判据的分工（**不重复发明**）

| 判据类型 | 载体 | 理由 |
|---|---|---|
| 文本 / 结构（端口表 · 驱动守恒 · 集合差）| `tests/test_hierarchy_verilog.cpp`（既有发射层语料与写法）| 文本测试**判不了行为** ⇒ 不塞行为判据 |
| **行为 / 逐拍**（混合粒度：层内 inline 子消费层外 layered 输出）| `tests/test_hierarchy_equivalence.cpp`（既有混合粒度 DUT · A1 实施时已落）| 既有全局粒度用例判不了混合粒度形态（= A1 的盲区形态）|
| 新 DUT 是否进 `tests/hier_corpus_registry.md` | **必须给结论**（进 / 不进 + 理由）| 语料登记有守恒判据 ⇒ 不能悬空 |
| **产品级零驱动**（静态 · 秒级）| `scripts/verify_examples_rtl_sim.sh` 的**新检查字母**（不新建入口）| verilator `-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志（⚠️ 非 `-Werror-`，见 §架构依据④）⇒ 覆盖**产品规模**，而非只在单测语料里覆盖 |

### 2.2 本提案**现在**的直接受益者（**必须先解决 · metis 隐藏意图 4**）

- `.rddf/checks/stream-ip-inventory.tsv` 的结论 = **已接入挂载点全部「直连」· 当前无需任何 stream 版 IP**
  ⇒ ⇒ 「逐 IP 接入」这条线**现在没有对象**（人口为零 ⇒ ⚠️ **限定**（第 2 轮 · B16）：该结论建立在
  **6/10 行仍是 `verified=todo`** 的表上 ⇒ ⇒ 「人口为零」**尚未被核** ⇒ ⇒ ⇒ 本提案现在交付的不是「四门制度」，
  而是「**防复发**的机械判据」**（A1 这一类缺陷今后**当场**被抓住）+「**未来**新增挂载点时的登记纪律」。
- ⇒ ⇒ 四门（G1–G4）降级为 **P3 的叙述性清单**（执行时按 §2.1 的既有载体跑），**不是 P1 的交付物**
  ⇒ ⇒ 这也意味着 **P1 的价值独立于 P2（交付门变更）是否被批准**（见 §范围 Out Scope）。

## 范围

- **In Scope**:
  - **P1 的交付物 = 四件事**（**刻意做少** —— metis「AI slop 风险」第 1 条）：
    ① **产品级零驱动门 + 门定义文件**（`-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志 · 落 `verify_examples_rtl_sim.sh` 的**新检查字母** ·
       实现落 `scripts/lib/*.py` 辅助 ⇒ ⇒ **不新建** `scripts/verify_*.sh` 入口 ⇒ ⇒ 免掉新入口的
       `verify_guard_reachability.sh`（双向 1:1）+ `ci.yml` + 可执行位 + `verify_runtime_budget_registry.sh`
       登记成本；**门定义文件** = `.rddf/checks/stream-soc-integration-gates.md`（机器可读的门定义 + 命令 + N/A 规则
       ⇒ §Capabilities 的落点**必须**真的被建出来）；② **结构 fixture 补「多消费者扇出」**（A1 实施时已落的 fixture
       覆盖 §Acceptance 第 2 条 ①–⑥ 中的 **4 项** ⇒ **缺 ② 多消费者扇出** 与 **⑥ 两个根输出的手推行为**
       ⇒ 后者独立成小步）；③ **tsv 的 schema 收口**（**加 `reason` + `return_condition` 两列** ·
       **列声明与数据对齐**（现声明 7 列 / 数据 8 字段 ⇒ 两者已不一致）· **列守恒并入既有脚本的新字母**
       ⇒ ⇒ **不新建** `verify_stream_ip_inventory.sh`（⚠️ 第 2 轮指出：新建它与 Out Scope「不新建入口」**自相矛盾**
       ⇒ ⇒ 本轮**删除**该新建项，改并入既有入口）；④ **成本闸门的机械分类器**（§What Changes 第 3 条）。
  - **G3 的可机判定义（**必须先解决** · metis 建议 3）** —— 落 `verify_examples_rtl_sim.sh` 的新检查字母：
    - **consumer 集合来源 = 产物文本**（**模块作用域** ⇒ 扫 `module <name>` 段内，不扫全文）⇒ 且
      **期望条数来自既有期望源**（`.rddf/checks/examples-rtl-expectations.md` 的对应产品节 ⇒ ⇒ **与 R8′ 同源**
      ⇒ ⇒ **不新建**「每产品一份手推表」这个第二真相源）⇒ 否则「两侧都空」⇒ 集合差恒绿 ⇒ **空集即红**；
    - **「恰好一个驱动」= 多重集计数**（同 `(LHS,RHS)` 的重复 `assign` 在 set 语义下**不可见** ⇒ ⇒ 用计数）；
    - **集合差 = `(LHS,RHS)` 对集合** + **两侧非空** + **每个 consumer 在两侧都出现**（缺一 ⇒ 静默变空集）；
    - **RHS 规范化 = 叶网标识符集合**（表达式 `assign x = a & b;` / 拼接 `assign {a,b} = c;` /
      多赋值 `assign a=b, c=d;` / 带初值的声明式驱动 ⇒ ⇒ 扫描器**显式支持或响亮拒绝** ⇒ **禁静默漏计**）
      ⇒ ⚠️ **口径统一（第 2 轮）**：单测 fixture 现实现是**原始 RHS 子串**比较 ⇒ ⇒ 脚本化时 MUST 与 fixture
      **同一口径**（否则 fixture 的「已落」不等于新判据的「已落」）⇒ ⇒ 归入 §Acceptance 第 2 条的验收项；
    - **consumer 名在产物中只属于一个 module**（同名网在多 module 声明 ⇒ 误判 ⇒ 必须断言唯一）。
  - **成本闸门 = 机械分类器（**必须先解决**）** ⇒ **两条通道**（第 2 轮订正：`--name-only` **结构性看不见内容级判据**）：
    - **通道 A · 路径 glob**：`git diff --name-only <base>` ⇒ 路径 → 门集合；
    - **通道 B · diff 内容**：`git diff <base> -- <paths>` ⇒ 「**新增/删除** `ch_in`/`ch_out`」「改 `CH_HIERARCHY_LAYER`」
      「改 `ch_mem` 用法」⇒ **算「跨层形态」**（只写「`__io` / 接线」**过宽** ⇒ 会被绕过）；
    - **fail-closed**：任一通道未命中 ⇒ **全量**；
    - ⚠️ **显式豁免（第 2 轮 · 否则门第一天就是噪音）**：**只改文档 / `.rddf/**`（不含 `.rddf/checks/*.tsv` 数据行）
      ⇒ 无门**（docs-only 提交不触发 G3/G4）⇒ ⇒ 分类器**必须**有这一条，否则本提案自己的提交就会要求全量门；
    - 分类器的**输出 MUST 进登记行**（可复核 ⇒ ⇒ 不靠「谁记得跑什么」）。
  - **「一个 IP 接入」的判定物（**必须先解决** · metis 歧义 1）**：**新挂载点** ⇒
    ① `stream-ip-inventory.tsv` **新增一行**（`mount_kind` / `port_match` / `a1_exposure` / `reason` / `return_condition`）
    + ② SoC 顶层**新增挂载**（`ch_module`（inline）或 `ch_layer`（layered）**或** root 级挂载 ⇒ ⇒ 第 2 轮订正：
    只写「新增 `ch_module`」**过窄** ⇒ ⇒ 新增**成层**或**根级**挂载**不触发** ⇒ ⇒ 三种 `mount_kind` 都算）
    + ③ 该行**进入覆盖表**（`kind=target` / `kind=hier` 行 + 期望源节 + 锚点）。
    ⇒ ⇒ **无此三者 ⇒ 不构成一次「接入」** ⇒ ⇒ 门因此**有触发点**。
  - **G3 拆两级（**必须先解决** · metis 建议 6）**：**G3a = 静态**（端口表 + 驱动守恒 + 集合差 +
    `-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志的 lint ⇒ **秒级** ⇒ **任何触碰 stream 产品的改动都跑**）；**G3b = 两形态 TB 跑**
    （≈ 编译级 ⇒ 只在「改跨层形态 / 改共享发射层」时跑）⇒ ⇒ 成本闸门才守得住。
  - **四门（G1–G4）= P3 的叙述性清单**：G1 改为「**引用既有护栏**」（`verify_dual_backend_parity.sh` +
    `DUAL_BACKEND_PARITY_*` 锚点 ⇒ **不新建口径**）· G2 = 既有 SoC 级等式 · G3 = 上面两级 · G4 = 存量零回归。
  - **G3 的 N/A 规则（**必须先解决** · metis 第 2 轮：第 1 轮处置表**声称**已改写但正文**缺**该段 ⇒ 本轮补上）**：
    | N/A 条件 | 判据（机械） | 登记义务 | 回填条件（`return_condition`）|
    |---|---|---|---|
    | **接口类型 ∈ 白名单外**（`ch_mem` / `ch_reg` / bundle / `ch_stream` / `inout` …）⇒ ⇒ 发射器**响亮拒绝**（`ok=false`）| 发射返回 `ok=false` + 错误点名接口类型 | 登记 `conclusion=n/a` + `reason` | 接口类型回到白名单 ⇒ ⇒ 重跑 G3 |
    | **全 inline**（产品**退化**为 hier ≡ flat 逐字节）⇒ ⇒ `⑧′`（≥2 module）会红 | 产物 module 数 == 1 | 登记 `conclusion=n/a` + `reason` | 该产品被登记为 `kind=hier` ⇒ ⇒ 重跑 G3（**前提**：只有**登记为 `hier`** 才触发此 N/A ⇒ 未登记的全 inline 产品不在本门作用面内）|
    | **持 `ch_mem` 的 IP 且跨模块访问**（R5 拒绝）⇒ ⇒ **root 持 `ch_mem`（合法）不在此列** | 发射 `ok=false` + 点名 `cross-module ch_mem` | 登记 `conclusion=n/a` + `reason` | 改为同 module 访问 ⇒ ⇒ 重跑 G3 |
    | **无独立 SoC 层**（IP 自身即根，如 `stream-riscv-mini`）⇒ ⇒ **G2** N/A（**但 G3 不可随之 N/A**：它仍有 `a1_exposure=yes`**）| tsv `unit` + 顶层即根 | 登记 `conclusion=n/a` + `reason`（仅对 G2）| 有独立 SoC 层 ⇒ ⇒ 重跑 G2 |
    | **G3 子项 · `a1_exposure=no`**（该挂载点不落在「layered 输出 → inline 输入」面）⇒ ⇒ **端口表仍要** | tsv `a1_exposure` 列 | 登记 `reason` | `a1_exposure` 变 `yes` ⇒ ⇒ 重跑集合差 |
    ⇒ ⇒ 每条 N/A MUST 带 **`reason` + `return_condition`** ⇒ ⇒ **载体 = tsv 的两列**（§范围 In Scope ①③）⇒ ⇒
    ⇒ ⇒ **不再**用「结构体端口 IP ⇒ 可能出不了层次化产物」当 N/A 理由（第 1 轮已证伪：现役 stream IP 就用结构体端口且成层发射成功）。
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
   `verilator --lint-only -Wno-fatal -Wwarn-UNDRIVEN` + **扫日志** `%Warning-UNDRIVEN` ⇒ **零未登记 UNDRIVEN** ⇒ ⇒ 覆盖**产品规模**（A1 形态
   恰在此面：父侧 inline `logic` 声明了但无 `assign`）⇒ ⇒ 判据来自**verilator**（**独立于发射器**）。
2. **结构 fixture 补齐 + 脚本化**：① `tests/test_hierarchy_verilog.cpp` 的 fixture 补「**多消费者扇出**」
   （同一 layered output 被两个 inline consumer 消费 ⇒ 两个 consumer 各自**恰好一个**驱动 ⇒ 两侧集合差为空）
   ②「**两个根输出的手推行为**」**独立成小步**（可后置 · metis 建议 11）③ **驱动守恒 / 边集集合差**落
   `scripts/lib/*.py` 辅助 + `verify_examples_rtl_sim.sh` 的新检查字母 ⇒ ⇒ 判据**可复算、可投毒**。
3. **成本闸门 = 机械分类器（**两条通道** · 第 2 轮订正）**：`scripts/select_integration_gates.sh --diff-base <ref>`
   （或等价）输出「必跑门集合」⇒ 规则 =
   · **通道 A · 路径 glob**：`git diff --name-only <base>` ⇒ 路径 → 门；
   · **通道 B · diff 内容**：`git diff <base> -- <paths>` ⇒ 「**新增/删除** `ch_in`/`ch_out`」「改 `CH_HIERARCHY_LAYER`」
     「改 `ch_mem` 用法」⇒ **算跨层形态**（`--name-only` **结构性看不见内容级判据** ⇒ ⇒ 只写通道 A = 判据失效）；
   · **fail-closed**：任一通道未命中 ⇒ **全量**；
   · **显式豁免**：**只改文档 / `.rddf/**`（不含 tsv 数据行）⇒ 无门**（⇒ 否则门第一天就对本提案自己的提交要求全量）；
   · 分类器的**输出 MUST 进登记行**（可复核 ⇒ ⇒ 不靠「谁记得跑什么」）。
4. **登记纪律**：tsv **加 `reason` + `return_condition` 两列** + **列声明与数据对齐**（现声明 7 列 / 数据 8 字段）
   + **列守恒并入 `verify_examples_rtl_sim.sh` 的新检查字母**（⚠️ 第 2 轮：新建 `verify_stream_ip_inventory.sh`
   与 Out Scope「不新建入口」**自相矛盾** ⇒ ⇒ 本轮**删除**该新建项）⇒ ⇒ 「一个 IP 接入」的判定物
   （§范围 In Scope）可机判 ⇒ ⇒ 下一个 IP 接入时**逐条可查**。
5. **变异自证（**逐条件** · metis 建议 10 · + 第 2 轮补齐纪律）**：不复制「整段取消豁免」，而是**逐条投**：
   `src/hierarchy_verilog.cpp` 抑制段豁免的**三条条件**（① `type_input` 判定 · ② `landing_by_driver` 命中 ·
   ③ 落点网名 == 驱动端点名）各投一次 ⇒ 期望：①/③ 失效 ⇒ fixture 红（RHS 不是落点网 / 全局放行）；
   ② 失效 ⇒ 集合差红 ⇒ ⇒ 比「整段取消」**新增**判别力（单条件收窄的形态 A1 的 AC 未覆盖）。
   ⇒ ⇒ **纪律（AGENTS 明文 · 第 2 轮补）**：每条变异 MUST ① **先确认仍能编译**（编译失败 ⇒ 跑的是旧二进制 ⇒ 假绿）
   ② **期望红因先测后写**（不预设红在哪一条）③ 还原后**全量重建**再复绿（还原源码 ≠ 复原）④ **无效变异如实登记**
   （恒绿 ⇒ 不改变可观测行为 ⇒ 不是判别力缺口）。
6. **产品面投毒（**先测后写** · metis 建议 9 + 第 2 轮补）**：`verify_examples_rtl_sim.sh --self-test` 增
   `drop_dtcm_wvalid`（**符号从产物/名称表生成** ⇒ 不手写）⇒ 期望 = **编译成功 + 红因恰为 SV TB
   `fails=<首次实测值>`**（**首次实测后写死**；若实测 ≠ 4 ⇒ 写明原因）⇒ ⇒ 并登记该投毒的**增量墙钟**
   （冷 Verilator 编译 ⇒ `--self-test` 每轮都付 ⇒ ⇒ 否则拖慢整条 CI job）。
   ⇒ ⇒ **第 2 轮补**：MUST 钉「**投在哪一行 / 哪个 module 的 assign**」（`fails=` 的取值依产品而行 ⇒ 未指明产品时是二义）
   ⇒ ⇒ 且**新检查 MUST 排在既有 21 条投毒之后**（排在前面 ⇒ **抢走既有投毒的红因** ⇒ 若干自检会以
   「红了但不是期望的判据」失败 ⇒ ⇒ 且 `--self-test` 的 fixture 只有 3 行 ⇒ 新门在自检里只有**一个** hier 载体 ⇒ ⇒
   ⇒ **首测 MUST 在 mini 产品行上做**（自检的 hier fixture 正是 RV32I mini）。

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
| B12 | **`lint_off UNDRIVEN` 灭门**：产物里加一行 `verilator lint_off UNDRIVEN` ⇒ 新门**永久绿**且**无任何判据转红**（`verify_hierarchical_rtl.sh` 的白名单只覆盖 WIDTHEXPAND/WIDTHTRUNC 且只对小语料生效）| **MUST 判红**（产物文本出现 `lint_off UNDRIVEN` ⇒ 红）或**剥掉 `lint_off` 后重 lint**（形态同 R3）|
| B13 | **被 elide 的子树**：Verilator 可能对未被例化/被优化掉的子树**不发** UNDRIVEN ⇒ 「零 UNDRIVEN」可能来自「没看」| MUST 有**正面对照**（至少一个消费者 / 至少一次告警抑制）⇒ 形态同 B1 的非空断言 |
| B14 | **docs / `.rddf/**` 改动触发全量门**（fail-closed 的直接后果 ⇒ 最容易被绕过的一格）| 成本分类器**显式豁免** docs-only 提交（§范围 In Scope）|
| B15 | **`kind=soc` 行在不在门内**（`examples/riscv-soc` · 17 module）| **写清作用面**：新门覆盖 `kind ∈ {hier, soc}`（与 ⑧′ 同口径）⇒ ⇒ 不留「只写 hier ⇒ soc 漏检」的缝 |
| B16 | **`verified=todo` 的 6/10 行**（tsv）⇒ §2.2 的「人口为零」结论**建立在这张表上** ⇒ ⇒ 而 `return_condition` 规则只绑 `n/a` ⇒ ⇒ 这张表可以永远 `todo` ⇒ ⇒ 「人口为零」**从未被核** | `return_condition` **最该绑 `todo`** ⇒ ⇒ §范围 In Scope ①③ 的加列清单 MUST 含「`verified=todo` 行 MUST 带 `return_condition`」⇒ ⇒ 且 §2.2 的结论 MUST 加限定「**按当前表**」|
| B17 | **新检查在 `--self-test` 里的位置**（既有 21 条投毒用「期望含关键词」判定 ⇒ 新检查若排在前面 ⇒ **抢红**）| 新检查 MUST 排在既有 21 条之后 ⇒ ⇒ 且复核既有 21 条的期望关键词未被抢红 |
| B18 | **`--self-test` 只有 3 行 fixture**（axi4 扁平 / RV32I mini hier / axi4 verilator）⇒ 新门在自检里只有**一个** hier 载体 | 首测 MUST 在 **mini 产品行**上做（自检的 hier fixture 正是 RV32I mini）|
| B19 | **`drop_dtcm_wvalid` 未钉「投在哪一行」**（`fails=` 依产品而行：mini 24 条 / full 8 条 ⇒ 未指明产品时二义）| MUST 钉「投在哪一行 / 哪个 module 的 assign」|
| B20 | **AC ① 与 B5 的措辞冲突**：AC ① 写「`unnamed_input` 与 `unnamed_input_1` 两种命名都被覆盖」⇒ 逐字实现就是**硬编码 `_1`** ⇒ 与 B5（编号不稳定）+ A1 草稿的「不硬编码 `_1`」**正面冲突** | AC ① 改为「**至少一个**匹配 `unnamed_input` **且** 至少一个匹配 `unnamed_input_[0-9]+`（**不硬编码具体数字**）」|
| B21 | **fixture 与脚本的 RHS 口径两套**（fixture 现比较**原始 RHS 子串** · §范围定的是**叶网标识符集合**）⇒ ⇒ fixture 的「已落」**不自动等于**新判据的「已落」 | 脚本化时 MUST 与 fixture **同一口径** ⇒ ⇒ 归入 §Acceptance 第 2 条的验收项 |

## Acceptance

> ⚠️ **P1 的出口判据 = 下面 10 条勾选项**（**每条对应 §范围 In Scope 的「四件事」**）。
> ⇒ ⇒ **不在此列**的（逐 IP 接入登记 · 交付门变更）⇒ 见本节末「**非 P1 验收项**」⇒ ⇒
> ⇒ ⇒ **P2 被否时 P1 仍然成立**（metis 第 2 轮：前稿把这两条**放进了勾选列** ⇒ 字面上就在 P1 出口内 ⇒ 自相矛盾）。

- [x] **① flag 探针（P1 实测订正：语义与第 2 轮写法相反）**：探针实测（verilator 5.048）
      · `-Wwarn-UNDRIVEN` ⇒ **报** UNDRIVEN（默认「告警即致命」⇒ `rc≠0`）
      · `-Werror-UNDRIVEN` ⇒ **抑制该告警**（既不报也不改 `rc`）⇒ ⇒ 用它做的门**恒绿** ⇒ **禁用**
      · `-Wno-fatal -Wwarn-` ⇒ 报，但 `rc==0` ⇒ ⇒ **判据 = 扫日志 `%Warning-UNDRIVEN`**
      ⇒ ⇒ **证据**：`python3 scripts/lib/rtl_undriven_check.py --probe build/verilator-install/bin/verilator`
      ⇒ **rc=0**；且每次 `verify_examples_rtl_sim.sh` 以 **⑩-a** 自证（语义变了即转红 · fail-closed）。
- [x] **② 产品级零驱动门绿**：`verify_examples_rtl_sim.sh` 新检查字母 **⑩**（⑩-a 探针 / ⑩-b 禁令 / ⑩-c 基线等式）
      ⇒ 层次化/SoC 产物 `verilator --lint-only -Wno-fatal -Wwarn-UNDRIVEN` + 扫日志 ⇒ **零「未登记」UNDRIVEN**。
      ⚠️ **口径**：与 R1 **分开**的独立调用（R1/R1a 不动）⇒ ⇒ 兼容性已写进脚本头注释。
      ⚠️ **作用面**：覆盖 `kind ∈ {hier, soc}` 共 **6 个** target（`kind=soc` 行不漏检）。
      ⇒ ⇒ **证据**：`verify_examples_rtl_sim.sh --self-test` PASS（24 条投毒）+ 全量门 PASS（24 项 · 5m29s）。
- [x] **③ 存量基线 + `lint_off UNDRIVEN` 禁令**：① 基线落 `.rddf/checks/rtl-undriven-baseline.tsv`
      ⇒ 6 个 target 中**只有 2 个**各 1 条 `top_src_mem`（源记忆体按设计只读 ⇒ 合法例外，逐条写了理由）
      ⇒ ⇒ 判据 = **双向等式**（新增即红 · 失效也红）；② ⑩-b：产物文本出现 `lint_off UNDRIVEN` ⇒ **判红**。
      ⇒ ⇒ **证据**：投毒 23（注入 `lint_off`）⇒ 红；投毒 22（注入未驱动信号）⇒ 红；基线文件已随 C1 提交。
- [x] **④ A1 形态的直投毒**（**两条证据**，比原稿要求的「只关条件①」更强）：
      · **产物级（永久 · 自检投毒 24）**：删掉一条「驱动父侧 inline 输入」的 `assign` ⇒ 该输入零驱动
      ⇒ ⑩ 必红（实测：1 个未登记的未驱动信号）。
      · **源码级（一次性复算 · 非 CI）**：抑制段豁免的**三条条件各关一次**（`type_input` 判定 /
      `landing_by_driver` 命中 / 落点网名相等）⇒ 重建 ⇒ 重发射 mini 层次化产物 ⇒
      **UNDRIVEN = 20** + fixture **2 failed** ⇒ 还原 + 全量重建 ⇒ 复绿。
      ⇒ ⇒ 幂等记录见 `.rddf/checks/stream-soc-integration-gates.md` 的「A1 形态直投毒」节。
- [x] **⑤ 结构 fixture 绿**（落 `tests/test_hierarchy_verilog.cpp` · **只加 TEST_CASE** ⇒ 锚点不变）：
      ① 名字由 **`build_verilog_name_table`** 派生（⇒ **不硬编码 `_N` 后缀**，比原稿「各匹配一个」更强：
      任何后缀形态都被覆盖）；② **多消费者扇出**（两个 consumer 各**恰好一个**驱动 · 19 断言）；
      ③ 每个 inline input **恰好一个**驱动（多重集计数 ⇒ 重复 `assign` 可见）；④ RHS = **手推**的落点网
      （`name_of(prod.io().dout.impl())`）；⑤ 两形态 `(consumer, producer)` **集合差双向为空** +
      两侧非空 + 扇出同一根网（ADR-066 决策 ⑤）。
      ⇒ ⇒ **证据**：`ctest -R test_hierarchy_verilog` 全绿（A1 两用例共 **47 断言**，其中扇出用例 **19** 条）。
      ⚠️ **⑥「两个根输出的手推行为」未做** ⇒ ⇒ §In Scope ① 已明示「独立成小步（可后置）」
      ⇒ ⇒ 明确移入**非 P1 验收项**（不是静默丢项）。
- [x] **⑥ 反向变异（逐条件 + 纪律）**：三条条件**各投一次** ⇒ 期望红因**实测**：每次 `UNDRIVEN = 20`
      （⇒ 新门红）+ fixture **2 failed**（⇒ 结构判据红）。
      **纪律**：① 每次变异后**先确认仍能编译**（构建失败即还原，不当证据）；② 红因**先测后写**；
      ③ 还原后**全量重建**（`cmake --build build -j4`）再复绿；④ **无无效变异**（三条全部命中，无需登记豁免）。
      ⇒ ⇒ **命令（一次性 · 不进 CI · 脚本不随仓提交）**：逐条执行，**每条之后还原 + 全量重建**：
      ```bash
      cp src/hierarchy_verilog.cpp /tmp/opencode/a1-backup.cpp
      # 逐条改一处 → 重建 → 发射 → lint，期望 UNDRIVEN = 20 且 fixture 2 failed
      cmake --build build --target tb_stream_riscv_mini test_hierarchy_verilog -j"$(nproc)"
      ./build/examples/stream-riscv-mini/tb_stream_riscv_mini --emit-rtl --hierarchical --out /tmp/opencode/a1
      build/verilator-install/bin/verilator --lint-only --top-module top \
          -Wno-fatal -Wwarn-UNDRIVEN /tmp/opencode/a1/top.v 2>&1 | grep -c '%Warning-UNDRIVEN'
      ./build/tests/test_hierarchy_verilog '[a1]'
      # 三处改点：① 豁免里的 `type_input` → `type_output`
      #           ② `landing_by_driver.find(m.key)` → 不存在的 key
      #           ③ 落点网名比较 `==` → `!=`
      cp /tmp/opencode/a1-backup.cpp src/hierarchy_verilog.cpp && cmake --build build -j"$(nproc)"
      ```
      ⇒ ⇒ 布局与判据同 `.rddf/checks/stream-soc-integration-gates.md` 的「A1 形态直投毒」节。
- [x] **⑦ 产品面投毒（先测后写 + 钉位置）**：`verify_examples_rtl_sim.sh --self-test` 现为 **24 条**投毒
      ⇒ 本提案新增的 **22 / 23 / 24** 三条**只打新门**（红因 = 「未登记的未驱动信号」/「`lint_off UNDRIVEN`」），
      不再借道 SV TB 的 `fails=` ⇒ ⇒ 因果链（「这个门抓得住 A1」）**有机械证据**。
      ⇒ **钉位置**：三条都由 `scripts/lib/rtl_undriven_inject.py` **按模式定位**
      （注入 `module top` 尾部 / 注入 `lint_off` 行前缀 / 删第一条驱动父侧 inline 输入的 `assign`）
      ⇒ ⇒ 夹具形态变了会**显式失败**（不是静默落空）。
      ⇒ ⇒ **排序（B17）**：22–24 排在既有 21 条之后 ✅。**成本（B18）**：⑩ 的 lint 单项 **0.57s** × 6 target
      ≈ **3.4s**，全量门 **5m29s** 仍在 CI step 的 job 级 30 分钟上限内 ✅。
      ⚠️ **原稿的 `drop_dtcm_wvalid` 已由上述三条取代**（它的红因定为「SV TB fails=」⇒ 恰**绕开**新门）。
- [x] **⑧ 成本闸门可机判（两条通道 + fail-closed + docs 豁免）**：`scripts/select_integration_gates.sh`
      ⇒ 通道 A（路径）+ 通道 B（diff 内容：`ch_in` / `ch_out` / `CH_HIERARCHY_LAYER` / `ch_mem`）
      ⇒ 未命中任何规则 ⇒ **全量（fail-closed）**；只改文档 / `.rddf/**.md` ⇒ **无门**；
      `.rddf/checks/*.tsv` ⇒ G3a；输出可直接消费（`--json` 为合法数组）。
      ⇒ ⇒ **证据**：脚本 `--self-test` **6/6 PASS**；实跑对照：发射层改动 ⇒ 命中 **G3a+G3b+G4**。
- [x] **⑨ N/A 载体与列守恒（不新建入口）**：tsv 加 `reason` + `return_condition`（**10 列**）+ 列声明与数据对齐
      （原「声明 7 列 / 数据 8 字段」的漂移**已修**）+ 列守恒并入 `verify_examples_rtl_sim.sh` 的 **⑪**
      ⇒ 判据：① 列声明 == 数据列数 ② 每个 `n/a` 带 `reason` + `return_condition` ③ `verified=todo` 带 `return_condition`
      ④ `a1_exposure=yes` 的 unit 在期望源清单里有登记行（**unit 由 `source` 目录名派生** ⇒ 新 unit 自动覆盖）。
      ⇒ ⇒ **证据**：`--self-test` + 全量门全绿；反向自证：ghost unit ⇒ 红、新 unit（目录名派生）⇒ 绿。
      ⚠️ **如实登记**：`verified=todo` 仍有 **6 行**（端口面未逐条核对）⇒ 「人口为零」**尚未被核**。
- [x] **⑩ 门定义文件 + 登记义务**：`.rddf/checks/stream-soc-integration-gates.md` **已创建**（`GATE:` / `RULE:` /
      `N/A:` 机器可读 + 人读指针 + 实现记录）⇒ 被 `scripts/select_integration_gates.sh` 直接读取（单一真相）。
      **登记义务**：脚本头注释 ✅ · `--self-test` 计数注释 **21 → 24**（原稿写的 22 是当时的预估）✅ ·
      **无需改 `ci.yml`**（⑩/⑪ 落在**既有** step 内 ⇒ 不新增入口 ⇒ `guard-reachability` 与 `runtime_budget` 均不适用）。
      ⇒ ⇒ **证据**：`verify_guard_reachability.sh` PASS；文件被分类器与提案双向引用。

### 非 P1 验收项（**不计入 P1 出口** · 第 2 轮移出勾选列）

| 项 | 归属 | 为什么不在 P1 出口 |
|---|---|---|
| **A1 fixture 的「两个根输出」手推行为**（AC ⑤ 的原 ⑥ 子项）| **P3**（后置小步）| §In Scope ① 已明示「独立成小步（**可后置**）」⇒ ⇒ P1 的逐拍判据已**手推**（`dout = din ^ din2`，4 组激励逐值断言）⇒ ⇒ 第二个根输出是**增量加严**，不是 A1 的判别力缺口 ⇒ ⇒ 不静默丢项，在此登记 |
| **逐 IP 接入登记**（下一个 stream 化 IP 接入时四门判据逐条可查 + `kind` 行 + 期望源节 + 锚点）| **P3** | 人口为零（§2.2 · 按当前表）⇒ ⇒ 今天**恒真**（两条命令现在就是绿的）⇒ ⇒ **假 AC** ⇒ ⇒ 留待 P3 首次真实接入时判定 |
| **交付门变更**（层次化形态升为**交付硬门**的口径）| **P2**（architect / 用户批准）| 属**决策** ⇒ ⇒ 未批准前**不得**写成既成事实 ⇒ ⇒ **且 P1 的价值 MUST 独立于它**（P2 被否时 P1 仍成立）|

## Capabilities

- **不新增 capability**：共享**发射语义**归 `rtl-hierarchical-output` · **产品装配**归
  `stream-bus-product-line` ⇒ ⇒ 仅当出现二者都不拥有的**新外部契约**时才新增。
- ⚠️ **落点订正（**必须先解决** · metis 歧义 10 + 第 2 轮）**：`openspec/specs/stream-bus-product-line/spec.md` 只有
  `## Purpose` + 5 个 `### Requirement:` ⇒ **没有「纪律段」** ⇒ ⇒ 「写成交付纪律（不改 Requirement 正文）」
  在结构上**无处安放** ⇒ ⇒ 改为：纪律落 **`.rddf/checks/stream-soc-integration-gates.md`**（机器可读的门定义
  + 命令 + N/A 规则）+ **`docs/developer_guide/`** 出人读版 ⇒ ⇒ spec **只在 P2 获批后**才动（走 change + MODIFIED）。
  ⇒ ⇒ ⚠️ **该文件 MUST 真的被建出来**（第 2 轮：前稿只在此处**点名**它，却既不在「四件事」里、也不在任何 AC 里
  ⇒ ⇒ 落在一个**没人建的文件**上）⇒ ⇒ 现已登记为 **P1 四件事 ① 的组成部分 + AC ⑩**。

## Impact

- **影响面**：**流程与判据资产**（护栏脚本 + 单测 fixture + 登记纪律）⇒ ⇒ **不改产品行为**；
  成本增量集中在「每次 IP 接入多跑 G3a/G3b」⇒ ⇒ 由**成本闸门**（机械分类器）控制。
- **风险**：① 门过重 ⇒ 被绕过 ⇒ **成本闸门**（机械分类器 + fail-closed）+ G3a 秒级常跑；② 「整类」结论再靠计数
  ⇒ ⇒ 一律用 **(LHS,RHS) 集合差** + 多重集计数 + 过滤口径覆盖无编号信号；③ 交付门变更未批准 ⇒ ⇒ 明确标「待批准」
  且**不进 P1 的出口判据**；④ **UNDRIVEN 的宽松面**（`public` / 单元素写入 / 被 elide 的子树）⇒ ⇒ 本门**不覆盖**
  「被优化掉的消费者」⇒ ⇒ 靠驱动守恒兜底（两判据互补）⑤ **冷 Verilator 编译** ⇒ 投毒每轮都付 ⇒ ⇒ 须登记墙钟
  + CI step 余量；⑥ **`lint_off UNDRIVEN` 灭门**（加一行注释即可让门永久绿）⇒ ⇒ MUST 有禁令判据（AC ③）。
- ⚠️ **红了归谁修（**必须先解决** · metis 第 2 轮：第 1 轮处置表**声称**已给「IP / wrapper / 发射层三分」，
  而正文**没有**这一段 ⇒ 本轮补上）**：门红 ⇒ 按**归属面**分诊 ⇒
  ① **IP 内部**（`include/axi4/**` · `include/cpu/**`（**不做** stream 版）· `examples/**` 的 IP 头）⇒ 修 IP；
  ② **wrapper**（端口面不匹配 ⇒ 薄 wrapper · ADR-088 D4 · **不改 IP 本体**）⇒ 修 wrapper；
  ③ **共享发射层**（`src/hierarchy_analysis.cpp` / `src/hierarchy_verilog.cpp` / `src/codegen_verilog.cpp`）
  ⇒ ⇒ 修发射层 **+ MUST 跑 G4 全量**（存量零回归）。
  ⇒ ⇒ **分诊顺序 = ① → ② → ③**（先排除「是 IP 自己的问题」）⇒ ⇒ 责任矩阵随 **P3** 的四门清单实施时补
  （P1 只交付判据资产 ⇒ 不承担门执行职责 ⇒ ⇒ 该矩阵**不属 P1 出口**）。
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
| 13 | N/A 里「结构体端口 IP ⇒ 可能出不了层次化产物」是**错的 N/A 理由**（现役 stream IP 就用结构体端口且成层发射成功）⇒ 会误豁免真形态 | **必须先解决** | **采（⚠️ 第 2 轮订正：第 1 轮处置表**声称**已改写 §范围，但正文**缺**该段 ⇒ 本轮才真正写入）**：§范围 In Scope 新增「**G3 的 N/A 规则**」表（5 条：接口类型 ∈ 白名单外 ⇒ 发射器 `ok=false` ⇒ G3 N/A + 登记 + 回填条件 · 全 inline ⇒ 退化 · `ch_mem` 跨模块（R5 拒绝）· 无独立 SoC 层（**G2 only**）· `a1_exposure=no` ⇒ **端口表仍要**）⇒ 每条带 `reason` + `return_condition` ⇒ ⇒ **不再**用「结构体端口」当理由）|
| 14 | 「成本闸门」的分类不可机判（交给人判 = 自证）| **必须先解决** | **采**：§范围「成本闸门 = 机械分类器」+ §What Changes 第 3 条（路径 glob → 门 · 未命中 ⇒ 全量 · fail-closed · 输出进登记行）|
| 15 | Capabilities 段的落点不存在（spec 无纪律段）| **必须先解决** | **采（⚠️ 第 2 轮补落）**：§Capabilities「落点订正」（纪律落 `.rddf/checks/stream-soc-integration-gates.md` + `docs/developer_guide/` · spec 只在 P2 获批后动）⇒ ⇒ **第 2 轮补**：该文件原**不在**「四件事」与任何 AC 里 ⇒ ⇒ 现已登记为 **四件事 ① 的组成部分 + AC ⑩**（「门定义文件 MUST 被创建」）⇒ ⇒ 落点不再指向**没人建的文件**）|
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
| — | **缺失 AC · verilator 口径**（与 R1 兼容 + `MULTIDRIVEN` 语义误用 + UNDRIVEN 宽松面）| **必须先解决** | **采**：§架构依据「口径纪律」三条（删 MULTIDRIVEN 误用 · 独立 lint 调用 · 登记 UNDRIVEN 宽松面）⇒ ⚠️ **P1 实测后** flag 组合订正为 `-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志（原「`-Werror-`」写法被实测证伪，见 §架构依据④）|
| — | **缺失 AC · 新检查的登记义务**（投毒 / ci.yml / guard-reachability / runtime_budget）| **必须先解决** | **采**：§Acceptance「新检查的登记义务齐」条 |
| — | **缺失 AC · N/A 的载体与机器判据**（tsv **没有** `return_condition` 列）| **必须先解决** | **采**：§范围 In Scope 第 1 条 ③ + §What Changes 第 4 条 + §Acceptance「N/A 载体与守恒」条 |
| — | **缺失 AC · G3 的墙钟预算**（冷 Verilator 编译）| **必须先解决** | **采**：§Impact 风险 ④⑤ + §Acceptance「产品面投毒（先测后写）」条（登记增量墙钟）|
| — | **缺失 AC · 手推期望表的出处**（谁写 / 谁审 / 防「改期望表把门弄绿」）| 可后置 | **部分采**：本轮**只**复用 R8′ 的既有机制（RV32I 一条）⇒ ⇒ 「谁审」留待扩面时随 R8′ 扩面一并定义（**不**新建目录 ⇒ ⇒ 不产生第二个真相源）|
| — | **缺失 AC · 红了归谁修** | 可后置 | **部分采（⚠️ 第 2 轮补落）**：第 1 轮处置表**声称**「§Impact 风险条已给 IP / wrapper / 发射层三分」⇒ 实际**没有**那一段 ⇒ ⇒ **第 2 轮已在 §Impact 补上「红了归谁修」节**（分诊顺序 = IP → wrapper → 发射层 + 发射层必跑 G4）⇒ ⇒ 责任矩阵（谁在什么面负责改）随 P1 实施时补 |
| — | **边界 · 零消费者设计 / consumer 名两形态不同 / 同名网多 module / 表达式与拼接 / `unnamed_input_N` 编号不稳定 / 同 IP 多实例 / 全 inline / IP 自身是根 / `ch_mem` 两种形态 / 投毒与 lint 抢红 / `generated=no` 行**（11 条）| **必须先解决** | **采**：新增 §边界情况 B1–B11（逐条处置）⇒ 其中 B8（G3 **不**随 G2 一起 N/A）与 B5（**不得硬编码 `_1`**）为草稿原有口径的**实质修正** |
| — | **建议 11 · fanout fixture 的 ⑥「两个根输出的手推行为」**与「多消费者扇出」是两个判别点 | 可后置 | **采**：§Acceptance 第 2 条 ⑥ 标「**独立小步**」⇒ 不塞进同一 TEST_CASE（失败定位更难）|
| — | **建议 12 · 删 G1** | 可后置 | **采**：同 #18 ⇒ 改为「引用既有护栏 + 锚点」|
| — | **建议 1 · 字面数字订正**（「19 条」vs A1 文档的「18 条」· `ctest -L base（270）`· 「9 用例 / 414 断言」）| **必须先解决** | **采**：§架构依据第 ③ 条改「**逐条差集 = 19 条**」+ 注明「**计数不是判据**」⇒ ⇒ **A1 草稿的「18 条」同步订正**（planner 侧同批）· roadmap 的两个字面数字改为「**引用 AGENTS.md 锚点**」⇒ ⇒ 本提案**不再出现**字面计数（除规模说明）|

> ⚠️ **第 1 轮之后的待办（**如实登记 · 不预写已处置**）**：
> ① 第 1 轮修订**改动幅度 ≥ 1/3** ⇒ 按 planner 的审查配对，**需 metis 第 2 轮复核** ⇒ ⇒
>    **第 1 轮时**本 improvement 的 metis 预算 1/1 已用 ⇒ ⇒ **用户已于 2026-12-13 批准追加** ⇒ ⇒ **第 2 轮已执行**
>    （处置表见下节）。
> ② §范围 In Scope 第 1 条的**四件事**尚未实施（P1 · builder）⇒ ⇒ 本提案的 `evidence:` 保持 `unmeasured`
>    （**未实测就是诚实值**）。

### metis 第 2 轮处置记录（2026-12-13 · **用户批准追加预算 1/1 → 2/2**）

> ⚠️ **第 2 轮最重要的产出 = 抓出「第 1 轮处置表里的三处过度声称」**：
> 处置表写着「**采** ⇒ 已改写 §范围 N/A」/「**采** ⇒ 纪律落 `.rddf/checks/…`」/「**部分采** ⇒ §Impact 已给三分」，
> 而**正文里根本没有对应文字** ⇒ ⇒ **处置表 ≠ 已落** ⇒ ⇒ 本轮三处**全部补进正文**并订正了处置表的措辞。
> ⇒ ⇒ 教训（已写进 §What Changes 的纪律）：**「采」必须能指到正文的一行**。

#### ① 第 1 轮 finding 的逐条闭合性复核（metis 自评 + 本轮复核）

| # | 第 1 轮 finding | 闭合状态 | 本轮处置（落点）|
|---|---|---|---|
| 1 | 门不必重 · 真问题是「当场能变红的机械动作」| 闭而不到位 | 采：四件事 + G3a 秒级（§范围）· **缺口**：`-Wwarn-` 字面矛盾 ⇒ **本轮统一为 `-Werror-`**（§架构依据 ④）+ 新增 **AC ① flag 探针**（退出码见证）|
| 2 | P1 独立于 P2 | 闭而不到位 | 采：§范围 Out Scope ③ + **AC 末节「非 P1 验收项」**（把两条移出勾选列 ⇒ 不再自相矛盾）|
| 3 | 判据从脚本出 + `--self-test` | 闭而不到位 | 采：§范围「G3 的可机判定义」⇒ 落既有脚本新字母 + `scripts/lib/*.py` ⇒ **缺口**：产品规模期望集无载体 ⇒ **本轮定案**：落在既有 `examples-rtl-expectations.md` 对应产品节（与 R8′ 同源 ⇒ 不新建第二真相源）|
| 4 | 人口为零 ⇒ 写明受益者 | 已闭合（加限定）| 采：§2.2 ⇒ **本轮加限定**「**按当前表**」（B16：6/10 行仍 `verified=todo` ⇒ 「人口为零」未被核）|
| 5 | 「一个 IP 接入」的判定物 | 已闭合（过窄已修）| 采：§范围 In Scope ⇒ **本轮修**：② 由「新增 `ch_module`」放宽为「新增挂载（inline / layered / root 三种 `mount_kind`）」|
| 6 | G2 的「部分装配」口径 | 已闭合（defer）| 部分采：G2 留在 P3 ⇒ 本轮把它移出 P1 勾选列（**非 P1 验收项**）⇒ 避免「defer 了却要逐条可查」|
| 7 | A1 已收口 | 已闭合 | —— |
| 8 | G3 与 G4 重叠 | 已闭合 | —— |
| 9 | 驱动守恒的对象如何识别 | 闭而不到位 | 采：模块作用域 + 唯一 module 断言 + 不用 `signal_map` ⇒ **缺口**：期望条数载体 ⇒ **本轮定案**（见 #3）|
| 10 | RHS 规范化未定 | 闭而不到位 | 采：叶网标识符集合 + 表达式/拼接响亮拒绝 ⇒ **缺口**：fixture 与脚本两套口径（B21）⇒ **本轮写入 AC ⑤**（两侧口径必须一致）|
| 11 | 两形态命名同源未验证 | 闭而不到位 | 采：每个 consumer 两侧都出现 + 名缺失即红 ⇒ **缺口**：B2 只有禁令无回退规则 ⇒ **本轮记为 AC ⑤ 的验收项**（规则本体留待 P1 实施时写进门定义文件）|
| 12 | 端口表期望无权威载体 | 已闭合 | 采：不建第二真相源 + 复用 R8′ |
| 13 | 「结构体端口 ⇒ 出不了层次化产物」是错的 N/A 理由 | **未闭合 → 本轮补落** | 采：§范围 In Scope 新增「**G3 的 N/A 规则**」表（5 条 + `reason`/`return_condition`）⇒ 并订正处置表措辞 |
| 14 | 成本闸门不可机判 | 闭而不到位 | 采：机械分类器 + fail-closed ⇒ **缺口 a**：`--name-only` 看不见内容级判据 ⇒ **本轮拆「通道 A 路径 / 通道 B 内容」**；**缺口 b**：「输出 MUST 进登记行」无强制点 ⇒ **本轮 AC ⑧ 明写** + 显式 docs-only 豁免（B14）|
| 15 | Capabilities 落点不存在 | **未闭合 → 本轮补落** | 采：§Capabilities「落点订正」+ **四件事 ① + AC ⑩**（该文件 MUST 被创建）|
| 16 | G1「手推」列在机械可判列 | 已闭合（措辞弱）| 采：roadmap 表已改（手推属期望值来源）|
| 17 | 6 个机制解 1 类缺陷 ⇒ 删减 | 已闭合（数量已对齐）| 采：四件事 ⇒ **本轮**：In Scope 的条目数与「四件事」**逐条对齐**（G3 可机判定义 / 拆两级 / 判定物 **并入**四件事各自的验收行 ⇒ 不再并列成新条目）|
| 18 | G1 是既有义务重述 | 已闭合 | 采：引用既有护栏 + 锚点 |
| 19 | 新建 `scripts/` = 重复 + 登记成本 | **未闭合（自相矛盾）→ 本轮消除** | 采：**删除** `verify_stream_ip_inventory.sh` 这一新建项 ⇒ 列守恒**并入**既有脚本的新字母 ⇒ 与 Out Scope「不新建入口」一致（**本轮的三方矛盾已消**）|
| 20 | 每产品手推表 = 第二真相源 | 闭而不到位 | 采：不新建 + 复用 R8′/期望源节 ⇒ 与 #3/#9 同源 ⇒ **本轮定案**（一处口径）|
| 21 | 变异集 = A1 的 AC⑥ 复制 | 闭而不到位 | 采：逐条件投 ⇒ **缺口**：缺变异纪律 ⇒ **本轮写入 What Changes 5 + AC ⑥**（编译成功 / 期望红因先测后写 / 全量重建复绿 / 无效变异如实登记）|
| 22 | `drop_dtcm_wvalid` 符号未核实 + 「恰好 4 红」是推测 | 闭而不到位 | 采：先测后写 + 符号从产物生成 ⇒ **缺口**：未钉「投在哪一行」（B19）+ 抢红（B10/B17）⇒ **本轮写入 AC ⑦** |
| 额外·分类器 AC | 机械分类器 + fail-closed | 已闭合 | 采：AC ⑧（+ 两条通道 + docs 豁免）|
| 额外·空集 fail-closed | 两侧都空 ⇒ 恒真 | 已闭合 | 采：AC ⑤ + B1/B2 |
| 额外·多重集 | 重复 `assign` 在 set 语义下不可见 | 已闭合 | 采：AC ⑤ ③ |
| 额外·verilator 口径 | 与 R1 兼容 + `MULTIDRIVEN` 误用 + UNDRIVEN 宽松面 | 闭而不到位 | 采：§架构依据 ①②③ ⇒ **本轮补 ④**（`-Werror-` 统一 + 退出码见证 AC ①）|
| 额外·新检查登记义务 | 投毒 / ci.yml / guard-reachability / runtime_budget | 闭而不到位（载体错位）| 采：AC ⑩ ⇒ **本轮订正载体**：`guard-reachability` 是**脚本级**、`runtime_budget` 是 **ctest 级** ⇒ ⇒ 对「既有脚本新增检查字母」二者**都管不到** ⇒ ⇒ 真正义务 = **脚本头注释 + `--self-test` 计数（21→22）+ CI step 的 `timeout-minutes` 余量**|
| 额外·N/A 载体 | `reason` 列不存在 + guard 不存在 | **未闭合 → 本轮补落** | 采：AC ⑨（`reason` + `return_condition` 两列 + 列声明对齐 + **守恒并入既有脚本**）⇒ ⇒ 并加「`verified=todo` 行 MUST 带 `return_condition`」（B16）|
| 额外·G3 墙钟预算 | 冷 Verilator 编译 | 闭而不到位 | 采：AC ⑦（登记增量墙钟 + **CI step 余量 ≥ 实测增量**）|
| 额外·手推期望表出处 | 谁写 / 谁审 / 防「改期望表把门弄绿」| 闭而不到位 | 部分采：复用既有期望源节 + R8′ 机制 ⇒ 「谁审」随扩面一并定义（**不新建目录** ⇒ 不产生第二真相源）|
| 额外·红了归谁修 | 归属面 | **未闭合 → 本轮补落** | 采：§Impact 新增「红了归谁修」节（IP → wrapper → 发射层 + 发射层必跑 G4）|
| 额外·边界 B1–B11 | 11 条边界 | 已闭合 | 采：§边界情况 B1–B11 ⇒ **本轮补 B12–B21**（metis 第 2 轮新增 10 条）|
| 额外·建议 11（⑥ 独立小步）| 两个判别点别塞一个用例 | 闭而不到位 | 采：AC ⑤ ⑥ 标「独立小步」⇒ **本轮**：仍**留在** P1 的 AC 内（⇒ 不再是「后置 ⇒ 永远勾不上」）|
| 额外·建议 12（删 G1）| 引用既有护栏 | 已闭合 | 采 |
| 额外·建议 1（字面数字）| 18/19 条 · `ctest` 锚点 · 「6 项中的 5 项」| 已闭合 | 采：19 条 + 引用 AGENTS.md 锚点 ⇒ **本轮**：A1 fixture 的覆盖数订正为 **4/6**（缺 ② 与 ⑥）· 同族计数（「结构级 6 项」/「28 断言」）**一并去数字**（改为「A1 已落的结构级 fixture + 逐拍 fixture」⇒ 不写计数）|

#### ② 修订**新引入**的问题（metis 第 2 轮 · 按必须修的先后）

| # | 问题 | 优先级 | 处置（落点）|
|---|---|---|---|
| N1 | `-Wwarn-UNDRIVEN`（照抄即**恒绿**）与 `-Werror-` 口径矛盾 | **P0** | **采**：§架构依据 ④（口径统一）+ **AC ① flag 探针**（退出码见证）|
| N2 | `--name-only` 与内容级判据结构性不相容 | **P0** | **采**：§范围「成本闸门」拆**通道 A / 通道 B** + **AC ⑧** |
| N3 | 新 guard / 不新建入口 / 新 guard 要 `--self-test` 三方矛盾 | **P0** | **采**：**删除**新建 guard ⇒ 列守恒并入既有脚本 ⇒ **AC ⑨** + Out Scope 一致 |
| N4 | 两条非 P1 出口的项混在勾选列（含一条**恒真**的假 AC）| **P0** | **采**：移出勾选列 ⇒ **§Acceptance 末「非 P1 验收项」表**（逐 IP 接入 = P3 · 交付门 = P2）|
| N5 | #13 的 N/A 规则正文缺失（处置表声称已落）| **P0** | **采**：§范围 In Scope 新增「**G3 的 N/A 规则**」表（5 条）+ 订正处置表措辞 |
| N6 | `.rddf/checks/stream-soc-integration-gates.md` 落在**没人建的文件**上 | **P0** | **采**：登记为**四件事 ① 的组成部分 + AC ⑩**（MUST 被创建）|
| N7 | 产品规模期望集无载体（与「不建第二真相源」相撞）| P1 | **采**：定案落在既有 `examples-rtl-expectations.md` 对应产品节（与 R8′ 同源）|
| N8 | 缺「A1 形态直投毒 + 存量基线 + `lint_off UNDRIVEN` 禁令」⇒ 「这个门抓得住 A1」**无机械证据** | P1 | **采**：**AC ③**（存量基线 + `lint_off` 禁令）+ **AC ④**（A1 形态直投毒）|
| N9 | tsv schema：`reason` 列 + 列数/列序 + `todo` 绑定 | P1 | **采**：**AC ⑨**（两列 + 声明对齐 + `verified=todo` 也绑 `return_condition`）|
| N10 | 「6 项中的 5 项」与同族计数过时 | P1 | **采**：订正为 **4/6** + 同族计数**去数字** |
| N11 | 门作用面（`kind=soc` 在不在门内）| P1 | **采**：**AC ②** 明写作用面 = `kind ∈ {hier, soc}`（与 ⑧′ 同口径）+ **B15** |
| N12 | AC ① 与 B5 冲突（硬编码 `_1`）| P1 | **采**：**AC ⑤ ①** 改为「至少一个匹配 `unnamed_input` 且至少一个匹配 `unnamed_input_[0-9]+`」|
| N13 | 变异纪律缺「编译成功 / 全量重建 / 无效变异登记」| P2 | **采**：§What Changes 5 + **AC ⑥** |
| N14 | 新检查在 `--self-test` 里抢既有 21 条投毒的红因 | P2 | **采**：§What Changes 6 + **AC ⑦**（排在既有 21 条之后 + 复核期望关键词 + 首测在 mini 行）|
| N15 | roadmap 侧一致性（行号锚点已失效 / 「本批新起草」/ 「手推」措辞）| P2 | **采**：roadmap 同步（符号锚点 `landing_by_driver` / 抑制段 · metis 状态 · 措辞）|
| N16 | 减法：提案不复制四门表（只留 roadmap 指针）| P2 | **采（已成立）**：提案只保留「四门 = P3 叙述性清单」一句 ⇒ 四门表**仅存于 roadmap** ⇒ 避免读者按四门实施 |

> ⚠️ **本轮之后的待办（**如实登记 · 不预写已处置**）**：
> ① **审查预算 2/2 已用** ⇒ ⇒ 本次修订**不再追加第 3 轮 metis** ⇒ ⇒ 故本稿**保持 `draft`**；
>    ⇒ ⇒ 收口判据 = ① 本节逐条应答（**每条都指到正文的一行**）② §Acceptance 的 10 条 P1 出口判据**可机判**
>    ③ **P1 实施时由门判据自证**（护栏 + fixture + 投毒）⇒ ⇒ 而非「再审一轮」。
> ② §范围 In Scope 的**四件事**尚未实施（P1 · builder）⇒ ⇒ 本提案的 `evidence:` 保持 `unmeasured`。
> ③ **P1 的实施需要一次 builder 回合**（四件事 + 10 条 AC）⇒ ⇒ 归属见 roadmap 的 P1 行。

---

## P1 实施回填（2026-12-13 · builder · 已 push）

> ⚠️ **上面两处「待办」是当时的快照** —— **保留原文不改写**（metis 处置表是记录，不是现状）。
> ⇒ ⇒ **现状**：§范围 In Scope 的四件事**已实施并验收**
> （`a03eb5f1` 护栏 + 登记面 · `26846bb3` fixture）⇒ ⇒ AC ①–⑩ **全部勾选**（每条附证据）。
> ⇒ ⇒ frontmatter：`evidence:` 由 `unmeasured` → `probe:scripts/verify_examples_rtl_sim.sh`；
> `状态:` 由 `draft` → `partial`（残余 = P2 交付门 + P3 三项，见 frontmatter `残余:`）。
> ⇒ ⇒ **验收实测**：`ctest -L base` **270/270** · `run_all_ported_tests` **32/32** ·
> `verify_examples_rtl_sim.sh --self-test` **24 条投毒全红 + 2 条必绿 + 还原复绿** ·
> 全量门 **24 项 PASS** · `verify_hierarchical_rtl.sh` **R1–R9 PASS** ·
> `verify_guard_reachability` / `verify_docs_links` / `verify_improvement_index` /
> `verify_improvement_status_truth` / `verify_ledger_evidence` / `verify_test_counts` /
> `verify_examples_rtl_sim_coverage` / `verify_example_test_wiring` 全 PASS。
> ⚠️ **P1 实施时订正的一条事实**：第 2 轮把 `-Werror-UNDRIVEN` 写成正确用法 —— 实测（5.048）**相反**
> （`-Wwarn-` 才报 · `-Werror-` **抑制**）⇒ ⇒ 全稿已按 §架构依据④ 订正，AC ① 即该语义的**永久见证**（⑩-a 探针）。
> ⚠️ **仍未决**：**P2**（层次化形态升为交付硬门 · 待用户 / architect 批准）
> ⇒ ⇒ 本提案**不**因 P1 完成而转终态。

---

## P2 / P3 / P4 收口回填（2026-12-15 · planner）

> ⚠️ 上节末「仍未决：P2」是 2026-12-13 P1 回填时的快照；现状如下。

- ✅ **P2 交付门**：2026-12-13 **ADR-089** Accepted + 落地 change `hier-delivery-evidence-2026-12` 已归档。
- ✅ **P3 三项**：① 逐 IP 接入登记（人口为零已核 2026-12-14）· ② 四门责任矩阵
  （`.rddf/checks/stream-soc-integration-gates.md`）· ③ A1 fixture 第二根输出（`cae5a339`）。
- ✅ **P4**：2026-12-15 用户裁定**维持 ADR-088 D2 并行轨**（不替换 legacy）；前置条件清单
  （`.rddf/roadmap/stream-soc-integration-track-2026-12.md` §7）**长期备查**；
  决策记录 `.rddf/reviews/p4-legacy-replacement-decision-2026-12-15.md`（`3888280f`）。
- **状态**：`implemented`；残余仅「首次真实 stream IP 接入」未来义务
  （触发时按 `.rddf/checks/stream-ip-inventory.tsv` 加行）。

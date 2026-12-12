# stream 产品线 · SoC 集成轨道规划（逐 IP 增量验收）

> **角色**：planner · **日期**：2026-12-12 · **触发**：change `stream-interface-hw-and-soc-2026-12`
> 归档后的 A1 缺陷实测（层次化形态「父侧 inline 输入整类连接缺失 19 条」）。
> **关联**：`openspec/specs/stream-bus-product-line/spec.md`（5 条 Requirement）·
> `docs/architecture/stream-bus-product-line-design.md`（设计权威）· ADR-088（产品线决策）·
> `.rddf/improvements/stream-soc-integration-gate-2026-12.md`（本轨道的**提案**）·
> `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md`（A1 裁决与实测全链）。

---

## 1. 为什么改轨道（教训驱动，非偏好）

A1 缺陷的三条实测事实，**共同否定了「先建完所有 IP 的 stream 接口版本、各自单测通过，再组装 SoC」**：

| 事实 | 证据 | 推论 |
|---|---|---|
| ① **IP 级单测全绿**，缺陷仍在 | `StreamMiniIc`（引擎 wrapper）的 IP 级判据（`tests/test_full_adapter_fields.cpp` 等）全绿，而缺陷出在 **mini 变体的 SoC 装配**（`dcache`/`dslave` inline × `ic` 成层 ⇒ 跨层连接）| ⇒ **「IP 单测通过」对装配类缺陷结构性失明** |
| ② 缺陷**只在层次化形态**暴露 | 同设计 **扁平 = `checks=8 fails=0`** · **层次化 = `checks=8 fails=4`** | ⇒ ⇒ 若 IP 单测只跑扁平/解释器，**整类层次化缺陷一路潜伏**（本次潜伏到归档之后）|
| ③ 缺陷是**整类**而非单点 | 「layered `ch_out` → 父侧 inline `ch_in`」**19 条**全部缺失（`hierarchy_verilog.cpp:976-990` + `:1302-1333` + `:1553-1582` 三段组合）| ⇒ ⇒ 单点验收会漏「整类」；必须按 **(LHS,RHS) 集合差**判，不按计数 |

⇒ ⇒ **轨道改为：每个 IP 接入 SoC 时逐个过固定门（vertical slice）**，而不是「全建完 → 一次组装」。
⇒ ⇒ 但**「每个 IP 先有 stream 接口版本 + 双后端单测」这一步仍然必要**（它保证接口契约正确）⇒
⇒ ⇒ 改的是**验收时机与门集合**，不是**放弃前置**。

## 2. 四道门（每个 IP 接入时逐个满足）

| 门 | 内容 | 判据形态（机械可判） | 挡什么 |
|---|---|---|---|
| **G1 · IP 级** | 该 IP 的 **stream 接口版本** + **双后端**单测 | 判据**手推**（禁抄仿真）· 双后端 parity（`DUAL_BACKEND_PARITY_*` 锚点守恒）· 新增/改动 parity 源 ⇒ 同步 `DUAL_BACKEND_PARITY_PAIRS` / `TOTAL` | 接口契约错 · 同构缺陷 |
| **G2 · 装配级** | 该 IP 接入后的 **SoC 级端到端** | `examples/stream-full-soc/tests/test_stream_full_diff.cpp` 等的**终值等式**（store/writeback 逐值）· `RESULT: checks=N fails=0` | 接线语义错 · 响应错配 |
| **G3 · 产物面 · 两形态** | **扁平与层次化都验** | ① **驱动守恒**：每个父层 inline input **恰好一个**驱动（不限 RHS 的 LHS 扫描）② **边集守恒**：两形态的 `(consumer, producer)` **集合差双向为空**（`unnamed_input` **与** `unnamed_input_N` 都要覆盖）③ **顶层端口表 == 手推期望集** ④ **回归对照**：legacy mini hier `checks=24 fails=0` · stream full hier 17 module `8/0` | **A1 这一类**（只在层次化暴露）|
| **G4 · 存量零回归** | 共享发射层被触碰时的存量线 | `ctest -L base`（270）· `bash scripts/verify_hierarchical_rtl.sh`（R1–R8）· `tests/test_hierarchy_equivalence.cpp`（9 用例 / 414 断言）· `bash scripts/verify_examples_rtl_sim.sh` | 改坏存量 |

### 2.1 成本闸门（**防止门被绕过**）

G3/G4 全量很贵 ⇒ ⇒ 明确**触发条件**，否则门会因太贵而被跳过 ⇒ 门形同虚设：

| 变更面 | 必跑 |
|---|---|
| 只改 IP 内部逻辑（不改 `__io` / 接线 / 发射层）| G1 + G2 |
| 改 IP 的 `__io` / 接线 / **任何跨层连接形态** | G1 + G2 + **G3 全量**（两形态产物面）|
| 改**共享发射层**（`src/hierarchy_analysis.cpp` / `src/hierarchy_verilog.cpp` / `src/codegen_verilog.cpp`）| **G3 + G4 全量**（含 legacy mini / legacy full / stream full 三条层次化回归）|

⇒ ⇒ **G3 的「集合差」判据一旦落地为脚本 ⇒ 日常增量只跑受影响子集**（成本可控 ⇒ 门才守得住）。

## 3. 阶段划分（每阶段的出口判据都机械可判）

| 阶段 | 内容 | 出口判据 | 归属 |
|---|---|---|---|
| **P0**（**先做**）| **A1 实施**：修法①（条件化豁免跨模块 `assign` 抑制）+ 永久 fixture + 两类反向自证 + 收口 | fixture 绿 · mini 两形态 `8/0` · 端口表 53 · `REGISTERED_HIER` 3→4 · 台账 id=28 转 `已收口` | builder |
| **P-IP**（**前置**）| **挂载点匹配清单**（stream **拓扑**驱动 · 非目录驱动）：以引擎的**腿**为单位（`m0`/`m1`/…/`axil`）⇒ 列出每腿的挂载 IP + 其端口面 ⇒ 判定 **直连 / 薄 wrapper / 需新增适配** ⇒ ⇒ 产出 `.rddf/checks/stream-ip-inventory.tsv`（机器可读 · 列：腿 · 挂载 IP · 端口面 · 匹配判定 · 结论 · `return_condition`）⇒ ⇒ **它同时就是「哪些 IP 该有 stream 接口版本」的答案载体**。⚠️ **不普遍做 stream 版 IP** —— `FullMasterPorts`/`FullSlavePorts` 的成员**就是普通 `ch_in`/`ch_out`** ⇒ **同名同类型即可直连**（实证：mini 线 `dslave`（AXI 从口）↔ `ic.s0`（`FullSlavePorts`）**直连**）⇒ ⇒ 只有**端口面不匹配**者才需**薄 wrapper**（ADR-088 D4 · 不改 IP 本体）⇒ ⇒ **`include/cpu/**`（cache / pipeline）明确不做**（核内结构 · ADR-086 D1 / ADR-087 并行轨边界）| planner | 清单 tsv 齐备（每挂载点有结论 + `return_condition`）· `include/cpu/**` 零 stream 版 IP（登记理由）|
| **P1** | **把 G3 落成护栏**：① `tests/test_hierarchy_verilog.cpp` 的 fanout fixture（复用 `MixLeaf` 作 producer + 双输入 inline consumer，覆盖 `unnamed_input` 与 `unnamed_input_1` + 多消费者扇出 + 单连接不变式）② 产品面投毒 `drop_dtcm_wvalid`（只删一条 ⇒ 转同一组 4/8）③ 驱动守恒 / 边集集合差脚本 | fixture 红绿双向自证 · 投毒必红 · 护栏脚本 PASS | builder |
| **P2** | **交付门变更**（**(b) 层 · 待批准**）：把「产品线层次化形态**必须两形态全绿**」写入验收口径 | **用户 / architect 批准**后落（⚠️ 未批准前**不得**当既成事实引用）| architect / 用户 |
| **P3** | **逐 IP 接入**：每个 stream 化 IP 走 G1→G4 ⇒ 接入完成即登记（`kind=target` / `kind=hier` 行 + 期望源节 + 锚点）| 每 IP 的四门判据全绿 + 登记完备 | planner → builder（逐 IP）|
| **P4** | **SoC 级收口**：stream 版 SoC 的顶层端口面 / 行为面判据 + legacy 替换前置条件评估 | stream SoC 两形态全绿 · 替换前置条件清单 | planner → builder |

## 4. 与已登记提案的关系

| 提案 | 轨道位置 | 状态 |
|---|---|---|
| `hier-struct-port-member-direction-2026-12`（A1）| **P0**（本次缺陷本体）| 机制已闭合（§2.8）· 待实施 |
| `stream-dma-boot-program-diff-2026-12`（A2）| **P2**（DMA boot 链的同程序差分 · 载体在 `stream-full` 线 ⇒ 与 A1 **无耦合**）| draft · 可并行 |
| `stream-wrapper-incremental-hooks-2026-12`（A3）| **P2**（封装三钩子 D6 用例）| draft · 可并行 |
| `stream-soc-integration-gate-2026-12`（**本轨道的提案**）| **P1 + P3**（把四道门落成护栏 + 逐 IP 增量验收）| **本批新起草** |

⚠️ **A2 / A3 与 A1 的唯一耦合**：若 A1 修复触碰**共享发射层** ⇒ full 线层次化回归必须一起跑（G4）⇒ 已在 A1 的风险项登记。

## 5. 本规划**不做**的事

- ❌ 不改任何已签批 ADR 的决策（契约已覆盖本次缺陷 ⇒ **无需新 ADR**）。
- ❌ 不新增 capability（共享发射语义归 `rtl-hierarchical-output` · 产品装配归 `stream-bus-product-line`）。
- ❌ 不把「交付门变更」当作既成事实（**待批准**，见 P2）。
- ❌ 不承诺「全 IP 建完再组装」或「边建边接」中的任何一方为**唯一**正确 —— ⇒ **本规划取「逐 IP 增量验收 + 固定门 + 成本闸门」**，两条极端都规避。

## 6. 风险

| 风险 | 缓解 |
|---|---|
| G3 成本过高 ⇒ 门被绕过 | **成本闸门**（§2.1）+ 判据落成脚本后日常跑子集 |
| 「整类」结论再次靠计数得出 | 判据一律用 **(LHS,RHS) 集合差** + 过滤口径覆盖**无编号**信号 |
| 逐 IP 接入 ⇒ 接口不兼容问题推迟到最后一处 | 每 IP 接入即过 G1（接口契约）+ G2（装配级）⇒ 不兼容当场暴露 |
| **普遍做 stream 版 IP** ⇒ 造出无人使用的接口面（Zero-Debt 禁止）⇒ 成本与维护面双增 | **P-IP 先出匹配清单** ⇒ 只对**端口面不匹配**的挂载点做薄 wrapper ⇒ ⇒ 清单本身即「谁需要」的答案 |
| 层次化形态长期 PARTIAL ⇒ 能力差距扩大 | **P2 的交付门变更**（待批准）+ P1 把 G3 落成护栏 ⇒ 形态缺口**可见且可回归** |

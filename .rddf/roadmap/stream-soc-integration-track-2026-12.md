# stream 产品线 · SoC 集成轨道规划（逐 IP 增量验收）

> **角色**：planner · **日期**：2026-12-12 · **触发**：change `stream-interface-hw-and-soc-2026-12`
> 归档后的 A1 缺陷实测（层次化形态「父侧 inline 输入整类连接缺失 19 条」）。
> **2026-12-15 更新**：P-IP / P1 / P2 / P3 已收口（P3 仅余「首次真实接入」未来义务）；
> **P4 已关闭**：用户裁定维持 ADR-088 D2 并行轨（不替换 legacy · §7），清单长期备查。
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
| ③ 缺陷是**整类**而非单点 | 「layered `ch_out` → 父侧 inline `ch_in`」**19 条**全部缺失（落点三段：`src/hierarchy_verilog.cpp` 的**父侧落点网改接**（`landing_by_driver` 索引登记处）+ **跨 module 驱动 `assign` 抑制**（抑制段 · 豁免三条条件）+ **合成端口承载解析**）⇒ ⚠️ **符号锚点，非行号**（行号随 A1 提交失效）⇒ ⇒ ⇒ | ⇒ ⇒ 单点验收会漏「整类」；必须按 **(LHS,RHS) 集合差**判，不按计数 |

⇒ ⇒ **轨道改为：每个 IP 接入 SoC 时逐个过固定门（vertical slice）**，而不是「全建完 → 一次组装」。
⇒ ⇒ 但**「每个 IP 先有 stream 接口版本 + 双后端单测」这一步仍然必要**（它保证接口契约正确）⇒
⇒ ⇒ 改的是**验收时机与门集合**，不是**放弃前置**。

> ⚠️ **2026-12-13 订正（上表三条事实的「当前态」）**：三条**触发事实**本身不变（它们是本轨道改制的**理由**，保留原文），
> 但 **A1 已于 2026-12-13 实施并收口**（修复 `82fc96d4` · 收口 `2e7bc5d9` · 台账 id=28 转「已收口」）
> ⇒ ⇒ **当前态**：mini 变体层次化产物 = `checks=8 fails=0`（修复前 4/8）· 整类缺失的 **19 条**已补齐（与 M19 手工补线**逐字相同**）
> ⇒ ⇒ ⇒ 本轨道现存的价值 = **把这次教训固化成制度**（四门 + 成本闸门 + 逐 IP 增量），而非「修那个 bug」。

## 2. 四道门（每个 IP 接入时逐个满足）

> ⚠️ **2026-12-13 · metis 第 1 轮订正（三处）**：
> ① **G1 的「手推」不属于机械判据** ⇒ 移出本列（手推属**期望值来源**登记）⇒ G1 改为「**引用既有护栏**」
> （`verify_dual_backend_parity.sh` + `DUAL_BACKEND_PARITY_*` 锚点）⇒ **不新建口径**。
> ② **G3 与 G4 原本重叠**（G3 ④ 就是 G4 的内容）⇒ ⇒ **G3 = 形态判据**（静态 · 两形态产物面）·
> **G4 = 跑存量**（零回归）⇒ 两者的分界 = 「**判形态**」vs「**跑存量**」。
> ③ **本表不再写字面数字**（测试数 / 断言数 / 端口数）⇒ ⇒ 一律**引用 `AGENTS.md` 的 CI 锚点**
> （`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*`）⇒ ⇒ 数字漂移不再靠人同步。
> ④ **G3 拆两级**（G3a 静态 · 秒级 ⇒ 常跑 / G3b 两形态 TB 跑 ⇒ 只在改跨层形态/发射层时跑）⇒
> ⇒ 见提案 `stream-soc-integration-gate-2026-12` §范围。

| 门 | 内容 | 判据形态（机械可判） | 挡什么 |
|---|---|---|---|
| **G1 · IP 级** | 该 IP 的 **stream 接口版本** + **双后端**单测 | **引用既有护栏**：双后端 parity（`DUAL_BACKEND_PARITY_*` 锚点守恒）· 新增/改动 parity 源 ⇒ 同步 `DUAL_BACKEND_PARITY_PAIRS` / `TOTAL` | 接口契约错 · 同构缺陷 |
| **G2 · 装配级** | 该 IP 接入后的 **SoC 级端到端** | `examples/stream-full-soc/tests/test_stream_full_diff.cpp` 等的**终值等式**（store/writeback 逐值）· `RESULT: checks=N fails=0` | 接线语义错 · 响应错配 |
| **G3 · 产物面 · 两形态** | **扁平与层次化都验**（⚠️ = **形态判据**，不含跑存量 ⇒ 存量归 G4）| ① **驱动守恒**：每个父层 inline input **恰好一个**驱动（**多重集计数** ⇒ 重复 `assign` 可见）② **边集守恒**：两形态的 `(consumer, producer)` **集合差双向为空**（`unnamed_input` **与** `unnamed_input_N` 都要覆盖）**且两侧非空 + 每个 consumer 两侧都出现**（空集即红）③ **顶层端口表 == 手推期望集**（**复用 R8′ 的既有手推机制**按期扩面 ⇒ 不新建第二真相源）④ **产品级零驱动**：`verilator --lint-only -Wno-fatal -Wwarn-UNDRIVEN` + **扫日志** ⇒ 零「未登记」`UNDRIVEN`（⚠️ 独立于 R1 的调用 ⇒ R1/R1a 不动；⚠️ 勿用 `-Werror-UNDRIVEN` —— 实测它会**抑制**该告警 ⇒ 门恒绿）| **A1 这一类**（只在层次化暴露）|
| **G4 · 存量零回归** | 共享发射层被触碰时的存量线（⚠️ = **跑存量**）| `ctest -L base`（**数量引用 `AGENTS.md` 的 `CTEST_TOTAL` 锚点**）· `bash scripts/verify_hierarchical_rtl.sh`（R1–R8）· `tests/test_hierarchy_equivalence.cpp`（**用例/断言数引用 `AGENTS.md` 锚点**）· `bash scripts/verify_examples_rtl_sim.sh` | 改坏存量 |

### 2.1 成本闸门（**防止门被绕过**）

G3/G4 全量很贵 ⇒ ⇒ 明确**触发条件**，否则门会因太贵而被跳过 ⇒ 门形同虚设：

| 变更面 | 必跑 |
|---|---|
| 只改 IP 内部逻辑（不改 `__io` / 接线 / 发射层）| G1 + G2 |
| 改 IP 的 `__io` / 接线 / **任何跨层连接形态** | G1 + G2 + **G3 全量**（两形态产物面）|
| 改**共享发射层**（`src/hierarchy_analysis.cpp` / `src/hierarchy_verilog.cpp` / `src/codegen_verilog.cpp`）| **G3 + G4 全量**（含 legacy mini / legacy full / stream full 三条层次化回归）|

⇒ ⇒ **G3 的「集合差」判据一旦落地为脚本 ⇒ 日常增量只跑受影响子集**（成本可控 ⇒ 门才守得住）。

> ⚠️ **2026-12-13 · metis 第 1 轮订正：成本闸门 MUST 是「机械分类器」而非「交给人判」**
> （交给人判 = 自证 ⇒ 门会被绕过 ⇒ 正是「过重 ⇒ 被跳过」的根因）：
> · **分类器** = `git diff --name-only <base>` 的**路径 glob → 门集合**（实现落 `scripts/select_integration_gates.sh` 或等价）
> · **未命中任何规则 ⇒ 全量（fail-closed）**
> · 「跨层形态」判定 MUST 含：**新增/删除 `ch_in`/`ch_out`** · **改 `CH_HIERARCHY_LAYER`** · **改 `ch_mem` 用法**
>   （只写「`__io` / 接线」**过宽** ⇒ 会被绕过）
> · 分类器的**输出 MUST 进登记行**（可复核 ⇒ ⇒ 不靠「谁记得跑什么」）
> ⇒ ⇒ 配套：**G3 拆两级**（**G3a 静态 · 秒级** ⇒ 任何触碰 stream 产品的改动都跑；
> **G3b 两形态 TB 跑** ⇒ 只在「改跨层形态 / 改共享发射层」时跑）⇒ ⇒ 成本闸门才**守得住**。

## 3. 阶段划分（每阶段的出口判据都机械可判）

| 阶段 | 内容 | 出口判据 | 归属 |
|---|---|---|---|
| **P0**（**先做**）| **A1 实施**：修法①（条件化豁免跨模块 `assign` 抑制）+ 永久 fixture + 两类反向自证 + 收口 | fixture 绿 · mini 两形态 `8/0` · 端口表 53 · `REGISTERED_HIER` 3→4 · 台账 id=28 转 `已收口` · ✅ **2026-12-13 已完成**（修复 `82fc96d4` + 收口 `2e7bc5d9` · 出口判据逐条成立）| builder |
| **P-IP**（**前置**）| **挂载点匹配清单**（stream **拓扑**驱动 · 非目录驱动）：以引擎的**腿**为单位（`m0`/`m1`/…/`axil`）⇒ 列出每腿的挂载 IP + 其端口面 ⇒ 判定 **直连 / 薄 wrapper / 需新增适配** ⇒ ⇒ 产出 `.rddf/checks/stream-ip-inventory.tsv`（机器可读 · 列：腿 · 挂载 IP · 端口面 · 匹配判定 · 结论 · `return_condition`）⇒ ⇒ **它同时就是「哪些 IP 该有 stream 接口版本」的答案载体**。⚠️ **不普遍做 stream 版 IP** —— `FullMasterPorts`/`FullSlavePorts` 的成员**就是普通 `ch_in`/`ch_out`** ⇒ **同名同类型即可直连**（实证：mini 线 `dslave`（AXI 从口）↔ `ic.s0`（`FullSlavePorts`）**直连**）⇒ ⇒ 只有**端口面不匹配**者才需**薄 wrapper**（ADR-088 D4 · 不改 IP 本体）⇒ ⇒ **`include/cpu/**`（cache / pipeline）明确不做**（核内结构 · ADR-086 D1 / ADR-087 并行轨边界）| planner | 清单 tsv 齐备（每挂载点有结论 + `return_condition`）· `include/cpu/**` 零 stream 版 IP（登记理由）· ✅ **2026-12-14 已完成**（10 行全 `prod` · 6 行 `todo` 核销 + 补登 `dtcm_slave` + ⑪⑤ 端口面核对常驻）|
| **P1** | **防复发的四件事**（2026-12-13 · metis 第 1 轮**大幅收窄**：原「把四门落成护栏」过重 ⇒ 6 个机制解 1 类缺陷 ⇒ 门越重越会被绕过）：① **产品级零驱动门**（`-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志 + 基线双向等式 · 落 `verify_examples_rtl_sim.sh` 的**新检查字母 ⑩** ⇒ **不新建入口**）② **结构 fixture 补「多消费者扇出」**（19 断言）③ **tsv 加 `reason` + `return_condition` 两列 + 列定义对齐（10 列）+ 守恒 guard ⑪** ④ **成本闸门的机械分类器**（路径 glob + diff 内容两条通道 · 未命中 ⇒ 全量 · fail-closed） | 产品级 lint 零「未登记」`UNDRIVEN` · fixture 红绿双向自证 · 集合差**两侧非空**（空集即红）· 分类器 fail-closed · 登记义务齐（复用既有 step ⇒ 无需改 ci.yml）⇒ ⇒ ✅ **2026-12-13 已完成**（`a03eb5f1` 护栏 + 登记面 · `26846bb3` fixture；⚠️ ① 的 flag 组合按实测订正为 `-Wno-fatal -Wwarn-` ⇒ `-Werror-UNDRIVEN` **抑制告警**、用作门会恒绿）| builder |
| **P2** | **交付门变更**（**(b) 层**）：把「产品线层次化形态**必须两形态全绿**」写入验收口径 | **用户 / architect 批准**后落 · ✅ **2026-12-13 已收口**（ADR-089 Accepted · 落地 change `hier-delivery-evidence-2026-12` 已归档）| architect / 用户 |
| **P3** | **逐 IP 接入**：每个 stream 化 IP 走 G1→G4 ⇒ 接入完成即登记（`kind=target` / `kind=hier` 行 + 期望源节 + 锚点）| 每 IP 的四门判据全绿 + 登记完备 · **当前无待接入 IP**（人口为零已核 2026-12-14）⇒ 仅余「首次真实接入」未来义务 | planner → builder（逐 IP）|
| **P4** | **SoC 级收口**：stream 版 SoC 的顶层端口面 / 行为面判据 + legacy 替换前置条件评估 | stream SoC 两形态全绿 · 替换前置条件清单 · ✅ **2026-12-15 清单已交付（§7）** + ✅ **已关闭（维持并行 · 2026-12-15 裁定）** | planner → builder |

## 4. 与已登记提案的关系

| 提案 | 轨道位置 | 状态 |
|---|---|---|
| `hier-struct-port-member-direction-2026-12`（A1）| **P0**（本次缺陷本体）| 机制已闭合（§2.8）· **已实施**（2026-12-13 · 修复 `82fc96d4` + 收口 `2e7bc5d9`）· 台账 id=28 **已收口** ⇒ ⇒ 本提案只继承其**验收制度**部分 |
| `stream-dma-boot-program-diff-2026-12`（A2）| **P2**（DMA boot 链的同程序差分 · 载体在 `stream-full` 线 ⇒ 与 A1 **无耦合**）| ✅ **已归档 2026-12-15**（`openspec/changes/archive/2026-12-15-stream-dma-boot-program-diff-2026-12/` · J6 同程序差分）|
| `stream-wrapper-incremental-hooks-2026-12`（A3）| **P2**（封装三钩子 D6 用例）| ✅ **已归档 2026-12-15**（`openspec/changes/archive/2026-12-15-stream-wrapper-incremental-hooks-2026-12/` · D6 三钩子）|
| `stream-soc-integration-gate-2026-12`（**本轨道的提案**）| **P1 + P3**（把四道门落成护栏 + 逐 IP 增量验收）| **metis 第 1 轮已处置 + 第 2 轮已执行**（2026-12-13 · 预算 2/2 · 22 条 + 16 条全处置）⇒ ⇒ **`implemented`（2026-12-15 收口）**：P1 四件事（`a03eb5f1` + `26846bb3`）· P2（ADR-089 · `hier-delivery-evidence-2026-12` 已归档）· P3 ① 逐 IP 接入登记（人口为零已核）② 四门责任矩阵（`stream-soc-integration-gates.md`）③ 第二根输出 fixture（`cae5a339`）**全闭** ⇒ 仅剩「首次真实接入」未来义务；P4 清单见 §7 |

⚠️ **A2 / A3 与 A1 的唯一耦合**：若 A1 修复触碰**共享发射层** ⇒ full 线层次化回归必须一起跑（G4）⇒ 已在 A1 的风险项登记。

## 5. 本规划**不做**的事

- ❌ 不改任何已签批 ADR 的决策（契约已覆盖本次缺陷 ⇒ **无需新 ADR**）。
- ❌ 不新增 capability（共享发射语义归 `rtl-hierarchical-output` · 产品装配归 `stream-bus-product-line`）。
- ~~❌ 不把「交付门变更」当作既成事实（待批准，见 P2）。~~ ⇒ ✅ 2026-12-13 已由 ADR-089 批准并落地（`hier-delivery-evidence-2026-12`）。
- ❌ 不承诺「全 IP 建完再组装」或「边建边接」中的任何一方为**唯一**正确 —— ⇒ **本规划取「逐 IP 增量验收 + 固定门 + 成本闸门」**，两条极端都规避。

## 6. 风险

| 风险 | 缓解 |
|---|---|
| G3 成本过高 ⇒ 门被绕过 | **成本闸门**（§2.1）+ 判据落成脚本后日常跑子集 |
| 「整类」结论再次靠计数得出 | 判据一律用 **(LHS,RHS) 集合差** + 过滤口径覆盖**无编号**信号 |
| 逐 IP 接入 ⇒ 接口不兼容问题推迟到最后一处 | 每 IP 接入即过 G1（接口契约）+ G2（装配级）⇒ 不兼容当场暴露 |
| **普遍做 stream 版 IP** ⇒ 造出无人使用的接口面（Zero-Debt 禁止）⇒ 成本与维护面双增 | **P-IP 先出匹配清单** ⇒ 只对**端口面不匹配**的挂载点做薄 wrapper ⇒ ⇒ 清单本身即「谁需要」的答案 |
| 层次化形态长期 PARTIAL ⇒ 能力差距扩大 | **P2 的交付门变更**（ADR-089 已收口）+ P1 把 G3 落成护栏 ⇒ 形态缺口**可见且可回归** |

## 7. P4 收口：legacy 替换前置条件清单（2026-12-15 · planner 交付）

> **状态**：**✅ 已关闭（2026-12-15）** —— 用户拍板 **维持 ADR-088 D2 并行轨**（不替换 legacy）；
> 本节清单**长期备查**（不设定期复核，重开条件见决策记录 §3）。
> **决策记录**：`.rddf/reviews/p4-legacy-replacement-decision-2026-12-15.md`（architect · `3888280f`）。
> **输入**：builder 证据汇总 `.rddf/handoffs/p4-legacy-replacement-preconditions-2026-12-15.md`（`a66ac52e`）。

### 7.1 前置条件（逐条有证据）

| # | 前置条件 | 状态 | 证据 |
|---|---|---|---|
| 1 | **同一份固件**在 stream 线整机跑通 | ✅ | A2 归档：`2026-12-15-stream-dma-boot-program-diff-2026-12/`（DMA boot 同程序差分 · match 5 / mismatch 4 · 两线逐值相等） |
| 2 | 封装层用户可踩语义有机械判据 | ✅ | A3 归档：`2026-12-15-stream-wrapper-incremental-hooks-2026-12/`（B 回传 / SLVERR 透传 / per-leg 单 outstanding） |
| 3 | DECERR / trap / 复位代际 / golden 差分 | ✅ | `test_stream_full_decerr` D1–D5 + v7A/B/C · `test_stream_full_trap` · `test_stream_ic_reset` · `.rddf/checks/stream-golden-manifest.md` |
| 4 | 两形态交付证据（扁平 / 层次化） | ✅ | tsv `kind=target` + `kind=hier`；⑧′ module 数 17 / 9；R8′ 覆盖守恒 4 单元 |
| 5 | 故意差异已登记（不是漂移） | ✅ | golden manifest §2：Δ1 `kReserved`（legacy 挂死 / stream DECERR）· Δ2 MMIO 进引擎表 · Δ3 其余 MMIO 段值同路径异 · Δ4 并发度不同 · line_id 2 vs 3 |
| 6 | 地址表单真相 / N==S | ✅ | `stream_full_soc_map.h` 编译期 `static_assert`（N==S · 窗口==库层表） |
| 7 | 单引擎 + 单表（无第二份路由真相） | ✅ | `StreamFullIc` = `EngineMS<3,4,...>`；legacy `AxiInterconnect4x4`/`AxiLiteCrossbar` 不在 stream 产物 |
| 8 | 全量回归 | ✅ | A3 最终 tip `68de4a2b` 上 `ctest -L base -j2` **270/270**（3067s） |
| 9 | **legacy 退役 / 就地替换的决策** | ✅ **已裁定（维持并行）** | 用户 2026-12-15 裁定：**维持 ADR-088 D2 并行轨**，不启动 ADR-086 D1 修订 / 不退役 U6 / 不批 930 断言回归（`.rddf/reviews/p4-legacy-replacement-decision-2026-12-15.md` · `3888280f`） |
| 10 | 多 outstanding master | ❌ **明确不做** | 设计 §2.5 I2：本线三腿均单 outstanding；接入多 outstanding master = `design_drift` |

### 7.2 architect / 用户三问的裁定结果（2026-12-15 · 用户选择 A）

1. **替换 vs 并行** ⇒ **维持 ADR-088 D2 并行轨**（不启动 ADR-086 D1 受控修订）。
2. **U6 退役与 930 断言回归预算** ⇒ **不适用**（不启动替换 ⇒ 不退役 U6、不批回归预算）。
3. **清单备查 vs 定期复核** ⇒ **长期备查**（不设定期复核；重开条件三条见决策记录 §3：
   ADR-088 D2 前提崩塌 / 外部兼容义务要求改 `kReserved` 语义 / 必须单产品线的维护性事件）。

### 7.3 本阶段的出口

- ✅ stream SoC 两形态全绿（R8′ 4 单元 · `verify_examples_rtl_sim` 24 项）
- ✅ 替换前置条件清单（§7.1）
- ✅ **P4 关闭（2026-12-15 裁定 · 维持并行 · 无新 ADR · 本清单长期备查）**

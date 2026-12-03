# 审稿记录：`ADR-085-runtime-guard-budget-and-timeout-semantics.md`（+ A1 / A2 两条 dated 订正）

- **日期**：2026-12-03 · **角色**：architect（build agent 代执行）
- **对象**：`docs/adr/ADR-085-runtime-guard-budget-and-timeout-semantics.md`（**新建**）·
  `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md`（**§2.11 注记 + §7.5**）·
  `docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**头部取代关系行**）·
  `docs/adr/ADR-077-two-level-tops-and-soc-composition.md`（**§5 末尾 dated addendum**）
- **触发**：用户 2026-12-03 指令 —— ① C-D2 的 **Q3（运行时预算口径）** 裁决为「**优化用例**」
  ② **A1 / A2** 起草具体加注文本
- **审稿链**：**oracle 2 轮 + critic 2 轮**（全闭）⇒ ⇒ ADR-085 Status 于 2026-12-03 转 `Accepted`

## 1. 轮次流水

| 轮 | 审查者 | 结论 | finding 数 | 处置 |
|---|---|---|---|---|
| 1 | oracle | **REJECT** | ADR-085 **6** 条 + A1 **3** 条 + A2 **1** 条 | 全部逐条闭合（见 §2）|
| 2 | oracle | **APPROVE** | 0（逐条核「已闭合」）| — |
| 1 | critic | **REJECT**（mergeable: no · scope_exceeded: true）| **1 BLOCKER** + 2 SHOULD_FIX + 2 NIT + 2 超范围发现 | 全部闭合（见 §3）；超范围发现入 §4 backlog |
| 2 | critic | **APPROVE**（mergeable: yes · scope_exceeded: false）| 0 BLOCKER + 0 SHOULD_FIX + 1 NIT | NIT 已同步（见 §5）|

**预算**：critic **2/2 用尽**（每 change 上限 2）⇒ ⇒ 第 2 轮之后不再有 critic 轮。

## 2. oracle 第 1 轮的 finding 与闭合

| # | finding | 闭合动作 |
|---|---|---|
| A-1 | **D1 只规定「报告面」· 没规定「门的通过性」** ⇒ ⇒ 「超时即通过」通道：把超时做成「不计入 FAIL ⇒ exit 0」**字面不违反** D1 | **D1 增补**：标题改「超时 ≠ 失败（**只改报告口径，不改门的通过性**）」+ 警示段「**超时 MUST 仍使护栏整体判红**（退出码非零）… **MUST NOT** 做成『不计入失败数 ⇒ exit 0』」+ **V2 反向判据**（构造必超时用例 ⇒ 护栏 MUST 红 + 报实测耗时 ⇒ 「不计入失败数」变异 MUST 转红）|
| A-2 | **D2 第 2 步「抬预算 = 例外」只靠人工审计兜底**（无「复核期到期」的后果）| **D4 增补**：复核期到期未复核 ⇒ 登记失效 ⇒ 视同未登记 ⇒ 护栏 MUST 红（引仓内机械先例 = `run_all_ported_tests.sh` 的 known-failing STALE 检查）+ 登记载体 MUST 落在**脚本可读**的位置 |
| A-3 | **D3 允许列的示例选了承重窗**（「尾部填充观察窗」= riscv-full-soc 的 **C7** 正是靠它观测）| 示例条件化（「**仅当**该窗口**不被任何断言观测** ⇒ 优化者 MUST 逐条指认断言集为空」）+ **点名 C7 为承重反例** |
| A-4 | **D5 事实错**（仓内锚点**只有分组形态** · 标量零命中）| D5 改写为「当前**仅分组形态**」+ 新形态须同步扩展 |
| A-5 | **§1.2 P1 事实错**（脚本早有 `TIMEOUT (>30s)` 标签）| P1 改写为「**没有『超时』的独立类目**（有标签，但不单独计数 · 不报实测耗时）⇒ ⇒ 在**计数面**与失败混同」|
| A-6 | **空转脚本不在 `ci.yml` / `guard-reachability` 内** ⇒ 危害路径 = 手工引用 | §1.1 现象④补行（并注明 **V5 的投毒自证是它重新可被引用的前提**）|
| A-7 | **V6/V7 口径接缝**（V6 的「登记」vs V7 的 known-failing 表）| V6 加注：「此处的登记 = **D2 第 2 步的预算登记**，**不是** known-failing 表」|
| A-8 | **V4 不可机械判定** ⇒ 应降级标注 | V4 加注「⚠️ **本条为『人工核对』**」+ 载体 = 核对记录（change 内点名）；V1 加注「登记载体路径由 change 点名」|
| A-9 | **A1 缺旧位置的 dated 指针**（ADR-078 §2.11 注记仍写「保留 = … 不经 full 互连」· ADR-084 把它平述为保留项）| 追加**两条 dated 指针**（各一行，不触决策文本）：ADR-078 §2.11 注记末尾 + ADR-084 头部取代关系行 ⇒ ⇒ 闭合 grep 可达性与归档 `tasks.md` 登记的落点（§2.11）|
| A-10 | **§7.5 的 ADDED/MODIFIED 三种表述不一致** | §7.5 统一为「`axi-dma-boot`（MODIFIED）· `axi-interconnect-routing`（ADDED Requirements）」+ 追加**口径订正**（归档 proposal 的措辞与之不符 ⇒ **以 delta 文件头为准** ⇒ ⇒ **已归档件不改写**，此处登记）|
| A-11 | **A2**（full 线两级顶层 addendum）| oracle 判定「干净，全部数字经独立复核一致」⇒ ⇒ **零改动** |

## 3. critic 第 1 轮的 finding 与闭合

| # | finding | 闭合动作 |
|---|---|---|
| C-1 | **BLOCKER**：ADR-077 addendum 断言「**D4 不变（full 线仍是单行 `kind=soc`）**」，与登记面**两点矛盾**（① `tb_riscv_full_soc` 的 kind = `target` 而非 `soc` ② full 线实际是 **target + hier 两行**）⇒ ⇒ 属「把未决写成已决」+「与登记面矛盾」⇒ ⇒ **实施方无法判断** | ① **删掉**假断言；② 改为**事实登记 + dated 适用边界**（D4 适用 = 「层次化形态为默认、且扁平形态未被单独登记」的产品 = mini 线 SoC 根；full 线「两形态都交付」⇒ 两桶**有信息增量** ⇒ ⇒ D4 的**决策面逐字不变**）；③ **「full 线 SoC 根的 `kind` 归属 = 待裁决」如实写成未决** + 理由（改锚点 `REGISTERED_TARGETS`/`REGISTERED_SOC`/`REGISTERED_HIER` 与护栏桶口径 ⇒ ⇒ **属独立 change** ⇒ ⇒ **MUST NOT** 顺手改登记面 ⇒ ⇒ 登记面**维持现状**）；④ 新增**残余登记块**（归属 = roadmap 独立行 · 责任面 = 覆盖表 + 三锚点 + 桶口径）|
| C-2 | SHOULD_FIX：ADR-085 的**关联面漏 capability `example-runtime-coverage`**（其 spec 写「超时**记为失败**」与 D1 标题**字面相反**）⇒ ⇒ 无 spec 同步义务 | 头部新增「**受本 ADR 影响的既有 capability**」段 + **V12**（spec 措辞 MUST 由该 change 的 spec delta 同步）+ AC 映射表补「含 V12」|
| C-3 | SHOULD_FIX：**V10 ③ 越权**（地址映射漂移 + 自检 fixture 混入 **不属** D1–D5 的决策面）⇒ ⇒ verifier 核不了「结论对不对」| V10 逐条标注：①② **属本 ADR 决策面**（①=第 ① 层 `ctest TIMEOUT` · ②=第 ② 层护栏 `timeout`）· ③「**处置口径不属本 ADR 决策面** ⇒ ⇒ 只作**登记** ⇒ ⇒ 由 change 的 AC5 承接 ⇒ ⇒ 本 ADR **不**为 ③ 背书」+ AC 映射表同条免责 |
| C-4 | NIT：ADR-085 的 **Parent 行**关联牵强（ADR-077 D1/D3 · ADR-078 D5/D8 与护栏预算无直接关系）| Parent 行改写为**直接先例**：ADR-072 **D1**（fail-closed ⇒ D5 的依据）· ADR-084（护栏/拓扑政策 = 独立 ADR 的先例）· 仓内机械先例（known-failing STALE 检查）|
| C-5 | NIT：**P5 的「三层」漏第 ④ 层**（CI job 级 `timeout-minutes`）| P5 改为**四层**（补 ④ 并注明出处 = capability spec 的既有形态）|

## 4. critic 指出的**超范围发现**（⇒ backlog · 不在本 ADR 批）

| # | 发现 | 归属 |
|---|---|---|
| B-1 | `.rddf/checks/examples-rtl-sim-targets.tsv` 的 full 线 hier 行 note 仍写「层次化产物 = **14** module」⇒ S4c-3a 后实测 **17** | **登记面同步债** · 归 `rv32i-full-interconnect-2026-12` 的收尾 ⇒ ⇒ 由 **builder** 修（ADR-077 addendum 的残余块已登记）|
| B-2 | `.rddf/roadmap/soc-bus-changes-2026-11.md` 的三处「D11 须复议（走取代，不是 dated 订正）」/「不经 full 互连」是 2026-11 的计划语境（已由 ADR-084 部分取代兑现）⇒ ⇒ 叙事陈旧易误读 | **人工域台账** · 归 roadmap 的口径收敛 ⇒ ⇒ 不在 ADR 批 |

## 5. critic 第 2 轮后的 NIT（已同步）

D2 的「适用对象 = 三层」与 P5 的「四层」数字不一致 ⇒ ⇒ 已改为「**四层**」+ 注明第 ④ 层（job 级防挂死上限）
**不适用**单用例处置顺序 ⇒ ⇒ 只受「MUST NOT 被误当判据预算」约束。

## 6. 遗留与下一步（交给 change）

- **实施载体**：change `guard-ci-red-debt-2026-12`（roadmap **C-D2**）⇒ ⇒ **未开工**；
  ⇒ ⇒ ADR-085 的 **V1–V7 / V9–V12** 是该 change 的验收判据（V8 已闭）⇒ ⇒ **AC 映射**见 ADR-085 头部表；
- **change 侧同步债**（oracle 明确判为非阻断）：`guard-ci-red-debt-2026-12/proposal.md:72` 仍写
  「超时不再被当成失败」⇒ ⇒ **g4 批开工前** MUST 同步为「报告类目单列 · 门内仍判红」（= ADR-085 D1 口径）；
- **spec 同步义务**（= V12）：capability `example-runtime-coverage` 的主 spec 措辞 MUST 由该 change 的
  **spec delta** 改写 ⇒ ⇒ 归档后 `grep -n "记为失败" openspec/specs/example-runtime-coverage/spec.md`
  应零命中（或仅剩带新上下文的命中）；
- **C-B5b / C-B7 的未决问题收窄**（A1/A2 的副作用）：
  · **C-B6 的 Q1**（DRAM 初值装载通道）⇒ ⇒ A1 已把「DMA 目标 = I-TCM」**锁死**（ADR-078 §7.5）
    ⇒ ⇒ 「让 DMA 写 DRAM」这条路**已被决策面排除**⇒ ⇒ Q1 只剩「另开装载口（触 ADR-077 D3）」
    或「复用 SoC 根 `prog_*`」两条 ⇒ ⇒ 仍需 architect 裁决；
  · **C-B7 的 Q1**（可观测手段）⇒ ⇒ A2 已把 full 线的两级形态与「根端口面 9」**写进 ADR-077**
    ⇒ ⇒ Q1 的「改根端口面」选项**代价明确**（触 ADR-077 D3）⇒ ⇒ 仍需 architect 裁决；
- **架构面自检登记**：ADR-077 正文 259 → **280 行**（超过 architect 契约的「正文 ≤ 250 行」自检）
  ⇒ ⇒ 该自检**无护栏**且仓内既有 ADR 普遍超（最大 897 行）⇒ ⇒ 按既有形态如实登记，**不重构他人 ADR**。

## 7. 已执行的写集边界（自查）

architect 本批只写：`docs/adr/**`（arch_paths 命中）+ `.rddf/reviews/**` ⇒ ⇒ **未**写
`openspec/**` / `src/**` / `include/**` / `scripts/**`（这些属 builder 面）⇒ ⇒ 与角色矩阵一致。

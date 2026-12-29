# ADR-094 审稿报告

- ADR: `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`
- 日期: 2026-12-18
- 角色: architect

## oracle（第 1 轮 + 增量闭合复核）

- **第 1 轮**：REJECT（F-01 BLOCKER + F-02～F-07 HIGH + F-08～F-10 MEDIUM + F-11 LOW）。要点：
  - F-01（BLOCKER）：`examples/interconnect` 纳入 `CH_TRACKED_EXAMPLE_TARGETS` 却不登记任何落选/覆盖表 ⇒ 触发
    `verify_examples_rtl_sim_coverage.sh` ① CI 红（落点归 ADR-095）。
  - F-02：TL-C/CHI 的 L1 PacketChannel 仅逐通道 1 深度 FIFO，且 `core/**` 不变 ⇒ 需钉死「点对点独立通道链路」拓扑边界。
  - F-03：AXI4 Full/Lite 端口面（标准 AMBA vs 旧 4-bit len/`wid`/硬编码 size=3）、运行期 WRAP 无防线、同族跨协议未约束。
  - F-04：APB/AHB-Lite 共享/两相总线需 L2 汇合串行化 + FSM + 响应保持；`size` tie。
  - F-05：含状态 L2 的 `rst_n` flush 纪律（`PilotMemAdapter::WSkid` 先例未传 flush）与中途复位用例。
  - F-06：TL/CHI 字段映射硬缺口（opcode 编号不同、`a_mask` 无载体、TL-UH 多拍换算、CHI `last`、PacketChannel opcode 命名空间、flit 宽度）。
  - F-07：`interconnect_protocol_isolation.py` 的 `PROTO_ALLOWED` 硬编码白名单需派生化 + 空占位投毒。
  - F-08：`.non-product-lines` / 四锚点 / AGENTS 体积上限 / 计数注释；F-09：emit-only smoke 机器入口与 `rtl_emit/cli.h`；
  - F-10：文档同步清单与 V3 自相矛盾；F-11：捕获测试落点、禁 TEST_CASE、分批 commit、`rst_n` 入参形态。
- **修订后增量复核**：F-01～F-11 **全部 CLOSED**，无新 BLOCKER。
  - `判定: APPROVE`（ADR-094）
  - `判定: APPROVE`（ADR-095）
- 非阻塞措辞（2 项）已顺手对齐：ADR-095 标题/背景改标准 emit-rtl；V5 增 `WSkid` 修正的 `tests/**` 例外。

## critic（第 1 轮 + 闭合复审）

- **第 1 轮（arch 档）**：REJECT（mergeable: no · scope_exceeded: false）
  - **BLOCKER**：ADR-094 `prot` 处置自相矛盾（D1 写含 3-bit prot 但 tie/丢弃；D2 Full 行归入排除、Lite 行写可选）
    ⇒ 无法判定 Ports 是否携带及透传/tie 口径。
  - SHOULD_FIX 1：取代/修订落盘清单分散在 D4/V1/V7，需集中可勾选。
  - SHOULD_FIX 2：`WSkid` 复位修正缺可验收边界（接口兼容、受影响范围、用例/变异落点）。
  - SHOULD_FIX 3：emit-only smoke 载体写成二选一，未钉死单一入口/CI 挂点。
  - SHOULD_FIX 4：未写运行时预算登记口径（`runtime-budget-registry.tsv`）。
  - NIT：D2b 字段表格式沿用既有 schema；审稿指针/AC 映射待回填。
- **修订处置**：
  1. BLOCKER：D1/D2 统一为「Full/Lite 均含 3-bit `awprot/arprot`；canonical 无 prot ⇒ L2 统一丢弃（字段契约表登记 +
     捕获测试）；`cache/qos/region/lock` 不属首期 Ports、排除」。
  2. SF1：V7 改为逐项可勾选的取代/修订落盘清单（ADR-092 D1 addendum / ADR-093 D3 addendum / theme doc 头部+§4+§8 /
     `docs/architecture/README.md`）。
  3. SF2：D3 补修正边界：`WSkid(MP &p, ch_bool rst_n)`、受影响范围、call site、回归用例（`tests/test_interconnect_mem_mapped.cpp`）
     + 去 flush 变异必红登记。
  4. SF3：ADR-095 钉死唯一载体 `scripts/verify_examples_interconnect_emit.sh`（含 `--self-test`），挂 `ci.yml` +
     `guard-reachability.md` 双向登记。
  5. SF4：ADR-095 D2 增运行时预算条（默认 `TIMEOUT_SECONDS`；超默认预算 MUST 登记 `guard-example` 行，ADR-085 D4 口径）。
  6. NIT：D2b 补 schema 沿用句；审稿指针/关联 change 已回填。
- **闭合复审（第 2 轮）**：**未执行** —— critic subagent 返回 `Model unavailable: opencode/iceman-contributor-free`
  （调用失败不重试，按降级路径处理）。

## 降级自检（architect 内置清单，代替 critic 闭合复审）

⚠️ 未启用 critic 闭合复审（原因：network/model unavailable）—— 已用内置自检清单代替；不将「不可用」当作通过。

**architect 产出形态契约 · 必备四要素**
1. 元数据（Status/Date/Author/Parent/关联 change/AC 映射/审稿指针）：齐（关联 change 为 backlog 占位；AC 映射待立项回填）。
2. 选项对比表 ≥3 行（含结论+理由）：齐（D1/D2 两决策共 14 行）。
3. 独立「后果 / 代价」章（正面/负面风险/回滚）：齐。
4. Verification 前瞻可勾选判据：齐（V1–V7）。

**arch 档审稿判据摘要**
- BLOCKER 四类：① 与已签批 ADR 冲突未走取代流程 → ADR-092 D1 部分取代与 ADR-093 D3 新增 APB 均按 addendum 流程声明并在 V7
  逐项勾选；② 缺备选/取舍/回滚 → 已备；③ 文档内自相矛盾 → 已统一 `prot` 口径（本轮修订）；④ 未决写已决 → 无（待立项项明示
  backlog/待回填）。
- SHOULD_FIX 六类：决策陈述未稀释（正文 ~190 行且决策/后果/备选足够）；无过程日志（Status 仅留审稿结果一行）；有独立后果章；
  Verification 为前瞻判据；元数据头未膨胀；单决策主题（协议范围与能力边界，D2b/D3/D4 为其落点）。
- 结论：自检通过；ADR Status 转 **Proposed**（待用户签批），并在 Metadata 注明 critic 闭合复审降级情况。

## 2026-12-18 dated addenda（G1–G4）审稿补记

- **背景**：planner 立项 `interconnect-real-protocol-adapters-and-examples` 时 metis 第 1 轮发现 4 项实施前置（G1 TL-C/CHI opcode/dst/schema；G2 `WSkid` 必填；G3 窄传；G4 运行期非法应答形态），由 architect 以 ADR-094 §6 / D2b / D2 表修订 + ADR-095 V5 修正承接。
- **oracle 第 1 轮**：REJECT（AF-01～AF-07：窄传范围与 TL/pilot_mem 冲突、`a_mask` 四象限职责写反、G4 缺 L2 落点/防死锁/ID 回显、CHI `dst` 填错与 `DST_W`、表外 opcode 三选一、schema 细节/TL-C E tie/R5 可选、AHB-Lite HSIZE 冲突）。
- **已修订**：D2 表（AXI4-Lite `awsize/arsize` 转接 + AHB-Lite `HSIZE/HTRANS/HBURST/HPROT`）、D2b(1)(2)(3)(5)、§6.1（TL/CHI opcode 表、闭集拒收、dst=`TgtID`、DST_W、schema 细化 + R5 MUST）、§6.3（窄传适配器范围、`pilot_mem` 豁免、TL 子字访问/禁负移位）、§6.4（L2 落点 + 三条防死锁不变量 + 回显请求 id + TL `Denied` 行）。
- **oracle 增量复核**：AF-01～AF-07 **全 CLOSED**、无新 BLOCKER；`判定: APPROVE`。（非阻断簿记：improvement AC-4 Lite size 措辞/ADR V4 交叉引用/`HPROT` 字段表登记，随 planner/builder 正文同步。）
- **critic 审稿**：**未执行** —— subagent 返回 `Model unavailable: opencode/iceman-contributor-free`（调用失败不重试，按降级路径处理）。
- **降级自检（architect 内置清单，代替 critic）**：
  - 必备四要素：元数据（含 dated addenda 指针）/选项对比表（既有 D1–D4 表 + D2b 映射契约）/独立后果章（既有 §4）/Verification（既有 V1–V7，§6 交叉引用）齐备。
  - arch 档 BLOCKER 四类：无未走流程的冲突（ADR-092/093 既有句已在 §1/§4 记载取代/修订）；有备选/取舍/回滚；无文档内自相矛盾（D2 表/D2b/§6 已对齐，oracle 复核确认）；无未决写成已决（闭集拒收已拍板）。
  - SHOULD_FIX 六类：无稀释/过程日志/缺后果章/实测日志替代判据/元数据膨胀/多独立决策混入（§6 为同一修订主题 G1–G4）。
  - 结论：自检通过；addenda 已在 oracle APPROVE + 降级自检下生效，ADR 保持 **Accepted**。

---

## 2026-12-25 dated addendum（§7 G5「类 4 三头的退役路径」）审稿补记

- **背景**：用户 2026-12-25 裁决（目标 A+B 都要 · 分两条独立 change）· oracle 架构审查（REJECT「三合一 + 整体搬迁」原案 · 采纳「依赖闭包切分 / 最小可行正确子集」）· 24 头资产矩阵（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`）。ADR-094 D1 留了「后续是否淘汰旧实现另立 ADR」的口子 ⇒ §7 G5 启动它：**类 4 三头的 4 个公开符号**（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2`）作为**一个原子退役单元**公开弃用 + **逐符号就绪矩阵** + **复审目标日 2027-06-30**（**非**硬期限）+ **流程事件触发点**。
- **oracle 第 1 轮**：**REJECT**（8 条 finding）：
  1. 事件门槛未覆盖 `AxiLiteToAxiAdapter` + 「同等协议面」无判定载体 + 「可机判」表述过强；
  2. 条件②把「继任者验证就绪」与「旧测试迁移时机」混在一起（会制造「旧 spec 尚在、旧覆盖已撤」中间态）；
  3. 日历上限只阻止误删、不保证按时发生 + 条件③未定义（「届满」≠「所有未知下游已迁移」）；
  4. 「下游可开始迁移」与公告能力不符（≥3 符号无替身 + 无编译器信号）+ §7.2 未授权 CHANGELOG；
  5. V8 用「整章行数 == 4」错误（该章既有 2 条数据行 ⇒ 新增后 6 条）+ 关键字断言会被旧行打破；
  6. §7 把 `byte_lane` 排除在决策外、§7.3 却强制要求其转发改写 ⇒ 自相矛盾；
  7. `[[deprecated]]` 不应本批加（ADR-036:28-29 的 315 告警回滚先例）；
  8. protected-diff 澄清须收窄 + 选项③须拆分（③' 独立为「延后评估」）。
- **已修订（oracle 轮）**：§7 整节重写 —— 逐符号就绪矩阵（4 行 · 新增 `AxiLiteToAxiAdapter` + 标「无 capability 管辖」+ 两个 converter「零库级测试」）· 判定主体 = architect（机器只查锚点）· 措辞降级为「**可审计，关键产物可机判**」· 三轨窗口表（就绪矩阵 / 下游窗口起点 = CHANGELOG 日期条目 / 复审目标日）· 旧 spec·tests·examples·护栏·锚点的**原子迁移清单**归入**独立移除 change** · §7.2 授权收缩 + protected-diff 收窄 · V8–V11 重写。
- **oracle 增量复核**：**7/8 闭合**；#4 尚余「活账章标题仍写『—— 下游现在就该迁移』与新增公告矛盾」⇒ 按其**最小修补**落 §7.2 授权（删标题后缀）+ V8 **章标题等值断言**（等值判定，**非**关键字扫描 ⇒ 不违反 V8「禁扫全章」）⇒ oracle **预算用尽**（2 轮）。
- **critic 第 1 轮**：**REJECT**（2 BLOCKER + 2 SHOULD_FIX + 1 NIT）：
  - **BLOCKER 1**：V11 要求 `include/axi4/**` diff「全为空」，但同 change 的 improvement B2' 会改 `byte_lane.h` ⇒ **决策自相矛盾（二义）**；
  - **BLOCKER 2**：D1 末句「后续是否淘汰旧实现另立 ADR」已被 §7 承接并回答，但元数据**未做取代/范围声明** ⇒ 与已签批决策冲突；
  - **SHOULD_FIX 1**：「下游窗口」起点引用了尚不存在的载体（仓内 CHANGELOG 为日期分节、无版本号）；
  - **SHOULD_FIX 2**：弃用日硬编码「2026-12-25」而 §7 仍 draft ⇒ 漂移空间；
  - **NIT 1**：V10「target 名存在」未指明载体（文件存在 vs 注册为 ctest target）。
- **已修订（critic 轮）**：① V11 口径限定为「**弃用登记批**」+ **⚠️ 口径归属**段（`byte_lane` 属 improvement 的**另一批次** ⇒ 各自判据独立成立）；② 元数据追加「**并承接 D1 末句**…对**类 4 三头**由 §7 承接（**不再另立 ADR**）；对**其余类**（含其余 21 头的目录级退役）该句**继续有效**」；③ 下游窗口起点改 CHANGELOG 日期条目；④ 弃用日「**起草日即口径**」+ V8 增断言；⑤ V10 明确「文件存在**且**注册为 ctest target」。
- **critic 复审**：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 5/5 闭合 · **预算用尽** · 无返工项）；核验「新增 diff 自身未引入新矛盾」，并确认 §7.2 protected-diff 收窄 ↔ 元数据行互指一致、§7.2 授权② ↔ V8 章标题断言一致、V11 护栏清单 ↔ 零测试/零 spec/零锚点授权面自洽。
- **残留 NIT（不阻断 · 记账）**：① D1「新旧关系」条目仍用「标记弃用」字样（与元数据 / §7.1 的「公开弃用 + 就绪矩阵」**语义相容**，仅术语对齐）；② §7.1 表 #1 列了 2 个测试文件而 V10 锚点只覆盖前者（V10 是**最小**锚点集 ⇒ `test_axi_lite_verilator_e2e.cpp` 的消失不会被 V10 抓到）⇒ ⇒ 留待**下一次触及本 ADR** 时顺手处理。
- **结论**：§7 G5 在 oracle（2 轮）+ critic（2 轮）双审下**闭合并生效**；ADR 整体维持 **Accepted**（D1 对类 1/2/3/5 的既有决策**逐字不变**）。关联 change `axi4-legacy-retirement-2026-12` 尚未立项 ⇒ §7 的 V8–V11 **AC 编号暂缺**（立项后回填）。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：11 条 checkbox 收口（含 V7 的 4 个缩进子项）+ N-2 术语统一 + AC 映射字段行 + V10 锚点取齐。

---

## 2026-12-28 治理后续批复审（oracle 第 1 轮 + critic 第 1 轮 · 本批）

- **批次**：`governance_tasks` 落地批（同日 follow-up；台账 = `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`）· 上承主审账本 `adr-092-102-governance-review-2026-12-28.md` §7.4 P-1 / §8.2。
- **oracle（arch 档 · 本批第 1 轮）**：判定 **APPROVE**（7 条 SHOULD_FIX/NIT 已同批处置：AC 映射补 AC-3 · 护栏绿出处合并 · objective 订正映射锚定 · `LLVM_DIR` sed · noc TU emit 隔离 · `[ch-stream][ports]` 标签 · V11 行尾「原字面判据由 R-4 取代」）。
- **critic（arch, plan, build 档 · 本批第 1 轮）**：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT（`verify_downstream_consumer.sh:236` 报错路径指向已删 `$WORK` —— 记录，不阻断））。
- **本 ADR 本批落笔**：`## dated addendum（2026-12-28 · R-4 · V11 口径修订：显式例外集）` + V11 `- [ ]` → `- [x]`（显式例外集 · 固定双端点 `15e39da6~1 → 15e39da6`）+ AC 映射行回填（AC-3 + AC-4 + AC-5 + AC-6）+ 护栏绿出处合并。
- **关联 change / AC**：V11 → `axi4-legacy-retirement-2026-12` 的 AC-3 / AC-4 / AC-5 / AC-6（回填完成 ⇒ 「V11 的 AC 归属待补」已闭合）。

---

## 2026-12-29 §8 G6 dated addendum 审稿记录（Accepted · 2026-12-29 用户签批）

- **批次**：`axilite-matrix-removal-2026-12`（architect 主会话 · 2026-12-29）· 主审记录 = `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md`。
- **oracle 第 1 轮**：`REJECT`（R1–R7 / B1–B6，含 §8 的下游窗口须明示豁免 + 移除前公告前置 + 取代句清单 + G12 + Δ 锚点 + 类 3 门径）⇒ 已逐条修订（§8 重写）。
- **oracle 第 2 轮**：`REJECT`（F1–F4；F1 生效时点/回滚 · F2 V13 · F3 Purpose 通道与完整重述 + 失效现状句 · F4 V12/V15/G12/V8–V10 时点）⇒ 已逐条修订。
- **oracle 第 3 轮**（用户批准）：`REJECT`（N1–N5；N1 = 主 spec 第二条 Requirement 仍有 `` `N!=S` `` 义务须第二条 MODIFIED delta · N3 §7.3 V8–V10 注记须纳入回滚 · N4 V12 枚举与 8.2.3/V13 时点 · N5 残留⑯ `:57-59` / `:70-71` / G6-D2b 指节）⇒ 已逐条修订（见主审记录「第 3 轮后修订」）。
- **critic（arch 档）**：待执行。**用户签批**：待签批（§8 两个决策：逐符号就绪 + #4 下游窗口明示豁免须明示批准）。
- **oracle 第 4 轮**（用户批准）：`REJECT`（唯一阻断 = §8.4 回滚第 ④ 处坐标「末段清单上方」应为 `:341-343`）⇒ 已修；同批修归类措辞与 V13 指针、文件尾空行。
- **oracle 第 5 轮**（用户批准 · 极窄复核）：`APPROVE`（第 4 轮唯一阻断已闭合，无新增阻断）；待 critic（arch 档）+ 用户签批（须明示批准 §8 两个子决策：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）。
- **critic 第 1 轮（arch 档 · 2026-12-29）**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**（1 SHOULD_FIX 在 ADR-103 的 `ch_cache_config.h:115` 注释、已收编；1 NIT 为 §8 V12 措辞）⇒ §8 待用户签批（须明示批准两个子决策）。
- **用户签批（2026-12-29）**：§8 G6 转 **Accepted 并生效**（两个子决策均批准：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）；§7.1/§7.3 行内指针与元数据同步更新。

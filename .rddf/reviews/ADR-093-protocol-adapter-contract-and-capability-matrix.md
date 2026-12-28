# 审稿记录 — ADR-093 协议适配器契约、能力描述与全协议接口覆盖边界

- **对象**: `docs/adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md`
- **审稿日期**: 2026-12-17
- **流程**: metis gap 分析 → oracle（REJECT → 修订 → 复审 APPROVE）→ critic（第 1 轮 REJECT 1 BLOCKER → 修订 → 窄复审 APPROVE, mergeable: yes）
- **关联主题文档**: `docs/architecture/generic-interconnect-architecture.md`

## 0. 意图检查点

同 ADR-092：用户意图明确（2026-12-17 裁决），无隐藏意图需追问；metis 单独先行。
ADR-093 承接 ADR-092 的分层与规范模型，定义适配器契约、协议接口矩阵、一致性边界与自定义 NoC 插件契约。

## 1. metis gap 分析（已吸收）

主要处置：适配器契约缺通道模型/薄边界定义；能力失败时机未定义；协议矩阵事实错误（TL-UH 仅 A/D、TL-C 才 A–E；AXIS TID/TDEST）；自定义 NoC `profile` 应为三族之一；tie 契约表无路径/schema；一致性预留重复/空钩子；Verification 空洞真出口；"三件套"与可选 Traits 统一。

## 2. oracle 审稿

- **oracle 第 1 轮**: 判定 **REJECT**（MemMapped 通道拓扑/分帧/错误枚举/WRAP/宽 payload；PacketChannel 异构通道/反向通道/CHI credit/dst；L1 framing 锁；适配器接线纪律/形态 E/rst_n/护栏盲区/width_adapter；Verification 空洞真出口；ProtocolTraits 空壳；枚举物理表示与聚合头）。
- **修订 v2** 后 **oracle 复审**: 判定 **REJECT**（残留：写事务完成判据矛盾、`wr_resp` 漏 `corrupt`、`a_mask` 列表、V6 基线、R8 规则、措辞）。
- **修订 v3** 后 **oracle 增量复审**: 判定 **REJECT**（仅 `d_corrupt`/`a_corrupt` 通道归属错置）。
- **修订 v4** 后 **oracle 最终单行核对**: 判定 **APPROVE**。

## 3. critic 审稿

- **critic 第 1 轮**: 审查结论 **REJECT**（1 BLOCKER + SHOULD_FIX）：
  - **BLOCKER**：规范字段集缺 `op`/`opcode`，却在 ADR-093 D4.1/V5 等引用 ⇒ 一致性预留的 opcode 可扩展字段无载体、V5 判据不可实现。
  - SHOULD_FIX：D1 `XxxPorts` 仅"可"放入 `__io`（弱于 ADR-088 D4 的 MUST）；tie schema 缺"适配器/组件"列与缺失字段覆盖；V5/V6 可判口径；V1/V3/V7/V8 空洞真出口；D3/D4 措辞等。
- **修订 v2** 后 **critic 窄复审**: 审查结论 **APPROVE**（mergeable: yes；BLOCKER 已闭合；无新 BLOCKER）。
  - 残留 SHOULD_FIX（非阻断，已同批吸收）：SF-1 V1 黑名单派生源（跨 ADR-092/093 共用，改在 ADR-092）；SF-2 opcode tie 二义；SF-3 运行期未支持 opcode 失败契约；SF-4 "Core 解释 opcode" 措辞；SF-5 不变量缺防饿死；SF-6 主题文档同步；SF-7 错误应答 pilot。均已随三份文档同批修订吸收。
  - 最终修订：D5 明确 Core 对 `opcode` 仅作不透明规范值；`XxxPorts` 改 MUST 在宿主 `__io`；新增 A 通道 `a_corrupt` 与 D 通道 `d_corrupt` 的正确映射归属（TL 字段契约表登记）；协议矩阵 Wishbone classic/pipelined 分列、AXIS TLAST 强制/无 TLAST 排除、TL-UH 仅 Get/Put + opcode 预留、TL-XA 不在封闭清单。

## 4. 收口状态

- critic BLOCKER 已闭合（窄复审确认），oracle 最终 APPROVE；
- Status 从 Draft → Proposed → **Accepted**（2026-12-17 用户签批）；
- 关联 change 未立项 ⇒ `backlog: generic-interconnect-architecture`（ADR 元数据），AC 映射待 planner 立项后回填；
- 实现期交付：`interconnect-canonical-fields.md`、`interconnect-adapter-field-contracts.md`、护栏扩展（R8 扫描面/G5 发现根/naming registry/新 `verify_interconnect_*.sh` 挂 CI 与 guard-reachability）、共享窗口一致性夹具。

## 5. 2026-12-17 dated 澄清（architect · planner 交回项）

- **事项**：ADR-093 D3「拟支持协议清单为封闭清单」与 planner P0 强制合成 pilot 命名
  （`pilot_mem` 非 AXI4 / `pilot_noc` 自定义 NoC）的边界需澄清；ADR-092 D1 将既有 AXI4/Lite 接入列为非承诺，
  而 V1/V2 强制三族 pilot 且不得推迟。
- **澄清**：封闭清单约束**产品协议矩阵**，不限制实施期**合成 pilot**；`pilot_mem`（MemMapped 合成协议，非 AXI4）
  与 `pilot_noc`（归矩阵「自定义 NoC 协议」行）是 profile/pilot 实例，不新增矩阵产品协议行；pilot 命名/目录由
  planner/change 决定；既有 AXI4 Full/Lite 接入仍为非承诺；每个 pilot 仍须遵守 ADR-093 D1/D2/D3
  （Ports/Adapter/字段契约表/手推期望/双后端 parity/变异）。
- **审查**：oracle（其他审查）判定 **APPROVE** —— `pilot_noc` 归既有「自定义 NoC 协议」行、
  `pilot_mem` 显式非 AXI4 且不新增产品行，不破坏封闭清单；形式沿用 ADR-088 的 dated 澄清先例。
- **审稿轮次**：1 轮（oracle APPROVE）；未触及核心决策轴，不触发 critic 复审。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：8 条 checkbox 收口 + G-2 标签对齐。

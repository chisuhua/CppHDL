# 审稿记录 — ADR-092 通用可插拔互连：分层边界与协议无关规范事务模型

- **对象**: `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md`
- **审稿日期**: 2026-12-17
- **流程**: metis gap 分析 → oracle（REJECT → 修订 → 复审 APPROVE）→ critic（第 1 轮 REJECT 1 BLOCKER → 修订 → 窄复审 APPROVE, mergeable: yes）
- **关联主题文档**: `docs/architecture/generic-interconnect-architecture.md`

## 0. 意图检查点

用户意图明确（2026-12-17 裁决）：
1. 能力清单 = 互联协议接口（AXI4-Stream/CHI/TileLink/Wishbone 等），不含 NoC 路由算法；
2. 架构前期统筹所有拟支持协议接口，实施分期；
3. CHI/TileLink-C 本期只做协议层接口适配，架构预留将来一致性引擎路径；
4. 新层独立并行，现有 `stream-bus` 保存不动。

无需向用户追问隐藏意图。metis gap 分析先于 oracle 单独执行（不与 oracle 并行）。

## 1. metis gap 分析（已吸收）

主要 P0 发现及处置：
- 三份文档单一真相/坏引用 → 主题文档去规范性复述、矩阵 owner 明确；
- TileLink 事实（UL/UH 仅 A/D，TL-C 为 A–E）、AXIS TLAST 显式 sideband / TID·TDEST；
- `EngineExtension`/`kHasCoherenceChannels` 空钩子 → 删除，改结构性预留；
- 补最小字段语义/物理表示/被丢弃字段、tie 契约表 schema、跨族桥接边界、可判 Verification；
- 协议矩阵增状态/排除项列。

## 2. oracle 审稿

- **oracle 第 1 轮**: 判定 **REJECT**（5 项高影响阻断：MemMapped 通道拓扑/分帧矛盾；PacketChannel 单一万能 Packet 与异构通道冲突/反向通道死锁；L1 多拍 framing 锁缺失；适配器契约漏 ready 所有权/形态 E/rst_n 归属/护栏盲区/width_adapter 碎头；Verification 空洞真出口与不可机判）。
- **修订 v2** 后 **oracle 复审**: 判定 **REJECT**（残留：写事务完成判据与 ADR-087 D2/D4 冲突（W 末拍 vs B 握手）；`wr_resp` 漏 `corrupt`；`a_mask` 列表；V6 基线；R8 发现规则；FR 措辞）。
- **修订 v3** 后 **oracle 增量复审**: 判定 **REJECT**（仅 `d_corrupt`/`a_corrupt` 通道归属错置）。
- **修订 v4** 后 **oracle 最终单行核对**: 判定 **APPROVE**（无阻断项）。

## 3. critic 审稿

- **critic 第 1 轮**: 审查结论 **REJECT**（1 BLOCKER + SHOULD_FIX）：
  - **BLOCKER**：规范字段集缺 `op`/`opcode` 字段，却在正文/一致性预留/V5 多处引用 ⇒ 一致性预留无载体、TL-UH opcode 无表达、字段集未闭合。
  - SHOULD_FIX：互连不变量漏三条（命令面 live-until-locked / per-slave 串行非 `any_act` / 读 active 释放 = `rd_beat.last`）；W 先于 AW 仅一句缺可判语义；字段表无载体路径/owner；固定字段缺 tie 覆盖；AXIS TLAST 可选 vs 多拍需 last 冲突；TL-UH 原子操作为 TL-XA 事实错误、Wishbone classic/pipelined 未分列；L1 复用 `FullWindowDesc` 与协议无关冲突；护栏机制与现状不符；`XxxPorts` 可放 `__io` 弱于 MUST；ADR-082 触发未裁定；缺回滚路径；Verification 口径待钉。
- **修订 v2** 后 **critic 窄复审**: 审查结论 **APPROVE**（mergeable: yes；BLOCKER 已闭合；未引入新 BLOCKER）。
  - 复审残留 SHOULD_FIX（非阻断，已同批吸收）：SF-1 V1 黑名单派生源指错且缺规范字段排除；SF-2 无 opcode 协议 tie 值二义；SF-3 运行期未支持 opcode 失败形态；SF-4 "Core 解释 opcode" 措辞；SF-5 不变量缺"指针让位防饿死"；SF-6 主题文档 §6 未同步；SF-7 错误应答路径无首期 pilot（未映射地址 DECERR）。
  - 处置：SF-1..SF-7 已在修订 v2 后的同批文本修改中吸收（V1 黑名单改为 adapter-field-contracts + 显式清单并 MUST 排除规范字段名；tie 固定为 Put；运行期不支持 opcode 走 DecErr；opcode 为不透明规范值；补不变量 ⑨ 与 V2 防饿死判据；主题文档同步；V2 增未映射地址 DECERR 判据）。

## 4. 收口状态

- critic BLOCKER 已闭合（窄复审确认），oracle 最终 APPROVE；
- Status 从 Draft → Proposed → **Accepted**（2026-12-17 用户签批）；
- 关联 change 未立项 ⇒ 登记 `backlog: generic-interconnect-architecture`（ADR 元数据），AC 映射待 planner 立项后回填；
- 剩余 SHOULD_FIX 见上节（已在文本中吸收）；实现期需落：`interconnect-canonical-fields.md`、`interconnect-adapter-field-contracts.md`、护栏扫描扩展与共享窗口夹具。

## 5. 2026-12-17 dated 澄清（architect · planner 交回项）

- **事项**：ADR-092 §2.3 原要求「新组件登记 `.rddf/checks/chlib-naming-honesty-registry.md`」与
  `scripts/lib/chlib_naming_honesty.py` R1（`component_exists()` 仅 glob `include/chlib/*.h`）冲突（登记必红）。
- **澄清**：`include/interconnect/**` 不登记 chlib 命名诚实性登记表；命名诚实性由 ADR-093 D1 契约 +
  `verify_port_naming`/`verify_component_naming` + 评审承担；若将来需要 interconnect 专用登记表须新建
  `.rddf/checks/interconnect-naming-honesty-registry.md` + 独立护栏（`--self-test`，挂 `ci.yml` + `guard-reachability.md`），
  本期不默认。R8/G5 扩面与新增 `verify_interconnect_*.sh` 义务原样保留。
- **审查**：oracle（其他审查）判定 **APPROVE** —— 属无核心决策变更的 dated 澄清，与 B8（chlib 表 scope 限定）一致，
  不构成决策反转、无需新 ADR；提醒 planner 立项时 `<!-- touched-components: ... -->` 不要混入 interconnect 组件名
  （`chlib_naming_honesty.py` R3 以 proposal 含 `"include/chlib/"` 子串判定最近 chlib change）。
- **审稿轮次**：1 轮（oracle APPROVE）；未触及核心决策轴，不触发 critic 复审。

## 6. 2026-12-25 dated 修订（architect · 依 ADR-101 · 只增档不反转）

- **事项**：ADR-101（Proposed · 已双审闭合）新增「装配层 `include/interconnect/fabric/`（Component 形态）」与「多跳路由层 `include/noc/`（独立目录）」，需把这两项落进已签批的 ADR-092 D1（目录落点 + 形态纪律 + 措辞精度）。
- **改动**：`docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md` D1 段新增 dated 修订块（纯插入 +6/-0，原句逐字未动）：
  ① 保留「L1 引擎 = 类模板 helper（非 `Component`）」，另新增一档「装配层（`include/interconnect/fabric/**`）= `Component`」（`core/**` 仍 helper-only、不得出现 `__io`；`fabric/**` 属装配档而非 L1，只组装 L1+L2、不自实现协议语义/多跳路由）；
  ② 「目录落点」新增第 4 个子目录档 `include/interconnect/fabric/**`，并说明 `include/noc/**`（多跳路由层）是 L1 之上的独立目录（不属 interconnect 的三层）；
  ③ 「单跳静态译码交换」的「静态」仅指路由映射静态（MemMapped 即地址窗口表）—— 实测 L1 的 MemMapped 引擎含 per-slave 动态 grant + 轮转指针防饿死（`include/interconnect/core/mem_mapped_core.h:57-75,137,278-284,347,512-518`；ADR-092 D3 ②/⑨），仲裁是动态的；其余句不变。
- **oracle 第 1 轮**：判定 **APPROVE**（无阻断项；3 条可选 NIT 已采纳：证据行号补准、主语改为「L1 的 MemMapped 引擎」、「第 4 个子目录档」、`include/noc/**` 加「（多跳路由层）」标签、① 补「fabric/** 属装配档而非 L1」；另修正 ADR-101 D6 的「ADR-092 D2a ⑨」→「D3 ⑨」）。
- **critic 第 1 轮**：审查结论 **APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 无 BLOCKER · 无 SHOULD_FIX）。逐项确认：只增档不反转（原句逐字保留、目录落点纯增量、`include/noc/**` 与 D1:41 预留位同向）；「静态」精度化与 D3 ②/⑨ 一致（修复同文档自相矛盾，非反转）；与 ADR-101 D1/D2/D6 逐条对应；「L1 MUST NOT 出现具体协议字段名」不受影响（扫描面 = `core/**` + `canonical/**`）。
- **NITS（记录，不阻断）**：① 修订块为单个 bullet 内连续长句（与既有 dated 修订形态一致）；② `include/interconnect/AGENTS.md` 边界段尚无 `fabric/**` 行 —— 属实施期文档同步项（ADR-101 V1 已列）。
- **审稿轮次**：oracle 1 轮 + critic 1 轮（均 APPROVE）。
- **验证建议（交 fabric change）**：`git diff -- docs/adr/ADR-092-*.md` 应纯插入；`grep -c '__io' include/interconnect/core/**` 应为 0；fabric 立项时明确 `fabric/**` 在 `verify_interconnect_protocol_isolation` 词表扫描中的归属（fabric 需实例化 L2 adapter 类型，不能按 core/canonical 禁词口径扫，否则假红）。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：R-3 状态标注 dated 段（D2 跨族桥接 · 原文保留）+ 7 条 checkbox 收口。

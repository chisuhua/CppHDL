# ADR-093 —— 协议适配器契约、能力描述与全协议接口覆盖边界

- **Status**: **Accepted**（2026-12-17 用户签批 · metis 已吸收 · oracle 复审 APPROVE · critic 第 1 轮 REJECT（1 BLOCKER）→ 修订 → 复审 **APPROVE**（BLOCKER 闭合 · mergeable: yes））
- **Date**: 2026-12-17
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092（分层与规范模型）· ADR-087（`FullAdapter`/`LiteAdapter` 先例）· ADR-042 D5 · ADR-008 D2 · ADR-054 形态 E · ADR-091
- **关联 change**: `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/`（**已归档**）
- **AC 映射**: V1→A2a/A2b/A2c/A6 · V2→A3 · V3→A6 · V4→A6 · V5→A5 · V6→A2c/A7 · V7→A4/A2d/A7 · V8→A3
- **审稿指针**: `.rddf/reviews/ADR-093-protocol-adapter-contract-and-capability-matrix.md`
- **与既有 ADR 关系**: 不修订 ADR-087/088/091。

---

## 1. 背景与问题

ADR-092 定了分层与三族规范模型，但未钉死：适配器统一契约与接线纪律；能力缺失失败形态（静默 tie 是高频缺陷族）；
全协议接口覆盖边界与每协议排除项；CHI/TileLink-C 将来一致性引擎预留；自定义 NoC 插件契约。

## 2. 决策

### 2.1 **D1** —— 适配器契约 = `Ports + Adapter`（+ 有实际消费者时的 `Traits`）+ 显式通道模型

- **`XxxPorts`**：原生端口结构体，叶子平铺 `ch_in/ch_out`（ADR-042 D5）；**MUST 在宿主 `__io` 内**（ADR-088 D4，
  禁止脱离 `__io` 的内联装配；判定口径 = 全部递归叶子均为 `ch_in`/`ch_out`）。
  `rst_n` **留在 wrapper 根级 `__io`**，不进 `XxxPorts`（input-port registry / 接线护栏依赖）。
- **`ProtocolTraits`**：**仅当存在实际模板消费者时才定义**（别名/常量集），不预造全量 bool 汤，不造空壳（Zero-Debt）。
- **`XxxAdapter`**：四象限 `master_in/master_out/slave_in/slave_out` + **显式通道模型**
  （通道名/方向/角色/payload 类型/配对关系）；多通道协议（AXI 五通道、CHI 四通道、TileLink A–E、
  TL-C/CHI 的 snoop/probe 反向通道）的汇合/拆分/响应匹配/保序逻辑归 L2；「薄」= 不含通用路由/仲裁策略，
  非「纯字段拷贝」。
- **接线纪律**：`ch_stream` 遵守 ADR-054 形态 E ready 所有权（消费端 `<<=` 覆盖，默认恒就绪会静默丢拍）；
  `as_master()` 前置；改边须在 `Simulator` 构造前完成；沿用 `LiteAdapter`/`FullAdapter` 时序（输入在 build 前、输出在 build 后）。
- 扩展字段通过**单一**模板参数 bundle `ExtraHeader` 注入（固定宽度、受 ADR-091 D3.1 约束）；Core 仅解释规范字段，其余透传。

### 2.2 **D2** —— 能力不匹配 = 编译期 fail-closed；两张登记表分工固定

- Core/适配器提出的能力需求与 Trait/profile 不满足时 MUST 编译期拒收（`static_assert`/concepts），不静默降级/tie；
- **两张表分工**：
  - `interconnect-canonical-fields.md`（`.rddf/checks/`，owner = 关联 change 首批实现）：
    规范字段/枚举编码/保留位宽/必填性 —— 与 ADR-092 D2 共用同一载体；
  - `interconnect-adapter-field-contracts.md`（`.rddf/checks/`）：逐协议字段转接/tie/拒收/扩展头处置
    （schema：适配器/组件 | 协议 | 端口字段 | 方向 | 处置（转接/tie/生成/拒收/扩展头）| 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件）；
    **所有**固定字段在协议中缺失（`id`/`wstrb`/`corrupt` 等）须在此逐项登记 tie；**每条**配行为反例测试 + 改错必红变异（禁止抽样）；
- 不允许未登记字段默默接常量；未用字段不存在于 profile 类型。

### 2.3 **D3** —— 架构统筹全协议接口；实施分期；每行写明排除项与状态

架构侧统筹覆盖（主题文档 §4 为矩阵 owner）：AXI4 Full/Lite、**AXI4-Stream**、**Wishbone（classic / pipelined 分列）**、
**TileLink（UL/UH 只 A/D；C 为 A–E 通道视图）**、**CHI（REQ/RSP/SNP/DAT）**、AHB-Lite、Avalon-MM、**自定义 NoC**。

- **拟支持协议清单为封闭清单**（TL-XA 原子操作不在清单内），新增协议需更新矩阵（必要时新 ADR）；
  **⚠️ 2026-12-18 dated addendum（architect）**：封闭清单新增 **APB**（归 MemMapped 单拍）；各协议首期能力边界与
  AXI4 Full/Lite 新层接入由 [ADR-094](ADR-094-real-protocol-adapters-and-axi4-family.md) 承接（矩阵状态/排除项以
  ADR-094 D2/D3 为准）；
  **⚠️ 2026-12-17 dated 澄清（architect · 无核心决策变更）**：封闭清单约束**产品协议矩阵**，不限制实施期
  **合成 pilot** —— `pilot_mem`（MemMapped 合成协议，**非 AXI4**）与 `pilot_noc`（自定义 NoC 协议，归矩阵
  「自定义 NoC 协议」行）是 profile/pilot 实例，不新增矩阵产品协议行；pilot 的具体命名/目录由 planner/change
  决定，既有 AXI4 Full/Lite 接入新层仍属 ADR-092 D1 的非承诺项；每个 pilot 仍须遵守 ADR-093 D1/D2/D3
  （Ports/Adapter/字段契约表/手推期望/双后端 parity/变异）。
- 未实施协议只占矩阵行，不建占位适配器文件（Zero-Debt）；
- 矩阵每行必含：profile 家族、通道模型、多拍/分帧、ID/outstanding、响应/错误（含 `d_denied`/`d_corrupt`；
  A 通道请求字段另含 `a_mask`/`a_corrupt`）、状态（当前/未实施/只接口）、排除项；
- 实施分期由 planner/change 决定；不得因分期改契约；
- 每协议交付含：Ports/Adapter + 字段契约表（转接/tie/生成/拒收/扩展头）+ 手推期望双后端 parity + 变异反例；
- 首期显式延后/排除项：WRAP、AHB-Lite/Wishbone classic 突发重建、多 outstanding/乱序、跨族桥接实现、
  TL-XA 原子操作、TL-UH Hint/Arithmetic/Logical 实现（仅 opcode 字段预留）、AXIS 无 TLAST 连续流（显式排除）。

### 2.4 **D4** —— 一致性边界与将来引入路径（唯一 owner；不造空钩子）

- 本期 CHI/TileLink-C **只做协议层包接口/通道/flit 字段与握手适配**（CHI 链路层 credit/retry/CRC 不在本期；
  若接 credit 链路层另做 shim）；cache 一致性状态机/snoop 策略不在本期，不声称协议合规；
- 预留以**显式规范字段** + 结构性约束表达（不新增无消费者空模板参数/空 Trait）：
  1. `PacketChannel` 的通道类型可扩展；**`opcode` 是规范字段**（固定宽度 `ch_uint<N>`，保留位宽/编码登记
     `interconnect-canonical-fields.md`）⇒ 将来一致性 opcode 命名空间有载体，具体映射由**未来 ADR**定义；
  2. 将来一致性引擎作为 **L3 扩展层**消费规范流，不改写 L1 规范模型/Core 契约；
  3. 需要新 Trait/新通道时按新 ADR 增量扩展。

### 2.5 **D5** —— 自定义 NoC 协议接入 = Ports/Adapter（+ 可选 Traits）+ 扩展头；路由算法归 L1 之上的使用方组合

- 自定义协议 MUST 归入三族之一（推荐 PacketChannel + `ExtraHeader`）；用户提供 Ports/Adapter（+ 必要时 Traits）；
- Core 仅解释规范标准字段（MemMapped addr / PacketChannel 的强制 `dst`）；`opcode` 仅作**不透明规范值**携带/与受支持集合比对（语义映射只在 L2 + 字段表）；
  L2 可把自定义/扩展头字段**纯字段映射**到 `dst`/`opcode`；Core 不解释其余扩展头字段；
- 需要**路由算法**（XY/源路由/自适应等，非静态 `dst` 字段映射）时，使用方须在 **L1 之上的独立组合/模块**实现选路
  （不得放 L2，不宣称 Core 提供 NoC 路由）；
- Core 只提供通用交换原语（复用 chlib mux/demux/arbiter/fifo/fork/join 等）+ 静态译码描述符；
  L1 = 单跳静态译码交换，**不是多跳 NoC fabric**；路由算法不在架构/Core 内。

### 2.6 **D6** —— 适用边界（与 ADR-092 D1 一致）

单时钟域（ADR-008 D2）；顶层端口平铺（ADR-042 D5）；接口级适配不承诺合规；不改既有 stream-bus/chlib 契约；
宽 payload/顶层 >64 位受后端约束（拆分 + 产物面测试）。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 适配器契约 | **A 运行期动态注册表** | ❌ 拒 | 建图期硬件图；运行期分支延迟暴露能力错误 |
| 适配器契约 | **B 每协议自由写法无契约** | ❌ 拒 | 无法插拔/无法统一验证 |
| 适配器契约 | **C `Ports+Adapter(+Traits)` + 显式通道模型（本 ADR D1）** | ✅ 采纳 | 与既有适配器先例一致；多通道可表达；不造空 Traits |
| 能力缺失 | **A 静默 tie 默认值** | ❌ 拒 | 本仓高频静默缺陷族 |
| 能力缺失 | **B 编译期 fail-closed + tie 登记 schema（本 ADR D2）** | ✅ 采纳 | 缺陷提前暴露；tie 可追溯可测 |
| 一致性边界 | **A 本期完整实现一致性引擎** | ❌ 拒 | 范围膨胀，与用户边界冲突 |
| 一致性边界 | **B 只接口适配 + 空钩子预留** | ❌ 拒 | 空钩子无消费者，是死代码/空洞判据（Zero-Debt） |
| 一致性边界 | **C 只接口适配 + 显式 opcode 字段/结构性预留（本 ADR D4）** | ✅ 采纳 | 预留有字段载体；不造空壳；未来经新 ADR 在 L3 扩展 |
| 自定义 NoC 接入 | **A Core 增加自定义路由字段/算法支持** | ❌ 拒 | Core 无法协议无关；越界 NoC 能力 |
| 自定义 NoC 接入 | **B 三族映射 + 扩展头透传 + 路由算法归 L1 之上组合（本 ADR D5）** | ✅ 采纳 | Core 零感知；边界清晰 |
| 全协议范围 | **A 只按当前实现协议设计契约** | ❌ 拒 | 后续协议迫使改 Core/契约 |
| 全协议范围 | **B 架构统筹封闭清单 + 矩阵状态/排除项 + 实施分期（本 ADR D3）** | ✅ 采纳 | 前期统筹、实施分批；未实施不假称可用 |

## 4. 后果 / 代价

**正面**：统一可验证适配器契约；能力缺失编译期暴露；tie 可追溯可测；协议矩阵/排除项清晰；自定义 NoC 插件化；一致性预留有显式 opcode 载体。

**负面 / 风险**：每协议需字段契约表 + 全套反例测试，交付成本高；矩阵含未实施项存在误读风险（状态列/排除项缓解）；
首期 cap（单 outstanding/按序、无变长头、无 WRAP、无 CDC）限制复杂协议直用；
宽 flit/顶层 >64 位需拆分；预留仅为字段/结构边界，未来一致性仍需新 ADR 与 L3 实现工作。

**回滚路径**：新层独立并行 ⇒ 回滚 = 删除 `include/interconnect/**` + 撤回护栏扫描扩展 + 撤登记表条目/矩阵行；
既有 `include/chlib/**`/`include/axi4/**` 零改动。

## 5. Verification（前瞻验收判据 · 目标态；均须在关联 change AC 落具体命令/基线）

- [x] **V1**（未来，可机判）**适配器交付完整性**：change 明确列出本期交付协议集合，**至少** MemMapped 一个 +
  StreamLink 一个 + PacketChannel 一个 pilot（不得以「推迟并登记」豁免）；每个已交付协议具备 Ports/Adapter +
  字段契约表（含排除项/丢弃字段/错误映射/缺失字段 tie）+ 手推期望双后端 parity + 映射变异必红。
- [x] **V2**（未来，可机判）**能力编译期拒收**：负例 TU（单拍协议请求 burst / 未实现 opcode / 超能力配置）编译失败且
  diagnostic 含固定 `static_assert` 子串；正例 TU 编译通过对照。
- [x] **V3**（未来，可机判）**tie 契约可追溯**：`.rddf/checks/interconnect-adapter-field-contracts.md` 存在且条目合 schema；
  `id`/`wstrb`/`corrupt` 等缺失字段 tie 逐项登记（含 `interconnect-canonical-fields.md` 分工）；
  **每条** tie 绑定捕获测试名，改错 tie 的变异测试必红（禁止抽样）。
- [x] **V4**（未来，可机判）**协议矩阵完整性**：主题文档 §4 每行含 profile/通道/状态/排除项/错误码；
  TL UL/UH=A/D、TL-C=A–E；AXIS 注明 `TLAST` 显式 sideband、多拍/分帧必须带 `TLAST`、无 TLAST 连续流为排除项、
  `TID/TDEST` 可选；Wishbone classic / pipelined 分列；自定义 NoC 归三族；未实施项标「未实施」；
  `d_denied`/`d_corrupt`/`a_mask`（及 A 通道 `a_corrupt`）在 TL 行/字段契约表显式列出。
- [x] **V5**（未来，可机判）**一致性边界与预留**：文档声明 CHI/TL-C「只协议层包接口适配、合规与一致性不做」；
  **`opcode` 字段存在且为 `ch_uint<N>`**（MemMapped 命令流 + PacketChannel payload），编码/保留位登记
  `interconnect-canonical-fields.md`；L1/Core 无一致性状态机；不预置无消费者空 Trait/空模板参数（评审 + 结构检查）。
- [x] **V6**（未来，可机判）**扩展头与 Core 稳定性**：自定义 NoC pilot 的 `ExtraHeader` 哨兵字段跨 Core 逐位保持
  （含反压/多拍）；**首个含 Core 的 pilot 落地 commit → 后续新增第 2 个 L2 协议的 commit，
  `include/interconnect/core/**` 目录 diff 为空**（同 change 多 pilot 时按 pilot 分批 commit 比对）；
  L1/L2 无路由算法（按 change AC 允许的静态译码白名单 + 禁止项清单）。
- [x] **V7**（未来，可机判）**边界保持**：既有 stream-bus / chlib 既有契约测试全绿且改动为空（基线+路径清单进 change AC）；
  顶层端口平铺/单时钟域结构检查通过；**>64 位内部 payload 与顶层拆分的产物面用例必跑**（无条件）。
- [x] **V8**（未来）**跨族桥接**：明确不在首期验收；首期只保留「禁止隐式跨族连接」类型约束；待真实消费者另立 ADR/change。

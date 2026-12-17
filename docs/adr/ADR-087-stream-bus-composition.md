# ADR-087 —— 总线**内部数据面 = ch_stream 组合**，编译期按协议实例化路由引擎（一期含 AXI4-Lite + Full）

- **Status**: **Accepted**（**rev.4** · 2026-12-08 · 决策被接受）—— 覆盖 **rev.1 的 D1–D7** + **rev.2–rev.4 的 D8 扩展面**
  （D8 = 读侧轮转规范载体 + 第 5 条 MODIFIED + ⑭ 提级）。
  **审稿链（终态）** = oracle **1 轮 rev.1（APPROVE 附阻断条件）** + critic **5 轮 rev.1（B1–B12 闭合）**
  + oracle **1 轮 rev.3（独立审查 · REJECT）** + critic **1 轮 rev.3（APPROVE_WITH_CONDITIONS · mergeable: yes · 无 BLOCKER）**；
  **轮次流水与逐条处置见 `.rddf/reviews/ADR-087-stream-bus-composition.md`**（不在本行承载）。
  - **rev.2（2026-12-08）· 已并入 rev.4**：新增 **D8**（读侧轮转的规范载体裁定）+ D7 增第 4 条 MODIFIED 义务（3→4 条）。
  - **rev.3（2026-12-08 · oracle 独立审查 REJECT 后修订）**：用户裁决 **⑰ 提升为第 5 条 MODIFIED** + **⑭ 提级**
    ⇒ MODIFIED 义务 4→**5 条**；**订正** rev.2 的第 3 层论证（`:152` 推导不成立）、**补齐** V13 的指针表示前提
    （one-hot 形态下变异恒绿）、**消解** `:136` 第 3 点与 `:369` 的冲突。
  - **rev.4（2026-12-08 · critic 第 1 轮 APPROVE_WITH_CONDITIONS 后修订 · 本版转正）**：critic 第 1 轮判
    **APPROVE_WITH_CONDITIONS · mergeable: yes · 无 BLOCKER**（6 SHOULD_FIX + 4 NITS）⇒ rev.4 **全量处置**
    （**不改裁定面**：第 4/5 条 MODIFIED 的条款文本逐字未动，只改台账 / 措辞 / 护栏 / AC 载体）。
    ⚠️ **转正依据**：critic **无 BLOCKER** ⇒ 按评审规则「无 BLOCKERS + 有 SHOULD_FIX → 记录后放行」；
    ADR 完成标志的「BLOCKER 复审闭合」条**不触发**。⚠️ **rev.4 的 6 SF 处置经用户人工审阅接受**（未再开 critic 复审 —— SHOULD_FIX 不要求复审）。
- **Date**: 2026-12-07（**rev.2 / rev.3 / rev.4**: 2026-12-08）
- **Author**: architect 角色（build agent）
- **Parent**: capability `chlib-stream-semantics`（ADR-045）· `chlib-stream-ready-ownership`（ADR-054/055/056/057）·
  `axi-interconnect-routing`（互连 8 条不变量）· `axi4-full-slave-burst` · ADR-042 D5（顶层不用 bundle 承载 TB 接口）
- **关联 change**: `openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/`（**change A** · 立项 change · 承载 **5 条** MODIFIED delta —— rev.3 起）
  + `openspec/changes/archive/2026-12-09-stream-bus-composition-purpose-2026-12/`（**change B** · `skip_specs:true` · `## Purpose` 专用载体）
  ⇒ AC 映射 = 母 improvement `.rddf/improvements/stream-bus-composition-2026-12.md` §3 的 V1a–V21 + 前置门（见下方「AC 映射」行）
- **关联 ADR**: **ADR-082**（从口面收敛 = 不采纳 · 与本篇**正交**：那篇论「是否**加**窄总线」，本篇论「已有总线**内部**怎么组合」）·
  **ADR-083**（地址单一真相 · D6 明示不引入自动分配）· **ADR-081**（窗口表不重叠守卫 · 本篇沿用）
- **证据载体**: `docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md`（Spike A / B / B2 / C / D 的复现命令与实测输出）
  —— **可枚举的实测清单不进本文正文**（ADR 不承载过程日志）
- **AC 映射**: **已回填**（2026-12-08 · 立项后）⇒ V1a/V1b/V1b′/V1b″/V2–V21 + 前置门 + 规范面
  ⇒ 对应 change A 的 `tasks.md`（P0–P4 批次 + T6 收口）；母 improvement = `.rddf/improvements/stream-bus-composition-2026-12.md`
- **超长自检**: 正文 > 250 建议线 ⇒ 判定 = **决策 + 后果 + 前瞻判据**（**非**设计规格）⇒ ⇒ **不拆分**。
  超出来源 = 四轮审查强制落地的**可判据 MUST**：D2 平面分述表（live-until-locked）· D3.1 分工 ·
  D4 两张表 · D7 修订义务（三条分通道 + 双 change）· V1a/V1b + V2–V18 判据。
  可枚举清单（spike 实测输出 / 逐条 finding 处置）**已外置**到 `docs/architecture/2026-12-07-*.md` 与
  `.rddf/reviews/ADR-087-*.md` ⇒ 正文只剩决策与前瞻判据。若后续仍嫌长，拆分点 = D7（可独立成"规范面同步"短 ADR）。

---

## 1. 背景与问题

### 1.1 现状事实（可复核）

| # | 事实 | 证据 |
|---|---|---|
| ① | **Lite 互连的数据面已完全由 stream 组合**：AW/AR = `stream_mux`→`stream_demux`，W = 每 master demux→每 slave mux，B/R = 每 slave demux→每 master mux；内部**不手写** `ready` 转发 | `include/axi4/axi_lite_crossbar.h:522-784`（头注释 `:12-24` 明文约束） |
| ② | **Full 互连（4×4）零 stream**：5 通道全部手写 valid/ready 与逐通道 decode/arbitrate，116 个端口声明、1104 行 | `include/axi4/axi_interconnect_4x4.h`（全文无 `ch_stream`） |
| ③ | **Lite 互连的 master/slave 数是类常量**，不是模板参数（从口面是 114 根具名端口；`b_demux`/`r_demux`/`b_mux`/`r_mux` 共 **21 处** `stream_demux`/`stream_mux` 实例、`b_demux{`/`r_demux{` 两个 7 项 initializer list **硬编码穷举**） | `axi_lite_crossbar.h:56-59` · `:617-632` · `:726-741`；ADR-082 事实②③ |
| ④ | **多拍在仓内一律手写 FSM**（AXI4 Full slave、TCM slave、I/D-Cache burst fill、端口 mux），从不经 stream | `axi4_full.h` · `tcm_axi_slave.h` · `cpu/cache/{i,d}_cache_sync.h` · `tcm_axi_port_mux.h` |
| ⑤ | **`ch_stream<T>` 只有 payload/valid/ready**，无 last/beat 计数；`demux<T>` 的默认值是硬编码 `0_d`（非数值 payload 编译失败） | `bundle/stream_bundle.h:19-24` · `chlib/logic.h:181-191` |
| ⑥ | **`ch_fragment<T>`（data_beat/last/first）存在，但挂 `ch_flow`（无 ready）且只在 `samples/` 用**，从未进总线 | `bundle/fragment.h:16-38` · 消费者仅 `samples/spinalhdl_stream_example.cpp` / `samples/nested_fragment_demo.cpp` |
| ⑦ | **框架无端口反射**：`__io` 展开成静态 `struct io_type`；`manifest.cpp` 的 `cpp_member` = 节点名减 owner 前缀（无反射 ⇒ 唯一存活的是显式命名串） | `include/core/io.h:319-329` · `src/rtl_emit/manifest.cpp:195-204` · `scripts/verify_port_naming.sh` 头注释 |
| ⑧ | **端口命名棘轮**已登记 **1432** 条未具名豁免；分析器只扫 `__io(...)` 块内文本 | `scripts/verify_port_naming.sh:64` · `scripts/lib/port_naming.py:34-45` |

### 1.2 问题

「用 stream 组合总线、按协议在编译期实例化」在 Lite 上已有半个实证（事实①），但要把它推到**一期含 Full**，有三处结构性缺口互不独立：

1. **多拍没有运输格式**（事实④⑤）。Lite 是单拍协议，所以"一笔事务 = 一次 stream 握手"成立；Full 的一笔事务 = `len+1` 个 beat 且路由必须全程锁定。若为此改造 `demux` 或引入 `ch_fragment` 组合子族（事实⑥），改动面大且无判别力证据。
2. **端口面无法自动生成**（事实⑦）。每加一种协议就要复制 19–30 根具名端口；`__io` 是静态声明，框架不反射 ⇒ 若不做任何事，"总线编译器"在端口面上仍要人肉书写。事实⑧说明端口命名还有一条**文本级**护栏，任何新端口形态都必须让它继续承重。
3. **可泛化边界未定义**。把"协议差异"错泛化会**静默错路由**（比不泛化更危险）；而不泛化则本 ADR 没有价值。必须**逐项**裁定哪些能进通用引擎、哪些必须每协议显式写。

### 1.3 本次实证（结论摘要）

| spike | 假设 | 结论 |
|---|---|---|
| **A** | `{last, data}` 打包成 `ch_uint<W+1>` 可原样穿过 `stream_mux`/`stream_demux`，反压不被破坏 | ✅ **成立**（含反压、bit8=last 穿越）|
| **B** | 端口**结构体**（装真 `ch_in`/`ch_out`）放进 `__io` 可得真实唯一顶层端口 | ✅ **成立**（仿真隔离 + 生成 Verilog 端口表正确） |
| **B2** | 该形态下 `manifest` / `.verif` 解析链仍可用 | ⚠️ **可用但口径变**：`cpp_member = m0_awaddr`（= 前缀+成员名），**不是** C++ 路径 `io().m0.awaddr` |
| **C** | **裸** `stream_mux` 在 stall 期间改 `select` ⇒ payload 变值 | 🔴 **已实测复现**：`0xA5 → 0x13C`（未完成握手下变值）；把 `select` **寄存器化**（不是直接接组合选择）后稳定 ⇒ **选择信号 MUST 来自寄存器，MUST NOT 是裸组合**（D2 不是选择而是必需；具体锁存时机按 D2 平面分述表） |

> 详细复现命令与输出 = 证据载体文档（§元数据「证据载体」）。本文只用其结论。

---

## 2. 决策

> **决策面 = D1–D6。D1 定目标与范围，D2/D3 定两个使能形态，D4 定泛化边界，D5 定迁移安全，D6 定不做的事。**

### 2.1 **D1** —— 目标形态：**内部数据面 = `ch_stream` 组合**，一期**同时**覆盖 Lite 与 Full

> 「总线」= **编译期按协议描述符实例化的路由引擎**：通道平面由 `ch_stream` 组合子（`stream_mux` / `stream_demux` /
> `stream_arbiter_round_robin`）拼接，**内部 MUST NOT 手写 `ready` 反压转发**（沿用 ADR-054/056 的 ready 所有权）。

- 一期范围 **MUST** 同时包含 AXI4-Lite 与 AXI4 Full。**只做 Lite 不算达成** —— Lite 已被事实①证明，不构成新证据。
- 判据落点：**同一个通用引擎**（模板）至少实例化出 Lite 与 Full 各一个互连；Lite 的既有 `AxiLiteCrossbar` 作 **golden 对照**。
- ⚠️ **本 ADR 不承诺"生成 RTL 的编译器"**：它承诺的是"**按协议描述符在 C++ 编译期实例化**路由引擎"。
  端口面（D3）与多拍（D2）各自有显式形态，不靠元编程"自动发现"协议。

#### 2.1.1 事务抽象的**定义方向**：由 **Full** 定义，Lite 是退化实例

> **一笔事务 = 带 `last` 的 beat 流**（`last ≡ 1` 即单拍）。Lite 的打包 payload 里的 `last` 位 **恒为常量 1**。

- **引擎按"等到 `last` 才释放 `active` / 才轮转仲裁指针"实现**，对 Lite 天然退化为单拍释放。
- 反过来做（先按 Lite 单拍语义、再给 Full 打补丁）会产出**两个方向的静默错**：
  - *Lite 泄漏进 Full*：`active` 在首拍清 ⇒ Full 的后续 R beat 被 `r_demux` 继续从从口消费并**静默丢弃** ⇒ master 等 `rlast` 永久挂死；
  - *Full 泄漏进 Lite*：若 Lite 的 pack **不含** `last` 位、而引擎按"等 `last` 释放"，则 `last` 恒 0 ⇒ `wr_act` **永不清零** ⇒ 第 2 笔起 `awready` 恒 0（**第一笔能过、第二笔挂死**——单笔激励抓不到）。
- ⇒ ⇒ **实施顺序**：先写 Full 的描述符与 beat 抽象，再回填 Lite。**golden 不定义抽象**（Lite 实例只做验收对照）。
- ⇒ ⇒ 判据要求：每个 master MUST 连续 ≥2 笔事务（V1a），专门抓"`active` 永不清零"。

### 2.2 **D2** —— 多拍运输格式 = **打包宽 `ch_uint`**；burst 路由锁 **MUST 在 stream 之外**

- 多拍信息（`last` / beat 计数 / ID 等）**MUST** 打包进位宽型 payload（例：`ch_uint<DATA_WIDTH+1>`，MSB = last），
  与既有 crossbar 的 `AwPayload = ch_uint<ADDR_WIDTH+2>` 同型（事实①的既有做法）。
- **MUST NOT** 为多拍改造 chlib 组合子：不改 `demux` 的 `0_d` 默认值、不引入 `ch_stream<ch_fragment<T>>` 组合子族、
  不改 `stream_mux` 的快路径判据。理由（两条，都实测）：
  1. Spike A 证明打包形态**零改动**即可承载 `last`；
  2. **打包 `ch_uint<N>` 是唯一与 `stream_fifo` 现实现天然兼容的 payload 形态** —— `stream_fifo` 内部是
     `sync_fifo<ch_width_v<T>, …>`（只存原始位），回写是 `result.pop_stream.payload = fifo_result.q_async`
     （`ch_uint<W>`）；bundle 只有 `operator=(const Derived&)`（节点重绑定）⇒ **bundle payload 无法从 `ch_uint` 回写**。
     ⇒ ⇒ 选打包形态不是"更省"，而是**结构上只能这样**。
- ⚠️ **`stream_fifo` 不在本引擎一期使用**（见 D4「必须显式写」的说明）：Spike A 未覆盖 fifo、且它是本仓踩坑最多的
  组合子（`stream.h:408-488` 的 7 段警示）。若未来某路由需求确需 fifo，须补 Spike C′ 再纳入。
- **route / grant 的机制 MUST 按平面分述**（**不是**一个统一的 "select 锁存寄存器"）：

  | 平面 | 选择信号来源 | 何时更新 / 保持 | 现状证据 |
  |---|---|---|---|
  | **AW / AR**（命令平面，单拍） | **live-until-locked**：`select = locked ? grant_lat : live_grant`。`live_grant` = `round_robin_selector` 输出的组合当拍仲裁结果；`grant_lat` = 首次发出 `valid` 时锁存的仲裁结果寄存器 | 空闲（未 `valid`）⇒ 用 `live_grant`（**0 拍**，与 golden 一致）；一旦 `valid` 抬起、`ready` 未到 ⇒ 切到 `grant_lat`（**stall 期间不变**）；`fire` 后解锁 | 见下方 B8/B9 说明；`axi_lite_crossbar.h:524-543`（永远活 grant，**stall 期会变** = 偏差）；`axi_interconnect_4x4.h:968-972`（`aw_ptr` 在 `wr_done` 轮转）合规参照 |
  | **W**（写数据，多拍） | **AW 握手锁存**的 `wr_route` | 锁存值，保持到 **B 握手** | `axi_lite_crossbar.h:575-603`（`w_demux` select = `wr_route[i]`）· `:795-796`（`aw_mine` 锁存 `wr_route`） |
  | **B** / **R**（响应，多拍） | **握手锁存**的 `wr_route` / `rd_route` | B 保持到 B 握手；R 保持到 **末拍 `rlast`** | `:643-657`（`b_mux` select = `wr_route`）· `axi_interconnect_4x4.h:975-982`（`rd_route` 在 `ar_hs`）· `:992-1003`（`rd_active` 在 `r_hs & rlast`） |

  ⇒ ⇒ **live-until-locked 是本 ADR 定的形态**，它同时满足三条约束（trilemma 的解）：
  - **保 0 拍等价**：空闲时用 `live_grant` ⇒ AW/AR 转发与两个 golden 一样是**组合 0 拍**（不引入 +1 拍）；
  - **保 stall 稳定**：`valid && !ready` 窗口切到 `grant_lat` ⇒ 另一 master 加入也不会让从口看到的选择/载荷变化（Spike C 的失败形态被消除）；
  - **不违反 spec 的"握手决策用当拍 grant"**：**首次**握手决策（`valid` 抬起那拍）确实用当拍 `live_grant`；只有在"已举起 `valid` 但 `ready` 未到"的窗口才用锁存值 —— 而这正是 spec `:93-95` 未覆盖的窗口（它只要求"握手当拍用当拍解码"，`valid` 抬起那拍已满足）。

- **仲裁指针的轮转条件 MUST = 事务真正完成**（写侧 = 当前 grant 指向 slave 的 `bvalid && bready`；
  读侧 = **修订后** `:136` 第 4 点的「事务完成拍」——`&& rlast` 是其 **AXI4 Full** 的 mapping，
  **AXI4-Lite** = 唯一响应拍）—— 这是**主 spec** `axi-interconnect-routing:136` 第 4 点的 MUST，
  新引擎 MUST 遵守。
  ⚠️ **rev.3 订正（oracle M2 · 履行 §2.8.3 的引用更新 MUST）**：rev.2 此处写「读侧 = `rvalid && rready && rlast`
  —— 这是**已签批主 spec** `:147-151` 的 MUST」⇒ ⇒ 该句在 **D8 归档前是假的**（主 spec 字面**没有** `rlast`）
  ⇒ ⇒ 且会让 builder 认为读侧**无需** delta（正是 D8 要堵的失效模式）⇒ ⇒ 改为「修订后 `:136` 第 4 点」。
  ⚠️ **现状分叉（如实登记）**：`AxiLiteCrossbar` 在 `aw_fire`/`ar_fire` 推进指针（`:805-806` / `:823-824`），
  这与「事务完成才轮转」**不一致**（Lite 在单 outstanding 下多数场景等价，但契约面是偏差）；
  `AxiInterconnect4x4` 在 `wr_done`/`rd_done` 推进（`:968-972` / `:1005-1010`）是**合规**参照。
  ⇒ ⇒ **新引擎 MUST 按 spec（完成时轮转）**；V1a 的"Lite 逐拍等价"**不覆盖**该格（单请求者、指针时机不可观测）
  ⇒ ⇒ **由 V13 单独判**（见 §6⑪）；不得反向把旧偏差固化成规范。
  ⇒ ⇒ **MUST NOT 用"每个 beat 都 `fire`"的条件去更新 W/B/R 的选择信号**（多拍通道每 beat 都 `fire` ⇒ burst 中途重路由）。
  ⇒ ⇒ **MUST NOT 用活地址/活 grant 转发 W/B/R**（AGENTS.md 互连层第 1 条 + ANTI-PATTERNS 首条）。

- ⚠️ **组合 `select`（无锁存）在多拍通道上是错的**：Spike C 已实测 —— 裸 `stream_mux` 的 payload 是组合
  `mux(payloads, select)`（`stream.h:879`），若 `select` 在 `valid && !ready` 窗口内变化，payload 会在
  **未完成握手下变值**（`0xA5 → 0x13C`）。
  ⇒ ⇒ **W / B / R 平面的 select MUST 是锁存寄存器**（握手锁存的路由），**MUST NOT** 直接接组合选择。
  ⇒ ⇒ **AW / AR 平面 MUST 用 live-until-locked（见上表）**：空闲用组合 `live_grant`、`valid && !ready` 窗口用 `grant_lat`。
  **MUST NOT** 把"每个 select 都是寄存器"当 blanket 规则 —— 那会强加 +1 拍、破坏 V1a/V16 的逐拍等价（B9）。
- ⚠️ **"始终用组合活 grant"不是可接受形态**：`round_robin_selector` 的 `grant` 是 `request` 的**纯组合函数**
  （`selector_arbiter.h:184-239`：逐位 `select(req_at_pos & !valid, …)`，只有 `ptr_reg->next` `:172` 是寄存器）
  ⇒ ⇒ 若另一 master 在 `valid && !ready` 窗口内举起请求，`request` 集合变 ⇒ grant 组合切换 ⇒ 从口看到的
  payload/目标从口在未完成握手下变化（违反 V10）。⇒ 这就是 live-until-locked 必须存在的理由。
- ⚠️ **打包 payload MUST NOT 暴露为顶层端口**：Verilator 后端对 `ch_in`/`ch_out` 有 **64 位上限**（ADR-035 R3）。
  `{last, data}` 在 `DATA_WIDTH = 64` 时是 **73 位**（=`64+8+1`）⇒ ⇒ 双后端测试的观测口**MUST**拆字段对外。
  ⚠️ 该 73 位在**内部**线上跑（端口上限只管端口）—— 但**本仓无实测先例**，见 §6 ③ 的立项前置门。

### 2.3 **D3** —— 外部端口面 = **端口结构体 + 实例前缀**（每协议一次、每实例一行）

> 每个协议写**一次**「端口结构体」（成员是真 `ch_in`/`ch_out`，构造时接名字前缀），实例化处只给前缀：
> `__io(LiteM m0{"m0_"}; LiteM m1{"m1_"};)`。Spike B/B2 已证：端口照常注册、生成端口名正确、`manifest` 可用。

⚠️ **2026-12-12 dated 术语澄清（architect · 无决策变更）** —— 本条的「**端口结构体**」= 成员**本身即**
`ch_in`/`ch_out` **节点**的聚合 ⇒ ⇒ 与 **ADR-062 §2.6 所禁的「bundle / `ch_stream`」**（成员**不是**端口 ⇒ 跨层走
隐式端口 + `CHWARN`）**是两个不同的东西** ⇒ ⇒ 二者**不冲突** ⇒ ⇒ 「端口结构体作成层组件接口」**不违反** ADR-062
（其叶子即端口 ⇒ 满足 ADR-062 决策①）⇒ ⇒ **判定口径 =「全部递归叶子均为 `ch_in`/`ch_out` 节点」；混合叶子聚合不在本次澄清范围。本段仅区分既有端口结构体与非端口 bundle，不新增任意嵌套聚合的发射能力承诺。**
⇒ ⇒ **方向参照**：`ch_in`/`ch_out` 的方向以**持有该 `__io` 的 wrapper** 为参照；`FullSlavePorts` 是 `FullMasterPorts` 的**镜像**（成员方向相反 · 各自相对其 holder 成立）。
⇒ ⇒ 跨 ADR 指针（**四载体互相引用**）：**ADR-062 §2.6** · **ADR-088 §2.4 D4** · 用户指南 **D1**。

#### 2.3.1 分工（**决策级，必须与 D4 一起读**）

> **数量参数化作用在【引擎】**（`StreamEngine<M, S, Desc>`，内部 `std::array` 尺寸由 M/S 推导）；
> **端口面按具体 (M,S) 实例化**（每产品一个薄 wrapper）。

- **端口面的"每实例一行"是当前可接受的形态，但它不是唯一形态**（Spike D 实测）：
  `vector<unique_ptr<ch_in/ch_out>>` + 循环命名可让端口**数量与名字都随模板参数变**
  （实测 `VecDut<3>` 得到 `top_m0/m1/m2`；`ParDut<3>` 可循环驱动且生成 Verilog `top_min0/mout0 …`）。
  ⇒ ⇒ 本章选"具名结构体实例"（每实例一行）而非"参数化集合"，理由是**访问语法**：
  具名结构体让 `describe()` 写 `io().m0.awaddr`（可读、可 grep）；集合形态是 `io().p.in[i]`（索引式）。
- ⇒ ⇒ **数量若必须随 N 变**，走"D3 Spike D 形态"（集合 + 循环命名），**不必**退到选项 E（文本生成）。
  ⚠️ 集合形态的**完整 AXI face**（19 字段 × 2 方向 × M 实例）机制同型但**未实测** ⇒ 见 §6⑨。
- 依据：`__io` 是静态 `struct io_type`（`io.h:319-329`），框架**无端口反射**（事实⑦）—— 但这**不阻止**
  在 `io_type` 里放一个**构造期循环填充的容器**（端口在构造期注册，与容器类型无关）。
  原"数量无法随模板参数变"的断言**已被 Spike D 证伪**，不再作为决策依据。

#### 2.3.2 其余义务

- **MUST** master face 与 slave face **两份**结构体（方向不同，不可共用）。
- **MUST** 每个实例给**唯一前缀**（否则顶层端口名冲突）。
- **MUST NOT** 用 bundle **信号**承载顶层端口 —— ADR-042 D5 逐字不变（本篇用的是"结构体里的真端口"，不是 bundle 信号）。
- **代价义务（与 D3 同批，缺一则 D3 不成立）**：
  1. **文本扫描型护栏 MUST 同步扩展**（结构体形态对它们是**同一种失明**，已实测其一）：
     - `scripts/verify_port_naming.sh`（当前对该形态**判 0 个端口**，1432 条豁免棘轮失明）；
     - `scripts/verify_input_port_additions.sh`（按 `__io` 体内 `ch_in<` 文本找"新增端口 + 实例化点" ⇒ 结构体形态下实例面归零）；
     - `scripts/verify_input_port_required_registry.sh`（登记表双向校验依赖别名/端口文本）；
     - `scripts/verify_rst_n_wiring.sh`（`COMPONENTS_W_RST_N` 清单 + per-test-case 文本检测）。
  2. **`verify_axi_window_overlap_guard.sh` 发现式扫描**（`include/axi4/**` 中读 `Map::windows` 者）会**自动发现**新引擎
     ⇒ ⇒ 新引擎 MUST 登记为窗口表消费者 + 每产品或引擎一条重叠 TU（该守卫的 G1/G4/G5）。
  3. 既有 P1 不变式「端口名可解析到 C++ 成员名」**改写**为「端口名 = **实例前缀 + 成员名**」，
     前缀规则 MUST 文档化（Spike B2：`cpp_member = m0_awaddr`，C++ 路径是 `io().m0.awaddr`）。
  4. `.verif` DSL 的标识符 MUST 用**端口名**（`m0_awaddr`），不是 C++ 访问路径。
- **降级路径（用户已接受的备选）**：若实施中发现结构体形态有不可解障碍 ⇒ 退回"端口面手写、仅内部路由自动生成"
  （= 现状 crossbar 的分工）。该降级**不改本 ADR 其余决策**。

### 2.4 **D4** —— 泛化边界：**可参数化** 与 **必须每协议显式写** 逐项裁定

**可进通用引擎（MUST 参数化）**：

| 项 | 现状缺口 |
|---|---|
| master / slave 数量 | 现在是**类常量**（事实③）⇒ MUST 变模板参数 |
| 各通道的 payload 打包类型 | 每通道一个 `using XxxPayload = ch_uint<…>`，由协议描述符给出 |
| 地址窗口 → 路由档解码（含 ERR 档） | 与 `Map` 同型（ADR-081 的不重叠守卫 MUST 保留） |
| owner / route 锁存策略 | 抽成策略对象（既有 `wr_route`/`rd_route` 的泛化） |
| ERR 应答的**触发条件** | 未映射 / `kErr` 窗口 ⇒ 互连自应答 |

**必须每协议显式写（MUST NOT 泛化）**：

| 项 | 为什么不能泛化 | 现状证据（契约存在性） |
|---|---|---|
| 端口结构体（D3） | 端口方向/位宽/命名是协议身份本身 | `io.h:319-329` |
| 通道语义（AW→W 相位分离、burst 类型、`wlast`/`rlast` 判定） | 泛化会把**协议差异**藏进运行时分支 ⇒ 静默错 | `axi4_full.h` · `tcm_axi_slave.h` |
| DECERR 的**拍数**（读方向） | Lite = **1 拍**；Full = **`len+1` 拍** | `include/axi4/AGENTS.md` 互连层第 5 条 |
| **`active` / `route` 的释放判据**（写 = B 握手；读 = **末拍** R） | 用 Lite 的"任一 `r_fire` 即清"⇒ Full 首拍解锁 ⇒ 后续 R beat 静默丢弃 + 挂死 | Lite 现实现 `axi_lite_crossbar.h:810-813`（`r_fire` 清 `rd_active`）；Full 用末拍语义 `axi_interconnect_4x4.h:706-740` |
| **在途门控的落点 = 门在 stream 的 `input.valid`，不能只门 `ready`** | 只门 `ready` ⇒ 幻影 AW ⇒ 双向死锁（`awvalid=1&awready=1` 即一次握手） | `axi_interconnect_4x4.h:389-397` · `AGENTS.md:109-117` |
| **仲裁指针轮转条件**（读 = 末拍 R；写 = B；两个独立 arbiter） | 指针在 `valid`（而非事务完成）推进 ⇒ **select 在 stall 中变化** ⇒ 从口接受另一 master 的载荷（Spike C 实测形态）；且**违反主 spec `:147-151`** | `spec.md:147-151`（MUST 事务完成才轮转）· `axi_interconnect_4x4.h:968-972,1005-1010`（合规）· `axi_lite_crossbar.h:805-806`（**Lite 偏差**，见 §6⑪） |
| ⚠️ **上行的平面限定（rev.3 补 · oracle Q5）** | 该行的失效形态（select 在 stall 中变化）发生在**命令平面**（AW / AR 的多路选择尚未锁存）⇒ **响应平面**的指针推进**不会**改路由（`:99-100` 的 W / B / R 锁存路由保证）⇒ ⇒ 本行 MUST NOT 被读成「与 D8 的响应平面结论冲突」⇒ ⇒ D8 的第 4 点（读侧 = 事务完成拍）与本行**同向**，二者不矛盾 | `spec.md:99-100`（锁存路由）· §2.8.1 结论第 3 层的 rev.3 订正 |
| **响应载荷在途门控**（无在途时 `bresp`/`bid`/`rdata`/`rresp`/`rlast` = 0） | 漏门控 ⇒ 镜像别的 master 的响应（"响应串线"表象） | `axi_interconnect_4x4.h:683-703,744-760` · `axi_lite_crossbar.h:662-666` |
| **未映射写的 W beat 全收 + `bvalid` 寄存器保持 + ID 回显** | 只回 1 拍 B ⇒ 早于 W 结束 ⇒ 双方状态失配（`bvalid` 必须在**最后一个 W beat 被接受后**才置位） | `axi_interconnect_4x4.h:219-222`（`err_w_busy/err_w_valid/err_w_remaining/err_w_id`）· `:604-644` |
| **同一 slave 串行**（同方向另一笔 MUST 不被接受：master 侧 `ready=0` 且 slave MUST NOT 看到第二次 `valid`） | 新引擎走 `round_robin_selector`（**无 active 入参**）⇒ 若不同时门控 "在途 master" 与 "同一 slave 在途"，会静默并发到同一 slave | `spec.md:364-369`；⚠️ **rev.4 订正**：既有组件**三选一** —— `AxiLiteCrossbar` 靠 `wr_busy[j]`（**per-slave，合规**，`axi_lite_crossbar.h:552-559`）· `AxiInterconnect4x4` 与 `AxiLiteMatrix2x2` 靠 `any_act` **全局** grant-hold（**二者都违反** `:369`，`axi_interconnect_4x4.h:332-337` / `axi4_lite_matrix.h:292-294`）⇒ ⇒ 新引擎 MUST 走 per-slave 门控（不得复制 `any_act` 形态） |
| 复位窗口义务（互连与下游 slave 同窗口） | 跨协议一致的**义务**，但落点在各协议状态机里；不同步 ⇒ 陈旧路由 ⇒ 永久死锁 | `include/axi4/AGENTS.md` 互连层第 7 条 |

⇒ ⇒ 「能泛化」的判据 = **该差异是数量/类型参数**；「不能泛化」的判据 = **该差异改变可观测协议行为**
（含"何时释放在途 / 何时轮转"这类**时序契约** —— 它们是 Lite 与 Full 的**语义差异**，不是数量差异）。

### 2.5 **D5** —— 迁移安全：**新增引擎 + golden 对照**，不重写既有产品互连

- 新引擎 **MUST** 是新头文件；既有 `AxiLiteCrossbar` **MUST** 先作 golden，
  **等价通过之后**才允许替换调用点 —— 替换本身**另立 change**（不在本篇的子 change 里顺手做）。
- **引擎 MUST NOT 产生 module 边界**：它是 `describe()` 内组合 `stream_mux`/`stream_demux` 的 helper，
  **不是** `Component`/`ch_module`（⚠️ 措辞订正：既有 `AxiLiteCrossbar` **是**带 `__io` 的 `Component`，引擎**不同型**——
  引擎是 header-only、在宿主 `describe()` 内被内联组合的 helper）。理由：若引擎自己是 `Component`，它的 `__io`
  受同一反射缺口约束 ⇒ 「数量参数化在引擎」退化为名义，且薄 wrapper 之外还要 O(N) 引擎端口面 + 接线
  （D3.1 的"19–30 根 → 1 行"代价陈述就不成立）。
- ⚠️ **引擎 MUST 是【类模板】而非函数模板**：互连第 8 条要求窗口表两两不重叠的 `static_assert` 落在
  **类作用域**（`include/axi4/AGENTS.md:155`：「放在非 static 成员函数体内 ⇒ 只在该函数被 odr-use 时才求值
  ⇒ 判据不承重」）。若引擎是函数模板，该编译期门会**静默失效**。
- 同一 change **MUST NOT** 同时重写 `AxiInterconnect4x4` 与 `AxiLiteCrossbar` 两个产品互连。
- **Full 实例 MUST 以 `AxiInterconnect4x4` 作为只读 golden 对照**（新能力是 Full，只靠 Lite golden 不够）：
  `AxiInterconnect4x4` 是互连 8 条不变量的参考实现，且已有 23 对 / 46 TEST_CASE / 474 断言的判别力资产
  （`include/axi4/AGENTS.md:327`）。"MUST NOT 同时重写两个产品互连"约束的是**重写**，不禁止把它当**只读 golden**。
- **等价判据 MUST 分层**（否则会把新引擎绑死到旧实现的仲裁序列上，而那**不是契约**）：
  - **单请求者**（全路由 / DECERR / `rst_n` 中途复位）⇒ **逐拍 + 载荷精确**（可判、应判）；
  - **多 master 争用同一 slave** ⇒ **契约判据**：任一拍至多一个 grant、每个请求最终被服务、
    单 slave 不并发、无 beat 丢失 —— **不**判 grant 序列相同。
  - 依据：`round_robin_selector` 是 `last_grant` + 组合 request 的函数（`selector_arbiter.h:185-225`）；
    指针规则是**应用层纪律**而非 chlib 契约 ⇒ 参数化引擎不必克隆旧指针规则。
- 新引擎 **MUST** 保留互连的既有不变量（`include/axi4/AGENTS.md` 互连层 1–8 条），**落点逐条**：
  | 不变量 | 落点 |
  |---|---|
  | 1 路由锁存（W/B/R 用锁存路由，MUST NOT 用活地址/活 grant） | D4 第二表「`active`/`route` 释放判据」+ D2 平面分述表 + D4 第一表「owner/route 锁存策略」 |
  | 2 在途门控 | D4 第二表「在途门控落点」 |
  | 3 独立仲裁（读=末拍 R / 写=B / 指针无请求则让位） | D4 第二表「仲裁指针轮转条件」 |
  | 4 地址映射可配置（实测 DECERR MUST 用**非默认映射**） | D4 第一表「窗口→路由档解码」+ V3 的激励前提 |
  | 5 error responder（写=bvalid 寄存器保持+ID 回显；读=len+1 拍） | D4 第二表「未映射写 W beat 全收」+ D4 第二表「DECERR 拍数」 |
  | 6 响应载荷在途门控 | D4 第二表「响应载荷在途门控」 |
  | 7 复位（同窗口） | D4 第二表「复位窗口义务」 |
  | 8 窗口表两两不重叠（编译期拒收） | D4 第一表「窗口→路由档解码」+ D3 义务 2（窗口守卫登记） |

### 2.6 **D6** —— **不做**的事（Out of Scope，显式登记）

- **不做**自动地址分配 / 不生成窗口表（ADR-083 结论不变）。
- **不做**协议自动转换（既有 `axi_to_axilite.h` 保留，不被本引擎吸收）。
- **不泛化** > 64 位数据面（未验证；见 D2 的 Verilator 上限）。
- **不改造** chlib 组合子的 multi-beat 能力（D2）。
- **不改** ADR-042 D5（顶层端口仍不用 bundle 信号）。

### 2.7 **D7** —— 与既有已签批 ADR / 主 spec 的**修订义务**（**本条是硬性前置**）

> 本 ADR 引入"第 4 个互连组件"并改变端口面形态 ⇒ ⇒ 必须同步处置两处既有规范，否则新引擎落在**无规范管辖的空白**里。

1. **ADR-082 V1③**（`docs/adr/ADR-082-axi-peripheral-bus-face-convergence.md:224-227`）明文：
   「互连组件清单**当前 3 个**（发现式扫描 `include/axi4/**`）⇒ 新增第 4 个 ⇒ **MUST 触发本篇的修订**（或 G-6 的重开记录）」。
   ⇒ ⇒ 新引擎（新头文件、`include/axi4/**` 下）**MUST** 在 ADR-082 留一条**修订记录**
   （确认"新引擎是第 4 个互连组件"，并说明 ADR-082 的"不采纳窄总线"结论是否被影响 —— 预计不受影响）。
   ⚠️ 本条**不是**"与本篇正交"就能豁免的：ADR-082 D6 的"已评估可发现性"机制要求**新增第 4 个即触发**。
2. **主 spec `axi-interconnect-routing`**（`openspec/specs/axi-interconnect-routing/spec.md`）—— **五条义务，分通道**
   （⚠️ **rev.2**：原四条 + **D8 追加的第 4 条 MODIFIED**，共 **4 条 MODIFIED + 1 条 Purpose 手工写**）：
   - **握手决策 Requirement**（`:83-100`，真标题 = `AXI 互连层 MUST 锁存路由目标`）：明文「握手决策（正向转发/反查）MUST 用**当拍**地址解码 + **当拍** grant」（`:93-95`）。
     ⇒ ⇒ 本 ADR 的 **live-until-locked**（D2）在"`valid` 抬起后、`ready` 未到"窗口用**锁存** grant，与 `:95` 的字面"当拍 grant"**有偏离** ⇒
     **MUST** 走 MODIFIED delta，显式登记偏离：「当拍 grant 在 `valid && !ready` 窗口内会随另一 master 加入而切换 ⇒ 不安全（Spike C 结论）；
     故首次握手决策用当拍 grant，此后窗口内用锁存 grant」。
   - **仲裁 / 状态更新时机 Requirement**（`:350-362`，标题 = `仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持`）：
     `:355` 明文「状态（在途标志 / 路由 / 响应）MUST **只在握手当拍**更新」。
     ⇒ ⇒ live-until-locked 的 `locked`（命令平面在途标志）与 `grant_lat`（路由选择）**MUST 在 `valid` 抬起那一拍写入**（早于握手）
     ⇒ ⇒ 与 `:355` 字面「只在握手当拍」**有偏离** ⇒ **MUST** 走 MODIFIED delta，显式登记：
     「`locked`/`grant_lat` 在 `valid` 抬起那拍写入（stall 窗口在握手**之前**）；该偏离是 live-until-locked 的机制必需
     （挪到握手当拍即退化为 +1 拍或 Spike C 失败形态）」。
     ⚠️ **这是与 `:83-100` 不同的 Requirement 标题** —— MODIFIED delta 按标题合并（`verify_openspec_delta.sh:136-161` R3），
     合并不到 `:355` ⇒ 必须**单独**登记这一条 MODIFIED（B12）。
   - **适用对象段**（`:12-16`，位于 **`## Purpose` 内**）现列 3 个组件 ⇒ 新引擎 MUST 补登记进该段。
     ⚠️ **通道 = 归档后手工写**：openspec 的 delta **不含 `## Purpose`**（`docs/developer_guide/openspec-specs-guide.md:157-163`；
     `scripts/verify_openspec_delta.sh:112` 的「`## Purpose` 不会被合并 ⇒ 不算违规」）⇒ ⇒ **change 流程改不了已存在 capability 的 Purpose**。
   - **端口具名 Requirement**（`spec.md:305`，真标题 = `AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道`，位于 `## Requirements` 内、**scoped 到 `AxiLiteCrossbar`**，`:298-301`）——
     明文「每个端口 MUST **具名**（**标识符 == 名字串**）」；端口结构体形态按构造**必然**不满足
     （成员 `awaddr`、名字串 `m0_awaddr`；Spike B2 实测 `cpp_member=m0_awaddr`）。
     ⇒ ⇒ 该 Requirement **MUST** 显式处置二选一：
     **(a)** 改写为「端口名 = **实例前缀 + 成员名**」（与 D3 义务 3 一致）—— ⚠️ 该 Requirement scoped 到 `AxiLiteCrossbar`，
         改写会**同时放松既有 3 个组件**的该契约（由 `verify_port_naming.sh` 棘轮承重）⇒ 选 (a) MUST 登记此副作用；
     **(b)** 显式裁定新引擎**不在**该 Requirement 的适用范围内，并写明管辖它的口径（**低副作用，推荐**）。
   - **读侧轮转 Requirement**（`:136-165`，真标题 = `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`）——
     `:149` 明文「读侧 = **当前 grant 指向的**那个 slave 的 `rvalid && rready`」。
     ⇒ ⇒ 该 Requirement **同时管辖 Full**（`## Purpose:12-16` 的适用对象含 `AxiInterconnect4x4`）⇒ ⇒ 对**多拍**读，
     字面 `rvalid && rready` 是**电平** ⇒ ⇒ 每个**响应握手拍**都成立（`rready` 常高时**每个时钟沿**都推进）
     ⇒ ⇒ 字面读法 = 指针**反复推进** ⇒ ⇒ **仲裁顺序 / 公平性偏差**（某 master 可能被跳过 ⇒ 饿死风险）。
     ⚠️ **rev.3 订正（oracle M1）**：**"违反 `:152`"的推导不成立** —— `:152` 约束的是 **grant**（在途 master 保持授权），
     **不是**指针；既有实现用**在途标志**保住 grant、指针与之解耦（`axi_interconnect_4x4.h:333-337` 的
     `grant = select(any_act, act, rr)`）⇒ ⇒ 指针推进**不吊销**授权 ⇒ ⇒ 本条 MUST NOT 以"违反 `:152`"作论据。
     ⚠️ **"中途换路由"不是必然后果**（`:99-100` 要求 W/B/R 用锁存路由 ⇒ 后续 beat 仍回到原 master）——
     三层论证见 §2.8.1。
     ⇒ ⇒ **MUST** 走**第 4 条 MODIFIED delta**（改写为协议无关的「事务完成拍」措辞）——
     完整裁定、证据与副作用见 **D8**（§2.8）；⚠️ 该条**不豁免**残留⑪（Lite crossbar 的 `ar_fire` 偏差）。

   ⚠️ **`## Purpose` 段与 `## Requirements` 段的通道互斥 —— 必须用两个 change（B11 定论）**：
   `skip_specs: true`（Purpose 专用载体）⇒ 归档**零 spec 合并**；而 `:83-100`、`:350-362` 与 `:305` 的 MODIFIED delta **必须合并**。
   两者在**同一个 change** 上不可同时成立（先例：`openspec/changes/archive/2026-11-30-axi-interconnect-routing-purpose-applicability-2026-11/proposal.md:29`
   的 Purpose 专用载体 `skip_specs:true`；`...-window-overlap-guard-2026-11/proposal.md:177`「本 change 有 ADDED delta ⇒ 该通道不可用」）。
   ⇒ ⇒ **MUST 拆为两个 change**：
   - **change A（立项 change）**：承载 `:83-100`、`:350-362`、`:305` 与（**D8 追加**）`:136` 的 **4 条 MODIFIED delta**（`.openspec.yaml` **不带** `skip_specs`，正常归档合并）；
   - **change B（Purpose 专用载体）**：`skip_specs: true`，归档后手工补写 `:12-16` 适用对象段。
   ⚠️ **无护栏会抓落空**：`scripts/verify_openspec_delta.sh` 的 R1–R4 **不检查** `skip_specs` 与 `specs/` 共存 ⇒
   ⇒ 若把 delta 塞进 `skip_specs:true` 的 change，MODIFIED **静默不合并**。⇒ 立项后 MUST 核 change A **不带** `skip_specs`
   且其 `specs/axi-interconnect-routing/spec.md` 里**四条 MODIFIED 标题与主 spec 逐字一致**。
   ⚠️ **rev.2 追加**：D8 裁定后本条义务由 **3 条 MODIFIED 增至 4 条**（新增 `:136` 的读侧轮转条款）
   ⇒ change A 的 delta 载体 MUST 相应增加第 4 条（标题见 D8）。

### 2.8 **D8** —— 读侧轮转的**规范载体**：**第 4 条 MODIFIED delta**（改 `:136` 的第 4 点）
### 　　　**＋第 5 条**（改 `:364`「同一 slave MUST 串行」· 消解 `:136` 第 3 点与 `:369` 的冲突 · rev.3）

> **本条是 rev.2 新增**（2026-12-08）。触发 = metis gap 分析发现 **V13 的读侧口径无规范承载**。
> ⚠️ **rev.3 扩充**（2026-12-08 · oracle 独立审查 REJECT 后 · 用户裁决）：新增第 5 条 MODIFIED（事实⑩），
> 并**订正** rev.2 的第 3 层论证（`:152` 推导不成立）、**补齐** V13 的指针表示前提（事实⑪）。

#### 2.8.1 缺口事实（可复核）

| # | 事实 | 证据 |
|---|---|---|
| ① | **V13 的读侧条件落在 Requirement `:136`**（真标题 = `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`）的**第 4 点**（`:147-151`），**不在** D7 已登记的三条（`:83-100` / `:350-362` / `:305`）之内 | `openspec/specs/axi-interconnect-routing/spec.md:136`、`:147-151` |
| ② | 该第 4 点字面：「轮转指针 MUST 在**事务真正完成**时轮转：… 读侧 = **当前 grant 指向的**那个 slave 的 `rvalid && rready`」 | 同上 `:148-150` |
| ③ | ⚠️ **该 Requirement 同时管辖 Full**（`:136` 段位于「AXI 互连层」总纲下，`## Purpose:12-16` 列的适用对象含 `AxiInterconnect4x4`）⇒ ⇒ 字面 `rvalid && rready` 是**电平**：对 **多拍**读，它在**每个响应握手拍**成立（`rready` 常高时**每个时钟沿**都成立）⇒ ⇒ 字面读法 = 指针**反复**推进 | `spec.md:12-16`、`:136`、`:148-150` |
| ④ | **既有 4×4 早已按 `r_hs & rlast` 实现** ⇒ ⇒ 既有实现**已经**与字面（③）分叉，且该分叉**从未被登记**（残留⑪ 只登记了 Lite 的 `aw_fire` 偏差） | `include/axi4/axi_interconnect_4x4.h:1005-1006`（`rd_done = (r_hs_m0 & m0_rlast) \| …`）· ADR-087 §6⑪ |
| ⑤ | **Lite matrix 2×2 的读侧按 `rd_active & r_hs` 推进** ⇒ Lite 单拍 ⇒ 与字面一致（无分叉） | `include/axi4/axi4_lite_matrix.h:530-532` |
| ⑥ | **Lite crossbar 的读侧在 `ar_fire` 推进** ⇒ 偏离"事务完成"（≠ `r_hs`）⇒ 已登记为残留⑪ | `include/axi4/axi_lite_crossbar.h:823-824` |
| ⑦ | ⚠️ **同一 spec 内已有正确的多拍完成判据**：Requirement `:487`「共享 AXI4 从口的 2:1 单事务串行 mux」明文「**读方向的完成握手 = `r_valid & r_ready & r_last`**；写方向的完成握手 = `bvalid & bready`」⇒ ⇒ `:149` 的字面与**本 spec 自己的既有定义**冲突 | `spec.md:492-493` |
| ⑧ | ⚠️ **同一 Requirement 内自相矛盾**：第 4 点总则写「轮转指针 MUST 在**事务真正完成**时轮转」，而**同一第 4 点**的字面展开式在多拍下**不等于**事务完成 ⇒ ⇒ **条款内部冲突** | `spec.md:147`、`:148-150`<br>⚠️ **rev.4 订正（critic SF-3）**：rev.3 此处**并引**了第 5 点（`:152`「在途事务的 master MUST 保持授权」）作共同论据 ⇒ ⇒ **该引用与 rev.3 自身的订正冲突**（`:152` 约束 **grant**、不是指针 ⇒ 与字面展开式**不矛盾**）⇒ ⇒ 第 5 点**已从本条论据中移除** ⇒ 本条**仅凭第 4 点自身**（总则 vs 同点的字面展开式）即成立 |
| ⑨ | ⚠️ **兄弟条款 `:350-362` 的推进时机**：`:353` 写「指针 MUST **只在握手后**推进（MUST NOT 每拍自转）」⇒ ⇒ "只在握手后"是**必要条件**，"每拍自转"**不覆盖**"每个 beat 握手都推进" ⇒ ⇒ 只改 `:136` 后**仍留一条可字面满足而行为错的条款** ⇒ ⇒ MUST 在**同一 change** 内同批收紧 | `spec.md:350-362`、`:353` |
| ⑩ | ⚠️ **同一 capability 内另一处条款冲突**：Requirement `:136` 第 3 点写「**无在途事务**」限定 +「在途期间 grant MUST 保持给在途 master，此时其他 master 的 grant 为 0 是**正确**行为」⇒ ⇒ 该句**未限定「在途」的粒度**，字面读作**全局**在途 ⇒ ⇒ 与 Requirement `:364`「同一 slave MUST 串行」的第 3 bullet「该限制 MUST 只影响**同一 slave**；**不同 slave 的并发事务 MUST NOT 被阻塞**」（`:369`）**冲突** ⇒ ⇒ 两句并存 ⇒ ⇒ 读者按 `:136` 第 3 点实现即得**全局串行化**（= `AxiInterconnect4x4` 的 `any_act` 行为）⇒ ⇒ 该冲突 MUST 同批消解 | `spec.md:142-146`、`:364-369`、`:369` |
| ⑪ | ⚠️ **判别力依赖未固定的实现细节**：D4 指定新引擎走 `round_robin_selector`（`include/chlib/selector_arbiter.h:186-210`），而该形态的指针是 **one-hot `last_grant`**（`start_pos = last_grant_idx + 1`）⇒ ⇒ 在此形态下 `last_grant := 完成该事务的 master` 对每次 `r_hs` 的重写是**同一个值** ⇒ ⇒ 「每拍推进」与合规实现**逐位相同** ⇒ ⇒ **变异恒绿**，且该形态下「指针反复推进」**本身也没有可观测后果** ⇒ ⇒ V13 的「必红」**必须**先钉死被测实现的指针表示（位置型 vs one-hot） | `include/chlib/selector_arbiter.h:194-197`、`:204` · `include/axi4/axi_lite_crossbar.h:823-824` · `include/axi4/axi_interconnect_4x4.h:1007-1010` |

⇒ ⇒ **结论（两层论证 · 按强度排序）**：
1. **同 spec 内部冲突**（事实⑧）：总则与第 5 点要求"事务完成"，字面展开式在多拍下**不是**事务完成 ⇒ ⇒ **条款缺陷**（不是可两解的措辞）。
2. **与同 spec 既有定义冲突**（事实⑦）：`:492-493` 已把读方向的完成握手定义为 `r_valid & r_ready & r_last` ⇒ ⇒ `:149` 是**同一 capability 内的两个不同答案**。
3. **行为后果**（事实③）：照字面实现 ⇒ 指针在响应握手拍**反复推进** ⇒ ⇒ **仲裁顺序 / 公平性偏差**
   （某 master 可能被跳过 ⇒ 饿死风险）。
   ⚠️ **rev.3 订正（oracle M1 · 独立复核）**：**原第 3 层论证（"违反 `:152`"）不成立** ——
   `:152`「在途事务的 master MUST 保持授权，直到其事务完成」约束的是 **grant**，**不是**指针；
   既有参考实现正是用**在途标志**保住 grant、指针与之解耦：
   `grant = select(any_act, act, rr)`（`include/axi4/axi_interconnect_4x4.h:333-337`）
   ⇒ ⇒ 指针在 burst 中途推进**不会**吊销授权 ⇒ ⇒ "违反 `:152`"只在「实现同时没有在途保持」时成立，
   而那种实现**本来就违反 `:152`** ⇒ ⇒ **论证循环**，MUST NOT 再作论据。
   ⇒ ⇒ **可观测后果的范围**（因 `:99-100` 要求 W / B / R 用**锁存路由**转发 ⇒ 后续 beat 仍回到原 master）：
   **仅**仲裁顺序 / 公平性偏差 —— **不含**数据损坏、错路由或挂死。
   ⚠️ **"中途换路由"不是必然后果**（**rev.2 订正**）：**错路由只在实现同时违反 `:99-100`（用活 grant 转发 R）时出现**
   ⇒ ⇒ 本条 MUST NOT 把"中途换路由"当必然后果来论证。
   ⚠️ **rev.3 新增**：上述两层论证（冲突）**已足够支撑**「条款缺陷」这一结论 ——
   论证支点是**条款自相矛盾 + 不可实施**，**不是**"行为危险" ⇒ ⇒ MUST NOT 用"违反 `:152`"或"会挂死"来加强说服力。

⇒ ⇒ **因此 V13 的 `&& rlast` 不是"收紧解释"，而是修复一处与同 spec 自身冲突的条款缺陷**，
且该修复**与既有 4×4 的实现方向一致**（事实④ ⇒ 既有实现才是对的，字面是错的）。

#### 2.8.2 三选项与裁定

| 选项 | 形态 | 结论 | 理由 |
|---|---|---|---|
| **(i)** | **第 4 条 MODIFIED delta**（改 `:136` 第 4 点读侧 + 同批收紧 `:350-362` 的推进时机句） | ✅ **采用** | ① 字面与同 spec 自身冲突（事实⑦⑧）⇒ 不是"解释"能覆盖的，是**条款缺陷** ⇒ 缺陷只能由 delta 修；② `:136` 是**唯一逐字承载读侧完成判据**的 Requirement（②）⇒ 载体唯一；③ MODIFIED 按标题合并 ⇒ 新增第 4 条**不覆盖**既有 3 条 ⇒ **既有组件行为零变化**；④ 修正后 spec 与既有 4×4（④）**同向** ⇒ 新引擎按 spec 实现即合规；⑤ 兄弟条款 `:353` 的漏洞（事实⑨）同批堵上 ⇒ 不留"可字面满足而行为错"的条款。 |
| (ii) | **契约解释**：不改 spec，把「`rvalid && rready`」解释为「事务完成拍」 | ❌ 未取 | ⚠️ 字面与同 spec 自身冲突（事实⑦⑧）⇒ "解释"只能靠**读者自觉替换字面** ⇒ 下一个实现者照字面写即**指针反复推进**（事实③）⇒ **公平性 / 仲裁顺序偏差**（⚠️ rev.3 订正：原理由中的"违反 `:152`"**不成立** —— `:152` 约束 grant 非指针，见 §2.8.1 结论第 3 层的订正）；且既有 4×4（④）会一直是"**已知但保留**的偏离"（⇒ 非"未登记分叉"，本 ADR 的 D7 义务将落空）。 |
| (iii) | **ADDED 新 Requirement**（另立一条讲多拍轮转） | ❌ 未取 | ADDED **只增不替** ⇒ 字面（②）**仍在主 spec 里** ⇒ 两条规范并存且字面仍与**第 4 点自身**（`:147` 总则 vs `:148-150` 字面展开式）冲突 ⇒ 读者仍会照字面写 ⇒ **缺陷未消**；且与 `:136` 第 4 点**并存冲突**。<br>⚠️ **rev.4 订正（critic SF-3）**：rev.3 此处写「字面仍与 `:147`/`:152` 冲突」⇒ ⇒ `:152`（第 5 点）**约束 grant、非指针** ⇒ 与字面展开式**不矛盾** ⇒ ⇒ 已从本条论据中移除 |
| (iv) | **第 5 条 MODIFIED delta**（改 Requirement `:364`「同一 slave MUST 串行」⇒ 明确异 slave 并发的粒度与判据）+ 第 4 条块内给 `:136` 第 3 点补「在途」粒度限定（消解事实⑩） | ✅ **采用**（**rev.3 · 用户裁决 2026-12-08**） | 事实⑩ 是**独立于读侧缺陷**的同 capability 冲突：`:136` 第 3 点的「在途」未限定粒度（字面=全局）⇒ 与 `:369`（异 slave 不得被阻塞）冲突 ⇒ ⇒ 按 `:136` 第 3 点实现即得**全局串行化**（= `AxiInterconnect4x4` 的 `any_act` 行为）⇒ ⇒ 该冲突 MUST 在**同一 change** 内消解。<br>⚠️ **载体约束（实测）**：`:136` 与 `:364` 是**两条不同 Requirement** ⇒ ⑰ 的修法 MUST 落在**两条不同的 MODIFIED 块** ⇒ 本 change 的 MODIFIED 由 4 条增至 **5 条**；`:136` 的第 3 点口径限定**并入第 4 条块**（同标题 **MUST NOT** 出现两条 MODIFIED —— 实测 `openspec validate --strict` 直接报 `Duplicate requirement in MODIFIED`）。 |

#### 2.8.3 裁定内容（**具体到条款文本**）

- **change A MUST 新增第 4 条 MODIFIED delta**，标题逐字 = `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`，
  且该 MODIFIED 块 MUST **逐字保留**以下内容：**写侧半句**（`写侧 = 当前 grant 指向的那个 slave 的 `bvalid && bready``）、
  MUST NOT 用「某个 slave 的 `awready` 为 1」、MUST NOT 用「任一 slave 的 `bvalid && bready`」、**编号点 1/2/3/5 全文**、
  **原有 2 个 Scenario**（`在途写事务期间授权不切换` / `读事务不被写请求阻塞`）
  ⇒ **允许的改动 = ① 读侧那半句 ② 新增 1 个 Scenario ③（rev.3）编号点 3 的「在途」粒度限定**（事实⑩）。
  ⚠️ **授权边界（rev.2 收紧 · oracle B3）**：该 MODIFIED 块 MUST **只含规范条款与 Scenario**，
  **MUST NOT** 含 `**MODIFIED**` 过程注释等**非规范**内容（MODIFIED 是**整块替换** ⇒ 块内每一行都会逐字进入主 spec）⇒
  过程性说明 MUST 留在 change 的 `proposal.md` / `design.md`。
- **读侧 MUST 改写为协议无关 + 带 mapping 的措辞**（rev.2 收紧 · oracle H2/H3 · critic B2）：
  - ⚠️ **归属修正只限读侧半句**（critic B2 的裁定 **(b)**）：原字面「**当前 grant 指向的**那个 slave」是**范畴错误**
    （仲裁器选的是 **master**：spec `:139-141` 的请求取自 master 的 `awvalid`/`arvalid`；
    `AxiInterconnect4x4::arbitrate` 的输入是 master 侧的 `req`/`act`；`AxiLiteMatrix2x2` 的 `aw_ptr`/`ar_ptr` 也是 master 指针）
    ⇒ ⇒ **读侧半句** MUST 改为「当前获授权 master 的读事务在响应通道上的完成拍握手（其锁存路由目标 slave 的最后一个响应 beat）」。
  - ⚠️ **写侧半句 MUST 保持主 spec 原文**（`写侧 = 当前 grant 指向的那个 slave 的 `bvalid && bready``）——
    **不**在本 delta 内改其归属措辞。理由（critic B2 的实质风险）：把写侧改为「当前获授权 master 的完成握手」是**契约收紧** ——
    既有 `AxiInterconnect4x4` 的 `wr_done = b_hs_m0 | … | b_hs_m3`（`axi_interconnect_4x4.h:968`）是「**任一在途** master 的 B 握手」，
    在**异 slave 并发**下与「当前获授权 master」**不等价**
    ⇒ ⇒ 若改写侧，必须补足对 3 个既有组件 + 新引擎在异 slave 并发下的合规分析 —— **超出 D8「只修读侧缺陷」的范围**
    ⇒ ⇒ 写侧归属措辞的范畴错误 **登记为残留⑯**（见 §6），另立 change 修。
    ⚠️ **rev.3 更新**：第 5 条 MODIFIED（选项 (iv)）已把**异 slave 并发的规范面**写清 ⇒ ⇒
    但**写侧完成判据的归属分析仍未做**（⑯ 的 trigger 随之更新为「第 5 条 delta 合入后」+ 残留⑭ 落地时）。
  - ⚠️ **MUST NOT** 只写 AXI 专名而漏掉 Lite 的对应判据（oracle H3）：条款 MUST 带**协议 mapping**：
    「**AXI4 Full** = 末拍（该拍为该读事务的最后一拍）；**AXI4-Lite** = 唯一响应拍；
    **其它协议 MUST 提供等价的事务结束判据（否则本点对其不适用）并在本 capability 另行登记其完成判据**」。
    ⇒ 协议专名（`rlast`）只进 change 的实现说明与测试判据，**不进**主 spec 条款正文。
  - ⚠️ **授权边界据此收窄（rev.3 更新）**：第 4 点 MODIFIED 的 diff **只允许**落在
    **① 读侧那半句**（归属 + 完成判据）**② 新增 Scenario** **③ 编号点 3 的「在途」粒度限定**（事实⑩ / 选项 (iv)）；
    **写侧半句与编号点 1/2/5 逐字不变**。handoff 的 body-diff 断言按此口径设期望。
- ⚠️ **第 5 条 MODIFIED delta（rev.3 新增 · 事实⑩ · 选项 (iv) · 用户裁决 2026-12-08）**：
  change A MUST **再新增一条** MODIFIED delta，标题逐字 = `同一 slave MUST 串行（写与读各自一套）`
  （主 spec `:364`），用于**消解 `:136` 第 3 点与 `:369` 的冲突** ⇒ MUST：
  - **保留**原第 1 / 第 2 bullet **逐字不变**（同一 slave 在途写 ⇒ 同方向另一笔不被接受；读方向同型 + 读写各自独立）；
  - **保留**原第 3 bullet「该限制 MUST 只影响**同一 slave**；不同 slave 的并发事务 MUST NOT 被阻塞」**逐字不变**；
  - **新增 1 个 bullet**：明确该限制的**粒度 MUST 是 `(master, slave, 方向)`**，
    MUST NOT 把「某 slave 有在途」扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权**
    （与 `:136` 第 3 点的新增限定**同口径**、互为交叉引用）；
  - **新增 1 个 Scenario**：两 master 各指向**不同** slave ⇒ 双方 MUST 都能被接受（**不互相阻塞**）。
    ⇒ ⇒ 该 Scenario 是 **V1b″ 反向判据**（残留⑭ 的修法方向 + 新引擎 per-slave 门控）在**规范面**的载体。
  ⚠️ **MUST NOT** 在本条内改写 `:369` 的既有文字（它**是对的**）⇒ ⇒ 冲突方在 `:136` 第 3 点。
  ⚠️ **同标题约束（实测）**：`:136` 与 `:364` 是两条不同 Requirement ⇒ MUST 落在**两个不同的 MODIFIED 块**；
  `:136` 的第 3 点限定**并入第 4 条块** ⇒ ⇒ **MUST NOT** 让同一 Requirement 出现两条 MODIFIED
  （实测 `openspec validate --strict` 直接报 `Duplicate requirement in MODIFIED`）。
- ⚠️ **兄弟条款 MUST 在同一 change 内同批收紧**（oracle H1 · 事实⑨）：change A 已承载的 `:350-362` MODIFIED 中，
  `:353` 的「指针 MUST **只在握手后**推进（MUST NOT 每拍自转）」MUST 收紧为
  「指针 MUST 只在该方向**事务完成**后推进（完成判据见 `:136` 第 4 点）；MUST NOT 每拍自转，
  **MUST NOT 在每个响应握手拍都推进**」⇒ ⇒ 否则归档后仍留一条可字面满足而行为错的条款。
- ⚠️ **本 delta 对既有 3 个组件的行为零变化**（逐条 · 合规状态分列 · oracle M5）：
  | 组件 | 改前 | 改后 | 行为 | 合规状态 |
  |---|---|---|---|---|
  | `AxiInterconnect4x4`（Full） | 末拍 `r_hs & rlast`（④） | 同 | **不变** | **对本条**：由"**未登记的字面分叉**"变为"合规"；⚠️ 它**仍违反** `:369`（残留⑭）⇒ **MUST NOT** 据此认为其全面合规 |
  | `AxiLiteMatrix2x2`（Lite） | `rd_active & r_hs`（⑤，单拍） | 同 | **不变** | **不变**（单拍 ⇒ 完成拍 = 该拍） |
  | `AxiLiteCrossbar`（Lite） | `ar_fire`（⑥） | 同 | **不变** | ⚠️ **仍违规**（D8 **不豁免**；见残留⑪ 的归位条件） |
- ⚠️ **残留⑪ 的处置不变**：Lite crossbar 的 `ar_fire` 偏差**仍**是偏差 ⇒ 本 delta **不豁免**它；
  **闭环条件见 §6 残留⑪**（backlog 登记 **或** follow-up change，二者择一 MUST 落地）。
- **V13 的读侧口径随之改写**：MUST NOT 再称其为"收紧解释"（不准确）⇒ 改为「与修订后 spec 一致」。
  ⚠️ **`spec.md:147-151` 的引用 MUST 随之更新** —— 不止 V13：**D2**（§2.2）、**D4**（§2.4 的「仲裁指针轮转条件」行）、**V13** 均引用该区间
  （`:149` 的字面将被本 delta 改写 ⇒ 全部引用 MUST 指向修订后的条款，不得再引"`rvalid && rready`"为读侧判据）。
- ⚠️ **change A 的 `.openspec.yaml` MUST NOT 带 `skip_specs`**（**5** 条 MODIFIED 全部要合并）⇒ 与 D7 的双 change 拆分**不冲突**
  （change B 仍只承载 `## Purpose`）。
- ⚠️ **逐字文本载体（oracle M6）**：第 4 条 MODIFIED 的**逐字文本**落
  `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md` §3（architect 写集内）；
  **本节 §2.8.3 是授权范围** ⇒ ⇒ 两者**不一致时以本节为准**，且 MUST **先修 handoff** 再落 change A。

#### 2.8.4 副作用清单

| 副作用 | 评估 |
|---|---|
| 主 spec `:136` 第 4 点被改写 | ⚠️ **改写既有已签批条款** ⇒ MUST 走 MODIFIED（`openspec` 的唯一改既有条款通道）⇒ **不手改主 spec**（`openspec/specs/` 直改被禁） |
| `:136` 的原 2 个 Scenario | MUST **全部保留**（MODIFIED 是整块替换 ⇒ 漏一个 ⇒ `openspec validate --strict` 直接拒）⇒ 已实测过一次该失败形态 |
| ⚠️ **原 Requirement 的编号点 1/2/3/5 无护栏**（oracle M1） | `verify_openspec_delta.sh` R3 **只比标题存在性**；`openspec validate` **只保护 Scenario**（漏编号点**不会**被拒）⇒ ⇒ **编号点漏失无机械门** ⇒ ⇒ 由 change A `tasks.md` 的 **body-diff 断言**承担（MUST 逐条核对 delta 正文与主 spec 的 diff **只允许读侧那半句**） |
| 既有 3 组件的行为 | **零变化**（逐条见 §2.8.3）⇒ 既有测试全绿预期不变（⚠️ 合规状态分列：crossbar 仍违规） |
| 兄弟条款 `:350-362` 的推进时机句 | ⚠️ **同批收紧**（事实⑨ / H1）⇒ 该 MODIFIED 的第 2 条 bullet 改写。⚠️ **不影响 4×4 / matrix 的行为**（它们本就不在该句字面内推进 = 按完成握手推进）；⚠️ **但 `AxiLiteCrossbar` 仍违规**（在 `aw_fire`/`ar_fire` 推进）⇒ ⇒ 残留⑪ 的闭环登记 MUST **同时点名两条**（`:136` 第 4 点 **与** 收紧后的 `:350-362` 第 2 bullet）|
| ⚠️ **第 5 条 MODIFIED（`:364`）的副作用（rev.3 新增 · rev.4 订正）** | 改写的是**另一条** Requirement ⇒ ⇒ `:369` 的既有文字**逐字保留**（它是对的）；新增的是**粒度限定 + 1 个 Scenario** ⇒ ⇒ **既有实现的合规状态**：`AxiInterconnect4x4`（**Full**）与 `AxiLiteMatrix2x2`（**Lite 2×2**）**都违反** `:369`（二者是**同族**的全局 grant-hold —— `axi_interconnect_4x4.h:333-337` 与 `axi4_lite_matrix.h:292-294` 的 `any_act`）；`AxiLiteCrossbar`（2×7）**合规**（`wr_busy[j]` 是 **per-slave**，见 `axi_lite_crossbar.h:552-559`）⇒ ⇒ ⚠️ **rev.4 订正**：rev.3 此处写「matrix/crossbar 的 per-slave 行为本已合规」是**事实错误**（`wr_busy[j]` 只在 crossbar）⇒ ⇒ 合规状态**未变**（两者本来就违反 `:369`），但**新增 Scenario 使它们的违规从「违反一条模糊条款」变为「违反一条有判据的条款」** ⇒ ⇒ **两者的修复 MUST 登记**（残留⑭ 已扩范围） |
| ⚠️ **`:136` 第 3 点「在途」粒度限定的副作用（rev.3 新增 · rev.4 补）** | 该 bullet 是**追加**（原 5 行逐字保留 + 3 行新增）⇒ ⇒ 对既有实现的**可实施性**不变（4×4 / matrix 的 `any_act` 本就是全局口径 ⇒ 仍违反，见残留⑭）；⇒ ⇒ **但它把「全局串行化」从「合法选择」降级为「违反」** ⇒ ⇒ 新引擎 MUST NOT 复制 `any_act` 形态。<br>⚠️ **rev.4 补（critic SF-2）**：**编号点 5**（`:152`「在途事务的 master MUST 保持授权」）**逐字保留、未加粒度限定**（授权边界要求它逐字不变）⇒ ⇒ 归档后主 spec 内，点 3（已限定 `(master, slave, 方向)`）与点 5（无限定）**并列** ⇒ ⇒ **点 5 MUST 按点 3 的粒度理解**（二者是「同一约束的两个侧面」：点 3 管**饿死/让位**、点 5 管**在途保持**）⇒ ⇒ 否则点 5 可被字面误读为「全局 grant-hold」（= rev.3 自己消除的那类误读）|
| ⚠️ **one-hot 指针形态下的判别力（rev.3 新增 · 事实⑪ · rev.4 订正）** | 「每拍推进」变异在 `round_robin_selector`（one-hot `last_grant`）形态下**恒绿** ⇒ ⇒ V13 MUST **先钉死被测实现的指针表示**，且判据 MUST **与之相容**（位置型 ⇒ 观测「下一笔授权」；one-hot ⇒ **源码级判据** + `--self-test` 投毒）⇒ ⇒ **MUST NOT** 单方面要求「位置型」（与 D4 冲突）⇒ ⇒ **D4 选了 one-hot ⇒ 新引擎默认走源码级判据** ⇒ ⇒ ⚠️ §2.8.4 原写「V13 的判别力与可机判性同时改善」对 one-hot 形态**不成立**（恰恰要**换**判据），此处已订正 |
| 残留⑪（Lite crossbar 偏差） | **不豁免** ⇒ **闭环条件见 §6 残留⑪**（backlog **或** follow-up change，择一 MUST 落地） |
| 新引擎的 V13 判据 | 从"无规范承载的收紧解释"变为"**规范明确要求的协议无关条款**" ⇒ V13 的判别力与可机判性同时改善（⚠️ 读侧变异 MUST 观测「下一笔授权顺序」，MUST NOT 靠中途路由）—— ⚠️ **rev.4 订正（critic SF-5）**：「判别力同时改善」**仅对位置型指针成立**；D4 指定的新引擎走 one-hot `round_robin_selector` ⇒ 该形态下 MUST **换用源码级判据**（见上一行）⇒ ⇒ **不得**据此宣称新引擎的 V13 变异天然「必红」 |
| ADR-087 正文体量 | §2.8 为**新增决策面**（D8）⇒ 正文超 250 建议线 ⇒ 按既有超长自检口径，**推导与逐条证据留在 `docs/architecture/` 与审稿记录**，正文只留决策 + 判据 |

> ⚠️ **D8 与 D7 的关系**：D8 **不推翻** D7 ⇒ D7 的双 change 拆分、3+1 条 MODIFIED 的归属
> （change A 承载 Requirements 条款、change B 承载 Purpose）**全部不变**，只是 MODIFIED 从 3 条增至 **4 条**
> （**rev.3**：用户裁决 ⑰ 提升后增至 **5 条** —— 第 5 条 = Requirement `:364`「同一 slave MUST 串行」）。

> ⚠️ **体量自检（rev.3 · 如实登记）**：本文正文 **642 行** > 250 建议线；其中 **§2.8 = 141 行**（rev.2 ≈ 100 行）。
> ⇒ ⇒ **自检结论**：§2.8 **不是**设计规格（不含可枚举的改动清单 / 逐文件裁决 / 实现步骤）⇒ ⇒ **保留在正文**。
> ⇒ ⇒ 其中**逐字条款文本 + 可执行机械断言**已外移到 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`
> （§3 / §3b / §4c）；**实施步骤与验收**在 `openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/{tasks,design}.md`。
> ⇒ ⇒ **留在正文的理由**：§2.8.3 的**授权边界**是执行依据（handoff 与本文不一致时**以本文为准**）⇒ ⇒ 不能外移。
> ⚠️ **未做的瘦身**（记录在此，不在本轮范围内）：若后续再增决策面，MUST 把 §2.8.1 的**证据列**（`file:line`）
> 迁到 handoff / 审稿记录，正文只留事实**编号 + 结论**。

---

## 3. 选项对比

| # | 方案 | 结论 | 理由 / 代价 |
|---|---|---|---|
| **B** | **端口结构体 + 打包宽 `ch_uint` + 通用引擎**（D1–D5） | ✅ **采用** | 两个使能项各有实证（Spike A/B/B2/C）；内部样板归零；端口名产物不变（`top_m0_awaddr` 等）；打包 `ch_uint` 是唯一与 `stream_fifo` 天然兼容的 payload 形态；Lite 可作 golden。代价 = 4 个文本护栏 + 窗口守卫同步扩展（D3 义务）|
| A | **维持现状**：每协议手写互连（Lite 用 stream、Full 手写） | ❌ 未取 | 两个互连实现风格分叉（事实①②）⇒ 同一不变量要在两份代码里各自维护；Full 的 1104 行手写 valid/ready 无复用；一期含 Full 时样板继续膨胀 |
| C | **让 bundle 信号成为顶层端口**（改框架/改 ADR-042 D5） | ❌ 未取 | **bundle 的方向是运行期状态** —— `ch_fragment::as_master_direction()`/`as_slave_direction()` 调 `make_output`/`make_input`（`fragment.h:29-31`），`ch_stream::as_master()`/`as_slave()` 同型（`stream_bundle.h:32-41`）；而顶层端口方向 MUST 在**建图期前**静态可知 ⇒ ⇒ 用运行期方向决定端口方向，与 ADR-042 静默失效第 3 条「`connect()` 方向盲」是**同族**缺陷。另加改动面（框架 + 全部既有产物 + 命名护栏）最大，相对 B 无额外收益 |
| D | **`ch_stream<ch_fragment<T>>` 组合子族**（改 `demux` 的 `0_d` + 新增 fragment mux/demux/fifo） | ❌ 未取 | 除"改共享组合子 + `ch_fragment` 现挂 `ch_flow`（无 ready）"外，**硬证据**：`stream_fifo` 内部 `sync_fifo<ch_width_v<T>,…>` 只存原始位、回写 `pop_stream.payload = fifo_result.q_async`（`ch_uint<W>`），而 bundle 只有 `operator=(const Derived&)`（节点重绑定）⇒ **bundle payload 无法从 `ch_uint` 回写** ⇒ D 必须**同时**改造 fifo。Spike A 证明打包形态零改动即达同一目标 |
| E | **代码生成器文本产出 `__io` 块** | ⏸ **保留为 D3 降级备选** | 可绕开结构体的反射缺口，但引入"生成代码不可读 / 生成器与手写风格漂移"的新债；**仅当 D3 的具名结构体形态有不可解障碍时启用**——注意：数量随 N 变**已由 Spike D 证明可做**（集合+循环命名），故 E **不再**是"数量必须随 N 变"的必需路径 |

> ⚠️ **2026-12-16 dated 订正（ADR-091 D3.1）**：上表方案 D 的事实依据②「bundle payload 无法从 `ch_uint` 回写」已被 ADR-091 D3.1 的 chlib 局部 pack/unpack 策略取代（`serialize`→`ch_uint<W>` 存储/选择→反序列化回填字段）；本 ADR 对方案 D 的结论（不引入 `ch_stream<ch_fragment<T>>` 组合子族）**不变**，仅该事实依据失效。

---

## 4. 后果 / 代价

**正面**

- 同一套内部组合逻辑覆盖 Lite 与 Full ⇒ 互连不变量只有**一处**实现（现在两处，事实①②）。
- Full 的 5 通道复用既有组合子 ⇒ 手写 `valid/ready` 从 1104 行量级收敛到"描述符 + 策略"。
- 端口面每协议只写一次 ⇒ 新协议接入成本从"复制 19–30 根端口"降到"加一份结构体 + 一个打包描述符"。
- Lite 既有实现可作 golden ⇒ 迁移期有逐拍等价判据，不是纯重构。
- **打包 `ch_uint` 与 `stream_fifo` 结构兼容**（唯一兼容形态）⇒ 未来若需 fifo，无需改 payload 表示。

**负面**

- **4 个文本护栏必须先扩展**（D3 义务 1：端口命名 / 输入端口增量 / 必需端口登记 / `rst_n` 接线），
  外加窗口重叠守卫登记（义务 2）。在此之前引入结构体形态会让这些护栏对新代码**失明**
  ⇒ ⇒ 该扩展是 D3 的**前置条件**，不是可选项。
- **P1 不变式改口径**：`cpp_member` 不再等于 C++ 成员路径（Spike B2 实测）⇒ 所有按 `cpp_member` 反查 C++ 成员的
  工具/文档须同步；`.verif` DSL 的写法随之固定为端口名。
- **端口面每实例一行是"访问语法"选择，不是被迫**（Spike D 证明数量可与名字都参数化）：若产品数增长，
  改用集合形态（`vector<unique_ptr<port>>`）可让数量随 N 变；代价是访问语法变索引式。
- **多拍路由锁是新增状态**：Full 引擎比 Lite 多一层"burst 在途 + 路由锁"状态 ⇒ 状态面积与复位义务增加
  （复位窗口不同步 ⇒ 陈旧路由 ⇒ 永久死锁，须在 V 判据里覆盖）。
- **双后端观测面受限**：打包 payload 不能整包上端口（D2）⇒ 测试须逐字段拆出，观测代码略增。
- **不是零成本替换**：既有 `AxiInterconnect4x4` / `AxiLiteCrossbar` 的调用点迁移另立 change（D5）。

**风险**

- 把协议差异误泛化（D4 的"必须显式写"表，尤其 `active` 释放 / 仲裁轮转 / 在途门控落点这三条时序契约）
  ⇒ 静默错路由，且**两后端同源 ⇒ parity 结构性失明**（根 AGENTS.md ANTI-PATTERNS）。
- **实施顺序若反过来**（先按 Lite 单拍语义、再补 Full）⇒ 两个方向的静默错（D1.1 已列）；正确顺序 = 先 Full 抽象、再回填 Lite。
- 端口结构体形态若被"顺手"引入而不扩护栏 ⇒ 命名债在新代码上**无护栏增长**。
- 73 位内部 payload（`DATA_WIDTH=64` 的 Full W 通道）**本仓无实测先例** ⇒ 见 §6 ③ 的立项前置门。

**回滚**：新引擎是新头文件、不动既有互连（D5）⇒ 删除新头 + 撤回调用点即可；产品端口面与既有产物零变化。
⚠️ **D8 的 spec delta 无回滚路径**（critic SF8）：条款改动在 **archive 后不可撤销** ⇒ 若 D8 被判错，唯一路径是
**另立 change 再改条款**（复原 = 恢复条款缺陷）。⇒ ⇒ 这也是 D8 必须在立项前把论证与副作用钉死的原因。

---

## 5. Verification（前瞻 · 可勾选）

> **2026-12-17 审查对齐**：关联 change 系列已全部归档（change A / Purpose 载体 /
> `2026-12-09-stream-bus-composition-mapped-fixes-2026-12` / `...-compliance-2026-12`）；
> 验收记录见 `.rddf/reviews/stream-bus-composition-compliance-2026-12-verify.md` 等。
> 按归档记录回填已满足项：V1a（`v1a_equiv_lite.cpp`）· V3/V15（compliance AC1–AC3
> `err_full`/`err_lite` 非默认映射）· V9（T6.1 三个既有互连套件全绿）· V11（compliance AC1 /
> b1.2 `len+1` W + `bid` 回显）· V16（`v16_equiv_4x4.cpp`）· V18（`b1_live_lock.cpp`）。
> **其余保持不勾**：归档 change 自盘已登记未覆盖 / 未独立测（V1b / V1b′ EngineMS 层轮转 ·
> V2 无独立编号测试 · V4 仅结构 · V5 Full 面 · V6 · V7（4 护栏只扩 2/4）· V8 · V10 · V12 ·
> V13 · V14 · V17 Full 复位仅 Lite 用例）⇒ 未补测前不得视为已满足。

- [x] **V1a（Lite 等价 · 单请求者 · 逐拍 + 载荷精确）**：新引擎 Lite 实例与既有 `AxiLiteCrossbar` 在**单请求者**
      激励下**逐拍 + 载荷精确**等价（覆盖 2×7 全路由、DECERR、`rst_n` 中途复位）；
      且**每个 master 连续 ≥2 笔事务**（专抓 `active` 永不清零 ⇒ 第 2 笔 `awready` 恒 0）。
      变异「路由档差一 / owner 反查错 / `active` 释放条件错」⇒ **必红**。
- [ ] **V1b（Lite 等价 · 争用 · 契约判据）**：多 master 争用同一 slave ⇒ 任一拍至多一个 grant、
      每个请求最终被服务、单 slave 不并发、无 beat 丢失（**不**判 grant 序列相同）。
- [ ] **V2（Full 多拍路由）**：一笔 `len ≥ 1` 的 INCR burst 经新引擎路由到唯一从口，**全程**路由锁不变；
      `rlast`/`bid`/`rid` 与手推期望一致。变异「中途按 beat 重算 route」⇒ **必红**。
- [x] **V3（未映射 burst 不退化）**：未映射 **Full** 读回 **`len+1` 拍** DECERR（末拍 `rlast=1`）；
      未映射 **Lite** 恒 **1 拍**。变异「Full 只回 1 拍」⇒ master 等 `rlast` 挂死 ⇒ **必红**。
- [ ] **V4（在途门控 / 幻影拒绝）**：master 在途期间举起下一笔 AW/AR ⇒ 不被转发给 slave、`awready`/`arready` 为 0。
      变异「去掉在途门控」⇒ **必红**（幻影 AW）。
- [ ] **V5（响应载荷门控）**：无在途事务时 `bresp`/`rdata`/`rresp`（Full 另含 `bid`/`rid`/`rlast`）为 0。
- [ ] **V6（端口面）**：结构体形态产出的顶层端口名 == 手写形态的端口名（逐字逐序），且 `manifest.port_table[]`
      与产物一致；`verif` DSL 能按端口名解析。变异「前缀缺失 / 两实例同前缀」⇒ 端口冲突 ⇒ **必红**。
- [ ] **V7（命名护栏承重）**：D3 义务 1 的 4 个护栏对端口结构体内部的**未具名 / 前缀不符**端口各自转红
      （每护栏 `--self-test` 投毒证据）；窗口重叠守卫 G5 把新引擎**发现**为消费者（未登记 ⇒ 红）。
- [ ] **V8（泛化边界）**：D4「必须显式写」的项在代码中**各自独立**（不得被模板参数吞掉）——
      判据 = 修改 Lite 的 DECERR 拍数不影响 Full，反之亦然；`active` 释放判据在两侧可独立替换。
- [x] **V9（既有面零回归）**：既有 `AxiLiteCrossbar` / `AxiInterconnect4x4` 的测试全绿；产品端口面与既有 golden 逐字节不变。
- [ ] **V10（stall 期间选择信号稳定性）**：`valid && !ready` 窗口内**从口看到的 payload/addr MUST 逐拍不变**。
      变异按平面分：**W/B/R** 变异「把锁存路由换成当拍活选择」；**AW/AR** 变异「去掉 live-until-locked、全程用组合
      `live_grant`」⇒ 另一 master 加入 ⇒ 从口选择/载荷变化 ⇒ **必红**（Spike C 实测形态：payload `0xA5→0x13C`）。
      ⚠️ **前置条件**：AW/AR 的变异要求复位后 `last_grant = 0` 的争用激励（`round_robin_selector` 的 `start_pos`
      从 `last_grant_idx+1` 起，若 `last_grant` 恰指向另一 master 则该变异可能不切换 grant ⇒ 恒绿）。
- [x] **V11（未映射写：`len+1` 个 W beat 全收 + ID 回显）**：未映射写 MUST 收满 `len+1` 个 W beat **之后**才置 `bvalid`，
      且 `bid` 回显锁存的 `awid`。变异「只回 1 拍 B」⇒ 必红。
- [ ] **V12（`active` 释放判据 · Full 侧）**：变异「把 Full 的 `rd_active` 清 0 条件从**末拍 R** 改成**任一 `r_fire`**」
      ⇒ 后续 R beat 被静默丢弃 + master 挂死 ⇒ **必红**（同一变异对 Lite 应**不**变红 —— 证明判据确实按协议分离）。
- [ ] **V13（仲裁指针轮转 = 事务完成）**：写侧指针 MUST 在**当前 grant 指向的 slave**（该 grant 的锁存路由目标）
      的 `bvalid` 与 master 的 `bready` 同时为 1 时轮转（⚠️ 写侧口径 = **主 spec `:148` 原文**，D8 **不改**它；
      「grant 指向 slave」的归属措辞问题另见残留⑯，**不属于**本 V13 的判据收紧）；
      读侧 MUST 在**事务完成拍**的握手轮转（单拍 = 该拍 `rvalid && rready`；**多拍 = 末拍**）；
      **MUST NOT** 用 `aw_fire`/`ar_fire`/`wlast`/`awready` 等与事务完成无关的条件
      （主 spec `:136` 的第 4 点 —— ⚠️ **rev.2**：该条款经 **D8** 的第 4 条 MODIFIED delta 改写；
      兄弟条款 `:350-362` 的推进时机句同批收紧）。
      变异「用 `wlast` 代替 B 握手 / 用 `aw_fire` 推进」⇒ **必红**。
      ⚠️ **读侧口径（rev.2 订正）**：此前称「`&& rlast` 是收紧解释」**不准确** ⇒ ⇒ 字面 `rvalid && rready` 在**多拍**下
      **每个响应握手拍**都成立 ⇒ ⇒ 字面读法 = 指针**反复推进** ⇒ ⇒ **仲裁顺序 / 公平性偏差**
      （⚠️ **rev.3 订正 · oracle M1**：原写「违反 `:152` 的推进语义」**不成立** —— `:152` 约束 **grant** 非指针，
      既有实现用 `select(any_act, act, rr)`（`axi_interconnect_4x4.h:333-337`）保住 grant ⇒ 指针推进**不吊销**授权）；
      ⚠️ **"中途换路由"不是必然后果**（`:99-100` 要求 W/B/R 用锁存路由）⇒ ⇒ 该条款是**缺陷**（不是可两解的措辞）⇒
      ⇒ 由 **D8** 走第 4 条 MODIFIED delta 修正 ⇒ ⇒ V13 与**修订后**的 spec 一致。
      - ⚠️ **指针表示 MUST 先钉死 · 判据 MUST 与之相容（rev.3 新增 · oracle H2 · 事实⑪ · rev.4 订正 · critic SF-5）**：
        **MUST NOT** 单方面要求被测实现采用某一种指针表示 —— ⚠️ **rev.4 订正**：rev.3 此处写「被测实现的仲裁指针
        **MUST 为位置型**」⇒ ⇒ **与 D4 冲突**（D4 规定新引擎走 `round_robin_selector`，而该形态是 **one-hot**
        `last_grant`）⇒ ⇒ 该要求**对 D4 指定的形态不可满足** ⇒ ⇒ 正确要求是：
        **判据 MUST 与被测实现的指针表示相容**，二选一 —— **(a) 位置型**（语义 =「下一个优先 master 索引」，
        参照 `axi_interconnect_4x4.h:969-972` / `:1007-1010` 的 `(ptr + 1) & 3`）⇒ 用「**完成后的下一笔授权顺序**」观测；
        **(b) one-hot `last_grant`**（`round_robin_selector` 形态，`selector_arbiter.h:194-197` 的
        `start_pos = last_grant_idx + 1`；`axi_lite_crossbar.h:823-824` 形态）⇒ ⇒ `last_grant := 完成该事务的 master`
        对每次 `r_hs` 的重写是**同一个值** ⇒ ⇒ 「每拍推进」与合规实现**逐位相同** ⇒ ⇒ **变异恒绿**，
        且该形态下「指针反复推进」**本身也无可观测后果** ⇒ ⇒ 此时 **MUST** 改用**源码级判据**：
        断言该 `ch_reg->next` 表达式的更新条件**只含完成事件**（并配 `--self-test` 投毒）。
        ⇒ ⇒ **MUST NOT** 在未钉死表示的情况下宣称本 V13 的变异「必红」；
        ⇒ ⇒ ⚠️ **D4 选定了 one-hot 形态 ⇒ 新引擎默认落 (b)** ⇒ ⇒ 本 V13 对新引擎**默认走源码级判据**。
      - **读侧变异（rev.2 新增 · oracle B4）**：变异「读指针在**每个响应握手拍**推进」⇒ **必红**。
        ⚠️ **观测面（关键）**：指针**不是端口** ⇒ MUST NOT 靠「中途路由」观测（那是锁存路由保证的，与指针无关）⇒
        **MUST 观测「完成后的下一笔授权顺序」**。
        ⚠️ **模数盲区**：若 beat 数 ≡ 1 (mod M)，两种实现的指针终态**相同** ⇒ 变异**恒绿** ⇒
        **MUST NOT** 选这类 beat 数。**判别力激励表**：`M = 4` · `len = 1`（**2 beat**）· 复位后 `start = 0` ·
        m1/m2/m3 同时请求 ⇒ **合规**下一授权 = **m1**（指针恰好前进一格）；**每拍推进** ⇒ 下一授权 = **m2** ⇒ **必红**。
        ⚠️ **rev.3 补两条前提（oracle H3 · 已实测验算）**：① **其余全部 master 的请求 MUST 指向 m0 本次读的
        **同一 slave** —— 否则 per-slave 并发引擎会在在途期间即授权它们 ⇒ 「下一笔授权」**无定义**；
        ② **m0 在完成后 MUST 亦对同一 slave 重新提出请求** —— 否则 `M = 2` 形态下「其余全部 master」只剩 m1，
        合规（指针 = 1）与每拍推进（指针 = 2 ≡ 0）在 m0 无请求时**都授权 m1** ⇒ **恒绿**。
        ⚠️ **补首拍变异**：只观测「完成后的下一笔」会**漏掉**「在**首拍**（非末拍）推进」这一最可能的 Full 误移植
        （终态相同、只在 burst 途中的授权决策上可观测）⇒ ⇒ MUST 另加一条判据观测**在途期间对另一 slave 的新授权顺序**。
        ⚠️ 写侧同样补时序前提：B 响应 MUST **晚于**末拍 `wlast`（否则「用 `wlast` 代替 B 握手」的变异不可观测）。
- [x] **V18（命令平面 live-until-locked）**：AW/AR 的 `stream_mux` select MUST 是 **live-until-locked**
      （空闲 = `live_grant`，`valid && !ready` = `grant_lat`）。
      变异「全程用纯组合 `live_grant`」+ 激励「复位后 `last_grant=0`、m0 指向 s3 且 `s3_awready=0` 期间 m1 加入请求」
      ⇒ 从口 `s3_awvalid`/`s3_awaddr` 在未完成握手下变化 ⇒ **必红**。
      ⚠️ 必须同时验证 **0 拍等价**（空闲态用 `live_grant` ⇒ AW/AR 转发与 golden 同拍，不是 +1 拍）。
- [ ] **V14（AW→W 相位分离）**：W 晚于 AW 若干拍到达（含同拍 AW+W 时该拍 W **不**被接受），
      写侧路由 MUST 用 **AW 握手锁存**的地址、MUST NOT 用当拍活 `awaddr`。变异「用活 `awaddr` 解码」⇒ **必红**。
- [x] **V15（非默认映射下测 DECERR）**：V3 的 DECERR 用例 MUST 用**非默认映射**实例化
      （默认映射铺满全地址 ⇒ DECERR 分支不可达 ⇒ V3 在默认映射下不可构造）。
- [x] **V16（Full golden 等价）**：新引擎的 Full 实例与 `AxiInterconnect4x4`（只读 golden）
      在**单请求者**激励下逐拍 + 载荷精确等价；争用场景按 V1b 的契约判据。
- [ ] **V17（复位窗口 · Full）**：Full 实例的中途 `rst_n` 与下游 slave 同窗口复位（V1a 只覆盖 Lite）。

> 实施后的实测证据落 `.rddf/reviews/<change>-verify.md`；本表只写"什么算满足"，不誊写实测日志。

---

## 6. 已知残留（**如实登记**）

| # | 残留 | 归位条件 |
|---|---|---|
| ① | **端口结构体形态下 4 个文本护栏失明**（已实测其一：端口命名判 0 个端口）| D3 义务 1 落地即闭；未落地前 MUST NOT 把该形态引入 product 面 |
| ② | `cpp_member` 语义在该形态下是"前缀+成员名"，**不等于** C++ 访问路径 | 若将来引入反射，可恢复为真实成员路径；当前靠 D3 义务 3 的文档化承担 |
| ③ | **>64 位打包 payload 不能上顶层端口**；且 `DATA_WIDTH=64` 的 Full W 通道有 **73 位内部 payload**（本仓无实测先例）| **立项前置门**：首个用 73 位内部 payload 的 DUT MUST 过 `--emit-rtl --hierarchical` + Verilator lint + 双后端跑通 **之后**才允许进 product 面（与残留①同构，范围扩到"产物面编译"）|
| ④ | `ch_fragment<T>` 仍挂 `ch_flow`（无 ready），不进 stream | 若未来需要"带 last 的一等 stream 类型"，另立决策（本 ADR 已明确不采用）|
| ⑤ | Lite 的从口面现状是 114 根具名端口 + `b_demux`/`r_demux` 两个 7 项 initializer list 硬编码 | D5 的迁移 change 内随"数量参数化"一并解决；本篇不实施 |
| ⑥ | 本 ADR 未覆盖 **AXI4 的 `ID` 多 outstanding** 泛化（一期按单 outstanding 策略） | 若需要多 outstanding 路由，另立决策（ID 空间分配与响应交叉是两个独立问题）|
| ⑦ | **`stream_fifo` 不在本引擎一期**（Spike A 未覆盖它；它是本仓踩坑最多的组合子）| 若某路由需求确需 fifo，补 Spike C′（打包 payload 过 fifo + 反压 + 双后端）再纳入 |
| ⑧ | **端口结构体的层次化发射 / Verilator lint 未验**（Spike B 只验 flat `toVerilog()`）| 与残留③合并为**立项前置门**：结构体形态 DUT MUST 先过 `--emit-rtl --hierarchical` + `verify_hierarchical_rtl.sh` R8′（端口表）+ Verilator lint |
| ⑨ | **参数化端口集合形态未验完整 AXI face**（Spike D 只验了同型小例：`VecDut<3>` / `ParDut<3>`）| 若选用集合形态（D3.1），首个 19 字段 × 2 方向 × M 实例的 DUT MUST 先过产物面编译（同⑧的前置门）|
| ⑩ | **D3 义务 3「P1 不变式改写」的载体未逐一点名**（`PORT-NAMING-GUIDE.md` / `include/core/AGENTS.md` / `verify_port_naming.sh` 三处同源）| 立项 change MUST 在「改哪几处 + 谁改 + 走什么流程」上落地；否则 P1 判据与实现长期不一致 |
| ⑪ | **`AxiLiteCrossbar` 的仲裁指针在 `aw_fire`/`ar_fire` 推进，与主 spec `:136` 第 4 点的"事务完成才轮转"不一致**（Lite 现实现的偏差；`AxiInterconnect4x4` 对本条合规）| 新引擎 MUST 按 spec（完成时轮转）；⚠️ **rev.2 订正（oracle M4）**：该偏差**不被** V1a 的等价判据覆盖（V1a 是**单请求者**、指针时机本就不可观测；V1b 不判 grant 序列）⇒ ⇒ **由 V13 单独判**；旧 Lite 的该偏差**另立 change** 修（不在本篇范围），且 MUST NOT 被固化进新引擎。⚠️ **rev.2**：D8 的第 4 条 MODIFIED **不豁免**本偏差（它只修条款的多拍表述，不改 Lite 的实现）⇒ ⇒ **闭环条件（oracle H4）**：**必须**在下列二者中择一落地 —— **(a) backlog**：在 `.rddf/checks/` 建一条登记（component = `AxiLiteCrossbar` · requirement = **`:136` 第 4 点 与 收紧后的 `:350-362` 第 2 bullet 两条** · 当前行为 = `aw_fire`/`ar_fire` 推进 · 为何本 change 不修 = D5 的 golden baseline · 建议修法 = 把 `s.aw_last_grant` / `s.ar_last_grant` 的推进改到完成握手（`r_fire` / `b_fire` 且 `rd_active`/`wr_active`）· **trigger** = 新引擎 Lite 回填（P4）之前或下一次触及 crossbar 时）；**(b) follow-up change**：直接改该实现 + 补双后端用例。⚠️ **MUST NOT** 再用「契约解释」含糊带过 |
| ⑫ | **live-until-locked 未实测**（D2 的命令平面形态：`select = locked ? grant_lat : live_grant`）| 立项首批任务 MUST 起一个 spike 验证三件事：① 空闲态 0 拍等价（AW/AR 转发与 golden 同拍）；② `valid && !ready` 窗口用 `grant_lat` 后从口 payload 稳定；③ `last_grant=0` 复位争用下变异（全程 `live_grant`）必红。未验前 MUST NOT 宣称该形态成立 |
| ⑬ | **live-until-locked 的 `locked`/`grant_lat` 在 `valid` 抬起那拍写入，偏离主 spec `:355`「状态只在握手当拍更新」** | D7 已登记 `:350-362` 的 MODIFIED delta；该偏离**不能消除**（挪到握手当拍 = 退化为 +1 拍或 Spike C 失败形态）⇒ 属**设计接受的偏离**，由 change A 的 delta 承载 |
| ⑭ | ⚠️ **rev.3 提级（用户裁决 2026-12-08）· rev.4 扩范围（critic SF-1）**：**既有 `AxiInterconnect4x4` 与 `AxiLiteMatrix2x2` 的全局 grant-hold 过阻塞** —— 二者是**同族**：`any_act = act0 \| act1 \| …` ⇒ 任一方向有在途时**该方向所有** master 的 grant 被压成「只授予在途 master」⇒ ⇒ **m0 在途时 m1 的 `awready` 恒 0（无论目标 slave）** ⇒ 违反 `spec.md:369`「不同 slave 的并发事务 MUST NOT 被阻塞」（`AxiLiteCrossbar` 靠 `wr_busy[j]` 是 per-slave，**合规**）| **已提级 = 紧邻 change（不再是无载体的远期 BACKLOG）**；载体 = `.rddf/checks/axi-interconnect-residuals-backlog.md` 的 `axi-interconnect-4x4-global-grant-hold` 条目（⚠️ **rev.4：该条目已扩到 `AxiLiteMatrix2x2`**）。<br>⚠️ **影响面（oracle 评估 · 已独立复核）**：**不是死锁**（在途事务终会完成，`any_act` 随 B / `rlast` 握手清）⇒ 而是 **① 全局串行化**（act 集合**每方向独立** ⇒ 读、写各自全互连同时只允许 **1 笔**在途 ⇒ 异 slave 也不许并发 ⇒ 吞吐塌到 1 txn/方向）+ **② 单点故障放大**（某 slave 永不响应 ⇒ 该方向**所有** master 全部挂住 —— spec `:500` 明说无 watchdog ⇒ 单 slave 故障升级为**方向级停摆**）。<br>⇒ **修法** = per-master + per-slave 门控（D4「同一 slave 串行」行）· **为何不修** = D5 禁在本 change 重写产品互连（两者是 golden baseline）· **trigger** = 下一次触及 4×4 / 2×2 matrix、或 full SoC 出现异 slave 并发需求时。⚠️ **本 change 已把规范面补齐**（第 5 条 MODIFIED 改 `:364` + 新增「异 slave 并发不被阻塞」Scenario）⇒ ⇒ **规范的载体已在，缺的只是这两个实现的门控** |
| ⑯ | ⚠️ **rev.2 新增（critic B2）**：主 spec `:148` 的**写侧半句**「写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`」也含「grant 指向 slave」的**范畴错误**（仲裁器选 master）。D8 **不**在本 delta 内改它 —— 因为把写侧改为「当前获授权 master 的完成握手」是**契约收紧**（`AxiInterconnect4x4` 的 `wr_done = b_hs_m0\|…\|b_hs_m3` 是「**任一在途** master 的 B 握手」，在异 slave 并发〔残留⑭〕下与「当前获授权 master」**不等价**）⇒ 改写侧须补足 3 组件 + 新引擎在异 slave 并发下的合规分析 ⇒ 超出 D8 范围 | **闭环登记（与⑪ 同口径 · critic SF）**：**(a) backlog** —— `slug = axi-write-side-arbitration-attribution`（建议值）· **requirement** = 主 spec `:148` 写侧半句 · **当前行为** = 3 组件均按「已登记/已实现的完成判据」轮转（`AxiInterconnect4x4` = 任一在途 master 的 `b_hs_m0\|…\|b_hs_m3`；`AxiLiteMatrix2x2` / `AxiLiteCrossbar` = `b_fire`）· **为何不修** = 改写侧是契约收紧且未做异 slave 并发分析（见左栏）· **建议修法** = 补足 3 组件 + 新引擎在异 slave 并发下的合规分析后再「master 化」归属措辞 · **trigger** = **第 5 条 MODIFIED 合入后**（异 slave 并发的规范面已具备）+ 残留⑭ 的异 slave 并发能力落地时，或下一次触及写侧仲裁时 · **owner** = 该 change 的 builder；**(b) follow-up change**：直接改该条款 + 补三组件与新引擎的异 slave 并发用例。⚠️ 写作时 MUST 同时处置「与残留⑭ 的交互」 |
| ⑱ | ⚠️ **rev.3 新增（oracle (C) 的未覆盖部分）**：**同拍多笔事务完成时，轮转指针 MUST 推进几次** —— 规范面**空白**。第 5 条 MODIFIED 引入「异 slave 并发 MUST NOT 被阻塞」⇒ ⇒ 两笔**不同 slave** 的事务可**同拍**完成 ⇒ ⇒ 位置型指针该 +1（跳过中间 master）还是 +2（不跳过）？**两种都是合理设计** ⇒ ⇒ 这是**需要决策**的规范空白（不是措辞修正）⇒ ⇒ 故 **MUST NOT** 顺手塞进本次 delta | **另立 change 决策**（触发 = 新引擎 P2 实现 per-slave 门控**之前** —— 届时 MUST 先定「同拍多完成」的指针推进语义）；决策时 MUST 同时明确 ① 指针是位置型还是 one-hot ② 推进次数 ③ 对公平性的影响；**本 delta 只保证「读侧推进条件 = 事务完成拍」，不定义「同拍多完成」的推进次数** ⇒ ⇒ 新引擎在 P2 前 MUST NOT 自选一种并固化 |

> **历史事实（非残留）**：`AxiInterconnect4x4` 的读侧轮转**早已按末拍实现**（`axi_interconnect_4x4.h:1005-1006`）
> ⇒ 在 D8 合入前它与 `:149` 字面分叉 ⇒ **D8 合入后该实现即对本条合规**（已在 §2.8.1 事实④登记）。
> ⚠️ **边界**：该事实**只覆盖读侧轮转** ⇒ `AxiInterconnect4x4` **仍违反** `:369`（残留⑭）⇒ **MUST NOT** 据此认为其全面合规。

---

## 7. 审查状态（**如实登记**）

- **审查链（终态）**：oracle **第 1 轮**（APPROVE 附阻断条件）→ critic **第 1 轮**（REJECT · B1–B4）→ 第 2 轮（B1–B4 闭，新 B5–B7）→ 第 3 轮（B5–B7 闭，新 B8–B11）→ 第 4 轮（B8–B11 闭，新 B12）→ **第 5 轮（B12 闭，APPROVE · mergeable: yes）**。
  **全部 12 条 BLOCKER 已闭合**；第 5 轮无新 BLOCKER。**Status = Accepted（rev.1）**。
- **审稿记录落点**：`.rddf/reviews/ADR-087-stream-bus-composition.md`（**轮次流水与逐条 finding/处置在此**；本文正文只留指针）。
- **系统性对照（第 4→5 轮之间由 architect 主动做）**：把主 spec **全部 20 条 Requirement** 逐条对过 D2/D4/D5/D7/V ⇒
  delta 义务已穷尽（**rev.1**）：**3 条 MODIFIED**（`:83-100` / `:350-362` / `:305`）+ **`## Purpose` 手工写**（change B）。
  ⚠️ **rev.2 订正**：该「已穷尽」结论**对 rev.2 不成立** —— D8 新增第 4 条 MODIFIED（`:136` 的读侧轮转条款）
  ⇒ ⇒ rev.2 的 delta 义务 = **4 条 MODIFIED**（`:83-100` / `:350-362` / `:305` / `:136`）+ **`## Purpose` 手工写**（change B）。
  ⚠️ **rev.3 订正**：oracle 独立审查（REJECT）后，用户裁决 **⑰ 提升为第 5 条 MODIFIED**（改 `:364`）
  ⇒ ⇒ rev.3 的 delta 义务 = **5 条 MODIFIED**（`:83-100` / `:350-362` / `:305` / `:136` / `:364`）+ **`## Purpose` 手工写**（change B）。
  ⚠️ **rev.3 的审查链**：oracle **独立审查 1 轮**（判定 **REJECT** · 1 BLOCKER + 1 SHOULD_FIX + 6 类 NITS/缺口）
  ⇒ ⇒ 已逐条处置（H1/H2/H3 + M1–M4 + L1）；critic **第 1 轮**（rev.3，**经用户明确批准**突破「每 change 2 轮」预算）
  ⇒ 判定 **APPROVE_WITH_CONDITIONS · mergeable: yes · 无 BLOCKER**（6 SHOULD_FIX + 4 NITS）
  ⇒ ⇒ **rev.4 已全部处置**：SF-1（matrix 也是全局 grant-hold —— rev.3 的「per-slave 合规」是**事实错误**）·
  SF-2（点 5 口径）· SF-3（3 处论证残留）· SF-4（新增内容无护栏 ⇒ 逐字钉住 + 禁非规范内容）·
  SF-5（V13 的「MUST 位置型」与 D4 冲突 ⇒ 改为「判据与表示相容」）· SF-6（AC 载体补判据）+
  N1（`:153`→`:152`）· N2（本节）· N3（design 口径）· N4（记录：删除计数对归档顺序敏感）。
  ⇒ ⇒ **rev.4 = Accepted**（2026-12-08）—— critic **无 BLOCKER** ⇒ 按「无 BLOCKERS + 有 SHOULD_FIX → 记录后放行」
  转正；rev.4 的 6 SF 处置经**用户人工审阅接受**（SHOULD_FIX 不要求复审，未再开 critic）。
- **收口后残留（交下游，不返工本 ADR）**：
  - §6 残留⑫（live-until-locked 未实测）→ 立项首批 spike；
  - §6 残留⑭（既有 `AxiInterconnect4x4` 全局 grant-hold 过阻塞，违反 `spec.md:369`）→ **rev.3 已提级** = 紧邻 change，
    载体 = `.rddf/checks/axi-interconnect-residuals-backlog.md` 的 `axi-interconnect-4x4-global-grant-hold` 条目；
    新引擎 MUST NOT 固化该形态；**规范面已由 rev.3 第 5 条 MODIFIED 补齐**；
  - §6 残留⑯（写侧归属措辞）· §6 残留⑱（同拍多完成时指针推进几次 = 规范空白）→ 另立 change；
  - change A 立项后回填 AC 映射（§元数据）；
  - change A/B 的 D7 义务在立项阶段落地（change A 不带 `skip_specs` + **5 条** MODIFIED 标题逐字；change B `skip_specs:true`）。

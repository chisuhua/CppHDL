# ADR-101 —— 互联组件库的**装配层**：`include/interconnect/fabric/`（装配）+ `ch-stream`（视图层）的库族定位（NoC 路由层另立 ADR-102）

- **Status**: **Accepted**（2026-12-25 起草 · oracle → critic 双审完成（无 BLOCKER）· **2026-12-26 用户签批**）· ✅ **2026-12-29 dated addendum（§7 D4 补一行 `AxiLiteCrossbar`）= 已决并生效（用户签批 2026-12-29）**：oracle 5 轮至 APPROVE → critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER）
- **Date**: 2026-12-25（rev 2026-12-29 · §7 dated addendum 起草）
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092（三层分层 · **本 ADR 修订其「目录落点」与「L1 只做静态译码交换」的措辞精度**）·
  ADR-094（AXI4 新层独立重实现 · **旧面退役的触发方**）· ADR-087（等价判据分层）· ADR-088（golden 差分范式）·
  ADR-090（产品 wrapper 落 examples）· ADR-099（`ch-dev` 库边界范式）· ADR-100（`ch-stream` 视图层 · **Accepted** 2026-12-25）·
  ADR-091（`chlib` stream 语义权威）· ADR-103（窗口路由描述符 `RoutedWindowDesc` + `kErr` + N≠S · §7 的片 2 前提）
- **关联 change**: `openspec/changes/archive/2026-12-26-stream-component-library-2026-12/`（已归档）· `openspec/changes/archive/2026-12-26-axi4-legacy-retirement-2026-12/`（已归档）·
  **fabric 装配层 change** = `openspec/changes/archive/2026-12-27-fabric-assembly-layer/`（已归档）·
  **noc 路由层 change** = `openspec/changes/archive/2026-12-27-noc-routing-layer/`（已归档）·
  §7 的片 2 迁移 change = `openspec/changes/archive/2026-12-30-axilite-crossbar-fabric-migration-2026-12/`（已归档 · 2026-12-30）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V5→A4 · V6→A5–A7 · V7→A8（本 change 交 V6 固定证据载体；legacy 移除 change 承接）· V9→A8 · V10→A9 · V4/V8→`noc-routing-layer`（ADR-102 V3/V4）· **§7 的 V13（片 2 前置）→ `axilite-crossbar-fabric-migration-2026-12` 的 A1–A6**（V11/V12 = 继任登记与 G5 零扰动 ⇒ 随 §7 的 D4 行落盘，不另派 change）
- **审稿指针**: `.rddf/reviews/ADR-101-interconnect-fabric-and-noc-layers.md`

---

## 1. 背景与问题

### 1.1 诉求（用户 2026-12-25）

把仓内的互联能力整理成**边界清晰、可分层复用**的组件库族，并让 **legacy AXI4/stream-bus 资产在有可验证替代品之后才退役**（用户明示倾向：*先建新装配层并实现和验证了能替代 legacy 后，再退役 legacy*）。

### 1.2 现状（实测 2026-12-25）

| 形态 | 位置 | 事实 |
|---|---|---|
| **L0 stream 语义** | `include/chlib/stream.h`（`chlib::stream_mux` 等 20+ 组合子） | functional · **无 `__io`/无端口面** |
| **L0 视图层（Component 化）** | `include/ch-stream/`（ADR-100 · Accepted · **未立项**） | ⚠️ **设计态**（目录尚未落盘）· pilot 仅 `ChStreamMux` · 平铺具名端口 · 路数 `{2,3,4,8}` · 零算法委托 |
| **L1 协议无关 Fabric Core** | `include/interconnect/core/{mem_mapped_core.h(523),packet_channel_core.h(41)}` | **类模板 helper（非 `Component`）** · per-profile 家族 · **含动态仲裁**（per-slave grant + 轮转指针 + 防饿死）· 路由映射**静态**（地址窗口表） |
| **L2 协议适配器** | `include/interconnect/proto/<proto>/**`（12 协议） | 端口 ↔ 规范流 |
| **canonical profile** | `include/interconnect/canonical/{mem_mapped,packet_channel,stream_link}.h` | MemMapped / PacketChannel / StreamLink 三家族 |
| **拓扑接线** | `include/interconnect/window_desc.h` + `proto/*/…WindowDesc` | 窗口/拓扑描述符 |
| **legacy fabric 引擎** | `include/axi4/stream_interconnect*.h`（`EngineMS` + adapters） | M×S **per-slave 动态仲裁** + 完成转指针 · **在役**（`stream-full-core` / `stream-full-soc` / `stream-riscv-mini`） |
| **legacy crossbar** | `include/axi4/axi_interconnect_4x4.h`(1104) / `axi4_lite_matrix.h`(562) | **当拍地址解码 + 当拍 RR grant**（**全局 `any_act` grant-hold** ⇒ 异 slave 也串行化）· 在役（`riscv-full-soc` / `riscv-soc`） |

### 1.3 三个缺口（本 ADR 处置）

1. **无「Component 化装配层」**：L1 是 helper ⇒ 想把「L1 core + L2 适配器」实例化成一个**有具名端口的组件**，仓内**只能在 example 层手写**（`examples/stream-full-core/src/stream_full_core_ic.h:28` `struct StreamFullCoreIc : public ch::Component` + `__io(...)` + `Eng::build(...)` + `Adapter::master_in/out(...)`）⇒ 库级零（`include/interconnect/**` 的 `__io(` 命中 **0**）。
2. **无「多跳 NoC 路由层」**：ADR-092 D1:40-41 明文「L1 ……**不是多跳 NoC fabric**」+「**自定义 NoC 路由策略由使用方在 L1 之上的独立组合实现**」⇒ ⇒ 该层**无库级落点**（只在文档里留了口）。**本 ADR 只定其定位与依赖方向**；详细设计（拓扑/路由算法/VC/死锁/公平性/单跳接口契约）**另立 ADR-102**（见 D2）。
3. **库族定位未登记**：`ch-cache` / `ch-cpu` / `ch-dev` 是 **canonical profile 上的领域 IP**（`ch-cache`/`ch-dev` = MemMapped；`ch-cpu` 原生 = **PacketChannel** + MemMapped 桥接面）；新增的 `ch-stream` 是 **L0 视图层**；若再引入「装配层」「路由层」⇒ ⇒ 同一 `ch-*` 前缀将同时指两类 ⇒ ⇒ 缺一张**可 grep 的库族分类表**。

### 1.4 ⚠️ 与 legacy 退役的关系（用户明示倾向的落法）

用户倾向：**先建新装配层 → 实现并验证能替代 legacy → 再退役 legacy** ⇒ 与 **ADR-094 §7 G5** 的「**就绪矩阵 + 独立移除 change**」咬合，
但**本 ADR 不修改 ADR-094 §7 的任何决策内容**：G5 的原子退役单元只有 4 个符号（`AxiLiteSlave` / `AxiToAxiLiteConverter` /
`AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2`）；`AxiInterconnect4x4` 与 `EngineMS`+adapters 属 ADR-094 D1 的**类 2/3（冻结）**，
**不是** G5 矩阵行 ⇒ 本 ADR 只**指定继任者**（D4），类 2/3 的退役须另走 ADR-094 的流程（另立 ADR/change）。

---

## 2. 决策

### 2.1 **D1** —— 新增「**fabric 装配层**」：`include/interconnect/fabric/`（ns `ch::interconnect::fabric`）

- **职责**：把 **L1 core（含动态仲裁）+ L2 适配器 + 拓扑描述符**装成**有具名端口、可 `ch_module` 实例化**的 Component ⇒ ⇒
  即「**协议无关的 fabric 组件**」（MemMapped 家族 / PacketChannel 家族 **per-profile**，与 L1 的 per-profile 划分一致）。
- **不**负责：多跳路由（→ D2）· 协议语义（→ L2）· 协议无关的**局部** stream 组合子（→ `ch-stream`）。
- **形态**：`include/interconnect/fabric/**` · 组件为 `ch::Component` 子类 + 具名 `__io` 端口 + 端口结构体
  （先例 `axi4::FullMasterPorts` / `canonical::MemMappedMasterPorts`）。
- ⚠️ **架构全家族 · 实施分批**（用户 2026-12-25 裁决）：**架构层**覆盖 **per-profile 全家族**（MemMapped / PacketChannel）
  ⇒ ⇒ **实施层**首批**仅** MemMapped ⇒ ⇒ 两层**范围分离**（见 §5 V10）⇒ ⇒ 首批**不得**因「只做一个家族」而简化
  per-profile 抽象（否则第二批要改抽象 ⇒ ⇒ **抽象先行**）。
  ⚠️ **StreamLink 不属 fabric 的「全家族」**：它是**纯流** profile（`canonical/stream_link.h`，无地址/路由语义）⇒ 无单跳交换可装配。
- **⚠️ 目录落点 = 对 ADR-092 D1 的 dated addendum**：D1:36-38 明列 3 个子目录 + `window_desc.h` + 聚合头 ⇒ ⇒
  **本 ADR 新增第 4 档 `fabric/`**（装配层 · **允许** `Component` 形态）⇒ ⇒ **D1:33 的形态纪律改写**：
  「**L1 引擎（`core/**`）= helper（不得出现 `__io`）**；**装配层（`fabric/**`）= Component**」⇒ ⇒
  ⇒ **`core/**` 的 helper-only 纪律**保持**可机判**（`core/**` 内 `__io` 命中必须为 0 ⇒ 护栏可判）。
- **备选落点（未采纳，留档）**：独立库 `include/ch-fabric/` ⇒ 边界最干净，但与用户「物理聚合在 interconnect 内」的倾向冲突 ⇒ 采 `interconnect/fabric/` 以**保住 `core/` 纪律** + 满足聚合偏好。

### 2.2 **D2** —— 「多跳 NoC 路由层」**只定定位与依赖方向**；详细设计另立 **ADR-102**

- **定位**：`include/noc/`（ns `ch::noc`）· **独立目录**（**不进** `include/interconnect/`）⇒ 理由：ADR-092 D1:40 明写
  「L1 ……**不是多跳 NoC fabric**」⇒ 若 `noc/` 落在 `interconnect/` 内 ⇒ 与该定义**同层** ⇒ 语义张力 ⇒ 独立目录让
  「L1+装配 = interconnect/」与「多跳 = noc/」**物理分层** ⇒ 且 **`noc/` 不受 ADR-092 的 L1 纪律约束**（它是 L1 **之上**的
  使用侧组合层 ⇒ ADR-092 D1:41 正是这么定位它的）。
- **依赖方向**：`noc` ⇒ 消费 **fabric 的协议中立单跳接口** + `ch-stream` 的局部接线件；**MUST NOT 直接 include `interconnect/proto/**`**
  （⇒ fabric 对 noc 暴露的接口 MUST 协议中立 ⇒ 具体 proto 类型不得出现在 noc 的 include 闭包中）。
- **⚠️ 详细设计不在本 ADR**（**未决，不得写成已决**）：拓扑 · 路由算法（确定性/自适应）· VC 分配 · 缓冲/credit ·
  通道依赖死锁 · 跨跳公平性 · 首期范围 · 单跳接口契约 · PacketChannel M×S 单跳交换的 owner（当前
  `PacketChannelCore` 只有单通道 1 深 FIFO，`packet_channel_core.h:26-38`，**无** M×S 译码/仲裁/交换）
  ⇒ ⇒ **全部由 ADR-102 定**；**ADR-102 签批前 `noc/` 不得开工**（V9 门控）。
  **⚠️ 2026-12-26 dated 修订（architect · 依 [ADR-102](ADR-102-noc-routing-layer.md) · 用户签批 · 无决策反转）**：
  ① D3 的边 `noc → fabric 的协议中立单跳接口 + ch-stream` 钉正为**可判口径**：`noc` 只依赖 `interconnect/canonical/packet_channel.h`
  + `fields.h` 的**类型**（`PacketChannelPayload`）+ `chlib` / `core` / `bundle` / `utils` 基础设施，**不** include `interconnect/fabric/**` ·
  `interconnect/core/**` · `interconnect/proto/**`；**删去** `noc → ch-stream` 这条边（无消费者 —— `ch-stream` 的 pilot `ChStreamMux` 不支持 bundle / >64 payload）；
  ② D2 / V8 的「`noc` MUST 消费 fabric 的协议中立单跳接口」按**类型契约**理解（`ch_stream<PacketChannelPayload>` 端口对 · 契约见 ADR-102 D2）
  ⇒ `noc` 与 `fabric` **共同消费** canonical 类型契约，不构成 `noc → fabric` 目录依赖边；③ V5 依赖图无环按上列可判边复判；
  ④ V9 的 `fabric V6 绿` + `legacy 移除` 降为 **noc 集成验收**前置（本地口 ⇄ fabric 单跳交换的端到端判据）⇒
  **router 单元实现的前置仅 = ADR-102 签批**；其余决策逐字未变。

### 2.3 **D3** —— 依赖栈（**单向、无环**）

```
依赖边（DAG，无环）：
  ch-stream → chlib
  fabric    → interconnect/{core,proto,canonical} + chlib        （**fabric ↛ ch-stream** · ADR-100 表 2）
  noc       → fabric 的协议中立单跳接口 + ch-stream              （详细设计见 ADR-102）
```

- `fabric` ⇒ 依赖 `interconnect/{core,proto}` + `interconnect/canonical` + `chlib`；**MUST NOT 依赖 `ch-stream`**
  （ADR-100 表 2 已明文禁止 `include/interconnect/**` include `ch-stream/**` ⇒ ⇒ 本 ADR **不修订 ADR-100**）
- `noc` ⇒ 依赖 `fabric` 的**协议中立单跳接口** + `ch-stream`（**禁**直接 include `interconnect/proto/**`）
  ⚠️ 2026-12-26 订正见上方 D2 dated 修订：`noc` 只依赖 `interconnect/canonical/packet_channel.h` + `fields.h` 类型 + `chlib`/`core`/`bundle`/`utils`
  （不再有 `ch-stream` 边 · 不 include `fabric/**`）。
- `ch-stream` ⇒ 依赖 `chlib` 家族（**禁**依赖 `interconnect/**` —— ADR-100 D5 已锁）
- ⇒ ⇒ **四个层两两不成环** ⇒ ⇒ 与 ADR-100 D5 的「协议无关」边界**一致**（`ch-stream` 不因 `fabric`/`noc` 的存在而扩边界）。

### 2.4 **D4** —— 与 legacy 退役的**继任关系**（本 ADR 指定的继任者，**不是** ADR-094 §7 G5 的矩阵行）

| legacy 资产 | ADR-094 归类 | **本 ADR 指定的继任者** |
|---|---|---|
| `AxiLiteMatrix2x2`（`axi4_lite_matrix.h`） | **G5 行 #4**（原子退役单元之一） | **`fabric` 的 MemMapped 家族 crossbar 形态** |
| `AxiInterconnect4x4`（`axi_interconnect_4x4.h`） | 类 3（D1 冻结）· **非 G5 行** | 同上（4×4 几何）· **本 ADR 新开的继任轨** |
| 类 2 `EngineMS` + `FullAdapter`/`LiteAdapter`（`include/axi4/stream_interconnect*.h`） | 类 2（D1 冻结）· **非 G5 行** | **`fabric` 的 per-profile 装配组件** · **本 ADR 新开的继任轨** |
| `AxiLiteCrossbar`（`axi_lite_crossbar.h`）⚠️ 2026-12-29 §7 新增（已签批 2026-12-29） | 类 3（D1 冻结）· **非 G5 行**（G5 的 4 符号不含它） | **`fabric` 的 MemMapped 家族 crossbar 形态** · 片 2 消费端迁移由独立 change 承担 |

⇒ ⇒ **本 ADR 不修改 ADR-094 §7 的任何决策内容**（G5 矩阵只要求「继任者 + 功能等价性已证 + 等价测试 target 在位」）⇒ ⇒
**只明确继任者的归属** ⇒ ⇒ legacy 的**移除 change 以「fabric 验证通过 + 等价判据绿」为前置**（用户明示倾向）
⇒ ⇒ 与 ADR-094 §7 G5 已定的「弃用登记先行（可立即做）→ 替代就绪 → 独立移除 change」三段式**完全一致**。
⚠️ **G5 的 4 行只有 #4 对应本 ADR 的继任者**（#1–#3 是 `AxiLiteSlave` / 两个 converter ⇒ 不在本 ADR 范围）⇒ ⇒
**不得**把「本 ADR 三类继任者验证通过」写成「G5 四行全部就绪」。⚠️ 本 ADR 只**指定继任者**；类 2/3 淘汰与否的最终决策仍按 ADR-094 D1:45「后续是否淘汰旧实现另立 ADR」另立。

> ⚠️ **2026-12-29 §7（已签批生效 · 2026-12-29）**：上书 D4 表第 4 行 `AxiLiteCrossbar` 为本次 addendum 新增（类 3 · **非** ADR-094 §7 G5 行；**不授权物理移除**）；
> 类 2/3（含 `AxiLiteCrossbar` / `AxiInterconnect4x4`）淘汰与否须**先按 ADR-094 D1:45 另立 ADR 决策淘汰，再由独立移除 change 执行**。
> 本段「三类继任者」是 2026-12-25 首批 3 项继任轨的**历史称谓**；签批后继任者关系以 D4 表 **4 行**为准；「不得写成 G5 四行全部就绪」不变。

#### 2.4.1 等价判据**分层**（沿用 ADR-087:248-253 · ADR-088:80-87）

- **公共可等价子集**（单请求者 · 端口映射与观测面/拍点已定义 · **不含** §2.4.2 的非等价行）⇒ **逐拍 + 载荷精确**；⚠️ 非等价行**不是不测** —— 而是「逐拍相同」这一关系对该差异**不适用**（改用事务级判据，见 §2.4.2）；
- **多 master 争用** ⇒ **契约判据**：同 slave 不并发 · 异 slave 可并发 · 请求最终被服务 · stall 期稳定 · 无 beat 丢失/串线
  —— **不比较 grant 序列**（`round_robin_selector` 指针规则是应用层纪律，非契约）；
- ⚠️ **legacy 与 fabric 的仲裁语义刻意不同**：legacy crossbar 用**全局 `any_act` grant-hold**（`axi_interconnect_4x4.h:333-337` ·
  `axi4_lite_matrix.h:292-295`）⇒ 异 slave 也串行化；fabric 的 L1 是 **per-slave 并发**（ADR-092:129-136 明文要求）
  ⇒ ⇒ **不得**用「逐拍等价」判多 master 场景（合法并发激励下恒红）。

#### 2.4.2 **差异表**（必须显式登记，**不得**靠缩小激励掩掉）

| 差异面 | legacy | 新层 | 验证关系 | 移除前通过条件 |
|---|---|---|---|---|
| `awprot`/`arprot` | Matrix 接收并转发 2-bit | Lite adapter **丢弃**（master 侧丢弃 · slave 侧 tie 0，`axi4_lite_adapter.h:69,110,115`） | 事务级 scoreboard（不判逐拍） | 消费者迁移验证（确认无消费者依赖 prot 转发）或迁移 shim |
| `wid` | Full 含 `wid` | 新 Full **无 `wid`**（ADR-094 刻意） | 事务级 scoreboard | 消费者迁移验证（确认无消费者依赖 `wid`） |
| `len` 宽度 | 4-bit | 新 Full **8-bit**（`axi4_full_ports.h:25-76`） | 映射表 + 映射后逐拍 | 映射表在位 + 逐拍判据绿 |
| W-before-AW | `wready` 等写事务 active 后才拉高（`axi_interconnect_4x4.h:629-648`） | 新 Full adapter W skid 允许 W 先于 AW（`axi4_full_adapter.h:163-196`） | 事务级 scoreboard（不判逐拍） | 消费者迁移验证（确认无消费者依赖旧 W 时序） |
| 非法 size/burst | Lite `LiteAdapter` 硬编码 `size=3` 方言（ADR-094 D1 禁止照抄） | 新 Lite `size != log2(DW/8) ⇒ SlaveErr`；新 Full 运行期 `WRAP(2)`/非法 burst ⇒ `SlaveErr`（ADR-094 D2） | 事务级判据（错误响应） | 逐项登记 + 判据绿 |
| 仲裁并发 | 全局 `any_act` 串行 | per-slave 并发 | 契约判据（§2.4.1） | 契约判据绿 |

⇒ ⇒ 每格配**手推期望 + 判别变异**（例：全局 `any_act` 变异必须被「异 slave 并发」抓红；删 live-lock 必须被 stall 抓红；提前清 active /
提前轮转 / 漏末 W 后 B / 错误 idle payload 各自转红）⇒ ⇒ 观测矩阵按 ADR-088 D5 格式（`程序 | 固件哈希 | 观测量 | 关系 | 完成条件 | 超时上限 | 配套变异`）。
⇒ ⇒ **总规则**：非等价行**可以**验证其声明的行为与迁移结果，但**不得**用逐拍差分判，也**不得**仅凭「登记差异」放行 legacy 移除（V6 通过 = 公共可等价子集逐拍绿 + 非等价行各自的事务级判据/迁移验证绿）。

### 2.5 **D5** —— 库族分类表（解决「`ch-*` 前缀混指」）

| 层 | 落点 | ns | 性质 | `ch-*` 前缀 |
|---|---|---|---|---|
| L0 语义 | `include/chlib/**` | `chlib` | 行为语义唯一持有者 | —（不属 `ch-` 前缀判据） |
| L0 视图层 | `include/ch-stream/**` | `ch::ch_stream_component` | 协议无关**局部**接线件的 Component 化 | ✅ 用（**但归类为「视图层」**） |
| L1 引擎 | `include/interconnect/core/**` | `ch::interconnect` | helper-only（**不得** `__io`） | — |
| L2 协议适配 | `include/interconnect/proto/*/**` | `ch::interconnect::proto::*` | 协议差异收敛 | — |
| **装配层** | `include/interconnect/fabric/**` | `ch::interconnect::fabric` | L1+L2 → 有端口的 Component | ❌ **不用**（避免与领域 IP 混指） |
| **多跳路由层** | `include/noc/**` | `ch::noc` | 定位见 D2（详细设计 ADR-102） | ❌ **不用** |
| 领域 IP | `include/ch-{cache,cpu,dev}/**` | `ch::ch_*` | **canonical profile 上的领域 IP**（`ch-cache`/`ch-dev` = MemMapped；`ch-cpu` 原生 = **PacketChannel** + MemMapped 桥接面） | ✅ 用 |

⇒ ⇒ **规则**：`ch-*` 前缀 ⇒ **可复用组件库**（canonical profile 上的领域 IP：`ch-cache`/`ch-cpu`/`ch-dev` **+ L0 视图层**：
  `ch-stream`）⇒ ⇒ 装配层用 `ch::interconnect::fabric`、路由层用 `ch::noc` ⇒ ⇒ **机器判据 = 「位于 `include/<name>/` 顶层
  且带 `ch-` 前缀」**（⇒ `interconnect/fabric/**` 与 `noc/**` 均**不带** `ch-` 前缀 ⇒ 目录级可判）⇒ ⇒ 前缀语义**可 grep**。
  ⚠️ **该判据只判命名，不判语义**（「视图层 / 领域 IP」的分类由**显式期望目录集 + 分类登记**承担）。

> **命名选项权衡（用户 2026-12-25 提出 ⇒ 裁决：维持 `include/ch-stream/`）**：① `include/stream/` ⇒ 需修订**已 Accepted** 的 ADR-100（目录 + ns + 类型名 + 边界表 + 审稿记录**全部**要改 + 重跑双审）⇒ 成本 ≈ 重做 ADR-100 的命名层；② `include/chlib/` 下建子目录 ⇒ `chlib` 是 **L0 行为语义唯一持有者**（ADR-091 + ADR-092 D1）⇒ 语义层与视图层同目录 + 同目录双 ns + 层次倒置观感 ⇒ ⇒ **两者均未采纳** ⇒ 采「**维持 `include/ch-stream/`** + 把 `ch-` 前缀的语义精确为『可复用组件库』」⇒ **ADR-100 零修订**。

> **dated addendum（2026-12-30 · ADR-104 Amends ③）**：`include/ch-verif/**`（ns `ch::ch_verif`）是**唯一具名验证库例外**（测试侧 · 非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面）。上文「`ch-*` 前缀 = 可复用组件库」的**默认语义**与「机器判据只判命名不判语义」的原结论**不变**；后续非组件库不得仅凭 `ch-` 前缀自行归类。

### 2.6 **D6** —— 对 ADR-092 的**精度订正**（dated addendum，非决策反转）

- **D1:33 的形态纪律**改写为「**L1 引擎（`core/**`）= 类模板 helper（不得出现 `__io`）**；**装配层（`fabric/**`）= Component**」
  （原句「L1 引擎 = 类模板 helper（非 `Component`）」**保持有效** ⇒ ⇒ 只**新增**一档 ⇒ ⇒ 非反转）。
- **D1:36-38 的「目录落点」**新增第 4 档 `include/interconnect/fabric/**`（装配层）+ 说明 `include/noc/**` 是
  **L1 之上**的独立目录（不属 interconnect 的三层）。
- ⚠️ **D1:40 的措辞精度**（本 ADR 实测发现）：原文「L1 只做**单跳静态译码交换**」易被读成「无动态仲裁」⇒ ⇒
  **实测 L1 含动态仲裁**（`include/interconnect/core/mem_mapped_core.h:63-69` 动态选举 · `:126-127` per-slave 命令面仲裁
  live-until-locked · ADR-092 D3 ⑨ 仲裁指针让位防饿死）⇒ ⇒ 「静态」指**路由映射静态**（地址窗口表），
  **仲裁是动态的** ⇒ ⇒ **本 ADR 明确该措辞的准确含义**（避免下游误判「L1 不能替代 legacy crossbar」）。

### 2.7 **D7** —— `ch-stream`（ADR-100）的定位**不变**

`ch-stream` = **协议无关的局部接线件**（语法层封装）⇒ ⇒ 它**不**承担装配层、**不**承担路由层、**不**新增 stream 语义
⇒ ⇒ ADR-100 的 D5 边界（禁依赖 `interconnect/**`）**不动** ⇒ ⇒ 本 ADR **不修订 ADR-100**。

---

## 3. 选项对比表

| 选项 | 结论 | 理由 |
|---|---|---|
| **① 装配层落 `include/interconnect/fabric/` + 路由层定位 `include/noc/`（详细设计另立 ADR-102）+ `ch-stream` 保持独立** | ✅ **采纳** | 装配层与 L1/L2 **物理聚合**（满足用户偏好）⇒ 且 **`core/` 的 helper-only 纪律仍可机判**（`core/**` 内 `__io` == 0）⇒ 路由层独立目录 ⇒ 与 ADR-092 D1:40「L1 不是多跳 NoC fabric」**不冲突** ⇒ 且 `ch-stream` 边界不动（不违反 ADR-100 表 2 反向禁令） |
| ② 装配层落独立库 `include/ch-fabric/` | ❌（留档） | 边界最干净，但放弃「装配层与 L1/L2 物理聚合」的偏好 ⇒ 且与 `ch-*` 家族又添一族（见 D5） |
| ③ 路由层落 `include/interconnect/noc/` | ❌ | 与 ADR-092 D1:40「L1 ……不是多跳 NoC fabric」**同层** ⇒ ⇒ 语义张力 ⇒ ⇒ 需更大范围的 ADR-092 改写 |
| ④ 路由层落 `include/ch-noc/` | ❌（留档） | 与 D5 的前缀规则冲突（`ch-*` 留给可复用组件库）⇒ ⇒ 改用 `ch::noc` + `include/noc/` |
| ⑤ 装配层只做「L1+L2 包装」**不含** crossbar 形态 | ❌ | legacy crossbar / EngineMS 的核心语义是**动态仲裁**（实测）⇒ ⇒ 缺了它 ⇒ ⇒ **无法替代 legacy** ⇒ ⇒ ADR-094 §7 矩阵的继任者落空 ⇒ ⇒ 用户风险 1 的倾向无法落地 |
| ⑥ 不新增装配层，继续在 example 层手写 fabric 包装 | ❌ | 同一装配形态在 3 条产品线各写一份（`stream-full-core` / `stream-full-soc` / `stream-riscv-mini`）⇒ ⇒ 同一语义多个物理载体 ⇒ ⇒ 与 ZERO-DEBT + 活账机制正面冲突 |
| ⑦ 把 `ch-stream` 并入装配层 | ❌ | 会要求 `ch-stream` 依赖 `interconnect/proto/**` ⇒ ⇒ **正面违反 ADR-100 D5**（已 Accepted）⇒ ⇒ 且把「协议无关局部件」与「canonical 事务装配」混为一谈 |
| ⑧ 让 `fabric` 复用 `ch-stream`（修订 ADR-100 表 2 反向禁令 · `ADR-100:154-162`） | ❌ | 违反已 Accepted 的 ADR-100 表 2（`include/interconnect/**` 禁 include `ch-stream/**`）⇒ 且删除该可选依赖的成本远低于重开 ADR-100 |

---

## 4. 后果 / 代价

- **正面**: ① 四个层的职责与**依赖方向**一次性钉死（`chlib → ch-stream` / `chlib → fabric → noc`），后续新增能力有明确落点；
  ② legacy 退役路径从「抽象的冻结」变成**有继任者、有验证手段、有等价判据**的流程（承接 ADR-094 §7 G5）；
  ③ 装配层库化 ⇒ 消除 3 条产品线各写一份 fabric 包装的重复（选项 ⑥ 的反面）；④ 库族分类表让「`ch-*` 指什么」可 grep；
  ⑤ D6 的措辞订正消除「L1 无动态仲裁 ⇒ 不能替代 legacy」的**潜在误判**。
- **负面**: ① **装配层是新增实现**（不是纯重构）⇒ 工作量与风险都显著高于 A/B 的 R1 批次；② `fabric` 落 `interconnect/` 内
  ⇒ 必须**修订 ADR-092 D1**（dated addendum）⇒ 引入「改已签批 ADR」的流程成本；③ `noc/` 的**边界设计最难**（多跳 + 死锁 +
  公平性 + VC 分配）⇒ 已拆到 ADR-102（本 ADR 只定定位）；④ 装配层 per-profile ⇒ **MemMapped 与 PacketChannel 两套**
  （工作量 ×2，首期只做 MemMapped）；⑤ legacy 在验证期必须**存活**⇒ 双载体并存期（⇒ 活账「已弃用」登记 + CHANGELOG 公告）。
- **风险**: ① **功能等价性判据不足** ⇒ 缓解：**等价判据分层 + 差异表 + 手推期望 + 判别变异**（§2.4.1/2.4.2 · V6）；
  ② 装配层长成第二个「大杂烩」⇒ 缓解：装配层**只准**依赖 `interconnect/{core,proto}` + `chlib`（**禁** `ch-stream`），
  且 **MUST NOT** 自行实现协议语义；③ `noc/` 与 ADR-092 的关系被误读 ⇒ 缓解：D2 明写它是「L1 之上的使用侧组合层」
  （D1:41 的预留位）且**独立目录**；④ 四个库同时推进 ⇒ 缓解：**顺序**（§5 V9 门控）；⑤ 「静态译码交换」措辞继续被误读
  ⇒ 缓解：D6 订正 + 本 ADR 的措辞澄清进 ADR-092 dated addendum。
- **回滚路径**：本 ADR 的决策**零物理改动**（只新增目录/文档）⇒ ⇒ 回滚 = 删除 `include/interconnect/fabric/**`（若已建）+
  撤回 ADR-092 dated addendum + 删除本 ADR 的关联 change ⇒ ⇒ **legacy 与既有 ADR 零变化**（ADR-092 除 addendum 指定句外逐字未变）。

---

## 5. Verification（前瞻可勾选验收判据）

> **AC 映射**：V1→A1 · V2→A2 · V3→A3 · V5→A4 · V6→A5–A7 · V7→A8 · V9→A8 · V10→A9 · V4/V8→`noc-routing-layer`（A1–A14）。

- [x] **V1 目录与命名族**：落 `include/interconnect/fabric/**`（ns `ch::interconnect::fabric`）+ `include/noc/**`（ns `ch::noc`）；
      库族分类表（§2.5）落 `include/AGENTS.md` + `docs/architecture/generic-interconnect-architecture.md` ⇒ 「`ch-*` 指什么」**可 grep**。
- [x] **V2 ADR-092 dated addendum**：D1:33 增「装配层 = Component」一档 · D1:36-38 增 `fabric/` 目录档 · D1:40「静态」措辞精度化
      （**L1 含动态仲裁**）⇒ **决策内容零反转**（只增档 + 精度化）⇒ **除本 dated addendum 指定句外**，ADR-092 其余正文逐字未变。
- [x] **V3 `core/` 的 helper-only 纪律仍可机判**：`include/interconnect/core/**` 内 `__io(` / `public ch::Component` 命中 **0**
      ⇒ 装配层的 Component 只允许出现在 `fabric/**` ⇒ 护栏（新增或扩展既有协议隔离护栏）能判。
- [x] **V4 `noc/` 的协议无关性**：本 ADR 只定「`include/noc/**` 不得**直接** include `interconnect/proto/**`」；详细判据由 ADR-102 定
      （复用 `scripts/lib/interconnect_protocol_isolation.py` 的「adapter 词表 − canonical 允许词」派生方式，**另建 noc 扫描 profile**）。
      ⚠️ 2026-12-26：具体扫描口径以 **ADR-102 V3** 为准（它明写**不**复用该扫描逻辑 —— 其词表含全三族豁免词 + `L1_FORBIDDEN`）。
- [x] **V5 依赖栈单向无环**：`ch-stream` ⇒ 禁依赖 `interconnect/**`（ADR-100 D5）· `fabric` ⇒ 依赖 `interconnect/{core,proto,canonical}` + `chlib`，
      **禁**依赖 `ch-stream`（ADR-100 表 2）· `noc` ⇒ 依赖 `interconnect/canonical/packet_channel.h` + `fields.h` 类型（+ `chlib`/`core`/`bundle`/`utils`）
      ⇒ 依赖图**无环**（护栏可判）⚠️ 2026-12-26 订正（见 D2 的 dated 修订）。
- [x] **V6 装配层的功能等价性（★ 核心 AC）**：按 §2.4.1/§2.4.2 **分层**判 —— ① **公共可等价子集**（单请求者 · 端口映射与
      观测面/拍点已定义 · 不含非等价行）**逐拍 + 载荷精确**；② **多 master 争用** **契约判据**（同 slave 不并发 · 异 slave 可并发 ·
      请求最终被服务 · stall 期稳定 · 无 beat 丢失/串线 · **不比较 grant 序列**）；③ **非等价行**（`prot` / `wid` / W-before-AW /
      非法 size/burst）按 §2.4.2 各自的事务级 scoreboard / 迁移验证判，**不得**用逐拍差分判、**不得**仅凭登记放行；
      ④ 每格配**手推期望 + 判别变异**（全局 `any_act` 变异被「异 slave 并发」抓红 · 删 live-lock 被 stall 抓红 · 提前清 active /
      提前轮转 / 漏末 W 后 B / 错误 idle payload 各自转红）⇒ 观测矩阵按 ADR-088 D5 格式 ⇒ **该 AC 是 legacy 移除的硬前置**。
- [x] **V7 legacy 移除的前置链**：移除 change 的 AC MUST 引用 V6 证据 + ADR-094 §7 就绪矩阵的**逐行**填充 ⇒ 且「弃用登记」
      （B 的 R1 批次）**先行**（已批准 · 零物理移动）⇒ 三段式（登记 → 验证 → 移除）可机判 ⇒ **不得**把「本 ADR 三类继任者
      验证通过」写成「G5 四行全部就绪」（G5 只有 #4 对应本 ADR）。
- [x] **V8 `noc/` 的边界（定位级）**：`noc/` MUST NOT 提供 L1 已有的单跳交换（避免重复）⇒ MUST NOT 直接依赖任何协议适配器
      ⇒ MUST 消费 fabric 的协议中立单跳接口 + `ch-stream` 的局部接线件 ⇒ **详细能力面（拓扑/路由/VC/死锁/公平性/单跳接口
      契约/PacketChannel 交换 owner）由 ADR-102 定** ⇒ 本 ADR **不声称**该边界已闭合。
      ⚠️ 2026-12-26 订正：接口按**类型契约**理解（`ch_stream<PacketChannelPayload>`）· **无 `ch-stream` 依赖**（见 D2 dated 修订 · 详细判据以 ADR-102 为准）。
- [x] **V9 顺序门控**：`ch-stream`（ADR-100 已签批）→ `fabric`（V6 绿）→ legacy 移除 change → `noc`（**ADR-102 签批后**）
      ⇒ **任一前序未满足 ⇒ 后序不得开工**（与 ADR-094 §7 G5 就绪矩阵一致）⇒ 门控落 `.rddf/roadmap/objectives/` 或 change 依赖声明。
      ⚠️ 2026-12-26 订正：`fabric V6 绿` + `legacy 移除` 是 **noc 集成验收**前置（本地口 ⇄ fabric 端到端），不是 router 单元实现前置
      （ADR-102 签批即可开工 noc 实施 change；见 D2 dated 修订）。 ⇒ 2026-12-28：门控载体已落 `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md`（门控链 + 逐环状态 + Go/No-Go）⇒ 满足
- [x] **V10 架构全家族 / 实施分批**：D1 的 per-profile 抽象**必须**覆盖 MemMapped + PacketChannel 两家族（**架构完整** ⇒ 首批实施
      **仅** MemMapped）⇒ PacketChannel 批次的前置 = MemMapped 批次的 **V6 绿** ⇒ 且首批**不得**简化 per-profile 抽象
      （**抽象先行**）；StreamLink 为纯流 profile，不属 fabric 全家族。

---

## 6. 用户裁决（2026-12-25 · 本 ADR 的 Draft → 评审前提）

1. ✅ **D1 落点 = `include/interconnect/fabric/`**（采纳本稿推荐：保 `core/` 的 helper-only 纪律**可机判** + 满足「装配层与
   L1/L2 物理聚合」偏好）⇒ ⇒ 须对 ADR-092 D1 追加 dated addendum（D1:33 增「装配层 = Component」一档 · D1:36-38 增
   `fabric/` 目录档 · D1:40「静态译码交换」措辞精度化）⇒ ⇒ **只增档、不反转 ADR-092 的决策**。
2. ✅ **命名族 = 维持 `include/ch-stream/`**（用户曾提 `include/stream/` 与 `include/chlib/` 下子目录两个选项 ⇒ 经权衡
   **均不采纳** ⇒ **ADR-100 零修订**；取舍依据见 §2.5 的权衡记录）⇒ ⇒ D5 规则相应精确为「`ch-*` = **可复用组件库**」。
3. ✅ **架构全家族 / 实施分批**：**架构**须覆盖 per-profile 全家族（MemMapped / PacketChannel）⇒ **实施首批仅 MemMapped**
   ⇒ ⇒ 两者**范围分离**（见 §2.1 D1 与 §5 V10）⇒ ⇒ PacketChannel 批次以 MemMapped 批次的 **V6 绿**为前置。

---

## 7. 2026-12-29 Dated addendum（D4 继任者表补一行：`AxiLiteCrossbar`）

> **状态**: **Accepted**（2026-12-29 用户签批生效 · oracle 5 轮至 APPROVE · critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER）
> **触发**: 片 2（`riscv-soc` / `riscv-full-soc` 的 Lite crossbar 消费端迁往 `MemMappedFabric`）的裁决请求
> `.rddf/checks/decision-request-fabric-window-target-2026-12.md`（Q5）。
> **范围边界**: 本节**只**在 D4 表补一行「`AxiLiteCrossbar` 的继任者」登记；**不改**任何既有决策句，
> **不改** ADR-094 §7 G5 的 4 行，**不授权** `AxiLiteCrossbar` 的物理移除。

### 7.1 **D4-add** —— D4 表新增第 4 行：`AxiLiteCrossbar`（**已落入 §2.4 表体**）

- 新增行已直接追加进 **§2.4 的 D4 表**（`AxiLiteCrossbar` · 类 3（D1 冻结）· **非 G5 行** · 继任者 = `fabric` 的 MemMapped 家族 crossbar 形态）；
  **既有 3 行逐字未动**。本节的表体唯一位置 = §2.4（不在本节另立第二张表）。
- **登记性质**：与 D4 表既有 3 行同语义 —— **只指定继任者**；`AxiLiteCrossbar` 属**类 3**（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md` 的 §A2 分类表）⇒
  其淘汰须**先按 ADR-094 D1:45 另立 ADR 决策淘汰，再由独立移除 change 执行**（**不在本节授权范围**）；
  ADR-094 §7 G5 的 4 行与「只有 #4 对应本 ADR」关系**不变**（G5 仍只有 `AxiLiteMatrix2x2` 一行对应本 ADR）。
- **前提**：`AxiLiteCrossbar` 的窗口语义（`AxiLiteMapWindow{base,size,target}` · `kErr` · N≠S）需先由
  [ADR-103](ADR-103-window-routing-target-and-kerr.md) 的 `RoutedWindowDesc` + `kErr` + N≠S 能力承接；
  片 2 迁移 change 按 §2.4.1/§2.4.2 的等价判据立项（含差异表第 1 行 `prot` 丢弃及相关端口/几何差异，见 V13）。
- **措辞读数**：§2.4/V7 的「三类继任者」是 2026-12-25 首批 3 项继任轨的**历史称谓**；继任者关系现以 D4 表 **4 行**为准；
  G5 四行就绪判定不受其影响。

> ⚠️ 本节 **Accepted**（2026-12-29 用户签批）；§2.4 表第 4 行自签批日生效（未签批则不生效，视为未登记）。
> 回滚 = 删除 §2.4 表第 4 行 + 删除 §2.4 表后本次新增的 dated 注记块 + 删除 `## 7` 整节 + 还原本次改动的 5 行元数据
> （Status / Date / Parent / 关联 change / AC 映射）至 HEAD 原文（其余既有句逐字恢复）。

### 7.2 选项对比（≥3 行 · 逐条含理由）

| 选项 | 结论 | 理由 |
|---|---|---|
| **A 不登记（只做消费端迁移，不改 ADR）** | ❌ 拒 | D4 继任者表缺行 ⇒ 片 2 迁移缺 ADR 依据；traceability 缺口（ADR-094 §7 G5 与 ADR-101 D4 实测均 0 命中 `AxiLiteCrossbar`） |
| **B 补 D4 一行 + 不改 G5 + 不授权物理移除（本 addendum）** | ✅ 采纳 | 最小改动：补继任关系；不碰 ADR-094 §7 的既有决策；不扩大退役授权 |
| **C 把 `AxiLiteCrossbar` 纳入 ADR-094 §7 G5 退役单元** | ❌ 拒 | 需改 ADR-094 §7 的 4 符号矩阵（已签批决策）且未到退役评估前提；本请求不要求物理移除 |

### 7.3 后果 / 代价

- **正面**：`AxiLiteCrossbar` 的继任关系可审计（片 2 迁移有 ADR 依据）；既有 3 行与 G5 关系零扰动。
- **负面**：D4 表多一行；ADR-101 与 ADR-103 的建筑依赖增加一处（ADR-103 为片 2 前置）。
- **风险**：① 被误读为「已授权移除 `AxiLiteCrossbar`」⇒ 7.1 明文不授权、G5 4 行不变；② 片 2 未做差异表（`prot` 丢弃等）
  ⇒ 按 §2.4.2 要求出 scoreboard / 迁移验证；缓解：片 2 立项时引用 §2.4.1/§2.4.2。

### 7.4 Verification（前瞻可勾选）

- [ ] **V11（D4 行在位）**：D4 表含 `AxiLiteCrossbar` 继任者行；`AxiLiteCrossbar` 头/测试仍在（物理移除未发生、未授权）。
- [ ] **V12（G5 零扰动）**：ADR-094 §7 G5 的 4 行与「只有 #4 对应本 ADR」表述不变；`AxiLiteMatrix2x2` 的 G5 归属不变。
- [ ] **V13（片 2 前置）**：片 2 迁移 change 引用 ADR-103（`RoutedWindowDesc`/`kErr`/N≠S）与 ADR-101 §2.4.1/§2.4.2；
  差异表第 1 行 `prot` 丢弃给消费者迁移验证/scoreboard（本两处 SoC：核 `axil_awprot/arprot` 为 2-bit **输出**且契约恒 0
  （`openspec/specs/rv32i-mmio-channel/spec.md:24`），fabric slave 侧 tie 0 ⇒ 实为 **0→0 保值**，可直接钉这一点）；
  **端口/几何差异须按侧写清**（实际类型 = `Axi4LiteMasterPorts` / `Axi4LiteSlavePorts`，`include/interconnect/proto/axi4_lite/axi4_lite_ports.h:22,62`）：
  - 上游核 → fabric **master 侧**（`ch_in`）：`m0.awsize/arsize <<= ch_uint<3>(2_d)`（同 `b01dbff2` 片 1）、
    `m0.awprot/arprot <<= ch_uint<3>(0_d)`（常量 tie 0：核 prot 契约恒 0，与 2→3 零扩展等值，**不是 slice**）；
    未用主口 `m1` 的全部输入（含 `awsize/arsize/prot`）按真实位宽显式 tie-off；
  - fabric **slave 侧**（`ch_out`）：`s{j}.awsize/arsize` 是输出，legacy 2-bit 外设无此口 ⇒ 不接；`s{j}.awprot/arprot`（3-bit 输出）经 `ch::core::bits<1,0>` 显式 slice 到 2-bit `ch_in`；
  - 几何钉死：`riscv-soc` S=6（`MemMappedFabric<2,6,32,1,32,4,...>`，target 最大 5）· `riscv-full-soc` S=7（`<2,7,32,1,32,4,...>`，`kDma target=6`；其余从口 tie-off；**不可缩为 `S=1`**）；N=8 由 `RoutedWindowDesc` 承接；
  - **module 集 / 期望文件须同批同步**：`examples/riscv-soc/src/soc_product_face.h`（`product_modules()` · `:49` 字面量 `"AxiLiteCrossbar"`，CI ④″ `--check-products` 执行）·
    `.rddf/checks/soc-rtl-expectations.md#riscv-soc`（`:279`）· `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc`（`:1922`）·
    `.rddf/checks/examples-rtl-sim-targets.tsv` 对应行 · 两份 `examples/riscv-{soc,full-soc}/README.md` 的 `AxiLiteCrossbar` 散文
    （`examples/riscv-soc/AGENTS.md:60` 为 S4b 历史叙事，保留不改）；
  - 判据：`tb_riscv_soc --check-products` 绿；`verify_examples_rtl_sim.sh` **全表**绿（覆盖 `tb_riscv_soc` `kind=soc` 行、`tb_riscv_full_soc` `kind=target` 行与
    `riscv-full-rv32i-soc-hier` `kind=hier` 行，`examples-rtl-sim-targets.tsv:80-82`）+ 核对 `soc-rtl-expectations.md:279` 与
    `examples-rtl-expectations.md:1922` 的 module 名集 == 实际发射 module 集；`verify_docs_links.sh` 绿。

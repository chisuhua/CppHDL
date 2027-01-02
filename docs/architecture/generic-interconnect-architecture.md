# 通用可插拔互连总体架构（Generic Pluggable Interconnect Architecture）

- **Status**: **当前态**（2026-12-17 起生效；ADR-092 / ADR-093 已 Accepted；实现按 planner/change 分期回填）
- **性质**: 架构主题文档 —— **组合叙事 + 目标态架构快照**；**无规范力**，决策正本在 Primary ADRs
- **Primary ADRs**: [ADR-092](../adr/ADR-092-generic-interconnect-layering-and-canonical-model.md)（Accepted）· [ADR-093](../adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md)（Accepted）· [ADR-094](../adr/ADR-094-real-protocol-adapters-and-axi4-family.md)（Accepted）· [ADR-095](../adr/ADR-095-examples-interconnect-protocol-demos.md)（Accepted）· [ADR-099](../adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md)（Accepted）· [ADR-101](../adr/ADR-101-interconnect-fabric-and-noc-layers.md)（Accepted 2026-12-26 · 装配层 `fabric/` + `noc/` 定位）· [ADR-103](../adr/ADR-103-window-routing-target-and-kerr.md)（Accepted 2026-12-29 · 窗口路由描述符 `RoutedWindowDesc` + `kErr` + `N≠S`；实施待立项）
- **关联**: ADR-042 D5 · ADR-008 D2 · ADR-054/056 · ADR-087/088/091
- **关联 change**: `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/`（P0 已交付；P1/P2 分期见 ADR-092/093）· `backlog: interconnect-real-protocol-adapters-and-examples`（ADR-094/095 规划，待立项）

---

## 1. 目标与边界

**目标**：协议可插拔的互连基础设施 —— 协议无关核心（L1）+ 每协议薄适配器（L2）+ 既有 `ch_stream` 原语（L0）；
自定义 NoC 协议须归入三族之一并通过插件接入。能力清单 = **互联协议接口**（AXI4-Stream / CHI / TileLink / Wishbone 等），
不含路由算法等 NoC 能力。

**非目标**：路由算法、VC/credit 流控、乱序重排、QoS；一致性协议引擎（CHI/TileLink-C 只做协议层接口适配，
预留将来引入，见 §7）；CDC（ADR-008 D2）；改造现有 `stream-bus`（独立并行）。

**规划口径**：架构侧统筹所有拟支持协议接口（§4 封闭清单）；实施按关键决策点分期，由 planner / openspec change 决定。

## 2. 分层架构

```
L3（未来）  可选协议引擎/扩展层（如一致性引擎）—— 本期不实现；将来经规范流接入，不侵入 L1
                 │  canonical ch_stream 家族
L2  协议适配器层：<proto>_ports.h / <proto>_adapter.h（+ 必要时 <proto>_traits.h）
    原生端口 ↔ 规范流；协议特有通道汇合/拆分/保序/字段映射归 L2；路由策略与通用仲裁不归 L2
                 │
设备层（片上设备）：`include/ch-dev/**`（`ChMemMappedRamSlave` / `ChMemMappedRegBlock` + 6 外设 IP `ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi` + 双面 DMA IP `ChDma`（`up` 从端 + `down` 主端 · ADR-107）· canonical · 协议无关 · ADR-099 D4 / ADR-106 / ADR-107）
                 │
L1  协议无关 Fabric Core（类模板 helper，非 Component）：三族规范 profile + 通用交换/静态译码/仲裁/缓冲/错误应答
    L1 = chlib 组合子 + 锁存 select（命令面 live-until-locked）+ 锁至显式 `last` 的包装
                 │
L0  ch_stream<T> 链路原语（`include/chlib/stream*.h`，不改语义）
```

- 新头文件目录：`include/interconnect/canonical/**`（规范 profile）· `include/interconnect/core/**`（L1）·
  `include/interconnect/proto/<proto>/**`（L2）· `include/interconnect/window_desc.h`（中立窗口描述符）· 聚合头 `include/interconnect.h`。
- 细节权威：**ADR-092**（分层/规范模型/framing 锁）· **ADR-093**（适配器/协议矩阵/一致性边界/自定义 NoC）。
- 已知失效模式速查（实现者必看）：stall 期裸 `select` 振荡（ADR-087 Spike C）· 形态 E 忘接 ready 静默恒 1 丢拍 ·
  `as_master()` 前置 / 改边须在 Simulator 构造前 · pack 后过 width_adapter 会碎头（仅限无头纯数据 beat）·
  顶层端口 >64 位被 Verilator 拒收（内部宽 payload 需拆分）· W 先于 AW 无缓冲会死锁（L2 ≥1 拍 skid）·
  PacketChannel 反向通道与正向共享锁会死锁（逐通道独立）。

## 3. 规范 profile 三家族（权威 = ADR-092 D2）

| 家族 | 规范载体 | 语义要素 | 代表协议 |
|---|---|---|---|
| **StreamLink** | `ch_stream<LinkBeat>`（模板参数选择可选 framing） | 握手 + 分帧；无地址/响应；无 `last` 时仅单拍 | AXI4-Stream、自定义流链路 |
| **MemMapped** | 读写与命令/数据通道分离：`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp`（显式 `last`） | addr/opcode/size/len/burst/id/wstrb/data/resp/corrupt | AXI4 Full/Lite、Wishbone、TileLink UL/UH、AHB-Lite、Avalon-MM |
| **PacketChannel** | 每通道独立 `ch_stream<Payload_c>`（真实字段 + 强制 `dst`/`opcode`/`last` + `ExtraHeader`） | 通道角色/方向；逐通道独立仲裁/缓冲 | CHI 通道、TileLink-C 通道视图、自定义 NoC |

## 4. 协议接口能力矩阵（目标态 + 实施状态）

> 封闭清单；架构侧统筹；**未实施项不得宣称可用**。口径与排除项归 ADR-093 D3。

| 协议 | profile | 通道模型 | 多拍/分帧 | ID / outstanding | 响应/错误 | 状态 / 排除项 |
|---|---|---|---|---|---|---|
| **AXI4 Full** | MemMapped | AW/W/B/AR/R | len/burst | ID | OKAY/EXOKAY/SLVERR/DECERR | 新层独立重实现 **已实施**（`proto/axi4_full` · change `interconnect-real-protocol-adapters-and-examples`）；旧 stream-bus 冻结不动 |
| **AXI4-Lite** | MemMapped | AW/W/B/AR/R | 无（单拍） | 无 | 同上 | 新层独立重实现 **已实施**（`proto/axi4_lite`）；旧 stream-bus 冻结不动 |
| **AXI4-Stream** | StreamLink | 单通道流 | `TLAST` 显式 sideband；多拍/分帧 MUST 带 `TLAST`；无 TLAST 连续流为排除项；`TID/TDEST` 可选身份 | 无强制 | 无 | **P0 pilot 已交付**（`proto/axi4_stream` · StreamLink） |
| **APB** | MemMapped | `PSEL/PENABLE/PREADY` + `PADDR/PWRITE/PWDATA/PRDATA/PSTRB` | 无（单拍；SETUP→ACCESS 两相由 L2 FSM） | 无 ID（tie 0） | `PSLVERR → SlaveErr` | **ADR-094 新入封闭清单**；**已实施**（`proto/apb`） |
| **Wishbone classic** | MemMapped | `cyc/stb/we/addr/data/sel/ack/err/rty` | `cti/bte` 突发重建**排除/延后**（首期单拍） | 无 ID（tie 0） | `ack/err/rty` 分别映射（`rty` → `Retry`） | **已实施**（`proto/wishbone_classic`） |
| **Wishbone pipelined** | MemMapped | `cyc/stb/we/addr/data/sel/ack/err/stall`（无 `rty`） | 多笔按序（首期不做多 outstanding）；`stall` 为流控信号 | 无 ID（tie 0） | `ack/err` | **已实施**（`proto/wishbone_pipelined`） |
| **TileLink TL-UL** | MemMapped | A/D | 单拍（首期） | source ID | D 响应/`d_denied`/`d_corrupt` | **已实施**（`proto/tilelink_ul`） |
| **TileLink TL-UH** | MemMapped | A/D | 多拍 Get/Put（首期）；Hint/Arithmetic/Logical 仅经 `opcode` 字段预留（实现延后）；TL-XA 原子操作不在清单/排除 | source ID | D 响应/`d_denied`/`d_corrupt`；A 通道请求字段 `a_mask`/`a_corrupt` 详见字段契约表（`a_param` 另列） | **已实施**（`proto/tilelink_uh`） |
| **TileLink TL-C** | PacketChannel（通道视图） | A/B/C/D/E | 多拍 | source/ID | 各通道响应 | **已实施**（`proto/tilelink_c`）；**只协议层接口适配**；一致性引擎不在本期（§7） |
| **CHI** | PacketChannel（通道视图） | REQ/RSP/SNP/DAT（各通道方向显式建模，逐通道独立） | flit/多拍 | TxnID/SrcID/TgtID | 各通道响应 | **已实施**（`proto/chi`）；**只协议层包接口**；link-layer credit/retry/CRC、协议级一致性不在本期；接 credit 链路层另做 shim |
| **AHB-Lite** | MemMapped | 地址/控制 + 读数据/响应 | 基础单拍；`HTRANS` 突发重建**延后** | 无 | OKAY/ERROR | **已实施**（`proto/ahb_lite`） |
| **Avalon-MM** | MemMapped | address/read/write/writedata/readdata/waitrequest/response | 无（基础） | 无 | response | **已实施**（`proto/avalon_mm`） |
| **自定义 NoC 协议** | 必须归入三族之一（推荐 PacketChannel + 扩展头） | 用户定义端口结构体 | 用户定义 | 用户定义 | 用户定义 | **P0 pilot 已交付**（`pilot_noc` 自定义 NoC 合成协议，归 PacketChannel · `ExtraHeader`）；路由算法仍不在本架构（使用方在 L1 之上组合） |

> **P0 pilot 说明**：MemMapped 合成协议 `pilot_mem`（**非 AXI4**，`proto/pilot_mem`）作为首期
> profile/pilot 实例交付，**不新增矩阵产品协议行**（ADR-093 D3 dated 澄清 2026-12-17）；
> `pilot_noc` 归「自定义 NoC 协议」行。P1 收口（2026-12-18）后本表**已无未实施项**（首批清单全部实施）；
> 不保留占位适配器文件。

> **2026-12-18 已交付（ADR-094/095 · change `interconnect-real-protocol-adapters-and-examples`）**：本表**全部协议**
> 的真实 L2 适配器已实施（`include/interconnect/proto/<proto>/**`；含 APB 新入清单、AXI4 Full/Lite 新层独立重实现；
> TL-C/CHI 仅协议层接口）+ `examples/interconnect` 12 协议示例集。首期能力 cap/字段映射/排除项以 ADR-094 D2/D2b/§6 为准；
> 字段处置逐项登记 `.rddf/checks/interconnect-adapter-field-contracts.md`。

## 5. 适配器契约摘要（权威 = ADR-093 D1/D2）

- 插件契约件：`XxxPorts`（平铺 `ch_in/ch_out`，ADR-042 D5；MUST 在宿主 `__io` 内（ADR-088 D4）；`rst_n` 留 wrapper 根级 `__io`）·
  `XxxAdapter`（四象限 + 显式通道角色/方向模型）· `ProtocolTraits` 仅在存在模板消费者时定义（不造空壳）。
- 接线纪律：形态 E ready 所有权（ADR-054）、`as_master()` 前置、改边在 Simulator 构造前、build 前输入 / build 后输出。
- 能力不匹配 = 编译期 fail-closed；允许 tie 常量按固定 schema 登记（`.rddf/checks/interconnect-adapter-field-contracts.md`）并配反例与变异测试。
- 扩展头 `ExtraHeader` 固定宽度、受 ADR-091 D3.1 约束；Core 只透传不解释。

## 6. Fabric Core 范围摘要（权威 = ADR-092 D1/D3）

- 提供：规范流承载、M×S 交换、**静态**地址/ID/端口译码表、per-port 仲裁、缓冲、错误应答、锁至 `last` 的多拍路由/仲裁包装；
- 继承 ADR-087 D2/D4 互连不变量（穷举见 ADR-092 D3 ①–⑨）：命令面 live-until-locked · per-slave 串行门控（非 `any_act`）·
  写完成 = `wr_resp` 握手 / 读 = `rd_beat.last` 后释放 · W 平面锁至 `wr_beat.last` · 错误应答拍数与保持型 ·
  无在途响应载荷清 0 · 同窗口复位 · 几何 `WindowDesc{base,size}` 保留为纯几何窗口；路由窗口表使用
  `RoutedWindowDesc{base,size,target}` + `kErr`（`0xFFFF'FFFFu`），`WindowTable<Map,S,ADDR_W>` 允许 `N` ≠ `S`，
  每窗 `target < S` 或 `target == kErr`，保留全表两两不重叠（跨 target 也判）；`decode` 将 `kErr` 与未命中地址
  统一映射到既有错误档 `S`（`MemMappedCore` 不变） · 指针指向无请求 master 时让位（防饿死）；
- 复用 `chlib` 既有组合子；不提供路由算法（路径计算/自适应/VC 分配）；首期不做多 outstanding/乱序。

## 7. 一致性协议引擎的预留方式（本期不实现）

不造空模板参数/空 Trait 钩子；预留以**结构性边界**表达（权威 = ADR-093 D4）：

1. `PacketChannel` 的 `opcode` 是显式规范字段（`ch_uint<N>` + 保留位宽登记 `interconnect-canonical-fields.md`），将来可承载 coherence 操作码；新增映射由**未来 ADR**定义；
2. 将来一致性引擎作为 **L3 扩展层**消费规范流，不改写 L1 规范模型/Core 契约；
3. 未来需新 Trait/新通道按新 ADR 增量扩展，不预置无消费者空字段。

## 8. 与现有 stream-bus 的关系

独立并行（ADR-092 D1）：`EngineMS`/`FullAdapter`/`LiteAdapter`/`StreamFull*Top` 及既有产品线不动；不包装旧引擎；
既有 AXI4/Lite 接入新层非既定承诺（若做须另立 ADR/change）。共享面仅为 `chlib` stream 组合子与 bundle/端口基础设施。
⚠️ **2026-12-18 dated**：其中「既有 AXI4/Lite 接入新层非既定承诺」句已由 ADR-094 部分取代（新层独立重实现，
与旧实现并行不包装）；其余不变。

## 9. 已知残留 / 边界

- 无 CDC（ADR-008 D2）；顶层端口平铺（ADR-042 D5）；
- 仅协议层接口适配，不声称 CHI/TileLink-C 等合规；>64 位宽 payload 内部表示与顶层拆分产物面另受限；
- 首期延后：WRAP、AHB-Lite/Wishbone classic 突发重建、多 outstanding/乱序、跨族桥接实现（仅保留禁止隐式跨族连接类型约束）、
  宽 flit 顶层端口策略；
- 实施分期与任务拆解由 planner/openspec change 决定；本文件不承载实施日志。
- **P0 已交付范围**（change `generic-interconnect-architecture-2026-12`）：L1 MemMapped/PacketChannel Core +
  三族 pilot（`pilot_mem` 合成 / `axi4_stream` 真实 / `pilot_noc` 自定义 NoC）+ 两张登记表 + 三组护栏 +
  编译负例 + 宽 payload 产物面 + 双后端 parity。
- **P1 已交付范围**（change `interconnect-real-protocol-adapters-and-examples` · 2026-12-18）：11 个真实协议适配器
  （`axi4_full`/`axi4_lite`/`apb`/`wishbone_classic`/`wishbone_pipelined`/`ahb_lite`/`avalon_mm`/`tilelink_ul`/
  `tilelink_uh`/`tilelink_c`/`chi`）+ `pilot_mem` WSkid 复位 flush + 字段契约表/测试/双后端 parity/编译负例 +
  `examples/interconnect` 12 协议示例集 + `scripts/verify_examples_interconnect_emit.sh`；
  `PilotMemAdapter::WSkid(MP &p, ch_bool rst_n)` 必填（ADR-094 §6.2 G2）。

## 10. 库族分类表（权威 = ADR-101 §2.5 · 2026-12-25）

| 层 | 落点 | ns | 性质 | `ch-*` 前缀 |
|---|---|---|---|---|
| L0 语义 | `include/chlib/**` | `chlib` | 行为语义唯一持有者 | —（不属 `ch-` 前缀判据） |
| L0 视图层 | `include/ch-stream/**` | `ch::ch_stream_component` | 协议无关**局部**接线件的 Component 化 | ✅ 用（归类为「视图层」） |
| L1 引擎 | `include/interconnect/core/**` | `ch::interconnect` | helper-only（**不得** `__io`） | — |
| L2 协议适配 | `include/interconnect/proto/*/**` | `ch::interconnect::proto::*` | 协议差异收敛 | — |
| **装配层** | `include/interconnect/fabric/**` | `ch::interconnect::fabric` | L1+L2 → 有端口的 Component | ❌ 不用（避免与领域 IP 混指） |
| **多跳路由层** | `include/noc/**` | `ch::noc` | 定位见 ADR-101 D2（详细设计 ADR-102） | ❌ 不用 |
| 领域 IP | `include/ch-{cache,cpu,dev}/**` | `ch::ch_*` | canonical profile 上的领域 IP（`ch-cache`/`ch-dev` = MemMapped；`ch-cpu` 原生 = PacketChannel + MemMapped 桥接面） | ✅ 用 |
| 验证库（测试侧） | `include/ch-verif/**`（ADR-104 · 2026-12-30 · ADR-105 · 2026-12-31） | `ch::ch_verif` | 测试侧 canonical MemMapped 流量库 + **边界流族**（`StreamProducer`/`StreamConsumer`/`StreamScoreboard` · ADR-105）（非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面） | ⚠️ **具名例外**（ADR-104） |

⇒ `ch-*` 前缀 = **可复用组件库**（**唯一具名例外**：验证库 `include/ch-verif/**` · ADR-104 / ADR-105）；机器判据 = 「位于 `include/<name>/` 顶层且带 `ch-` 前缀」（**只判命名，不判语义**）。后续非组件库不得仅凭 `ch-` 前缀自行归类（默认语义不变）。
依赖栈（DAG，无环）：`ch-stream → chlib` · `fabric → interconnect/{core,proto,canonical} + chlib`（**fabric ↛ ch-stream** · ADR-100 表 2）·
`noc → interconnect/canonical/{packet_channel,fields}.h` + `chlib/core/bundle/utils`（仅类型契约，不依赖 fabric / ch-stream · ADR-101 D2 / ADR-102 D2 dated 修订）。

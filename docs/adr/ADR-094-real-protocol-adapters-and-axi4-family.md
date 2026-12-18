# ADR-094 —— 通用互连层真实协议适配器范围与 AXI4 Full/Lite 新层重实现

- **Status**: **Accepted**（2026-12-18 用户签批 · 起草同日至 Proposed；oracle 首轮 REJECT（F-01～F-11）→ 修订 → 增量复核 **APPROVE** · critic 第 1 轮 REJECT（1 BLOCKER + 4 SF）→ 已逐条修订 → 闭合复审因模型不可用降级为内置自检代替，见审稿指针）· **2026-12-18 dated addenda（G1–G4，见 §6）**：oracle 首轮 REJECT（AF-01～AF-07）→ 修订 → 增量复核 APPROVE；critic 审稿因模型不可用按降级路径以内置自检代替（见审稿指针）
- **Date**: 2026-12-18
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 D1/D2/D3 · ADR-093 D1/D2/D3/D4 · ADR-087/088（stream-bus 保存不动）· ADR-042 D5 · ADR-008 D2 · 主题文档 `docs/architecture/generic-interconnect-architecture.md`
- **关联 change**: `openspec/changes/interconnect-real-protocol-adapters-and-examples/`（已立项）
- **AC 映射**: V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6 · V7→AC-7
- **审稿指针**: `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`
- **与既有 ADR 关系**: 部分取代 ADR-092 D1「既有 AXI4/Lite 接入新层非既定承诺（若做须另立 ADR/change）」一句（仅该句；其余不变）· 为 ADR-093 D3 封闭协议清单新增 **APB** 行并统一各协议首期能力边界（经 ADR-093 D3 dated addendum 回指本 ADR）· 不改 ADR-087/088/091。

---

## 1. 背景与问题

- change `generic-interconnect-architecture-2026-12`（P0）已交付：L1 MemMapped/PacketChannel Core +
  三族 pilot（`pilot_mem` 合成 / `axi4_stream` 真实 / `pilot_noc` 自定义 NoC）+ 两张登记表 + 三组护栏。
- ADR-092 D1 明文：既有 AXI4 Full/Lite 接入新层属于**非既定承诺**（若做须另立 ADR/change）；
  ADR-093 D3 的封闭协议矩阵**不含 APB**，各协议**首期能力 cap 与排除项**未逐一钉死。
- 用户裁决（2026-12-18）：**起独立 change 实施「真实协议适配器 + `examples/interconnect` 示例集」**；
  协议范围 = 封闭矩阵**全量**（含 TileLink/CHI 的协议层接口适配）**+ APB**，其中 AXI4 Full/Lite
  在新通用层**重新实现**（不改旧 `include/axi4/**`）。示例目录形态由 ADR-095 裁定。
- 需裁定：AXI4 Full/Lite 新层的实现形态与端口面（标准 AMBA vs 旧方言）；APB 归属与其余协议首期边界；
  TL/CHI 接口层所需的字段/编码映射与拓扑边界；统一首期 cap 与复位/字段表纪律。

## 2. 决策

### 2.1 **D1** —— AXI4 Full/Lite 新层**独立重实现**（标准 AMBA 端口面）；与旧 `include/axi4/**` **并行**

- 新增适配器：`include/interconnect/proto/axi4_full/**` 与 `include/interconnect/proto/axi4_lite/**`
  （按 ADR-093 D1/D2：`Ports + Adapter`；仅存在实际模板消费者时定义 `ProtocolTraits`）。
- **重实现** = 面向新层 canonical MemMapped 信号与 L1 Core 的薄适配器；**不迁移、不包装**旧
  `EngineMS` / `FullAdapter` / `LiteAdapter` / `StreamFull*Top`；**不修改** `include/axi4/**`（含其 AGENTS.md）/
  `examples/stream-*` / `src/**`（protected diff 为空）。
- **端口面对齐标准 AMBA AXI4**：`awlen/arlen` 8 位（对齐 canonical `kLenWidth=8`）· **不含已废弃的 `wid`** ·
  **Full 与 Lite 均含 3-bit `prot`（`awprot`/`arprot`）**；`cache`/`qos`/`region`/`lock` 不属首期 Ports、明确排除。
  canonical 无 `prot` 字段 ⇒ **L2 对 `awprot/arprot` 统一丢弃**（不驱动任何 canonical 字段；字段契约表逐项登记
  「丢弃」并绑定捕获测试，不得静默改语义）。
  **禁止照抄旧 `FullMasterSignals` 的 4-bit len / `wid` 与旧 `LiteAdapter` 硬编码 `size=3` 的方言**
  （旧方言是缺陷教训，不是可复用契约）。
- **新旧关系**：`include/axi4/**` = 既有已签批产品线（冻结，不删不迁）；`include/interconnect/proto/axi4_*`
  = 新通用层真实协议适配器。两者不得复用对方内部引擎/信号结构；共享面仅 `chlib` stream 组合子、bundle
  与端口基础设施。后续是否淘汰旧实现另立 ADR。
- **部分取代**：ADR-092 D1 句「既有 AXI4/Lite 接入新层非既定承诺（若做须另立 ADR/change）」由本 ADR 承接并解除。

### 2.2 **D2** —— 首期真实协议交付集合 = 封闭矩阵**全量** + **APB**（APB 新入清单）

| 协议 | profile | 新层适配器（目标路径） | 首期能力 cap / 排除 |
|---|---|---|---|
| AXI4 Full | MemMapped | `proto/axi4_full` | AW/W/B/AR/R 五通道；INCR/FIXED 突发；`len`/`size`/`wstrb`/`id` 转接；W 先于 AW 的 L2 skid（默认 1、深度可配）；运行期 `WRAP(2)`/非法 burst ⇒ `SlaveErr`（写收完 W 末拍后保持型 B；读 `len+1` 拍末拍 `last`）；排除多 outstanding/乱序、Exclusive；`cache/qos/region/lock` 不属 Ports；`awprot/arprot` 在 Ports 但 L2 丢弃（同 D1，字段表登记） |
| AXI4-Lite | MemMapped | `proto/axi4_lite` | 单拍 AW/W/B/AR/R；`awsize/arsize` 转接（标准 AMBA；**不沿用旧硬编码 `size=3`**）；无 `len`/`burst`/`id` ⇒ tie `len=0`/`burst=INCR`/`id=0`/`last=1`；`size != log2(DW/8)` ⇒ `SlaveErr`（§6.3）；`awprot/arprot` 在 Ports 但 L2 丢弃（同 Full，字段表登记）；无 outstanding |
| AXI4-Stream | StreamLink | `proto/axi4_stream`（P0 已交付，保持） | `TLAST` 强制；`TID/TDEST` 可选身份；无 TLAST 连续流排除 |
| **APB** | MemMapped | `proto/apb` | 单拍；**共享总线**：L2 将 L1 读/写独立仲裁输出汇合串行化 + `SETUP(PSEL)→ACCESS(PENABLE)` 两相 FSM（`PREADY` 反压）；`PRDATA/PSLVERR` 寄存保持至 canonical 握手；`pstrb↔wstrb`；`size` tie=`log2(DW/8)`；无 burst/ID（tie 0）；`PSLVERR → SlaveErr` |
| Wishbone classic | MemMapped | `proto/wishbone_classic` | 单拍；`cti/bte` 突发重建延后/排除；ID tie 0；`size` tie=`log2(DW/8)`；`ack/err/rty → Okay/SlaveErr/Retry` |
| Wishbone pipelined | MemMapped | `proto/wishbone_pipelined` | 单拍按序（无多 outstanding）；`stall` 流控；无 `rty`；ID tie 0；`size` tie=`log2(DW/8)` |
| AHB-Lite | MemMapped | `proto/ahb_lite` | 基础单拍；**两相时序**：L2 在地址相锁存地址/控制、数据相采样/驱动读数据与响应（`HREADY` 反压）；读写共享总线 ⇒ L2 汇合串行化 + 响应保持；Ports 含 `HSIZE/HTRANS/HBURST/HPROT`（首期仅 `HTRANS=NONSEQ`/`HBURST=SINGLE` 单拍、`HSIZE=log2(DW/8)`，其余 `SlaveErr`/拒收）；`HSIZE ↔ size` 转接；无 ID；`OKAY/ERROR` |
| Avalon-MM | MemMapped | `proto/avalon_mm` | 基础单拍；`waitrequest` 反压；无 ID；`response` 映射；`size` tie=`log2(DW/8)` |
| TileLink TL-UL | MemMapped | `proto/tilelink_ul` | 单拍 A/D；source ID；`opcode` 显式映射表（见 D2b）；`a_mask` 分方向（见 D2b）；`d_denied→Denied`、`d_corrupt→corrupt`；无一致性 |
| TileLink TL-UH | MemMapped | `proto/tilelink_uh` | 多拍 Get/Put（首期）；`a_size ↔ size+len` 换算与对齐检查（见 D2b）；Hint/Arithmetic/Logical 仅 `opcode` 预留（实现延后）；TL-XA 排除；source ID；`d_denied/d_corrupt`；`a_mask/a_corrupt` 分方向 |
| TileLink TL-C | PacketChannel（通道视图） | `proto/tilelink_c` | A/B/C/D/E 通道视图；**只协议层接口适配**；`opcode` 命名空间按 D2b；一致性引擎/snoop 策略/合规不做 |
| CHI | PacketChannel（通道视图） | `proto/chi` | REQ/RSP/SNP/DAT 通道视图；flit/多拍；TxnID/SrcID/TgtID；`last` 生成/剥离规则（见 D2b）；**只协议层包接口**；link-layer credit/retry/CRC 与一致性不做（接 credit 链路层另做 shim） |

- **APB 纳入 ADR-093 D3 封闭清单**（本 ADR 即 ADR-093 D3「新增协议需更新矩阵（必要时新 ADR）」的新 ADR；
  同步补 theme doc §4 矩阵行 + ADR-093 D3 dated addendum）。APB 归 **MemMapped**（有地址、读/写数据、
  字节选通与响应，单拍退化映射，与 Wishbone/AHB/Avalon 同族先例）。
- `pilot_mem` / `pilot_noc` 保持 P0 交付状态，不新增产品协议行；自定义 NoC 仍走三族插件接入。

### 2.2b **D2b** —— TileLink / CHI 协议层接口的**明文映射契约**（实现前必须按此登记，禁止直连）

1. **`opcode` 编码映射表**：TileLink A 通道 opcode 编号（标准 3-bit：`0=PutFullData,1=PutPartialData,2=ArithmeticData,
   3=LogicalData,4=Get,5=Hint,6=AcquireBlock,7=AcquirePerm`；⚠️ 2026-12-18 dated 订正：原文本 4/5 顺序有误，以 §6.1 为准）
   与 canonical MemMapped `opcode`（`0=Get,1=PutFull,2=PutPartial,3=Hint,4=Arithmetic,5=Logical`）**不同** ⇒
   L2 MUST 做显式映射（禁止直连/禁止按值透传），映射表逐项登记字段契约表并绑定捕获测试。
2. **`a_mask` 分象限（按 ADR-093 D1 四象限；⚠️ 2026-12-18 dated 订正：原稿 master/slave 职责写反）**：
   - **`master_in`**（上游 TL master → canonical）：Put 方向 `a_mask ↔ wstrb`（含对齐校验/处置）；Get 方向因 canonical
     `rd_req` 无 mask 字段 ⇒ **校验** `a_mask` 与 `addr`+`size` 一致，或按字段契约表登记**丢弃**（`a_mask` 是输入，不能生成）。
   - **`slave_out`**（canonical → 下游 TL slave，L2 充当 TL master）：Get 方向**由 `rd_req.addr`+`rd_req.size` 生成**
     `a_mask`；Put 方向由 `wstrb` 转接/校验。
3. **TL-UH/TL-UL 多拍换算**：多拍由 `a_size`（总字节数 log2）隐式决定、无 `len/burst` ⇒ L2 MUST 定义
   `canonical size = log2(总线字节宽)`、`len = (1 << (a_size - size)) - 1`；**必须先判 `a_size < size` 分支**（禁负移位，
   按 §6.3 视作子字请求）；非对齐 / 超出 `kMaxBeats` / TL-UL 收到多拍（`a_size > size`）⇒ 显式拒收/`Denied`
   （TL 线 `d_denied=1`），映射见 §6.4。
4. **CHI `last` 规则**：CHI REQ/RSP/SNP 无 `last`、DAT 多拍由 `Size/DataID` 隐式决定 ⇒ L2 MUST 生成/剥离
   canonical 强制 `last` 并在字段契约表登记（`dst`/`opcode` 同理）。
5. **PacketChannel `opcode` 编码命名空间**：本 ADR 钉死 TL-C / CHI 协议层 `opcode` 编码表并同步
   `interconnect-canonical-fields.md` 的 PacketChannel 段（保留位宽可扩展；表头/列/编码表格式**沿用既有
   schema，不另立第二张表**；⚠️ 2026-12-18 dated 细化见 §6.1：不另立第二个**文件**、不改主表 `CANON_COLS`，
   允许在同文件末尾追加独立小节表头）；**声明这只是协议层包操作码，不含一致性引擎语义**（不越 ADR-093 D4）。
6. **宽度**：CHI/TL-C 示例 flit/payload 顶层端口 ≤64 位（Verilator 约束；宽 flit 用顶层拆分或窄数据配置，
   归 `tests/` 宽 payload 拆分用例）；`ExtraHeader ≤64` 位（现有 `PacketChannelExtraHeaderGuard`）。

### 2.3 **D3** —— 统一首期能力天花板 + 逐协议排除 + 复位/字段表/状态纪律

- **通用 cap（全部协议继承）**：单 outstanding（MemMapped 按方向 / PacketChannel 按通道）· 按序 ·
  无乱序重排 · 无 WRAP · 无隐式跨族连接 · 单时钟域（ADR-008 D2）· 顶层端口平铺（ADR-042 D5）·
  内部 >64 位 payload 顶层拆分按既有规则。
- **逐协议排除**：见 D2 表。单拍协议（APB/Wishbone classic/AHB-Lite/Avalon-MM/TL-UL/AXI4-Lite）请求 burst
  ⇒ 编译期拒收；AXI4 Full 的 WRAP、多 outstanding/乱序 ⇒ 编译期/运行期显式拒收；**单拍协议 slave 侧收到
  `len != 0` MUST 显式报错（不得静默截断）**。
- **同族跨协议非目标**：本期示例与测试为**同协议自连**（Full↔Full、APB↔APB…）；同族跨协议突发/窄传转换
  不承诺（只保留「禁止隐式跨族连接」类型守卫）；跨族桥接仍按 ADR-092 D2 延后。
- **共享物理总线 L2 串行化**：对读写共享同一物理通道的协议（APB / AHB-Lite 等），L2 MUST 把 L1 独立的
  读/写仲裁输出**汇合串行化**（不得同拍发出冲突事务），并把完成响应（`PRDATA/PSLVERR` / AHB `RDATA/HRESP`）
  **寄存保持**至 canonical ready 握手。
- **复位纪律**：所有含状态 L2（W skid、APB/AHB FSM、TL-UH 拍计数、响应保持寄存器）MUST 以**实参**接收
  `rst_n`（不进 `XxxPorts`，wrapper 根级驱动）并同步清空（如 `stream_fifo(..., !rst_n)`）；
  **不得照抄 `PilotMemAdapter::WSkid` 未传 flush 的写法** —— 本 change 须同步修正既有 `pilot_mem` 的
  `WSkid` 复位 flush（同窗口复位，ADR-092 D3 ⑦）。
  **修正边界（可验收）**：`PilotMemAdapter::WSkid` 构造签名收紧为 `WSkid(MP &p, ch_bool rst_n)`（`!rst_n`
  接 `stream_fifo` flush）；受影响范围 = `proto/pilot_mem` 及本 change **全部**含状态 L2 适配器；全部 call site
  （当前 `tests/test_interconnect_mem_mapped.cpp`、`tests/test_interconnect_dual.cpp` 实例化点 + 新示例）同步更新；
  回归用例落 `tests/test_interconnect_mem_mapped.cpp`（「skid 存拍未释放时复位 ⇒ 复位后首笔写无旧 W 拍」）
  + 去 flush 变异必红并登记 verify 报告。
- **字段处置与捕获测试落点**：每协议缺失字段的 tie / 转接 / 生成 / 拒收 / 扩展头 MUST 逐项登记
  `.rddf/checks/interconnect-adapter-field-contracts.md`（每条 tie 绑定捕获测试名；错 tie 变异必红，禁止抽样）；
  **捕获测试名 MUST 指向 `tests/test_interconnect_*.cpp` 中的真实 Catch2 用例**（`interconnect_field_contracts.py`
  R3 只在 `tests/**` 搜索，不得填示例 TB 名）。规范字段表只登记规范字段/编码/保留位（TL-C/CHI 的 PacketChannel
  opcode 表按 D2b 补入）。
- **能力不足 fail-closed**：每协议至少一组编译负例 TU + 固定 `static_assert` 诊断子串 + 正例对照 TU（ADR-093 D2）。

### 2.4 **D4** —— 单一独立 change 交付；TL-C/CHI 拓扑边界；护栏白名单派生；文档同步

- **单一独立 change**（backlog `interconnect-real-protocol-adapters-and-examples`）交付 D2 全部协议适配器 +
  两张登记表增量 + 编译负例 + 手推期望双后端 parity + 变异反例；示例目录形态由 ADR-095 裁定。
  按协议**分批 commit**（`AXI4 Full/Lite + APB` → `Wishbone ×2 / AHB-Lite / Avalon-MM / TL-UL / TL-UH` →
  `AXI4-Stream 示例` → `TL-C / CHI`），逐批勾选 tasks/快照锚点；`include/interconnect/core/**` 不得因新增协议改动
  （协议无关性护栏继续守，含新协议词表派生）。
- **TL-C / CHI 首期拓扑边界**（与 ADR-095 D4 同句）：**协议层通道视图 + 点对点独立通道链路**
  （验证正向阻塞时反向通道独立推进）；**多节点 PacketChannel M×S 交换不在本期承诺**（不放开 `core/**`）；
  示例不得自写路由/仲裁（ADR-093 D5）。
- **护栏白名单派生**：`scripts/lib/interconnect_protocol_isolation.py` 的 `PROTO_ALLOWED` 硬编码白名单
  MUST 改为**派生自已登记契约的协议集合**（或要求目录内有实质 `<proto>_adapter.h` + 对应字段契约行才合法），
  并在 `--self-test` 增「已知名单内空占位目录仍红」投毒；新协议词表同步进派生的协议专属词黑名单。
- **文档同步**：本 ADR 落地时同步 theme doc（头部 Primary ADRs · §4 全量矩阵状态与 APB 行 · §8 非承诺句 dated 修订）、
  `docs/architecture/README.md` 索引、ADR-093 D3 dated addendum；**不改 `include/axi4/**`（含其 AGENTS.md）**。
- 现有 `pilot_mem`/`axi4_stream`/`pilot_noc` 行为不回归（除 D3 明确的 `WSkid` 复位 flush 修正）；
  `include/axi4/**` 产品线测试全绿。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| AXI4 Full/Lite 新层策略 | **A 复用/包装旧 `EngineMS`/`FullAdapter`/`LiteAdapter`** | ❌ 拒 | 旧引擎硬编码 AXI4 字段（4-bit len/`wid`/硬编码 size=3）；新层协议无关性被破；触碰 ADR-087/088 回归面 |
| AXI4 Full/Lite 新层策略 | **B 维持 P2 非承诺（不实现）** | ❌ 拒 | 用户裁决要求完整协议示例集与新层真实协议验证 |
| AXI4 Full/Lite 新层策略 | **C 新层独立 L2 适配器 + 标准 AMBA 端口面 + 旧实现冻结并行（本 ADR D1）** | ✅ 采纳 | 独立并行零回归；按 canonical profile 统一契约；不复刻旧方言缺陷 |
| 首期协议范围 | **A 仅 AXI4 家族（Full/Lite/Stream）** | ❌ 拒 | 不满足「全量矩阵 + 示例集」的用户裁决 |
| 首期协议范围 | **B 矩阵全量 + APB（本 ADR D2）** | ✅ 采纳 | 架构前期统筹全部协议接口；APB 补齐封闭清单缺口 |
| 首期协议范围 | **C 矩阵全量但不加 APB** | ❌ 拒 | 常用外设总线缺行，矩阵覆盖不完整 |
| APB 归属 profile | **A StreamLink** | ❌ 拒 | APB 有地址/读写方向/字节选通/响应，非纯流语义 |
| APB 归属 profile | **B PacketChannel** | ❌ 拒 | APB 单通道单拍内存映射事务，无包通道/扩展头语义 |
| APB 归属 profile | **C MemMapped 单拍退化（本 ADR D2）** | ✅ 采纳 | 与 Wishbone/AHB/Avalon 同族先例；两相 FSM 由 L2 负责 |
| 首期能力 cap | **A 每协议完整语义（多 outstanding/乱序/WRAP/突发重建）** | ❌ 拒 | 与 L1 首期 cap 冲突、验证面爆炸、超出 ADR-092 D2 |
| 首期能力 cap | **B 统一 cap + 逐协议显式排除/字段表登记（本 ADR D3）** | ✅ 采纳 | 可验证、可分批交付；排除项可机判 |
| TL/CHI 交付深度 | **A 完整协议 + 一致性引擎/链路层** | ❌ 拒 | 用户与 ADR-093 D4 排除；易虚假合规 |
| TL/CHI 交付深度 | **B 只协议层包/通道接口 + 明文映射契约 + 点对点拓扑（本 ADR D2b/D4）** | ✅ 采纳 | 边界一致；必要映射闭合（opcode/a_mask/last/换算）；可验证不越界 |

## 4. 后果 / 代价

**正面**：新层拥有封闭矩阵全量（含 APB）真实协议适配器，AXI4 Full/Lite 按统一契约/标准端口面重实现；
首期 cap、字段映射、复位与字段表纪律统一可机判；旧 `include/axi4/**` 与 stream-bus 产品线零改动。

**负面 / 风险**：
- 12 协议 ×（Ports/Adapter + 字段契约表 + 行为测试 + 变异 + 编译负例）交付成本高 ⇒ 按 D4 分批 commit / 分批验收。
- 新旧 AXI4 并存可能造成困惑 ⇒ 文档/示例（ADR-095）明确指向新层；旧路径仅冻结保留。
- 首期 cap（单 outstanding/按序/无 WRAP/无多 outstanding）限制复杂场景；后续扩展另立 ADR。
- TL/CHI 仅接口层仍有被误读为「合规」的风险 ⇒ 矩阵状态/字段表/示例注明排除。
- 协议无关性护栏的协议白名单若硬编码会失效 ⇒ D4 改派生 + 空占位投毒。

**回滚路径**：删除 `include/interconnect/proto/<新协议>/**` + `examples/interconnect/**` + 撤回字段表新增行/
编译负例/测试 + 矩阵状态回退；既有 `include/axi4/**`、`include/chlib/**`、`examples/stream-*` 零改动 ⇒ 无行为回滚风险。

## 5. Verification（前瞻可勾选验收判据 · 映射 AC-1～AC-7）

- [ ] **V1 协议完整性**：D2 表每个协议具备 `Ports + Adapter`（有消费者时才 `Traits`）+ 字段契约表条目
  （捕获测试名指向 `tests/test_interconnect_*.cpp`；每条 tie 绑定捕获测试名 + 错 tie 变异必红）+ 手推期望
  双后端 parity（含反压/错误路径/变异）；`pilot_mem`/`axi4_stream`/`pilot_noc` 无回归（含 `WSkid` flush 修正）；
  APB 行进入 theme doc §4 与 ADR-093 D3（dated addendum）。
- [ ] **V2 能力 fail-closed**：每协议编译负例 TU + 固定 `static_assert` 子串 + 正例对照编译通过；
  运行期 WRAP/非法 burst ⇒ 显式 `SlaveErr`；单拍协议 `len != 0` ⇒ 显式报错。
- [ ] **V3 旧面零变化**：以签批基线 commit 计，`include/chlib/**`、`include/core/**`、`include/bundle/**`、
  `include/axi4/**`（含 AGENTS.md）、`src/**`、`examples/stream-*` diff 为空；既有回归命令清单通过。
- [ ] **V4 AXI4 Full/Lite 新层行为 + 复位**：AXI4 Full 单拍 + INCR/FIXED 多拍 / W-before-AW skid / ID 回显 /
  运行期 WRAP 拒收 / 错误映射 / 变异；AXI4-Lite 单拍退化与 tie 捕获；**skid 存拍未释放时复位 ⇒ 复位后首笔写
  无旧 W 拍**（去 flush 变异必红）；新层适配器不引用旧 `include/axi4/**` 引擎。
- [ ] **V5 TL/CHI 边界与映射**：仅协议层通道/包接口；L1/Core 无一致性状态机（banned-token + 反例）；
  D2b 的 opcode 映射 / `a_mask` 分方向 / TL-UH 换算 / CHI `last` / PacketChannel opcode 命名空间均有字段契约表
  条目与捕获测试；credit/retry/CRC/snoop 显式排除；`ExtraHeader` 透传用例；flit 顶层宽度 ≤64 位（宽 flit 拆分归 tests）。
- [ ] **V6 结构与护栏**：L1 协议无关性扫描（黑名单随字段表派生、注释/规范字段不误报；`PROTO_ALLOWED` 派生 +
  「名单内空占位目录仍红」self-test 投毒）；单时钟域/顶层平铺端口结构检查通过；新增脚本/护栏挂 `ci.yml` 与
  `guard-reachability.md` 双向登记；根 AGENTS.md 四个测试锚点与 `examples` 主程序计数同步且
  `verify_agents_size.sh`（≤72 KiB）通过。
- [ ] **V7 取代/修订落盘清单（显式，逐项勾选）**：
  - [ ] ADR-092 D1 非承诺句 dated addendum（指向本 ADR；部分取代仅该句）；
  - [ ] ADR-093 D3 dated addendum（封闭清单新增 APB + 引用本 ADR）；
  - [ ] 主题文档 `docs/architecture/generic-interconnect-architecture.md`：头部 Primary ADRs、§4 全量矩阵状态与 APB 行、§8 非承诺句 dated 修订；
  - [ ] `docs/architecture/README.md:14` 索引行同步。

---

## 6. 2026-12-18 Dated addenda（G1–G4 · planner 立项时 metis 发现的实施前置）

### 6.1 **G1** —— TileLink / CHI 协议层 `opcode` 命名空间、`dst` 填充与字段表承载

- **TileLink 标准 opcode 数值表**（3-bit；TL 1.8/1.9）：A：`0=PutFullData,1=PutPartialData,2=ArithmeticData,
  3=LogicalData,4=Get,5=Hint(Intent),6=AcquireBlock,7=AcquirePerm`；B：`6=Probe/ProbeBlock,7=ProbePerm`；
  C：`4=ProbeAck,5=ProbeAckData,6=Release,7=ReleaseData`；D：`0=AccessAck,1=AccessAckData,2=HintAck,4=Grant,
  5=GrantData,6=ReleaseAck`；E：无 opcode 字段（仅 sink/valid/ready，GrantAck 由握手表达）。
- **CHI opcode 位宽**（Issue E）：REQ 7-bit / RSP 5-bit / SNP 5-bit / DAT 4-bit。
- **canonical `opcode` 仍为 4-bit（`kOpcodeWidth=4` 不变）**：L2 MUST 做显式映射表（禁止直连/按值透传；
  TL A `4=Get` 与 canonical `0=Get` 不同）。
- **PacketChannel 按协议/通道的 canonical opcode 命名空间（4-bit；表外 = 保留/不支持）**：

  | 协议/通道 | canonical opcode（4-bit） → 协议 opcode（标准语义） |
  |---|---|
  | TL-C A | `0..7` = TL A 标准值（PutFull/PutPartial/Arithmetic/Logical/Get/Hint/AcquireBlock/AcquirePerm）；`8..F` 保留 |
  | TL-C B | `6`=Probe(Block)，`7`=ProbePerm（其余保留） |
  | TL-C C | `4`=ProbeAck，`5`=ProbeAckData，`6`=Release，`7`=ReleaseData（其余保留） |
  | TL-C D | `0`=AccessAck，`1`=AccessAckData，`2`=HintAck，`4`=Grant，`5`=GrantData，`6`=ReleaseAck（其余保留） |
  | TL-C E | 协议无 opcode（仅 `sink/valid/ready`）⇒ canonical `opcode` **tie 0**（字段契约表登记） |
  | CHI REQ | `0`=ReadNoSnp(0x04)，`1`=ReadOnce(0x03)，`2`=ReadShared(0x01)，`3`=ReadUnique(0x07)，`4`=CleanShared(0x08)，`5`=CleanInvalid(0x09)，`6`=MakeInvalid(0x0A)，`7`=CleanUnique(0x0B)，`8`=MakeUnique(0x0C)，`9`=Evict(0x0D)，`A`=WriteNoSnpFull(0x1D)，`B`=WriteNoSnpPtl(0x1C)，`C`=WriteUniqueFull(0x19)，`D`=WriteUniquePtl(0x18)，`E`=WriteBackFull(0x1B)，`F`=WriteBackPtl(0x1A) |
  | CHI RSP | `0`=Comp(0x04)，`1`=CompAck(0x02)，`2`=CompDBIDResp(0x05)，`3`=DBIDResp(0x06)，`4`=RetryAck(0x03)，`5`=PCrdGrant(0x07)，`6`=ReadReceipt(0x08)，`7`=SnpResp(0x01)，`8`=RespSepData(0x0B)，`9`=DBIDRespOrd(0x0E)；其余保留 |
  | CHI SNP | `0`=SnpShared(0x01)，`1`=SnpClean(0x02)，`2`=SnpOnce(0x03)，`3`=SnpNotSharedDirty(0x04)，`4`=SnpUnique(0x07)，`5`=SnpCleanShared(0x08)，`6`=SnpCleanInvalid(0x09)，`7`=SnpMakeInvalid(0x0A)，`8`=SnpQuery(0x10)，`9`=SnpSharedFwd(0x11)，`A`=SnpCleanFwd(0x12)，`B`=SnpOnceFwd(0x13)，`C`=SnpNotSharedDirtyFwd(0x14)，`D`=SnpUniqueFwd(0x17)；其余保留 |
  | CHI DAT | `0`=CompData(0x4)，`1`=SnpRespData(0x1)，`2`=CopyBackWrData(0x2)，`3`=NonCopyBackWrData(0x3)，`4`=SnpRespDataPtl(0x5)，`5`=SnpRespDataFwded(0x6)，`6`=DataSepResp(0xB)，`7`=NCBWrDataCompAck(0xC)，`8`=WriteDataCancel(0x7)；其余保留（link-layer LCrdReturn 属链路层，不在本期） |

  - **表外 opcode 策略（拍板 = 闭集拒收）**：首期仅支持上表内 opcode；表外/未映射协议 opcode MUST 在 L2 **显式拒收**
    （仿真期 `CHERROR` + 拉低 ready，或丢弃并置 sticky 错误观测口），**禁止别名到已定义 4-bit 码**（多对一不可逆）。
    G4 错误应答表**仅适用 MemMapped**；PacketChannel（TL-C/CHI）不合成协议级错误包（不做 Completer/一致性引擎）。
    TL-C / CHI 属协议层接口（不含一致性引擎/snoop 策略），上表仅作通道/包接口编码载体。
  - CHI Issue E 数值表来源：ARM IHI0050（Issue E）+ 公开 opcode decoder（实施时以 ARM 规范复核并在字段表注来源）。
- **`dst` 填充（PacketChannel 强制字段）**：CHI 四通道统一 **`dst = TgtID`**（目的路由键；⚠️ 2026-12-18 dated 订正：
  旧稿 RSP→`SrcID`、CompData→`SrcID`、SNP 固定常量等写法作废——`SrcID` 是发送者自身，填它会把包路由回自己）。
  TL-C 通道无原生 dst ⇒ L2 按通道/方向填对端常量（首期点对点）并登记为 `生成`/`tie`。**`DST_W` 钉死**：CHI `DST_W=7`
  （NodeID 宽，可参数化 ≥7）；TL-C `DST_W=4`（对端常量）。Core 仅透传/不解析 dst 语义。
- **字段表承载 schema（不破 R1；对 D2b(5) 的细化）**：在 `.rddf/checks/interconnect-canonical-fields.md`
  **末尾追加独立小节**「PacketChannel opcode 命名空间（按协议/通道）」，表头
  `profile | channel | canonical_opcode | width | protocol_opcode | 协议语义 | 状态`；
  **明确：不另立第二个登记表文件、不修改主表 `CANON_COLS` 表头、不产生重复 `(profile, stream, field)` 键**
  （`interconnect_field_contracts.py` R1 不受影响）；主表 `(PacketChannel, channel, opcode)` 行引用本小节；`:54` 汇总行的
  `opcode 6..15 保留` **仅限 MemMapped**，`fields.h` 的 `kOpGet/kOpPutFull/...` 常量亦**仅用于 MemMapped**。
  实施 change **MUST** 在 `interconnect_field_contracts.py` 增 **R5** 校验该新表（表头/位宽/重复 canonical 码/协议码，
  含 `--self-test` 投毒）。

### 6.2 **G2** —— `WSkid` 必填 `rst_n`（无默认值；澄清并取代 ADR-095 V5 旧措辞）

- `PilotMemAdapter::WSkid(MP &p, ch_bool rst_n)` **必填、无默认值**（fail-closed，防漏传 reset 静默失效）；
  ADR-095 V5 旧措辞「`WSkid` 新参可带默认值保持源码兼容」**作废**；call sites（`tests/test_interconnect_mem_mapped.cpp`、
  `tests/test_interconnect_dual.cpp`、新示例）同步更新。

### 6.3 **G3** —— 窄传输首期处置

- **全宽 beat + 任意 `wstrb`（及 TL PutPartial `a_mask`）支持**；**逐拍窄传输 `size < log2(DW/8)` 首期显式不支持**。
  运行期 `SlaveErr` 规则的适用范围 = **本期新增且保留 `size` 端口的真实协议 L2**：`axi4_full`（`awsize/arsize`）、
  `axi4_lite`（`awsize/arsize`）、`ahb_lite`（`HSIZE`）；检测 `size != log2(DW/8)` ⇒ 形态同 §6.4（不发总线事务）。
  无 `size` 端口的协议（APB/Avalon-MM/Wishbone）`size` tie = `log2(DW/8)`。
- **既有 `pilot_mem` 显式豁免**：其 `rd_cmd_size`/`wr_cmd_size` 保持既有透传语义（`tests/test_interconnect_mem_mapped.cpp`
  的 `size=1/0` 用例必须继续通过；不施加 `SlaveErr`）。
- **TileLink 窄请求不是 `SlaveErr`**：TL `a_size < log2(DW/8)` 视为**子字访问** ⇒ canonical `size=log2(DW/8)`、`len=0`，
  按 `addr`/`a_size` 对齐生成/校验 `a_mask`（四象限职责见 D2b(2)）；算 `len` 前先判 `a_size < size` 分支（禁负移位）。
  TL-UL 单拍收到 `a_size > size` 或非对齐/超 `kMaxBeats` ⇒ 显式拒收 ⇒ §6.4（`Denied`，TL 线 `d_denied=1`）。

### 6.4 **G4** —— 运行期非法 burst / `len` / `opcode` 应答形态与 L2 落点（取代 D3「显式报错」的模糊表述）

- **落点**：`MemMappedCore` 只兜底「未映射地址」与不支持的 `OPCODE_MASK`（产 `DecErr`）；`SlaveErr` 类错误由 L2 承担：
  **master 侧 L2** 拦截外部非法 `burst`/`size`，**slave 侧 L2** 拦截 canonical 侧 `len != 0` / 单拍协议超限；不得重复应答。
- **三条防死锁不变量**：① 拒收后**绝不向下游发总线事务、不向 Core 置正常请求 `valid`**（master 侧拦截由 L2 本地 FSM 直接回
  `len+1` 拍 `SlaveErr` / 保持型 `wr_resp`）；② 写拒收**必须持续消费/排空至 `wlast`**（master 侧联动 pop `WSkid`；
  slave 侧对 Core 拉高 `wr_beat_ready`）；③ canonical `rd_beat.id` / `wr_resp.id` **一律回显请求 `id`**（`IDW>0` 禁止写死 0）。
- **应答形态（仅适用 MemMapped 协议适配器）**：

| 情形 | 读方向 | 写方向 | 备注 |
|---|---|---|---|
| `opcode` 运行期不支持（保留/未支持；Core 兜底） | `len+1` 拍逐拍 `DecErr`，末拍 `last=1`，ID 回显 | 收完 W 末拍后保持型 `wr_resp` `DecErr`，ID 回显 | 继承 ADR-092 D2 |
| 运行期非法 burst（AXI4 Full `awburst/arburst ∉ {INCR,FIXED}`，含 WRAP=2/3） | `len+1` 拍逐拍 `SlaveErr`，末拍 `last=1`，ID 回显 | 收完 W 末拍后保持型 `wr_resp` `SlaveErr`，ID 回显 | master 侧 L2 拦截；不发总线事务 |
| 单拍协议 slave 侧收到 `len != 0`、或 `size != log2(DW/8)`（§6.3 适用适配器） | 同上：`len+1` 拍 `SlaveErr`、末拍 `last`、ID 回显 | 收完 W 末拍后保持型 `wr_resp` `SlaveErr`、ID 回显（**回显请求 id**） | slave 侧 L2 拦截；排空至 wlast；不发总线事务 |
| TL-UL/UH 非法 `a_size`/非对齐/超 `kMaxBeats` | `len+1`（可判则 1 拍）`Denied`、末拍 `last`、ID 回显 | 保持型 `wr_resp` `Denied`、ID 回显 | TL 线 `d_denied=1` |

- 所有错误应答保持型语义同 ADR-092 D3 ⑤；每类配捕获测试（读/写）+ 字段契约表登记。
- **PacketChannel（TL-C/CHI）不在本表**：L2 不做协议级错误包合成；表外 opcode 按 §6.1 闭集拒收处理。

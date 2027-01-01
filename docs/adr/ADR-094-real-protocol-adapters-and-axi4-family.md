# ADR-094 —— 通用互连层真实协议适配器范围与 AXI4 Full/Lite 新层重实现

- **Status**: **Accepted**（2026-12-18 用户签批 · 起草同日至 Proposed；oracle 首轮 REJECT（F-01～F-11）→ 修订 → 增量复核 **APPROVE** · critic 第 1 轮 REJECT（1 BLOCKER + 4 SF）→ 已逐条修订 → 闭合复审因模型不可用降级为内置自检代替，见审稿指针）· **2026-12-18 dated addenda（G1–G4，见 §6）**：oracle 首轮 REJECT（AF-01～AF-07）→ 修订 → 增量复核 APPROVE；critic 审稿因模型不可用按降级路径以内置自检代替（见审稿指针）· ✅ **2026-12-25 dated addendum（§7 G5「类 4 三头的退役路径」）= 已决并生效**：oracle 第 1 轮 REJECT（8 条）→ 增量复审 7/8 闭合 → #4 最小修补；critic 第 1 轮 REJECT（2 BLOCKER + 2 SHOULD_FIX + 1 NIT）→ 复审 **APPROVE · mergeable: yes**（5/5 闭合 · 预算用尽 · 无返工项）⇒ **§7 G5 生效**（D1 对类 1/2/3/5 的既有决策**不受影响、继续有效**）· ✅ **2026-12-29 dated addendum（§8 G6「`AxiLiteMatrix2x2` 可单独退役：拆分原子单元」）= 已决并生效（用户签批 2026-12-29）**：oracle 5 轮（第 5 轮 APPROVE）→ critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER）⇒ **§8 G6 生效**（含两个子决策：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）
- **Date**: 2026-12-18（rev 2026-12-25 · §7 dated addendum 起草；rev 2026-12-29 · §8 dated addendum 起草）
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 D1/D2/D3 · ADR-093 D1/D2/D3/D4 · ADR-087/088（stream-bus 保存不动）· ADR-042 D5 · ADR-008 D2 · 主题文档 `docs/architecture/generic-interconnect-architecture.md`
- **关联 change**: `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/`（**已归档**）· **`openspec/changes/archive/2026-12-26-axi4-legacy-retirement-2026-12/`**（§7 的关联 change · **已归档**）· §8 的独立移除 change 待立项（`backlog: axilite-matrix-removal-2026-12`）
- **AC 映射**: V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6 · V7→AC-7 · **V8–V11（§7）→ `2026-12-26-axi4-legacy-retirement-2026-12` 的 AC-1..AC-8**（§7 G5 弃用登记批 · **已归档**；⚠️ **V9** 已由 AC-8 + `docs/CHANGELOG.md` **直接核对覆盖**（逐字含 4 个符号名 + 「不建议新设计采用」+「暂无可执行替换路径」+「复审目标日 2027-06-30」）⇒ **不再列为待补**；⚠️ **V11** 经 2026-12-28 **R-4 口径修订**（显式例外集 · 固定双端点 `15e39da6~1 → 15e39da6`）后，由 **AC-3**（`include/cpu` 零 diff + `byte_lane` 行为等价）+ **AC-4**（`include/axi4` diff ⊆ `{include/axi4/AGENTS.md, include/axi4/byte_lane.h}`）+ **AC-5**（`openspec/specs` · `tests` 零 diff）+ **AC-6**（6 条护栏）核对覆盖 ⇒ 已满足（见本 ADR `## dated addendum（2026-12-28 · R-4）`）⇒ **逐条证据表见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7** · **V12–V17（§8）→ 独立移除 change 的 AC（待立项后回填）**
- **审稿指针**: `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`（§7 G5 的 oracle/critic 审稿记录追加于同文件；§8 G6 的审稿记录亦追加于同文件）
- **与既有 ADR 关系**: 部分取代 ADR-092 D1「既有 AXI4/Lite 接入新层非既定承诺（若做须另立 ADR/change）」一句（仅该句；其余不变）· 为 ADR-093 D3 封闭协议清单新增 **APB** 行并统一各协议首期能力边界（经 ADR-093 D3 dated addendum 回指本 ADR）· **§7 G5**：D1「新旧关系」条目**仅**对类 4 三头（`axi4_lite_slave.h` / `axi4_lite_matrix.h` / `axi_to_axilite.h`）追加「**公开弃用 + 就绪矩阵**」，**其余类逐字不变**；D1 `:33-34` 的 protected-diff 承诺是 **ADR-094 自身 change 实施期**的承诺（**有时效**）⇒ 不构成对后续 change 的永久禁令（§7.2 澄清）· **并承接 D1 末句「后续是否淘汰旧实现另立 ADR」**：该句对**类 4 三头**由本 §7 承接（退役路径 = 本 addendum + **独立移除 change**，**不再另立 ADR**）；对**其余类**（含 `include/axi4/**` 其余 **21** 头的目录级退役）该句**继续有效** · 不改 ADR-087/088/091 · **§8 G6**：将 §7.1「4 个符号同生共死」原子性改为**逐符号就绪**（其余不变；#1–#3 的弃用/缺口与 D1 对类 1/2/3/5 的冻结逐字不变）。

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
- **新旧关系**：`include/axi4/**` = 既有已签批产品线（冻结，不删不迁；⚠️ **类 4 三头** = `axi4_lite_slave.h` /
  `axi4_lite_matrix.h` / `axi_to_axilite.h` 的退役路径见 **§7**（公开弃用 + 移除窗口）—— **其余类的「冻结，不删不迁」逐字不变**）；
  `include/interconnect/proto/axi4_*`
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

- [x] **V1 协议完整性**：D2 表每个协议具备 `Ports + Adapter`（有消费者时才 `Traits`）+ 字段契约表条目
  （捕获测试名指向 `tests/test_interconnect_*.cpp`；每条 tie 绑定捕获测试名 + 错 tie 变异必红）+ 手推期望
  双后端 parity（含反压/错误路径/变异）；`pilot_mem`/`axi4_stream`/`pilot_noc` 无回归（含 `WSkid` flush 修正）；
  APB 行进入 theme doc §4 与 ADR-093 D3（dated addendum）。
- [x] **V2 能力 fail-closed**：每协议编译负例 TU + 固定 `static_assert` 子串 + 正例对照编译通过；
  运行期 WRAP/非法 burst ⇒ 显式 `SlaveErr`；单拍协议 `len != 0` ⇒ 显式报错。
- [x] **V3 旧面零变化**：以签批基线 commit 计，`include/chlib/**`、`include/core/**`、`include/bundle/**`、
  `include/axi4/**`（含 AGENTS.md）、`src/**`、`examples/stream-*` diff 为空；既有回归命令清单通过。
- [x] **V4 AXI4 Full/Lite 新层行为 + 复位**：AXI4 Full 单拍 + INCR/FIXED 多拍 / W-before-AW skid / ID 回显 /
  运行期 WRAP 拒收 / 错误映射 / 变异；AXI4-Lite 单拍退化与 tie 捕获；**skid 存拍未释放时复位 ⇒ 复位后首笔写
  无旧 W 拍**（去 flush 变异必红）；新层适配器不引用旧 `include/axi4/**` 引擎。
- [x] **V5 TL/CHI 边界与映射**：仅协议层通道/包接口；L1/Core 无一致性状态机（banned-token + 反例）；
  D2b 的 opcode 映射 / `a_mask` 分方向 / TL-UH 换算 / CHI `last` / PacketChannel opcode 命名空间均有字段契约表
  条目与捕获测试；credit/retry/CRC/snoop 显式排除；`ExtraHeader` 透传用例；flit 顶层宽度 ≤64 位（宽 flit 拆分归 tests）。
- [x] **V6 结构与护栏**：L1 协议无关性扫描（黑名单随字段表派生、注释/规范字段不误报；`PROTO_ALLOWED` 派生 +
  「名单内空占位目录仍红」self-test 投毒）；单时钟域/顶层平铺端口结构检查通过；新增脚本/护栏挂 `ci.yml` 与
  `guard-reachability.md` 双向登记；根 AGENTS.md 四个测试锚点与 `examples` 主程序计数同步且
  `verify_agents_size.sh`（≤72 KiB）通过。
- [x] **V7 取代/修订落盘清单（显式，逐项勾选）**：
  - [x] ADR-092 D1 非承诺句 dated addendum（指向本 ADR；部分取代仅该句）；
  - [x] ADR-093 D3 dated addendum（封闭清单新增 APB + 引用本 ADR）；
  - [x] 主题文档 `docs/architecture/generic-interconnect-architecture.md`：头部 Primary ADRs、§4 全量矩阵状态与 APB 行、§8 非承诺句 dated 修订；
  - [x] `docs/architecture/README.md:14` 索引行同步。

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

---

## 7. 2026-12-25 Dated addendum（G5 —— 类 4 三头的退役路径：公开弃用 + 就绪矩阵）

> **状态**: **已决 · 2026-12-25 生效** —— oracle 第 1 轮 REJECT（8 条 finding）→ §7 整节重写 → oracle **增量复审 7/8 闭合**
> （#4 残余 = 活账章标题未删 ⇒ 已按其最小修补落 §7.2 + V8）⇒ critic 第 1 轮 **REJECT**（2 BLOCKER + 2 SHOULD_FIX +
> 1 NIT）→ §7 5 处修补 → critic **复审 APPROVE · mergeable: yes**（5/5 闭合 · 预算用尽 · 无返工项）⇒ ⇒ **§7 G5 生效**。
> ⚠️ **复审后的残留 NIT（不阻断 · 记账）**：① D1「新旧关系」条目仍用「标记弃用」字样（与元数据 / §7.1 的「公开弃用 +
> 就绪矩阵」**语义相容**，仅术语对齐）② §7.1 表 #1 列了 2 个测试文件，而 V10 锚点只覆盖前者（V10 是**最小**锚点集 ⇒
> `test_axi_lite_verilator_e2e.cpp` 的消失不会被 V10 抓到）⇒ ⇒ 两者留待**下一次触及本 ADR** 时顺手处理。
>
> **触发**: 用户 2026-12-25 裁决（目标 A+B 都要 · 分两条独立 change）· oracle 架构审查（REJECT「三合一 + 整体搬迁」
> 原案 · 采纳「依赖闭包切分 / 最小可行正确子集」）· 24 头资产矩阵
> （`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md` §A1–A5）
>
> **范围边界**: 本节**只**承载**一个**决策 = §7.1（D1 对类 4 三头的处置）。D1 对**类 1 / 2 / 3 / 5** 的「冻结，不删不迁」
> **逐字不变**；D1 其余各款、D2 / D2b / D3 / D4、§3 选项表、§4 后果、§5 V1–V7、§6 G1–G4 **一律不变**。
>
> **不属于本节**（决策/实施分层 + 避免「一文档一决策」违规）：① `include/axi4/byte_lane.h` 的**协议无关工具清出**
> 属**零行为变化的库面整理**，落 improvement `axi4-legacy-retirement-2026-12`；② 类 4 三头的**物理移除**属**独立移除
> change**；③ `[[deprecated]]` 属性、永久到期护栏、跨仓下游跟踪 ⇒ 均**不在**本节（见 §7.1 负面与 §7.2）。

### 7.1 **G5-D1** —— 类 4 三头的 4 个公开符号：**作为一个原子退役单元**公开弃用

> ⚠️ **2026-12-29 dated 修订（architect · 见 §8；§8 已签批生效 · 2026-12-29）**：本节标题与下段的「原子单元 /
> 同生共死」语义按 §8 改为**逐符号就绪**（§8.1）+#4 下游窗口明示豁免（§8.2.2）；**4 行就绪矩阵表体内容逐字不变**。

**决策**：D1「新旧关系」条目中，类 4 三头（`include/axi4/axi4_lite_slave.h` ·
`include/axi4/axi4_lite_matrix.h` · `include/axi4/axi_to_axilite.h`）的 **4 个**公开符号**作为一个原子单元**
**公开弃用**（4 个符号**同生共死**：任一未就绪 ⇒ 全部不可移除 ⇒ 避免「crossbar 未就位长期阻塞其余符号」）
⚠️ **2026-12-29 §8（已签批生效 · 2026-12-29）**：此「同生共死」语义由 §8.1 逐符号就绪取代：

| # | 符号 | 位置 | 继任者 / 缺口（**如实**） | 管辖 capability | 行为测试证据 | 下游公告证据 |
|---|---|---|---|---|---|---|
| 1 | `AxiLiteSlave` | `axi4_lite_slave.h` | ⚠️ **功能等价继任者未确立**：新层有标准 AMBA AXI4-Lite **主/从端口 + 适配器四象限**（`include/interconnect/proto/axi4_lite/axi4_lite_adapter.h`：`master_in/out` + `slave_in/out`），但本符号是 **4 寄存器简化态机** ⇒ 与标准 AMBA 面**非同一契约** ⇒ 等价性**未证** | `axi-slave-conformance` | `tests/test_axi_lite_slave_conformance.cpp`（双后端）+ `test_axi_lite_verilator_e2e.cpp` | CHANGELOG 弃用条目 |
| 2 | `AxiToAxiLiteConverter` | `axi_to_axilite.h` | ⚠️ **无协议等价继任者**：新层**不提供** AXI↔AXI4-Lite 转换器 | `axi-slave-conformance`（spec:5,269,274） | ⚠️ **仓内零库级测试**（`tests/` 对该头 include 命中 = 0）⇒ 移除前**须补**等价测试 | 同上 |
| 3 | `AxiLiteToAxiAdapter` | `axi_to_axilite.h`（同头 · `class` 定义于 `:221`） | ⚠️ 同 #2（与 #2 同头 ⇒ 同零测试） | ⚠️ **无 capability 管辖**（`axi-slave-conformance` spec **仅**提及 `AxiToAxiLiteConverter`）⇒ 该符号的契约缺口**本身**须在移除 change 前补齐 | ⚠️ 同 #2 | 同上 |
| 4 | `AxiLiteMatrix2x2` | `axi4_lite_matrix.h` | ⚠️ **无 crossbar 继任者**：新层只有静态译码交换 core，**无 crossbar** | `axi-interconnect-routing`（spec:318-322 **明文要求**它有专门的双后端单元测试文件） | `tests/test_axi_lite_matrix_2x2.cpp`（双后端） | 同上 |

⇒ ⇒ **「同等协议面就位」的判定主体 = architect**（依 capability + 验证证据）⇒ **机器只查锚点存在**
（头文件 / capability 条目 / 测试 target 名）⇒ ⇒ 本节的门槛是「**可审计，关键产物可机判**」
（⛔ **不**声称「完全可机判」：语义等价**不能**靠「出现 Ports/Adapter」自动成立）。

**退役窗口（两轨 · 均**非**自动触发）**：

| 轨 | 内容 | 触发方式 |
|---|---|---|
| **就绪矩阵**（必要条件） | 上表 **4 行全部**满足（继任者 + 功能等价性已证 + 等价测试 target 在位 + capability 覆盖无缺口）**且** 下游窗口届满 ⇒ ⇒ 允许发起**独立移除 change** | 移除 change 启动时由 architect 核 |
| **下游窗口** | 起点 = **首个包含公开弃用公告的 CHANGELOG 日期条目**（登记公告链接 + 起止日期 + 已知下游跟踪项；⚠️ 仓内 `docs/CHANGELOG.md` 为**日期分节**、**无版本号/release 机制** ⇒ 故以日期条目为锚；**若未来**引入版本号机制则以版本为准）⇒ 「届满」**≠**「所有未知下游均已迁移」 | 发布流程 |
| **复审目标日** | **2027-06-30** —— ⚠️ 是**目标日**，**不是**硬期限、**不**产生到期红色信号、**不**自动触发 | ⚠️ **无机械兜底** ⇒ 真实触发点 = **流程事件**：① 新层 AXI4-Lite 从端能力立项/就位时；② 任何触及 `include/axi4/**` 的 change 启动时 |

> ⚠️ **2026-12-29 §8（已签批生效 · 2026-12-29）**：上表「就绪矩阵」行的「上表 **4 行全部**满足」按 §8 改为**逐符号就绪**；
> **#4 `AxiLiteMatrix2x2` 的下游窗口**按 §8.2.2 由用户**明示豁免**（不冒称已自然届满）；
> §7.1 的 4 行就绪矩阵表体与 #1–#3 的行内容逐字不变。

⇒ ⇒ **移除 change 内的原子迁移清单**（**不在**本节授权，但必须在那一个 change 内完成 ⇒ 避免「旧 spec 尚在、旧覆盖已撤」
的中间态）：6 处库级测试（实际覆盖 2 个头：5 + 1）· 3 个 examples 顶层 · **2 份 capability spec**（含
`axi-interconnect-routing` spec:318-322 的「专门单元测试文件」义务）· 相关护栏 · 4 个计数锚点。

> ⚠️ **2026-12-29 §8（已签批生效 · 2026-12-29）**：本段「原子迁移清单」按 §8.1 第 3 条**逐符号**解释；
> 上句集体口径的旧数字（「6 处库级测试 · 3 个 examples 顶层」）自 §8 生效起由 **§8.2 的 matrix 实测清单**（G1–G12）取代
> （片 1 后 matrix 的 3 个 example 顶层已清零）；#1–#3 的迁移清单另由各自未来移除 ADR/change 给出。

**选项对比**：

| 选项 | 结论 | 理由 |
|---|---|---|
| **① 公开弃用 + 就绪矩阵 + 独立移除 change + 流程触发的复审** | ✅ **采纳** | 零物理移动 ⇒ 零 spec delta · 零测试迁移 · 零计数锚点变动；弃用先行 + 移除后置 ⇒ 下游有两阶段；**且不假装**有它没有的机器信号 |
| ② 继续无限期冻结 | ❌ | 与新层在同一协议面并存 ⇒ 两套语义源 ⇒ 下游不知该用哪套 |
| ③ 立即物理移除到 `examples/` | ❌ | 3 个头被 **capability spec 管辖**（`axi-slave-conformance` 管辖 `AxiLiteSlave` + `AxiToAxiLiteConverter`；`axi-interconnect-routing` 管辖 `AxiLiteMatrix2x2` 且 spec:318-322 明文要求专门单元测试文件）⇒ 物理移走 ⇒ **spec delta**；且库级测试要么跟着迁（改桶 + 4 个锚点）**或** include `examples/`（**层次倒置**） |
| ③' 保留旧头作转发头、实现迁到另一库目录 | ⏸ **延后评估**（不在本决策内） | 该形态**不必然**要求 spec delta / 测试迁移 ⇒ ⇒ 但它**既不创造继任能力、也不减少两套语义源** ⇒ ⇒ 待就绪矩阵推进时**另评估** |
| ④ 纯日历日期（无就绪矩阵） | ❌ | 与就位时点脱钩 ⇒ 可能到期而条件未满足 |
| ⑤ 纯就绪矩阵（无任何时间锚） | ❌ | 条件长期未齐 ⇒ 退回选项 ② 的无限期冻结（⇒ 故保留 2027-06-30 作**目标日** + 流程触发点） |

**后果 / 代价**：

- **正面**: ① 退役从「无限期冻结」变为**有条件、有矩阵、有触发点**的流程；② 窗口期零回归面（零物理移动 ⇒ 零 spec
  delta / 零测试迁移 / 零锚点变动 / 零护栏改路径）；③ 弃用公告**如实**告诉下游「不建议新设计采用 + 继任能力尚未确立
  + 暂无可执行替换路径」⇒ 阻止新增采用；④ 4 个符号的**门槛缺口被逐项登记**（含 2 个 converter 的**零测试**与
  `AxiLiteToAxiAdapter` 的**无 capability 管辖**）⇒ 这些缺口在移除前**必须**补齐。
- **负面**: ① 窗口期内两套语义源**并存**（本节**限制暴露期**而非消除它）；② 迁移指引**无法承诺「直接替换」** ⇒ 只能
  说「暂无可执行替换路径」；③ **无编译器可见信号**（本节**不加** `[[deprecated]]` ⇒ 依据 ADR-036:28-29 的仓内先例：
  「先加属性、后迁调用点」曾产生 **315** `-Wdeprecated-declarations`（20 个文件）并**被迫回滚**）⇒ ⇒ 下游只能经
  CHANGELOG / 活账 / 评审纪律得知；④ **无到期红色信号** ⇒ 复审依赖流程触发点 ⇒ 漏触发则退化为无限期冻结
  （**明确接受**的代价 —— 故本节**不**声称「硬期限」）；⑤ **R1 的完成不构成退役进度**（目录级退役在后续批次）。
- **风险**: ① 触发点漏挂 ⇒ 长期暴露（缓解：触发点写在**流程事件**上（新层从端立项 / 任何触及 `include/axi4/**` 的
  change）⇒ 不依赖人记日子）；② 弃用公告被读成「已可迁移」⇒ 缓解：措辞**必须**含「暂无可执行替换路径」+ V9 断言；
  ③ 弃用登记被误当作移除登记 ⇒ 提前动 tsv ⇒ 触发 `EXPECTED_PROBES` 锚点漂移（缓解：§7.2 + V8 负向断言）；
  ④ 「已弃用」章**无永久机械护栏**（`verify_public_api_visibility.sh` 的 R1–R6 **不读**该章）⇒ 本节由 V8 的**按符号**
  断言守 ⇒ 永久护栏 = **独立 follow-up**（新增 guard 需连带改 `guard-reachability.md` + `ci.yml` + 根 `AGENTS.md`
  护栏索引 ⇒ **不在**本节授权范围）；⑤ **弃用 ≠ 撤销 spec** ⇒ 窗口期内既有 capability spec 仍是旧实现的
  **兼容契约** ⇒ 撤销属移除 change 的 spec delta。

### 7.2 **G5-D2** —— 本节的实施边界（供 change 消费）

- 本节**只**授权：① 活账「已弃用（尚未移除）」章新增 **4 行**（按上表 4 个**精确符号**各一行；弃用日 = **2026-12-25**
  （**起草日即口径** —— 即使签批晚于该日亦以该日为准 ⇒ 消除漂移空间）·
  依据 = 本节 · 移除窗口 = 就绪矩阵 + 复审目标日 2027-06-30 + 流程触发点 · 迁移指引 = 「不建议新设计采用；继任能力
  尚未确立；现有下游暂无可执行替换路径」）；② **并**删去该章**标题**的后缀「—— 下游现在就该迁移」（⇒ 该章标题 MUST
  等于 `### **已弃用（尚未移除）**`）⇒ ⚠️ **取舍**：既有 2 条弃用行（ADR-036 的 `ch_bool` `&&`/`||` · ADR-039/041 的
  `ICacheComplete`/`DCacheComplete`）的迁移**仍然成立**，且各自「迁移指引」列**已含具体替换物**（`&`/`|` ·
  `ICacheSync`/`DCacheSync`）⇒ ⇒ 删标题后缀**不丢信息**，只是去掉一个对**新增 4 行不成立**的全局断言 ⇒ ⚠️ 除
  「新增 4 行」+「章标题后缀」外，活账**其余内容不得改动**；③ `docs/CHANGELOG.md` 公开弃用条目；④ 本 ADR 的修订落盘。
- 本节**不**授权：物理移除类 4 三头 · 改动 `openspec/specs/**`（**零 spec delta**）· 改动 `tests/**` 与
  `tests/CMakeLists.txt`（**零计数锚点变动**）· 改动 D1 对类 1 / 2 / 3 / 5 的冻结表述 · **改动 `include/axi4/**` 的
  任何头**（含 `byte_lane.h`；其工具清出属 improvement）· 加 `[[deprecated]]` · 新增永久护栏 · 启动跨仓下游跟踪。
- **protected-diff 的收窄澄清**：D1 `:33-34`（「**不修改** `include/axi4/**`（含其 AGENTS.md）…（protected diff 为空）」）与
  §5 V3（`:182-183`）是 **ADR-094 自身关联 change** 的**实施 / 验收范围** ⇒ ⇒ **后续 change 必须声明自己的
  protected diff** ⇒ ⇒ 本节**既不继承**原禁令，**也不授予**新例外。

### 7.3 Verification（前瞻可勾选验收判据）

> **AC 映射**：change `axi4-legacy-retirement-2026-12` **未立项** ⇒ AC 编号**暂缺**（立项后回填）。
> ⚠️ **2026-12-29 §8（已签批生效 · 2026-12-29）时点注记**：V8–V10 是 **2026-12-25 弃用登记批**的固定时点验收（锚定该批 commit），
> 其 `[x]` 记录不回改；#4 `AxiLiteMatrix2x2` 在本 §8 生效后的状态以 **V13–V16** 为准（V10 的「测试文件存在且注册为 ctest target」对 #4 由 V14 取代）。

- [x] **V8 弃用登记（按符号断言 · 可机判）**：活账「已弃用（尚未移除）」章**新增且仅新增** 4 行，分别对应
      `AxiLiteSlave` · `AxiToAxiLiteConverter` · `AxiLiteToAxiAdapter` · `AxiLiteMatrix2x2`
      ⇒ ⇒ 章内**数据行总数 = 6**（既有 2 + 新增 4）⇒ 每新增行 **5 列非空**（符号 / 弃用日 / 依据 / 移除窗口 /
      迁移指引）⇒ 弃用日列 MUST 等于 `2026-12-25`（起草日即口径）⇒ 移除窗口文本**逐字含**「2027-06-30」与「流程触发点」
      ⇒ 迁移指引文本**逐字含**「不建议新设计采用」与「暂无可执行替换路径」⇒ ⇒ **负向断言**：
      `.rddf/checks/public-api-removals.tsv` 与 `EXPECTED_PROBES` **不变**（弃用**不得**登记为移除）。
      ⚠️ **约束**：新增 4 行 MUST NOT 出现粗体 `**移除**` / `**改名**` / `**物理删除**` ⇒ 否则
      `verify_public_api_visibility.sh` R2 的行数正则（区间覆盖本节，锚点 `EXPECTED_REMOVAL_ROWS=37`）误计 ⇒ 红。
      ⚠️ **断言方式**：按**符号**匹配（**不得**用「整章行数 == 4」—— 既有 2 行会打破该判据；亦**不得**让关键字断言
      作用于全章 ⇒ 旧行会打破）。
      ⚠️ **章标题等值断言**：该章标题 MUST **等值**于 `### **已弃用（尚未移除）**`（⇒ 后缀「—— 下游现在就该迁移」
      MUST 已删）⇒ ⇒ 实施后不同时公开「现在就该迁移」与「暂无可执行替换路径」两种相反指引。
      ⚠️ 该断言是**等值**判定（**非**关键字扫描）⇒ 不违反 V8「禁关键字扫全章」的约束。
- [x] **V9 公开公告（CHANGELOG）**：`docs/CHANGELOG.md` 新增公开条目，**非空**且**逐字含** 4 个符号名 +
      「不建议新设计采用」+「暂无可执行替换路径」+「复审目标日 2027-06-30」⇒ ⇒ 弃用**可被仓外发现**
      （本节**不产生**编译器信号 ⇒ 公告是唯一对外通道）。
- [x] **V10 就绪矩阵的锚点存在性**：4 个符号在活账各占 1 行；`#1` / `#2` / `#4` 的**管辖 capability 引用存在**
      （`axi-slave-conformance` / `axi-interconnect-routing`）⇒ `#3`（`AxiLiteToAxiAdapter`）**明文标注「无 capability
      管辖」**（缺口已登记 ⇒ 移除 change 前须补）⇒ `#1` / `#4` 的**行为测试 target** MUST **文件存在** **且**
      **注册为 ctest target**（`tests/CMakeLists.txt` ⇒ 机判口径唯一：`test_axi_lite_slave_conformance` ·
      `test_axi_lite_matrix_2x2`）⇒ ⇒ `#2` / `#3` 的「⚠ 零库级测试」在矩阵中
      **如实登记**（移除前须补）。
- [x] **V11 弃用登记批的零改动面（口径限定 · 不与 byte_lane 批次冲突）**：本 addendum **只**授权「弃用登记批」
      （活账 4 行 + 章标题后缀 + `docs/CHANGELOG.md` 公开条目 + 本 ADR 修订）⇒ ⇒ 以签批基线 commit 计，
      `include/axi4/**` · `include/cpu/**` · `openspec/specs/**` · `tests/**` diff **全为空**
      （⇒ **本 addendum 不授权任何头改动**）⇒ ⇒ 行为逐位不变；
      既有护栏 `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_public_api_visibility.sh` ·
      `verify_example_only_headers.sh` · `verify_test_counts.sh` · `verify_axi_window_overlap_guard.sh` 全绿
      （后者扫 `include/axi4/axi4_lite_matrix.h` ⇒ 本批次**零改动**）。
      ⚠️ **口径归属**：`byte_lane` 的**协议无关工具清出**属 **improvement** `axi4-legacy-retirement-2026-12` 的
      **另一批次**（同仓、不同批次）⇒ ⇒ 其「`include/axi4/byte_lane.h` 转发改写 + `include/axi4/AGENTS.md` 注释行」
      由**该 improvement 自带判据**承担（AC-3 / AC-4）⇒ ⇒ **本条不覆盖**它 ⇒ ⇒ 两者**不构成冲突**，各自判据独立成立。 ⇒ 2026-12-28 R-4 口径修订（**原字面「diff 全为空」判据由 R-4 显式例外集口径取代** · 固定双端点 `15e39da6~1 → 15e39da6`）：实测 `git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu openspec/specs tests` = `{include/axi4/AGENTS.md, include/axi4/byte_lane.h}` ⊆ 例外集，且 `include/cpu` / `openspec/specs` / `tests` 各 0 文件 ⇒ 满足（详见本 ADR `## dated addendum（2026-12-28 · R-4）`）

---

## dated addendum（2026-12-28 · R-4 · V11 口径修订：显式例外集 · architect）

> **来源**：`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7.4 P-1（V11 字面口径不可机判）。
> **性质**：**判据本体修订**（只改 V11 的核验口径；**决策内容零改动** ⇒ 仍「本 addendum 不授权任何头改动」）。

- **问题**：V11 字面要求「以签批基线 commit 计，`include/axi4/**` · `include/cpu/**` · `openspec/specs/**` · `tests/**`
  diff 全为空」。实测该 change 的实施提交窗口 `git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu
  openspec/specs tests` = `include/axi4/AGENTS.md` + `include/axi4/byte_lane.h`（非空）⇒ 根因 = 「弃用登记批」与
  improvement `axi4-legacy-retirement-2026-12` 的 **`byte_lane` 中立化批**同处一个提交 `15e39da6`
  ⇒ **按提交 / 区间粒度不可隔离** ⇒ 原字面口径在验收时**不可机判**。
  ⚠️ 不能用 `5076d7f2..15e39da6` 作隔离区间 —— 该区间含同期 `stream-component-library-2026-12` 的合法改动
  （`openspec/specs/**` · `tests/**`）⇒ 会把别的 change 的改动误算进本条。
- **R-4 修订（V11 显式例外集口径 · 固定双端点）**：
  - 核验区间 = **固定双端点** `git diff 15e39da6~1 15e39da6`（该 change 的实施提交窗口）；
  - **显式例外集** = `{include/axi4/AGENTS.md, include/axi4/byte_lane.h}`（= `byte_lane` 中立化批的两个文件；
    其内容由 `axi4-legacy-retirement-2026-12` 的 **AC-3 / AC-4** 判据承担 ⇒ **本条不覆盖**它们）；
  - 可机判判据：`git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu openspec/specs tests`
    MUST **⊆** 显式例外集；**且** `include/cpu` · `openspec/specs` · `tests` 三项 **各自为空**；
  - **其余条款逐字不变**：本 addendum 不授权任何头改动（例外集内两个文件由上述两 AC 承担）· 行为逐位不变 ·
    6 条护栏全绿（`verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_public_api_visibility.sh` ·
    `verify_example_only_headers.sh` · `verify_test_counts.sh` · `verify_axi_window_overlap_guard.sh`）·
    公开弃用 4 行 / 章标题等值 / 零物理移除授权。
- **机制口径（与 ADR-096 R-1 同型）**：一次性历史判据一律**固定双端点**；**禁止**用浮动 HEAD 或 `git diff <base>`
  （工作区）作对照。
- **V11 实测（2026-12-28）**：`git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu openspec/specs tests`
  = 恰好显式例外集两行 ⇒ ⊆ 例外集成立；`include/cpu` / `openspec/specs` / `tests` 各 0 文件 ⇒ 满足。
- **AC 归属（回填）**：R-4 后 V11 由 `axi4-legacy-retirement-2026-12` 的 **AC-3**（`include/cpu` 零 diff · `byte_lane` 行为等价）+
  **AC-4**（`include/axi4` diff ⊆ 两个例外文件）+ **AC-5**（`openspec/specs` · `tests` 零 diff）+
  **AC-6**（6 条护栏全绿）核对覆盖。
- **护栏绿出处（合并）**：ALR 的 AC-6 报告当时记「6 条护栏 exit 0；2 条基线红同 main」——其中
  `verify_public_api_visibility.sh` 的基线红由治理账本 §9.1 修复（补两处归档 proposal 的 `## 用户可见变更`）后
  复跑 **rc=0**（见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §9.1）；其余 5 条在 ALR AC-6 绿集内
  ⇒ 「6 条护栏全绿」成立（**不是**把基线红当通过）。

---

## 8. 2026-12-29 Dated addendum（G6 —— `AxiLiteMatrix2x2` 可单独退役：拆分 §7.1 原子单元）

> **状态**: **Accepted**（2026-12-29 用户签批生效 · oracle 5 轮至 APPROVE · critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER；含两个子决策：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）
> **触发**: 用户 2026-12-29 同意裁决方向 · builder 请求单 `.rddf/checks/decision-request-axilite-matrix-removal-2026-12.md`
> **范围边界**: 本节承载**两个关联决策**：(a) 把 §7.1「4 个符号同生共死」的**原子性**改为**逐符号就绪**（§8.1）；
> (b) 对 #4 `AxiLiteMatrix2x2` 的**下游窗口等待期**由用户签批**明示豁免**（§8.2.2 · 不冒称「已自然届满」）。
> §7.1 的 **4 行就绪矩阵表体内容**、#1–#3 的弃用状态与「无继任者/零测试/无 capability」缺口、
> D1 对类 1/2/3/5 的冻结表述**逐字不变**；本节**不**执行物理移除（仍属独立移除 change）。

**取代范围（逐项 · 均仅在本节签批后生效）**：
- §7.1 标题「作为一个原子退役单元」；表前段「作为一个原子单元公开弃用」及「4 个符号**同生共死**：任一未就绪 ⇒ 全部不可移除 …」；
  退役窗口表「就绪矩阵」行的「上表 **4 行全部**满足」以及「下游窗口」对 #4 的适用（由 §8.2.2 明示豁免取代）；
  原 §7.1 末段「移除 change 内的原子迁移清单」按逐符号解释（下方 §8.1 第 3 条）。
- **§7.1 的 4 行就绪矩阵表体内容**（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2` 四行）**逐字不动**；
  §7.1 其余条款（选项表 / 后果）与 §7.3 V8–V11 正文、§7.2 授权面不改（仅 §7.3 V8–V10 上方加一条 Draft 时点注记）。

### 8.1 **G6-D1** —— 拆分原子单元：4 个符号**逐符号就绪 / 互不阻塞**（取代 §7.1 的「同生共死」语义）

**决策**：把 §7.1 表前段「4 个符号**同生共死**：任一未就绪 ⇒ 全部不可移除」的语义替换为：

- 4 个符号（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2`）**仍全部保持公开弃用**（4 行活账登记与弃用日 2026-12-25 不变）；
- **就绪判定改为逐符号**：**任一符号**满足自身四项必要条件（继任者 + 功能等价性已证 + 等价测试 target 在位 + capability 覆盖无缺口）
  **+ 该符号适用的下游窗口规则**（§7.1 原文「下游窗口」；#4 的处置见 §8.2.2）⇒ 即可由**独立移除 change** 移除该符号；
  **不再要求 4 行同时就绪**；各符号互不阻塞；
- 原 §7.1 末段「移除 change 内的原子迁移清单」按**逐符号**解释：某符号的移除 change 必须在该 change 内一并完成
  **该符号**的迁移清单（spec delta / 测试 / 夹具 / 锚点 / 文档），不得留下「旧 spec 尚在、旧覆盖已撤」的中间态；
- §7.2 的 protected-diff / 零 spec delta 授权面**只属于**弃用登记批（不变）；移除 change 自带其判据与 spec delta。

**逐符号状态表**（就绪判定由 architect 按 §7.1「判定主体 = architect」作出）：

| # | 符号 | 就绪状态 | 说明 |
|---|---|---|---|
| 1 | `AxiLiteSlave` | 未就绪 | 无功能等价继任者（`axi-slave-conformance` 有测试）⇒ 继续「已弃用（无继任者）」· 不动 |
| 2 | `AxiToAxiLiteConverter` | 未就绪 | 无协议等价继任者 · 零库级测试 ⇒ 继续「已弃用」· 不动 |
| 3 | `AxiLiteToAxiAdapter` | 未就绪 | 无继任者 · 无 capability 管辖 · 零测试 ⇒ 继续「已弃用」· 不动 |
| 4 | **`AxiLiteMatrix2x2`** | **已就绪** | 见 8.2；由独立移除 change 承接 |

### 8.2 **G6-D2** —— `AxiLiteMatrix2x2` 的就绪判定、下游窗口豁免与遗留子项处置

**8.2.1 就绪逐项**（§7.1「就绪矩阵」四项必要条件，全部有仓内证据）：
1. **继任者** = ADR-101 D4 指定的 fabric MemMapped 家族 crossbar 形态；已实现 `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`
   （change `fabric-assembly-layer` 已归档）；
2. **功能等价性已证** = ADR-101 V6（归档 change 的等价判据，载体 `tests/test_interconnect_fabric.cpp`：common equivalent subset 逐拍 + non-equivalent scoreboard + 多 master 契约）；
3. **等价测试 target 在位** = `test_interconnect_fabric`（双后端；含 legacy golden 对照）；
4. **capability 覆盖** = `axi-interconnect-routing` 的 matrix 条款由移除 change 同批做 spec delta 撤销（「无缺口遗留」指 delta 合入主 spec 后无缺口；
   物理移除改动开始前 delta 文件须已备好在 change 的 `specs/` 下 —— 通道见 G6-D2b）；
5. **产品消费端已清零** = 片 1 已迁（commit `b01dbff2`：`examples/axi4/axi_soc_example_top.h` → `MemMappedFabric`；示例 TB `RESULT: checks=15 fails=0`）。

**8.2.2 下游窗口（独立子决策 · 随本节签批生效）**：§7.1「退役窗口」原文要求「就绪矩阵满足 **且下游窗口届满**」；
其下游窗口起点 = CHANGELOG 2026-12-25 公告条目，但**正文未定义届满时长/止期**，2027-06-30 原文只作「复审目标日（非硬期限、不自动触发）」。
本 addendum **明示请求并（经用户签批后）决定：对 #4 `AxiLiteMatrix2x2` 豁免下游窗口等待期**——理由：公开弃用公告已在
`docs/CHANGELOG.md` 2026-12-25 条目（风险告知 + 当时「继任能力尚未确立」）、继任者已上线且等价证据在仓内、仓内产品消费者已清零（片 1）。
⚠️ **该豁免仅适用 #4**；#1–#3 仍受 §7.1 原「下游窗口」规则约束（其届满定义由各自未来移除 ADR/change 补齐）。
⚠️ **不冒称「窗口已自然届满」**（那是 §7.1 的另一条件，不能由「目标日非硬期限」推出）；
2027-06-30 仍为「复审目标日 · 非硬期限 · 不自动触发」（原文不变）。
⚠️ 若用户不批准此豁免 ⇒ 本 addendum 的两个决策均不生效（需按 §7.1 原等待期另行定义 #4 的窗口止期）。
✅ **2026-12-29 用户签批**：本豁免与 §8.1 逐符号就绪**均已批准生效**（仅 #4；#1–#3 仍受原规则）。

**8.2.3 移除前置公开公告（G6-D2c · 硬前置）**：在**任何物理移除改动开始前**（同一 change 的第 0 个独立文档批/commit，或先行独立文档批）完成：
1. `.rddf/checks/public-api-surface.md` 的 **#4 `AxiLiteMatrix2x2` 行**「迁移指引」更新为指向具体继任者
   `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>` 及 `size`/`prot` 迁移注意
   （**仅改 #4 行**；#1–#3 三行与 §7.1 表逐字不动；不碰「已弃用（尚未移除）」章标题/行数；
   ⚠️ 该行不得写入粗体 `**移除**` / `**改名**` / `**物理删除**` —— 否则 `verify_public_api_visibility.sh` 的行数正则误计）；
2. `docs/CHANGELOG.md` **新增一条当日 dated 条目**公告「matrix 继任者已就位 + 移除预告」（**不回改 2026-12-25 历史段**）。
⇒ 消除「活账仍写『暂无可执行替换路径』而 §8 宣布已就绪」的矛盾（下游先收到迁移路径，再移除）。
⚠️ 移除阶段新增的登记行首格须同时写出符号名 `AxiLiteMatrix2x2` 与完整路径 `include/axi4/axi4_lite_matrix.h`，
保证 `verify_public_api_visibility.sh` 的两个探针 id 皆可在登记表 grep 到。

**V6 golden 处置（G6-D2a）**：`tests/test_interconnect_fabric.cpp` 的 `LegacyLite = axi4::AxiLiteMatrix2x2<32,32>` golden 对照
**不得静默消失** ⇒ 由移除 change 新建 `tests/support/` 目录，把该 legacy golden **原样冻结**为
`tests/support/legacy_axi_lite_matrix_golden.h`（**保留 `axi4::AxiLiteMatrix2x2` 原名与类体逐字不变**；文件头注明 test-only frozen golden）；
`tests/test_interconnect_fabric.cpp:16` 的 include 改为 `#include "support/legacy_axi_lite_matrix_golden.h"`（其余对照代码零改动）；
**非公开 API · 不进 `include/` · 不登记公开符号表**；不得放回 `include/**` 或再导出公开头。
**防漂移判据**：移除 change 验收时以 `git show <移除前基线 SHA>:include/axi4/axi4_lite_matrix.h` 与副本**两侧做同一规则处理**
（统一截取从 `#pragma once` 起的全部字节，或两侧同剥文件头注释块）后 diff 为空；基线 SHA 在 verify 报告钉死为具体 commit
（禁浮动 ref），diff 证据归档（无需新增永久护栏）。

**spec delta（G6-D2b）**：由移除 change 修订（保留 `AxiInterconnect4x4` 的对应条款；不得留悬空符号引用）。
⚠️ 通道分两类：**Requirement delta 走 `openspec delta` 正常合并**（须按 `openspec-specs-guide.md:92` **完整重述且保留全部非 matrix Scenario**，
标题逐字一致；`verify_openspec_delta.sh` 的 R3 只核对标题、抓不到丢 Scenario）；**`## Purpose` 段不被 delta 合并**（脚本也不检查），
只能走归档后手工写通道（`openspec-specs-guide.md:163-169`）。

**A. `## Requirements` 内（delta 正常合并）**：
1. `openspec/specs/axi-interconnect-routing/spec.md` 3 条 Requirement：
   - `AXI 互连层 MUST 对全部 (master, slave) 对提供完整路由`（`:54-84`）：去掉 matrix 的「全部 4 对」义务（**整句 `:70-71` 两行一起删**，避免留孤立残句），保留其余 Scenario；
   - `AXI 互连层 MUST 提供低有效复位`（`:255-316`）：去掉 matrix 合称（`:257`）并**整条删除「理由第 3 条现状句」**（`:281-289`；其 `:283` 前半句
     `phase3a_top.h` 现状亦已被 `examples/axi4/phase3a_top.h:65-68` 证伪）⇒ 干净删除并重排编号，**不在主 spec 写过程批注**；
   - `AXI 互连层 MUST 有单元测试覆盖`（`:318-337`）：去掉 matrix 专门测试文件义务（`:318-322` 与 Scenario `:331`），保留 `AxiInterconnect4x4` 指针与其余 Scenario；
   - delta 正文不写 change 名（守 `verify_openspec_delta.sh` R1）。
2. `openspec/specs/rv32i-mmio-channel/spec.md` Requirement（`:14-44`）：`「与 AxiLiteMatrix2x2 的 m0_* 同型」`句（`:18`）→ 改为端口契约描述
   （不引用将消失的符号）；完整重述并保留全部 Scenario（`:30-44`）。
⇒ 验收：`scripts/verify_openspec_delta.sh` 绿 **且**归档后人工/grep 复核：主 spec 不再含 `AxiLiteMatrix2x2` 义务、且非 matrix Scenario 标题仍在。

**B. `## Purpose` 段修改（不走 delta 合并 · 归档后手工写）**：
- `axi-interconnect-routing/spec.md` 的 `## Purpose`（`:3-51`；`## Requirements` 在 `:52`）：
  对象清单（`:15`）去 matrix · **维护者 MUST**（`:48-50`）删去已删测试文件 `tests/test_axi_lite_matrix_2x2.cpp` 引用（保留
  `tests/test_axi_interconnect_4x4.cpp` 指针）· `:37` 属「由来」历史叙事可保留；
- 时点：**先** `openspec archive` 正常合并 A 的 Requirement delta（**严禁**对本 change 用 `--skip-specs`），**随后同批**按指南 `:163-169`
  执行上述 Purpose 手工更新，并留归档后主 spec `:15` / `:48-50` 不再含旧引用的 grep 证据。

**移除 change 的原子迁移面**（逐项以 builder 请求单 G1–G12 为准）：
- 删头 `include/axi4/axi4_lite_matrix.h`；撤专门单测 `tests/test_axi_lite_matrix_2x2.cpp`（17 `DUAL_BACKEND_TEST_PAIR` + ctest target）；
- 撤 3 个 window-overlap matrix 夹具 + `scripts/verify_axi_window_overlap_guard.sh` 接入清单；
- 同步 `example-only-headers.tsv` 行 + `verify_example_only_headers.sh` 的 `EXPECTED`（**Δ = −1**）；
  `port-naming-exempt.tsv` 的 77 行 + `verify_port_naming.sh` 的 `EXPECTED_EXEMPT_PORTS`（**Δ = −77**）；
  `input-port-required-registry.md` 的 `AxiLiteMatrix2x2` 行；
  `public-api-surface.md`（弃用行→移除行，新行须带 `**移除**` 记号）+ `public-api-removals.tsv` **新增 2 条探针**：
  `AxiLiteMatrix2x2`（kind `removed` · scope `include`）+ `include/axi4/axi4_lite_matrix.h`（kind `nofile` · scope 为同路径）
  ⇒ `EXPECTED_PROBES` **Δ = +2**（当前 56→58）· `EXPECTED_REMOVAL_ROWS` **Δ = +1**（当前 37→38）；
- **计数锚点按 Δ 增量 + 开工基线重算**（不在 ADR 写死绝对终值）：`CTEST_TOTAL` **Δ = −1** · `VERILATOR_E2E_TOTAL` **Δ = −1** ·
  `DUAL_BACKEND_PARITY_TOTAL` **Δ = −1** · `DUAL_BACKEND_PARITY_PAIRS` **Δ = −17**；根 `AGENTS.md` 非锚点快照表
  `tests/test_*.cpp` **Δ = −1** 与 `non-perf` **Δ = −1**（人工同步）；
- **G12 文档/台账项**（缺失会留悬空引用）：`include/axi4/AGENTS.md`（`:103,:127,:158` 等 + `grep ... axi4_lite_matrix.h` 命令）·
  `examples/riscv-mini/AGENTS.md:356` · `examples/riscv-soc/src/soc_product_face.h:30`（历史注释按 change 裁定）·
  `.rddf/checks/port-naming-registry.md:74`（77 豁免计数）·
  `.rddf/checks/axi-interconnect-residuals-backlog.md` 两处：**残留⑭（`:30-49`）** 保留 `AxiInterconnect4x4` 残留描述、去掉已删 matrix 主体；
  **残留⑯（`:51-62`）** 的 **`:57-59` 三行一起去 `AxiLiteMatrix2x2`、两处「3 组件」均改「2 组件」**（保留「+ 新引擎」）· `docs/CHANGELOG.md` 移除条目。
- **不授权**：本 addendum 不执行移除；不移除 #1–#3；不触及 D1 对类 1/2/3/5 的冻结表述；
  不移除 `AxiLiteCrossbar` / `AxiInterconnect4x4`（类 2/3 · 非 G5 行）⇒ **须先按 ADR-094 D1:45 另立 ADR 决策淘汰，
  再由独立移除 change 执行**（不得以仅 change 绕过另立 ADR）。

### 8.3 选项对比（≥3 行 · 逐条含理由）

| 选项 | 结论 | 理由 |
|---|---|---|
| **1 拆分原子单元（逐符号就绪 · 本 addendum）** | ✅ 采纳 | `AxiLiteMatrix2x2` 证据已齐（8.2）而 #1–#3 无继任者属结构性未就绪 ⇒ 同生共死会让 matrix 无限期滞留；最小 ADR 改动、兑现 ADR-101 D4 的继任关系 |
| **2 不拆分（维持 §7.1 同生共死）** | ❌ 拒 | #1–#3 均无继任者（F2） ⇒ matrix 可能无限期不能删；头 + 17 对测试 + spec 义务 + 3 夹具 + 77 条命名豁免长期滞留（ZERO-DEBT 冲突）；片 1 迁移无法收口 |
| **3 拆分但暂不删头（仅登记就绪）** | ❌ 拒 | 不减少任何存量；仍需一次 ADR 修改；无实际收益 |
| **4 拆分并同步处置 #1–#3** | ❌ 拒（另案） | #1–#3 需补继任者 / 等价测试 / capability 管辖（独立 work item）⇒ 超出本请求范围 |
| **Q3-V6 golden：(a) 冻结 test-only golden** | ✅ 采纳 | V6 判据持续可重跑；非公开 API、不进 `include/` ⇒ 不与公开符号移除冲突（已核对 `verify_public_api_visibility.sh` R5 只扫 `*.h` 于 `include` scope） |
| **Q3-V6 golden：(b) 归档一次性证据 + 手推替代** | ❌ 拒 | V6 持续回归保护缩水（legacy golden 对照消失）；仅在 (a) 不可行时作为备选 |
| **下游窗口：#4 明示豁免（本 addendum 8.2.2 · 需用户签批）** | ✅ 采纳（随签批生效） | §7.1 未定义届满时长（起点=公告日；2027-06-30 是复审目标日非硬期限）⇒ 不冒称「已自然届满」，由用户本次签批明示豁免 #4；仅适用 #4 |
| **下游窗口：保留等待期 / 定义具体止期** | ❌ 拒 | 公告后仅 4 天；与「继任者已上线 + 仓内消费者清零」事实不符；仅当用户不批豁免时才回到此路径 |

### 8.4 后果 / 代价

- **正面**：已就绪的 `AxiLiteMatrix2x2` 可真正退役（ZERO-DEBT 收口）；#1–#3 的弃用/未就绪状态保持清晰；
  V6 golden 判据按 G6-D2a 保持可重跑；`AxiLiteCrossbar` / `AxiInterconnect4x4` 零影响。
- **负面**：需一次 ADR 修订（用户签批 + oracle → critic）+ 独立移除 change 的 spec delta 与大批锚点/探针同步（G1–G12）；
  `tests/support/` 需新增一个 test-only golden 副本；#4 下游窗口等待期由用户明示豁免（须在签批中明确）。
- **风险**：① 误把 test-only golden 读作「公开 API 仍存在」⇒ 探针 scope 仅 `include` + 防漂移 diff 证据 + change 评审明示；
  ② 漏改某个锚点 ⇒ 护栏转红（缓解：G1–G12 清单 + Δ 锚点 + 全量 ctest/护栏）；③ #2 / #3 长期滞留 ⇒ 本 addendum 不恶化（原已如此），
  若要清理须先按 ADR-094 D1:45 另立 ADR；④ 「下游窗口」被误读成必须等 2027-06-30 ⇒ 8.2.2 明示豁免是**明示裁决**、
  2027-06-30 仍是**复审目标日**非硬期限；⑤ 移除前未先更新活账 #4 迁移指引 + 新发 CHANGELOG 公告 ⇒ 外部下游蒙受「无替换路径 → 直接删除」两连跳
  ⇒ G6-D2c 硬前置 + V13 验收。
- **回滚路径**：删除 §8 整节 + 撤除 §7.1 的 4 处行内 dated 指针（`:306-307` / `:312` / `:333-335` / `:341-343`）+
  删除 §7.3 新增的 V8–V10 时点注记（当前 `:395-396`）+ 元数据中的 §8 条目 + 还原 `:311` 句尾 `：` ⇒ 即恢复 §7.1「同生共死」原子性；
  其他条款与 #1–#3 零改动。

### 8.5 Verification（前瞻可勾选验收判据）

> **AC 映射**：独立移除 change 尚未立项 ⇒ AC 编号暂缺（立项后回填；本节的 V 编号 → 立项后回填）。

- [ ] **V12 原子性修订落盘 + 取代范围完整**：4 个被取代内容项按 §8 取代范围逐一落盘 ——
  ① 标题「作为一个原子退役单元」；② 表前段（「作为一个原子单元公开弃用」+「同生共死」句）；
  ③ 退役窗口表「就绪矩阵」行「上表 **4 行全部**满足」与「下游窗口」对 #4 的适用（由 §8.2.2 明示豁免取代）；
  ④ 末段「原子迁移清单」（逐符号解释 + 旧集体数字由 §8.2 实测清单取代）；
  **且** 上述 ①–④ 对应的 4 处位置均已加行内 dated 指针（签批前注明「§8 未签批则不生效」；2026-12-29 签批后更新为「已签批生效」；
  与 §8.4 回滚坐标的 4 处一一对应）；
  **§7.1 的 4 行就绪矩阵表体逐字未变**；#1–#3 的弃用行 / 就绪缺口 / D1 对类 1/2/3/5 冻结表述逐字未变。
- [ ] **V13 matrix 就绪判据 + 下游窗口豁免 + 公告前置可复查**：8.2.1 五项证据指针齐（ADR-101 D4 / V6 / `test_interconnect_fabric` /
  G6-D2b / `b01dbff2`）；8.2.2 下游窗口豁免**明示为用户签批裁决**（仅 #4；#1–#3 仍受原规则）；8.2.3 公告前置在**任何物理移除改动开始前**
  （同一 change 的第 0 个独立文档批/commit，或先行独立文档批）完成：`public-api-surface.md` #4 行迁移指引已更新（仅 #4 行）+
  `docs/CHANGELOG.md` 新增当日 dated 公告条目（未回改 2026-12-25 历史段）。
- [ ] **V14 移除 change 完整性**：`include/axi4/axi4_lite_matrix.h` 不存在；`tests/test_axi_lite_matrix_2x2.cpp` 与 ctest target 已撤；
  `include/` / `src/` / `examples/` 内对 `AxiLiteMatrix2x2` 的**剥注释与字符串字面量后**的代码引用为 0；原文 grep 命中另列「历史注释清单」逐条裁定；
  3 个 window-overlap matrix 夹具 + guard 接入清单已撤；锚点按 **Δ** 同批同步（`example-only` Δ−1 · `port-naming` Δ−77 ·
  `public-api` 探针 Δ+2（`removed` + `nofile` 各 1，且新登记行首格含符号名与完整路径）· `EXPECTED_REMOVAL_ROWS` Δ+1 · 4 个计数锚点 Δ：`CTEST_TOTAL` −1 ·
  `VERILATOR_E2E_TOTAL` −1 · `DUAL_BACKEND_PARITY_TOTAL` −1 · `DUAL_BACKEND_PARITY_PAIRS` −17）+ 根 `AGENTS.md` 非锚点表
  `tests/test_*.cpp` Δ−1 / `non-perf` Δ−1；G12 文档/台账项（`include/axi4/AGENTS.md` · `examples/riscv-mini/AGENTS.md` ·
  `port-naming-registry.md` · `axi-interconnect-residuals-backlog.md` 残留⑭（`:30-49`）与残留⑯（`:51-62`：`:57-59` 三行去 matrix、两处「3 组件」→「2 组件」）·
  `soc_product_face.h` 历史注释 · CHANGELOG）同批同步。
- [ ] **V15 V6 golden 持续（含防漂移）**：`tests/support/legacy_axi_lite_matrix_golden.h` 存在且保留原名/类体逐字一致 ——
  防漂移判据 = **两侧做同一规则处理**（统一截取从 `#pragma once` 起的全部字节，或两侧同剥文件头注释块）后 `diff` 为空，
  对照物为 `git show <移除前基线 SHA>:include/axi4/axi4_lite_matrix.h`（基线 SHA 在 verify 报告钉死为具体 commit，禁用浮动 ref），
  证据归档；`test_interconnect_fabric.cpp:16` 换 include 路径（其余对照代码零改动）；`test_interconnect_fabric` 双后端判据全绿；
  副本不在 `include/**`、未登记公开符号表。
- [ ] **V16 spec delta（通道正确 + 完整重述）**：A 类 Requirement delta 已按 `openspec-specs-guide.md:92` **完整重述**并保留全部非 matrix Scenario
  （`axi-interconnect-routing` 3 条：`:54-84` / `:255-316` 整条删理由第 3 条 `:281-289` 并重排编号 / `:318-337`；`rv32i-mmio-channel` `:14-44`），
  无 change 名在 delta 正文，`scripts/verify_openspec_delta.sh` 绿，归档后主 spec 无 matrix 义务且保留 Scenario 标题仍在；
  B 类 `## Purpose` 两处（`axi-interconnect-routing` `:15` 对象清单 与 `:48-50` 维护者 MUST 删已删测试文件引用）在 `openspec archive`
  **之后**同批手工更新（未对本 change 用 `--skip-specs`），grep 证据归档；`AxiInterconnect4x4` 条款保留。
- [ ] **V17 未越界**：`include/axi4/axi4_lite_slave.h` / `include/axi4/axi_to_axilite.h` / `include/axi4/axi_lite_crossbar.h` /
  `include/axi4/axi_interconnect_4x4.h` 仍在；#1–#3 与 `AxiLiteCrossbar` / `AxiInterconnect4x4` 的符号/测试/弃用行零改动；
  `ctest -LE perf` 零回归 + 相关护栏（`verify_public_api_visibility.sh` · `verify_example_only_headers.sh` · `verify_port_naming.sh` ·
  `verify_axi_window_overlap_guard.sh` · `verify_input_port_required_registry.sh` · `verify_test_counts.sh` ·
  `verify_rst_n_wiring.sh` · `verify_interconnect_fabric_boundary.sh`）**及其 CI 实跑的 `--self-test` 档位**全绿。

---

## dated addendum（2027-01-01 · ADR-106 · 6 个 AXI4-Lite 外设的继任路线登记 · 无决策变更）

> **来源**：ADR-106（`docs/adr/ADR-106-ch-dev-peripheral-ip.md`）· **Amends ②（无决策变更：仅登记继任路线）**
> **生效状态**：已生效（2027-01-01 · 用户签批 ADR-106 转 Accepted）。

- **D1「`include/axi4/**` = 既有已签批产品线（冻结，不删不迁）」逐字不变**。本段**只指定继任者路线**（与继任登记同性质）：6 个 AXI4-Lite 外设（`gpio` / `uart` / `timer` / `pwm` / `i2c` / `spi`）的继任路线为 `ch-dev` 原生重实现（ADR-106）。
- **本段不授权物理淘汰 / 移除、不加 `[[deprecated]]`、不改公开弃用行、不改 §7 / §8 的既有退役条款**。6 个旧头的淘汰仍须先按 **D1:45 原文「后续是否淘汰旧实现另立 ADR」** 另立退役 ADR，再由独立移除 change 执行（ADR-106 未豁免该义务）。
- **本段不解锁 `include/axi4/**` 目录级退役**：`axi_dma.h` / `axi_dma_lite_regs.h` 单列于 ADR-106 范围外，且 `axi4_full.h` 被 `axi_dma.h` 依赖。
- 本段**不修改** D1 对类 1/2/3/5 的冻结表述。

---

## dated addendum（2027-01-01 · ADR-107 · DMA 继任路线登记 · 无决策变更）

> **来源**：ADR-107（`docs/adr/ADR-107-dma-successor-ip.md`）· **Amends ②（无决策变更：仅登记继任路线）**
> **生效状态**：已生效（2027-01-01 · 用户签批 ADR-107 转 Accepted）。

- **D1「`include/axi4/**` = 既有已签批产品线（冻结，不删不迁）」逐字不变**。本段**只指定继任者路线**：`AxiDma`（`axi_dma.h`）与 `AxiDmaLiteRegs`（`axi_dma_lite_regs.h`）的继任路线为 `ChDma`（`include/ch-dev/peripherals/ch_dma.h` · ADR-107）。
- **本段不授权物理淘汰 / 移除、不加 `[[deprecated]]`、不改公开弃用行、不改 §7 / §8 的既有退役条款**。旧 DMA 两头淘汰仍须先按 **D1:45 原文「后续是否淘汰旧实现另立 ADR」** 另立退役 ADR，再由独立移除 change 执行（ADR-107 未豁免该义务）。
- **本段不解锁 `include/axi4/**` 目录级退役**：`axi4_full.h` 被旧 `axi_dma.h` 依赖。
- 本段**不修改** D1 对类 1/2/3/5 的冻结表述。

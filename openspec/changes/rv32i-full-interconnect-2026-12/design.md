# Design: full 线 **full 互连落地 + 核纯化**（C-B5a = S4c-3a）

> **决策来源**：`.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`
> （用户裁决 2026-12-02：范围 = 拆两批 · 本批 = 完整核纯化 · D11 改口径 · mini 不动 · MMIO 挂 Lite）
> **本文件只放推导与证据**；决策条款在 `proposal.md` 的 AC 与 `specs/**` 的 Requirement 里。

---

## 1. 事实（逐条带出处）

| # | 事实 | 出处 |
|---|---|---|
| F1 | full 核**持有** I-TCM / D-TCM（`itcm` / `dtcm` = `ch_module<DataTCM>`；`islave` / `dslave` = `ch_module<TcmAxiSlave>`） | `examples/riscv-full/src/rv32i_full_core_top.h:196-206` |
| F2 | mini 核**同形**（`InstrTCM` + `DataTCM` + `TcmAxiSlave`） | `examples/riscv-mini/src/rv32i_core_top.h:176-186` |
| F3 | 核的 D 侧 = `DCacheSync` → 核内 `dslave` → 核内 D-TCM；**D-L1 是 write-through**（单 beat · 只更新目标 lane · 无 dirty line） | `rv32i_full_core_top.h` 装配段 · `include/cpu/cache/d_cache_sync.h:268` |
| F4 | `DCacheSync` 的 AXI4 面 = **AR 6 + R 5 + AW 6 + W 5 = 22 根**（**无 ID** · **无 B 通道**） | `include/cpu/cache/d_cache_sync.h:99-126` |
| F5 | 共口 mux 的 **s 面 = 29 根**（AR 7 + R 6 + AW 7 + W 5 + B 4 · **含 4 位 ID** · **无 `w_id`**） | `include/axi4/tcm_axi_port_mux.h:97-124` |
| F6 | mux 的 **m0 = 取指**（I-L1）· **m1 = DMA 写**（2:1 单事务串行 · ADR-084 D1 = B） | `rv32i_full_core_top.h:195` · `include/axi4/tcm_axi_port_mux.h:48-95` |
| F7 | `AxiInterconnect4x4` = 4 master × 4 slave · 每面 30 根（含 ID）· **组合路由**（`window_hit` + 仲裁） | `include/axi4/axi_interconnect_4x4.h:30-104` |
| F8 | `AxiInterconnect4x4` 的默认 map = 4 × **1 GiB**（按 `[31:30]`）⇒ TCM（`0x8000_0000` / `0x8001_0000`）落在窗口 2 ⇒ ⇒ **默认 map 不可用** | `include/axi4/interconnect_common.h:61-68` · `include/cpu/riscv/rv32i_mem_map.h:62-65` |
| F9 | `TcmAxiSlave` = AXI4 面 **29 根**（**无 `w_id`**）+ TCM 面 7 根 + `rst_n`（低有效） | `include/axi4/tcm_axi_slave.h:48-97` |
| F10 | ADR-078 **D11**：「DMA 的数据面 MUST 直连 I-TCM 的从口（**不经 full 互连**）」；其**理由** = 「1 master × 1 slave ⇒ 无需互连 IP ⇒ full 互连留到 S4c-3」 | `docs/adr/ADR-078-...md:130-136` |
| F11 | ADR-077 **D3**：`prog_*` MUST 长期是 **SoC 根**端口 | `docs/adr/ADR-077-...md:90-92` |
| F12 | SoC 现状 = `lite`（2×7 Lite 互联）+ `dma_regs` + `dma` + `srcslave` + 内联 `src_mem`；**根端口面 9** | `examples/riscv-full-soc/src/rv32i_full_soc_top.h:134-215` |
| F13 | `Rv32iFullSocTop` 的构造签名 = `(parent, name, itcm_init, dtcm_init, src_init)` | 同上 `:116-124` |
| F14 | 库层地址表 = I-TCM `0x8000_0000`（16 KB）· D-TCM `0x8001_0000`（16 KB）· MMIO 8 段 `0x8010_0000`+4 KB；**无 DRAM 段** | `include/cpu/riscv/rv32i_mem_map.h:62-107` |

⇒ ⇒ **推论 P1**：F1 + F4 + F5 ⇒ 「核引出对外内存总线」与「TCM 留核内」**不可兼得**
（引出后核内 TCM 无人可达；tie 0 则 D-L1 立刻失效 = 行为破坏）⇒ ⇒ **必须外移 TCM**。
⇒ ⇒ **推论 P2**：F10 ⇒ D11 的「不经 full 互连」是**本批内**的实现形态（其理由自陈「full 互连留到
S4c-3」）⇒ ⇒ 本批**必须**给 D11 补 dated addendum，否则与「DMA 的写经互连」自相矛盾。
⇒ ⇒ **推论 P3**：F4（无 ID · 无 B）+ F5（含 ID · 含 B）⇒ 互连的 m0 面 **ID 恒 0**、**B 通道丢弃**；
m1 面 ID 直通 ⇒ ⇒ ID 语义在**核侧**就被固定（互连不改 ID）。

---

## 2. 拓扑：改前 / 改后

### 2.1 改前（现状）

```
核（Rv32iFullCoreTop · 端口 69）
  pipeline → icache ─┐
                      ├→ imux(2:1) → islave → itcm(I-TCM)     ← 取指 & DMA 写共用
  DMA(m1) ────────────┘
  pipeline → dcache → dslave → dtcm(D-TCM)                    ← 核内直连
  pipeline → mmio_master(19 根 axil_*) → SoC 的 Lite 互联
SoC（Rv32iFullSocTop · 端口 9）
  lite(2×7) · dma_regs(s6) · dma · srcslave + src_mem
```

### 2.2 改后（本批）

```
核（Rv32iFullCoreTop · 端口 117）—— **零 TCM**
  pipeline → icache ─┐
                      ├→ imux(2:1) ──[ i_* 29 根 ]──┐
  DMA(m1) ────────────┘                          │
  pipeline → dcache ──[ d_* 22 根 ]────────────┐│
  pipeline → mmio_master(19 根 axil_*) → Lite 互联（不动）
                                                 ▼
SoC（Rv32iFullSocTop · 端口 9）
  xbar = AxiInterconnect4x4
      m0 ← 核 d_*（22 根 · ID=0 · B 丢弃）
      m1 ← 核 i_*（29 根 · ID 直通 · `w_id` tie 0）
      s0 → itcm_slave(TcmAxiSlave) → itcm(ch_mem)   ← 装载体（prog_* 直写）+ 取指目标
      s1 → dtcm_slave(TcmAxiSlave) → dtcm(ch_mem)
      s2/s3 → tie 0（b 批的 DRAM / L2 预留）
  lite(2×7) · dma_regs(s6) · dma · srcslave + src_mem（**不动**）
```

⚠️ **DMA 的写现在经互连**：DMA 的 AW/W/B → 核的 `dma_*` → mux m1 → mux s → `i_*` → 互连 m1 → s0。
⇒ ⇒ 这是 **D11 的 dated addendum** 覆盖的那一处（F10 / P2）。

---

## 3. 互连接线表（逐根 · 改后）

### 3.1 m0（核 D 侧 · 22 根）—— **ID 恒 0 · B 通道丢弃**

| 互连口 | 源/宿 | 备注 |
|---|---|---|
| `m0_awaddr` / `m0_awlen` / `m0_awsize` / `m0_awburst` / `m0_awvalid` | ← 核 `d_aw*` | 直连 |
| `m0_awready` | → 核 `d_awready` | 直连 |
| `m0_wdata` / `m0_wstrb` / `m0_wlast` / `m0_wvalid` | ← 核 `d_w*` | 直连 |
| `m0_wready` | → 核 `d_wready` | 直连 |
| `m0_araddr` / `m0_arlen` / `m0_arsize` / `m0_arburst` / `m0_arvalid` | ← 核 `d_ar*` | 直连 |
| `m0_arready` | → 核 `d_arready` | 直连 |
| `m0_rdata` / `m0_rresp` / `m0_rlast` / `m0_rvalid` | → 核 `d_r*` | 直连 |
| `m0_rready` | ← 核 `d_rready` | 直连 |
| `m0_awid` / `m0_arid` | **tie 0** | D-L1 **无 ID**（F4）⇒ 恒 0 |
| `m0_wid` | **tie 0** | 同上 |
| `m0_bid` / `m0_bresp` / `m0_bvalid` | **丢弃**（无消费者） | D-L1 write-through **无 B 通道**（F4） |
| `m0_bready` | **tie 1** | ⚠️ **必须 tie 1**：否则从口的 `bvalid` 永不被消费 ⇒ 写通道挂死 |

### 3.2 m1（核 I 侧 29 根）—— **ID 直通 · `w_id` tie 0**

⇒ 29 根**逐字直连**（`i_*` ↔ `m1_*`）⇒ 无需适配 ⇒ ⇒ **ID 语义 = mux 分配的 ID**（m0 侧 I-L1 无 ID ⇒
mux 内部赋固定值 · m1 侧 DMA 的 ID 由 `dma_aw_id` 给出 ⇒ F5/F6）。

### 3.3 s0 / s1（SoC 级 TCM 从口）

| 互连口 | 接到 |
|---|---|
| `s0_aw*` / `s0_w*` / `s0_b*` / `s0_ar*` / `s0_r*` | `itcm_slave`（`TcmAxiSlave`）的 AXI 面（**29 根** · 其 `s0_wid` **无对应 ⇒ 丢弃**） |
| `s0_awready` 等 11 根「从口 → 互连」 | `itcm_slave` 的对应输出 |
| `itcm_slave` 的 TCM 面 7 根 | 内联 `ch_mem`（`itcm`） |
| `s1_*` | 同上，接 `dtcm_slave` + 内联 `ch_mem`（`dtcm`） |

⚠️ **`TcmAxiSlave` 的 `rst_n`（低有效）** MUST 由 SoC 驱动（`!ext_rst`）⇒ ⇒ 与既有
`srcslave.io().rst_n <<= !io().ext_rst;` 同型（F9）。

### 3.4 装载（`prog_*`）在改后的落点

改前：核内 `prog_active` 选通 `itcm`（`DataTCM`）的**存储侧**写口 ⇒ 装载优先于 AXI 写。
改后：`itcm` 在 SoC 级 ⇒ ⇒ **SoC 根**用同型选通驱动**存储侧**（内联 `ch_mem`）。

⚠️ **方向订正（2026-12-02 · a1 实施时实测）**：本节初稿的伪码写成
「`itcm_slave.tcm_addr ← select(prog_active, …)`」⇒ ⇒ **不可实现** ——
`tcm_addr` / `tcm_write` / `tcm_wdata` / `tcm_strbe` / `tcm_valid` 是
`TcmAxiSlave` 的**输出**（`include/axi4/tcm_axi_slave.h:91-95`）⇒ ⇒ SoC 侧**只能读**，
不能驱动 ⇒ ⇒ **真正的选通点 = 存储侧**（与改前的 `DataTCM` 同型）：

```
prog_active = io().prog_we
// ── 存储侧（内联 ch_mem）的写口：装载期选通 prog_*，否则选通从口的 TCM 请求 ──
mem_addr   ← select(prog_active, prog_addr[11:0], itcm_slave.tcm_addr)
mem_write  ← select(prog_active, 1,            itcm_slave.tcm_write)
mem_wdata  ← select(prog_active, prog_data,    itcm_slave.tcm_wdata)
mem_strbe  ← select(prog_active, 0xF,          itcm_slave.tcm_strbe)
mem_valid  ← select(prog_active, 1,            itcm_slave.tcm_valid)
mem.write(mem_addr, merge(mem_wdata, mem_strbe), mem_write & mem_valid)
// ── 读口（sread · 1 拍）：与 `src_mem` 同型 ──
mem_rdata  ← mem.sread(mem_addr, mem_valid)
itcm_slave.tcm_rdata ← mem_rdata
itcm_slave.tcm_ready ← !prog_active          // ⚠️ 见下方「死输入」
```

⚠️ **「装载期 AXI 写被背压」这句措辞不成立（实测订正）**：`TcmAxiSlave` 的 `tcm_ready`
是 `ch_in`（`tcm_axi_slave.h:96`）但**模块内零读取点** ⇒ ⇒ **从口根本不消费它**
⇒ ⇒ 上面那行 tie-off 是**空操作** ⇒ ⇒ 装载期的真实语义是
「**装载的地址/数据选通赢**」：装载期若恰有 AXI 写到达，它的 `tcm_addr`/`tcm_wdata`
被选通**丢弃** ⇒ ⇒ 那笔 AXI 写**被吞掉**（不会落到它自己的地址）。
⚠️ **改前（核内 `DataTCM`）是同一套机制**（`git show HEAD:…rv32i_full_core_top.h:310-321`
的 `islave.io().tcm_ready <<= select(prog_active, ch_bool(false), itcm.io().ready)` 同样
是**空操作**）⇒ ⇒ **语义逐字保持 · 无回归**（F11：SoC 根端口面仍 9 ⇒ 根端口面不变 ⇒ AC5）。
⚠️ 实际风险窗口 = **装载期**（`ext_rst = 1`）—— 此时核在复位（不发请求）且 DMA 未启动
⇒ ⇒ 仓内 TB 的装载期**无并发 AXI 写** ⇒ ⇒ 该窗口当前**不可达**（登记为 residual R2）。

---

## 4. 窗口表（`FullSocInterconnectMap`）

⚠️ **`AxiInterconnect4x4` 的窗口表没有 `target` 字段**：`Map::windows` 的元素是
`AxiAddrWindow{base, size}`（`include/axi4/interconnect_common.h:34-37`）⇒ ⇒
**窗口下标 == 从口下标**（`h0 → s0` · `h1 → s1` · `h2 → s2` · `h3 → s3`；
`include/axi4/axi_interconnect_4x4.h:290-299`）⇒ ⇒ **本 SoC 的 4 个窗口必须按下标排**：

| 窗口 | base | size | 落到 | 归属 |
|---|---|---|---|---|
| w0 | `riscv::kItcm.base`（`0x8000_0000`） | `riscv::kItcm.size`（`0x4000`） | **s0** | I-TCM（装载体 + 取指目标） |
| w1 | `riscv::kDtcm.base`（`0x8001_0000`） | `riscv::kDtcm.size`（`0x4000`） | **s1** | D-TCM（D 侧的唯一合法落点） |
| w2 | `0xF000_0000` | `0x1000`（4 KB） | s2（**tie 0**） | b 批的 DRAM 预留 |
| w3 | `0xF001_0000` | `0x1000`（4 KB） | s3（**tie 0**） | b 批的 L2 预留 |

⇒ ⇒ **窗口表逐段派生自库层地址表**（`riscv::kItcm` / `kDtcm`）⇒ ⇒ 禁手写第二份 ⇒ ⇒
每段一条 `static_assert`（base / size 与库层一致）⇒ ⇒ 与 C-B4 的 `FullSocCrossbarMap`（8 窗口）
同型（**但注意**：Lite 互联的窗口有 `target` 字段 ⇒ 可指向 `kErr`；**full 互连没有** ⇒ ⇒
「指向错误口」只能靠「**不进表**」实现）。

⚠️ **编译期护栏（自动生效）**：窗口 `size` MUST 非 0 且为 **2 的幂**、`base` MUST 按 `size` 对齐、
窗口 MUST 两两不重叠（`axi_windows_non_overlapping` · ADR-081）⇒ ⇒ 上表逐条满足
（`0x4000` / `0x1000` 是 2 的幂 · `0x8000_0000 % 0x4000 == 0` · `0x8001_0000 % 0x4000 == 0`）。

⚠️ **MMIO 段 MUST NOT 进表**：MMIO 在 `0x8010_0000`（F14）⇒ ⇒ 若进表就会被路由到某个从口
⇒ ⇒ 本 SoC 的 MMIO **继续挂 Lite 互联**（用户裁决⑤）⇒ ⇒ MMIO 段在 full 互连上**未映射** ⇒ ⇒
D 侧访问 MMIO 地址 ⇒ 互连**自应答 DECERR**（`mapped == 0` 的路径）⇒ ⇒ 判据 MUST 覆盖：
「D 侧访问 `0x8010_0000` ⇒ 收到 **DECERR** 且 **D-TCM 内容不变**」。

⚠️ **「未映射 ⇒ DECERR」只对「**不在表里**的地址」成立**（2026-12-02 · a1 实施时补记）：
w2 / w3 是**预留窗口**（`0xF000_0000` / `0xF001_0000`）⇒ ⇒ 它们**在表里** ⇒ ⇒ 访问这两个
地址会被**路由到 s2 / s3**（本批 tie 0 ⇒ `awready`/`arready` 恒 0）⇒ ⇒ 后果是
「**无响应 ⇒ 挂死**」，**不是** DECERR ⇒ ⇒ **DECERR 判据 MUST 只覆盖 MMIO 段**
（`0x8010_0000`）⇒ ⇒ 且 **b 批 MUST 把 s2 / s3 接上**（否则这两个窗口是死地址）。
⚠️ 互连的窗口表是**定长 4 项**（`AxiAddrWindow windows[4]`）⇒ ⇒ 「留空」不可表达
（`size` MUST 非 0 且为 2 的幂）⇒ ⇒ 只能靠「不进表」或「接上从口」两条路。

⚠️ **未映射地址的落点** = 互连**自应答** DECERR（不是某个 tie 掉的从口）⇒ ⇒ 判据 MUST 断言
「**响应是 DECERR**」而非「没有响应」（否则会挂死）。

---

## 5. 端口面账（核 69 → 117）

| 项 | 改前 | 改后 | Δ |
|---|---|---|---|
| 框架（`default_clock` / `default_reset`） | 2 | 2 | — |
| 核自有 | 67 | **115** | **+48** |
| **合计** | **69** | **117** | **+48** |

### 5.1 新增（51 根）

| 组 | 根数 | 端口名 |
|---|---|---|
| **D 侧读**（AR 6 + R 5） | 11 | `d_araddr` `d_arlen` `d_arsize` `d_arburst` `d_arvalid` `d_arready` `d_rdata` `d_rresp` `d_rlast` `d_rvalid` `d_rready` |
| **D 侧写**（AW 6 + W 5） | 11 | `d_awaddr` `d_awlen` `d_awsize` `d_awburst` `d_awvalid` `d_awready` `d_wdata` `d_wstrb` `d_wlast` `d_wvalid` `d_wready` |
| **I 侧读**（AR 7 + R 6） | 13 | `i_araddr` `i_arid` `i_arlen` `i_arsize` `i_arburst` `i_arvalid` `i_arready` `i_rdata` `i_rid` `i_rresp` `i_rlast` `i_rvalid` `i_rready` |
| **I 侧写**（AW 7 + W 5 + B 4） | 16 | `i_awaddr` `i_awid` `i_awlen` `i_awsize` `i_awburst` `i_awvalid` `i_awready` `i_wdata` `i_wstrb` `i_wlast` `i_wvalid` `i_wready` `i_bid` `i_bresp` `i_bvalid` `i_bready` |

⇒ **11 + 11 + 13 + 16 = 51** ✔（D 侧 **22** + I 侧 **29**）✔

⚠️ **I 侧无 `i_wid`**：核的 I 侧 = 共口 mux 的 **s 面**，**不带 W 数据 ID** ⇒ ⇒ 互连侧
`m1_wid` MUST tie 0（`rv32i_full_soc_top.h:417`）。D 侧同理**无 ID**（22 根里一个 `*_id` 都没有）。

### 5.2 移除（3 根）

`prog_we` · `prog_addr` · `prog_data`（TCM 移走后核内无装载目标；装载口在 SoC 根 · F11）。

### 5.3 恒等（67 − 3 = 64 根不动）

`axil_*` 19 根（C-B4 C4 批）· `dma_*` 16 根（C-B4 C5 批 · mux m1 面）· `obs_*` / `dbg_*` 29 根 ·
`ext_rst` 1 根。

⇒ ⇒ **67 − 3 + 51 = 115** ⇒ ⇒ **2 + 115 = 117** ✔

---

## 6. 判据口径（AC4 的「逐拍等价」怎么做）

⚠️ **不能用「两后端一致」当正确性证据**（根 `AGENTS.md` 的反模式：同构缺陷两后端一致地错）
⇒ ⇒ 等价性的**两侧**必须是**独立构造**的：

| 侧 | 构造 | 说明 |
|---|---|---|
| **基线** | 同一固件 + **改路径前**的 SoC（核内直连） | 用 git worktree / 临时构建取基线，**不改**工作树 |
| **候选** | 同一固件 + 改路径后的 SoC（经互连） | 本批产物 |

⇒ ⇒ 比对项（**逐项**相等）：① `store_count` ② `writeback_count` ③ 取指地址序列（逐拍）④
`line_id` ⑤ D-TCM 内容（逐字）⑥ I-TCM 内容（逐字）⇒ ⇒ **任一项不等 ⇒ 红**。

⇒ ⇒ **期望值 MUST 手推**：`store_count` / `writeback_count` 的**绝对值**来自固件的手推表
（与 C-B4 `test_dma_boot` 同法）⇒ ⇒ 等价性判据是**相对**的（改前 == 改后）⇒ ⇒ 但**绝对值**仍
要手推一条独立判据 ⇒ ⇒ **两条判据都要**（相对：等价性 · 绝对：手推值）。

⚠️ **等价性不是免费**：互连是**组合路由**（F7）⇒ ⇒ 预期**拍数不变** ⇒ ⇒ 若实测**不等** ⇒ ⇒
**不是「互连加了延迟」，而是缺陷**（与 C-B4 C4 批的 `mem_stall` 现象同族）⇒ ⇒ MUST 修在同批。

---

## 7. 选项对比与裁决（记录）

| 选项 | 内容 | 代价 | 结论 |
|---|---|---|---|
| **形态 1**（**采纳**） | 两个 TCM 都外移 · 核引出 `d_*` + `i_*` · 互连 m0/m1 + s0/s1 | 核组成变更（需 ADR addendum）· 核端口 117 | ✅ **用户裁决 2026-12-02** |
| 形态 2 | TCM 留核内 + SoC 新建 SRAM 从口 | 实际等价于形态 1 + 提前做 DRAM | ❌ |
| 形态 3 | a 批只做接口规格（零代码） | 无交付物 | ❌ |
| **子选项 (i)** | 只外移 D-TCM（I-TCM 留核内） | 核端口 90 · D11 零改动 · 但 D/I 路径形态不一致 | ❌（用户裁决：完整核纯化） |
| **子选项 (ii)**（**采纳**） | 两个 TCM 都外移 · 互连同时服务 D 侧与 I 侧 | 需 D11 dated addendum · 核失去 `prog_*` | ✅ **用户裁决 2026-12-02** |

---

## 8. 后果 / 代价

### 8.1 正面

| # | 后果 |
|---|---|
| P1 | 「核 = 可替换 IP」**第一次**在**内存面**上成立（ADR-077 的用户目标「后续加 L1/L2、内存控制器、总线」）：b 批挂 DRAM / L2 **不改核** |
| P2 | b 批的「挂 DRAM 的地方」= 互连的 slave 面（s2/s3）⇒ ⇒ 互连落地**就是** b 批的前置 |
| P3 | 核**零 TCM** ⇒ 核的组成 = 「流水线 + L1 + MMIO 主口」⇒ ⇒ 形态与 mini 线**分叉**（mini 仍是 TCM 直连的 spike）⇒ ⇒ 与 ADR-078 D1 的「按线裁剪」立意一致 |
| P4 | 判据是**等价性**（改路径不改行为）⇒ ⇒ 零猜测空间 |

### 8.2 负面 / 代价

| # | 代价 |
|---|---|
| N1 | **核端口面 69 → 117** ⇒ ⇒ 契约表 / C6 快照 / 护栏期望表**同批重算**（三方闭环） |
| N2 | 核**失去** `prog_*`（3 根）⇒ ⇒ 装载路径的**归属**从核移到 SoC ⇒ ⇒ 根端口面 9 不变（保 ADR-077 D3） |
| N3 | **两线形态分叉**（mini 的 TCM 在核内 · full 的在 SoC 级）⇒ ⇒ 需 ADR-077 D1 的 dated addendum 说明理由 ⇒ ⇒ **builder 不单方面改 ADR** ⇒ 登记为 residual |
| N4 | **D11 改口径**（DMA 数据面经互连）⇒ ⇒ 需 ADR-078 的 dated addendum ⇒ ⇒ 同样登记为 residual（先例 = ADR-078 自己的 §2.11 版本化注记机制） |
| N5 | 互连的 m0 面**ID 恒 0** ⇒ ⇒ D 侧**没有 outstanding 跟踪**（D-L1 本来就无 ID ⇒ 不是新限制） |
| N6 | **`TcmAxiSlave` 的 AR / W 并发窗口**（库层既有缺陷 · **非本批引入**）：`ar_ready <<= !r_active & !aw_valid`（`tcm_axi_slave.h:117`）**不看 `w_active`** ⇒ ⇒ 若一笔 AR 落在「AW 已握手、W beat 未到」的窗口里 ⇒ ⇒ `r_active` 置位 ⇒ ⇒ `tcm_wr_valid = w_active & w_fire & !r_active`（`:186`）把**后续 W beat 全部丢弃** ⇒ ⇒ `w_active` 永不清 ⇒ ⇒ **该从口永久卡死**。⚠️ **改路径前后同型**（改前 D-L1 直连 `TcmAxiSlave` ⇒ 同一窗口）⇒ ⇒ **无回归**；窗口窄（AR 必须落在 AW 握手后的 1–2 拍）⇒ ⇒ **a2 MUST 加判据探测可达性**（D 侧「store → load **同一地址**」）⇒ ⇒ 若判红 ⇒ 升级为阻塞缺陷（库层修复 ⇒ 需另立 change） |
| N7 | **`TcmAxiSlave::tcm_ready` 是死输入**（`ch_in` 但模块内零读取点）⇒ ⇒ 「装载期 AXI 写被背压」这个**机制**不成立（真实语义 = 装载的地址/数据选通赢 ⇒ 装载期的 AXI 写被**吞掉**）⇒ ⚠️ **改前同型**（无回归）⇒ ⇒ 清理（删端口）属**库层公开 API 变更** ⇒ MUST 走「移除 / 改名登记」（`.rddf/checks/public-api-surface.md` + CHANGELOG）⇒ ⇒ **本 change 不做**（登记为 residual R2） |
| N8 | **`DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` 是死端口**（`d_cache_sync.h:129-131` · 模块内零读取点 · `b_ready` 恒真）⇒ ⇒ D-L1 是 write-through ⇒ **B 通道在核边界被丢弃** ⇒ ⇒ 本批在核内显式 tie `b_resp=0` / `b_valid=false`（否则是**未驱动输入** ⇒ 分层发射器拒收 · ADR-072 D1-f）⇒ ⇒ 清理同 N7（登记为 residual R3） |

---

## 9. 待 architect 的 addendum（**builder 不单方面改 ADR**）

| # | 待补 | 归属 |
|---|---|---|
| A1 | ADR-078 **D11** 的 dated addendum：「不经 full 互连」**限定为 S4c-2 批内**；DMA 的**目标仍是 I-TCM**（决策面不变） | `docs/adr/ADR-078-...md` §2.11 |
| A2 | ADR-077 **D1** 的 dated addendum：full 线的**核复合体不再含 TCM**（两线形态分叉的理由：mini = spike / full = 总线化 SoC） | `docs/adr/ADR-077-...md` §2.1 |
| A3 | capability `axi-dma-boot` 的「DMA 数据面 MUST 直连 I-TCM 从口（不经 full 互连）」条款 ⇒ 改写为「**目标** MUST 是 I-TCM」（去掉拓扑限定） | `openspec/specs/axi-dma-boot/spec.md`（MODIFIED delta） |

### 9.1 库层既有缺陷 / 死代码（**非本批引入** ⇒ 本 change 不改）

| # | 项 | 证据 | 处置 |
|---|---|---|---|
| **R1** | `TcmAxiSlave` 的 AR / W 并发窗口 ⇒ W beat 被丢 ⇒ 从口永久卡死 | `include/axi4/tcm_axi_slave.h:117`（`ar_ready` 不看 `w_active`）+ `:186`（`tcm_wr_valid` 被 `!r_active` 门控） | **a2 加判据探测可达性**（D 侧 store→load 同一地址）⇒ 若红 ⇒ 另立 change 修库层 |
| **R2** | `TcmAxiSlave::tcm_ready` 死输入 ⇒ 「装载期背压」机制不成立 | `include/axi4/tcm_axi_slave.h:96`（声明）+ 全文件零读取点 | 清理须走「移除 / 改名登记」⇒ **本 change 不做** |
| **R3** | `DCacheSync::b_resp` / `b_valid` / `b_ready` 死端口 | `include/cpu/cache/d_cache_sync.h:129-131` + 模块内零读取点 | 同 R2；本批已 tie-off ⇒ 分层发射器不拒收 |

⚠️ **R1 / R2 / R3 都是「改路径前后同型」** ⇒ ⇒ **无回归** ⇒ ⇒ 但**必须登记**
（仓内纪律：零技术债 = 每批清点；范围外的历史遗留**只记录、不趁机清理**）。

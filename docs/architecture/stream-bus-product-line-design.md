# stream-bus 产品线设计 —— 适配器契约 · 地址表 · 装配形态

> **性质** = 架构主题文档（ADR-088 **Accepted** 的落地形态展开，决策与判据以 ADR 为准，本文不复制其论证）。
> **载体**：ADR-088（`docs/adr/ADR-088-stream-bus-product-line.md`）· 关联 change `backlog: stream-interface-hw-and-soc-2026-12`。
> **rev 2026-12-10b**：吸收 metis 对 improvement 草稿的 P0 裁定（mini 端口基线 34→**51/53** · `N==S` 的 S 来源改为引擎纯常量 · mini 表去 `kSrc` 改 N=S=1 · line_id 取 3 · 不变量章 · V8 反例落点 · 归线/锚点登记链）。
> **rev 2026-12-15**：新增 §9 IP 级第二形态（`StreamFullCoreTop` · 决策权威 = ADR-090 · D2 点名的 full 核复合体 stream 装配）。
> **不变式**：不改 IP 内部；不改 legacy full SoC；引擎/端口结构体/`LiteAdapter` **零行为改动**（唯一例外 = §2 的 `kM/kS` 编译期纯常量）。

## 1. 总拓扑（stream full SoC）

```
Rv32iFullCoreTop(117 口 · 复用不改)
 ├─ d_*(22) ──► FullAdapter·M腿 ──┐
 ├─ i_*(29 · 共口mux s面) ─► FullAdapter·M腿 ─┤   StreamFullIc(ch_layer · 薄 wrapper · D3.1)
 ├─ axil_*(19 · MMIO pre-cache 分流) ─► LiteAdapter·M腿 ─┤   EngineMS<3,4,32,4,32,4,Desc>
 └─ dma_*(16 · 不上引擎 · ADR-084 不变)                   │
                                                          │
 SoC 级 ── s0 itcm_*(29 总线根 + rst_n = 30) ◄─ FullAdapter·S腿 ◄── TcmAxiSlave(I-TCM)+ch_mem
       ── s1 dtcm_*(30) ◄─ FullAdapter·S腿 ◄── TcmAxiSlave(D-TCM)+ch_mem
       ── s2 l2_*(30)   ◄─ FullAdapter·S腿 ◄── FullSocL2(私有 DRAM 下游不变)
       ── s3 dma_*(19)  ◄─ LiteAdapter·S腿 ◄── AxiDmaLiteRegs
 AxiDma(数据面)：写 → core dma_*（共口 mux）；读 → srcslave 直连（与 legacy 同型）
```

引擎参数：`M=3 {m0=d, m1=i, m2=axil}`，`S=4 {s0=I-TCM, s1=D-TCM, s2=L2, s3=dma_regs}`，
`AW=32, IDW=4, DW=32, NB=4`。**混合腿规则**：所有 M/S 先归一到 `FullMasterSignals`/`FullSlaveSignals`
局部对象（Full 腿走新 `FullAdapter`，Lite 腿走既有 `LiteAdapter`），再 `std::array<FMS*,M>` 喂
`EngineMS::build(ma, sa, desc, rst_n)`——同型形态由 fixture `b2_reset.cpp:29-40` 实证（**仅仿真面**；
`__io` 内端口结构体的**层次化发射形态无先例** ⇒ §8 T0 spike 先行）。

## 2. stream SoC 地址表（`stream_full_soc_map.h`）

| 下标 | 段 | base | 从口 | 相对 legacy 的差异 |
|---|---|---|---|---|
| w0 | `kItcm` | `0x8000_0000` | s0 I-TCM | 同 |
| w1 | `kDtcm` | `0x8001_0000` | s1 D-TCM | 同 |
| w2 | `kDram` | `0xF001_0000` (16 KiB) | s2 L2 | 下标 3→2（删表不改段） |
| w3 | `kDma` | `0x8010_6000` (4 KiB) | s3 dma_regs | **差异②**：MMIO 段从 Lite 互联迁入引擎表 |
| — | `kReserved` `0xF000_0000` | **不进表** | — | **差异①**：legacy=路由 s2 挂死 / stream=引擎 ERR ⇒ DECERR |
| — | 其余 7 个 MMIO 段 / 全部其它地址 | 不进表 | — | 两线均 DECERR（responder 不同：4×4 error responder vs 引擎 ERR 档 · 值同路径异 ⇒ 差分对「路径错误」失明 ⇒ 判据单列 A3） |

编译期义务（单一真相链）：
1. 逐段 `static_assert(StreamMap::windows[i] == riscv::k*)`（形态 = `full_soc_interconnect_map.h:47-58`）；
2. **`N==S` 的来源（rev b 裁定）**：`EngineMS` 现**无** `static constexpr M/S` ⇒ 给引擎加**编译期纯常量**
   `static constexpr unsigned kM = M, kS = S;`（零行为改动 · 登记 `.rddf/checks/public-api-surface.md`），
   断言写 `static_assert(FullWindowDesc<StreamMap>::N == Eng::kS)`（N 从表派生、S 从引擎派生，**零第二真相**）。
   备选「本 TU 常量」被拒（改引擎 S 时断言照样绿）。
3. 反例 TU ×2（`N<S`/`N>S`）编译必红 ⇒ 落点与驱动见 §6（V8 行）；
4. 重叠/合法性 = 复用 `FullWindowDesc` 类作用域守卫，**禁第二份判据**；
5. 差异①②登记进 golden manifest（`.rddf/checks/stream-golden-manifest.md`，新建；必填列见 §6）。
6. **表会长**：新增设备 ⇒ 窗口与从口数**同批**长（`N==S` 是每次装配的约束，不是一次性常数）。

## 2.5 不变量与兼容矩阵（rev b 新增 · 各条绑判据）

- **I1 len 语义兼容**：`arlen>0` 能力的 M 腿（d/i）的访问 MUST NOT 落到 LiteAdapter 适配的从口
  （引擎转发 arlen，Lite 从侧 `rlast` 恒 1 单拍 ⇒ 4 拍 vs 1 拍错配）。现表天然成立
  （Full 腿地址域无 dma 段），但 MUST 写成**激励约束 + 文本判据**（dma 窗仅 axil 腿可达）。
- **I2 per-leg 单 outstanding**：引擎 ERR 平面与 act 平面**并行**、`er_ar` 只查 `act==0 && er_act==0`
  （`s6.h:365`）⇒ 同 master 多 outstanding 会 R 平面串流。本线三腿均单 outstanding（D-L1 req 单发 ·
  I 腿 mux 串行 · Lite 腿 tie）；**接入多 outstanding master ⇒ design_drift**。
- **I3 复位同窗**：wrapper/engine 与全部 slave `rst_n` 同取 SoC `!ext_rst`（单一取反点）；判据补
  「**复位释放后第一笔写的 B 不得来自旧事务**」（`b_fire` 不校验代际 · `s6.h:197` · `b2_reset.cpp` 未覆盖此面）。
- **I4 装载时序**：沿用 legacy 契约「固件 MUST 在 `ext_rst` 释放前装载完」（TCM 侧无 backpressure，
  装载 mux 屏蔽非背压）；「装载与引擎写同拍」= **契约外**（TB 义务），登记为已知边界 + 保留 C3 同款
  「装载期计数保持」判据。
- **I5 地址边界集**（A3 判据枚举）：`0x8000_0FFC` vs `0x8000_1000` · `0x8001_0FFC` vs `0x8001_1000` ·
  `0xF001_3FFC` vs `0xF001_4000` · `0xF000_0000`/`0xF000_0FFC` · `0x8010_6000`（dma · mapped 对照）·
  `0x8010_0000`（UART 段 · 未实现 → DECERR）。
- **I6 差分读回的确定性**：D-L1 write-through 的「完成」在 AW 握手，**load 紧跟 store 读回不可判**
  （AXI 不保证 W→AR 序）。裁定 = **首选 test-only 总线监视**（在 `StreamFullIc` 的 `m0` 腿断言
  AW 地址 + W 数据握手；与拍序无关）；次选 load 轮询到期望值（manifest 关系列标**下界** · 超时手推）。
- **I7 空语料守卫**：manifest 的每程序观测 MUST ≥1 个非零观测值 + 全局带一条「故意改错期望 ⇒ 红」负对照，
  防「差分成立」在空集上空洞真。
- **I8 封装增量钩子 D6 覆盖边界（2026-12-16 登记）**：B 回传 / SLVERR 透传 / per-leg 单 outstanding 三钩子
  只在 full-soc 代表形态 `examples/stream-full-soc/tests/test_stream_full_decerr.cpp` 判；三形态共用同一
  `EngineMS`/`FullAdapter` 实现 ⇒ `StreamFullCoreTop` / `StreamRiscvMiniTop` 不单列 D6 等价用例（显式覆盖边界，
  非缺口）。其中 per-leg 机械判据只覆盖写方向；读方向 per-leg 在 `stream-wrapper-incremental-hooks-2026-12`
  明示另案（未判）。

## 3. 逐腿适配器契约

### 3.0 `FullAdapter`（新库层头 `include/axi4/stream_interconnect_full.h`）

模板参数同 `FullMasterSignals`（`AW,IDW,DW,NB`）；四象限静态函数 `master_in/master_out/slave_in/slave_out`。
时序铁律（同 `LiteAdapter`，`stream_interconnect_lite.h:115-119`）：**inputs 在 `build` 前**
（`fs.x = lp.x.impl()`，普通信号 `=` = 节点 rebind）；**outputs 在 `build` 后**（`lp.x <<= fs.x.impl()`）。
Full 腿与 Lite 腿差异：**len/size/burst/ID 是转接不是 tie**；`FullMasterPorts` 无 prot 字段 ⇒
signals 的 `awprot/arprot` 在本适配器 **tie 0**（引擎对 prot 有 `if constexpr(requires)` 守卫
`stream_interconnect_s6.h:152,345` ⇒ 无消费者，语义无损）。
**异构腿机制**：D 腿（22）/I 腿（29）/Tcm·L2 腿（29+rst）端口名与集合不同 ⇒ 模板参数按**腿端口对象**
特化，可选字段逐根 `if constexpr (requires { lp.xxx; })` 守卫；判据 = 三种腿各实例化一次编译必过，
**删任一 `requires` 守卫 ⇒ 对应用例编译红**（本身即 V4 的一部分）。
落点：`include/**` 新头 ⇒ 登记 `verify_example_only_headers` 豁免表（库侧零消费者，`EXPECTED 43→44`）。

### 3.1 m0 = 核 D-L1 腿（`d_*` 22 根 → `FullMasterSignals`）

| signals 字段 | 来源 | 形态 |
|---|---|---|
| `awaddr/awvalid/wdata/wstrb/wlast/wvalid/araddr/arvalid/rready` | `d_*` 同名 | **转接** |
| `awlen/awsize/awburst/arlen/arsize/arburst` | `d_awlen/d_awsize/d_awburst/d_arlen/d_arsize/d_arburst` | **转接**（事实：D-L1 把它们作**输出常量**驱动 `ar_len=3`/`aw_len=0`，非可配输入 ⇒ 误 tie `arlen=0` ⇒ 行填充退化挂死 · V4 反例） |
| `awid/arid/wid` | — | **tie 0**（D-L1 无 ID） |
| `bready` | — | **tie 1**（`b_fire=act&bv&bready` `s6.h:197` ⇒ tie 0 ⇒ mapped 写 `act` 与 **ERR 写 `ew_bpend`（`s6.h:182-189`）双双永不清** ⇒ V4 反例 MUST 覆盖两条路径） |
| `awprot/arprot` | — | tie 0 |
| `awready/wready/arready` | → `d_awready/d_wready/d_arready` | 转接（out 侧） |
| `rdata/rresp/rlast/rvalid` | → `d_rdata/d_rresp/d_rlast/d_rvalid` | 转接 |
| `bid/bresp/bvalid/rid` | 无消费者 | 悬空（不接） |

### 3.2 m1 = 核 I 腿（`i_*` 29 根 · 共口 mux s 面 → `FullMasterSignals`）

除以下差异外全字段同名转接：`wid` **tie 0**（mux s 面无 W 数据 ID）；`bid/bresp/bvalid → i_*`、
`rid → i_rid`（mux 消费）；`bready ← i_bready` 转接（I 侧**有** B 通道，非 tie）。`awprot/arprot` tie 0。

### 3.3 m2 = 核 axil 腿（19 根 · **复用 `LiteAdapter::master_in/out` 零改动**）

tie 语义已归档合规（`awlen=0/awsize=3/wlast=1/ids=0`）；本线不新增判据，回归由 A7 承担。

### 3.4 s0/s1 = `TcmAxiSlave<32,32,kTcmAddrWidth>`（**29 总线根** + `rst_n` = 30 → `FullSlaveSignals`）

`ar_*/r_*/aw_*/w_*/b*` 与 signals 一一对应（下划线名 ↔ 无下划线名，逐字段表进 tasks）；
`fs.bid = lp.bid.impl()`（真回显，**不像 LiteAdapter tie 0**）；`awprot/arprot` 无消费者；
TCM 侧（`tcm_addr/write/wdata/strbe/valid/rdata`）+ `ch_mem` 装载/读回逻辑**逐字照抄 legacy SoC**
（含 `prog_*` 优先 mux、RMW 字节道、`sread` 1 拍）。

### 3.5 s2 = `FullSocL2`（29 上游总线根 + `rst_n` → `FullSlaveSignals`）

同 3.4 形态；L2 私有 DRAM 下游、复位、替换策略**零改动**；恒 OKAY（`full_soc_l2.h:232,308`）= 既有语义。

### 3.6 s3 = `AxiDmaLiteRegs`（19 根 · **复用 `LiteAdapter::slave_in/out` 零改动**）

`rlast=1` 单拍、`bid/rid` tie 0；与 legacy Lite 互联腿同语义；DECERR 拍数形态见 I1/§2 差异表。

## 4. 复位 · 根面 · line_id · 登记落点（rev b 裁定）

- **根面**：`StreamFullSocTop` 声明 7 根（`ext_rst/prog_we/prog_addr/prog_data/store_count/writeback_count/line_id`）
  + 框架 2（`default_clock/default_reset`）= **9**（口径源 `rv32i_full_soc_top.h:89-93` `kFullSocTopPorts=9`）。
- **line_id = 3**：`rv32i_full_soc_top.h:86-88` 明文「新增产品 MUST 取未用序号（mini=1 · full=2）」⇒
  stream SoC 取 **3**；差分/SV TB/期望表逐值断言 `==3`（legacy C8 的 ==2 断言不动）。
- **`rst_n` 链**：`ext_rst`（高有效根口）→ SoC 层**单次取反** → 各 ch_layer 子件 `rst_n` →
  `StreamFullIc` 根级 `ch_in rst_n` → `EngineMS::build(..., rst_n)`（AC12 义务）。
- **登记落点裁定（rev c · 实测修正）**：`StreamFullIc` **留 `examples/stream-full-soc/src/`**（与 ADR-088 D4 一致）。
  ⚠️ 实测（`scripts/lib/input_port_registry.py::r2`）：**R2 反向扫描根 = `include/` only** ⇒
  examples 组件不会被 R2 强制入表 ⇒ StreamFullIc 的登记行是**主动登记**（R1/R3 正向校验生效）；
  R2 窄幅扩 examples 被**拒**（会连坐其它 examples 侧带 rst_n 组件 ⇒ 既有表缺口全部转红 ⇒ 越界）。
  已知边界（写进登记表注记）：「R2 反向判据对 examples/** 失明 —— stream 线 wrapper 靠主动登记 + R3 用例承重」。
  ⚠️ 早前 metis/compliance 引用的「R2 只扫 include/** 的缺口」自 2026-11-18 起即如此（`example-file-boundary` D3
  只扩了 R3/R4 的 `source_files()` 根，R2 未扩）⇒ 本条按实况钉死，**不新开扫描面**。

## 5. `StreamRiscvMini`（IP 级第三形态 · 同 change 后置批）

- **端口基线（rev b 订正）**：根面 = `Rv32iCoreTop` 现行面逐字同集——机械判据 =
  `verify_no_duplicate_rv32i_headers.sh` 的 **riscv-mini C6 快照（核自有 51 条：名+方向+位宽）**，
  产物面 = `verify_riscv_soc_core_ports.sh --line riscv-mini`（**53** = 框架 2 + 51）。
  ⚠️ 草稿曾写「34 根」= **2026-11-24 S4a G-9 之前的旧值**（`examples/riscv-mini/AGENTS.md:353-357` 已记 34→53）
  ⇒ 该误值的 dated 订正入文档清单（本文件 rev b · improvement A9 · feature fragment · 根 `AGENTS.md:57` 行）。
- 拓扑：pipeline + InstrTCM（I 侧直连 · 无取指 cache · 不进引擎）+ `DCacheSync` ─`FullAdapter`─►
  `EngineMS<1,1,32,4,32,4>` ─► s0 = `TcmAxiSlave(D-TCM)`；`AxilMmioMaster` 仍为根口（IP 级无 MMIO 从设备）。
- 地址表 = **`{kDtcm}`，N = S = 1**（⚠ rev b：草案的 `kSrc` 在库层表**无对应常量** = 第二份地址真相 ⇒
  废弃；第二从口被移除后「非 kDtcm ⇒ ERR」由 N==S=1 天然成立）。
- **DECERR 判据形态差异**：I 侧不进引擎 ⇒ A3 的「取指未映射 ⇒ trap loop」在此**结构性不可达**；
  mini 侧判据 = **总线探针**（wrapper `m0` 腿 4-beat/保持型 B）+ TcmAxiSlave 观察；**ISA 联动判据不适用**（写明）。
- 语料共享 = 共享**程序/期望头**（`*_corpus_harness.h` 形态），各线 TB **各写**（`tb_rv32i_soc.cpp:312,378`
  硬编码 `ch_device<Rv32iCoreTop>` ⇒ 不改它）；守恒判据 = 「legacy mini `RESULT: checks=24 fails=0` 与产物不变」。
- 交付边界（机械）：本 change 内 mini 为**后置批**，verifier 按批判（批未开工 ⇒ A9 记「待批」而非红）。
- **交付状态（2026-12-11 · b6.5-① 批）**：mini 变体**行为面 + 扁平产物面**已交付
  （`tb_stream_riscv_mini.cpp` 四模式 + `tb_stream_riscv_mini.sv` 手写独立 TB · 8 条判据 ·
  产物 `port_table` 实测 **53** = 框架 2 + 核自有 51 · 期望源 `#stream-mini-rv32i-soc`）。
  ⚠️ **层次化形态未登记** —— **库层缺陷**（⚠️ **2026-12-12 实测订正**：原记「回程腿被声明成 output 且无驱动」
  **已被证伪** —— 方向正确且实例映射正确；**真实机制 = `ic` 的 `m0`（master 腿）端口方向在层次化产物中
  ⚠️ **2026-12-12 第五刀 + M1 定稿**：「`m0` 腿端口方向整体反转」**已被证伪并撤回**（方向**无缺陷**：`m0_arvalid`=`ch_in` ← `dcache.ar_valid` 源码 :313 ·
  `m0_arready`=`ch_out` → `dcache.ar_ready` :329）⇒ ⇒ 真实事实 = **整类连接缺失**（`layered ch_out → 父侧 inline ch_in` = flat **18 条** / hier **0 条**）
  ⇒ ⇒ **M19 定稿（2026-12-12）**：成因 = **整类连接缺失（19 条）** ⇒ 补齐后 SV TB `checks=8 fails=0`（M18 漏 WVALID = 4/8 ⇒ 成对变异自证）⇒ ⇒ **机制已闭合**
  ⇒ ⇒ 整类缺线即**本缺陷的成因**（非独立缺陷）⇒ 修复后 mini 层次化形态可登记（`REGISTERED_HIER` 3 → 4）
  ⇒ ⇒ **实现缺口 · 非契约缺口 · 非本 change 引入**
  ⇒ ⇒ `REGISTERED_HIER` 锚点保持 3（修后 3 → 4）· 详见 `.rddf/reviews/stream-interface-hw-and-soc-2026-12-verify.md` §12.3。
  ⇒ ⇒ **用户裁决 2026-12-11：分期** —— 本 change 按「**扁平形态闭合 + 层次化显式登记**」归档
    （A9 记 PARTIAL · 不静默）；层次化形态的修复**另立独立 work item**（落点 =
    `src/hierarchy_verilog.cpp` 的父侧落点网改接 + 跨模块驱动 `assign` 抑制 · **库层核心** ⇒ 需独立设计 + 独立审稿）。
- **2026-12-16 收口注记（dated）**：上段「层次化形态未登记 / 另立 work item / `REGISTERED_HIER` 3→4」
  为 2026-12-11 时点的历史记录；其后已收口 —— 层次化父侧连接修复落地（commit `82fc96d4`），
  `stream-mini-rv32i-soc-hier` 于 2026-12-13 登记（`.rddf/checks/examples-rtl-sim-targets.tsv:84` ·
  `checks=8 fails=0` · 9 module），`REGISTERED_HIER` 经 3→4→6（当前 **6** · 同表 `:52`），
  残留台账 `.rddf/checks/arch-residual-registry.md:64` id=28 已收口。
  **mini 第三形态规格口径（dated 决定）**：主 spec `openspec/specs/stream-bus-product-line/spec.md`
  未新增第三条专属 Requirement（只 :6/:12/:46 提到 mini）⇒ 其 A9 契约由本设计 §5 +
  `openspec/specs/examples-rtl-sim-coverage/spec.md` 承担；如未来要独立 Requirement，PR/change
  走 spec delta，不直接手改主 spec。

## 6. TB / 产物面 / 判据-suite 布局（rev b 扩）

| 资产 | 位置 | 判据映射 |
|---|---|---|
| `tb_stream_full_soc.cpp`（**三模式**：默认 C++ / `--emit-rtl` / `--emit-rtl --hierarchical`） | `examples/stream-full-soc/` | A2/A3/A6 |
| `tb_stream_full_soc.sv`（独立 TB · 两形态共用 · 端口期望 = 手推 7 声明根 + 框架 2） | 同上 | A6 |
| `test_stream_full_diff.cpp`（共享语料 × manifest 差分 · **J1 P0 / J2 P2 / J3 I6 写落点 / J4 P3 仅 stream / J5 P1 DRAM / J6 DMA boot 同程序差分** · 期望值一律取**语料常量**（单一真相）） | `examples/stream-full-soc/tests/` | A2 |
| `test_stream_full_decerr.cpp`（D1–D4 穿透 wrapper 的 4-beat DECERR + **D1b I5 前两对的映射半边**（I/D-TCM 段末字 ⇒ 路由 + OKAY 直通）· **D5 mapped arlen 直通 + slave 侧 R 拍数**（A4 反例观测点）· v7A 并发确定性 · v7B MMIO 经引擎表 · **v7C 轮询下界 ≥2 拍/次**） | 同上 | A3/A4/A5/A7 |
| `test_stream_full_trap.cpp`（**trap 三元组**：未映射取指 ⇒ `reason=2`/`mcause=2`/稳态 `mepc` + **核 I 侧 AR** 跨陷阱增长 + 无 `[FATAL]`（POSIX 抓取）· **SV 侧不判 trap 面**：总线面无可观测的 CSR/陷阱信号，独立 TB 只判 8 条等式协议） | 同上 | A3 |
| `test_full_adapter_fields.cpp`（腿三型实例化 + `requires` 守卫删减反证 + tie 反例 ×2 路径） | 同上 | A4 |
| **V8 反例**：`stream_ic_n_lt_s.cpp` / `stream_ic_n_gt_s.cpp` | `examples/stream-full-soc/compile_fail/`（**不进** `tests/`——`verify_example_test_wiring` C1 会把任意 `examples/**/tests/*.cpp` 计入并编译 ⇒ 先红；仓内无 compile-fail 先例 ⇒ 新建） | A8 |
| V8 驱动：`scripts/verify_stream_ic_compile_guards.sh`（断言编译失败 + stderr 含**专属 token**（防任意编译错误假红）+ 挂 `ci.yml` + `guard-reachability.md` 双向登记；不进 ctest ⇒ `CTEST_TOTAL` 不动） | `scripts/` | A8 |
| `.rddf/checks/stream-golden-manifest.md` | `.rddf/checks/` | A1/A2 |
| mini 变体 TB/tests（**四模式**：默认 C++ / `--emit-rtl` / `--emit-rtl --hierarchical` / `--emit-rtl --firmware-init` + **53 根产物面**）| `examples/stream-riscv-mini/`（`tb_stream_riscv_mini.cpp` + `tb_stream_riscv_mini.sv`）| A9 |

> ⚠️ **订正（2026-12-10 · 覆盖审计）**：本行原写「**四模式**」含 `--firmware-init` —— 与实现不符（`tb_stream_full_soc.cpp`
> 只 strip `--emit-rtl`）。**不是缺口**：`--firmware-init` 是 **mini 线**（`tb_rv32i_soc.cpp`）为「独立 SV TB 无装载通路」而设；
> 本线 SV TB **自带 `prog_*` 装载序列**（`tb_stream_full_soc.sv:24-26,91`）⇒ 固件烘焙无必要 ⇒ 与 **legacy full SoC TB
> 同构（也是三模式）**。A6 原文只要求「两形态 + 同一独立 SV TB + 判据集」，未点名四模式。

**归线登记链（rev b · 缺则「红在锚点、因在归属」）**：
`examples/stream-full-soc` → `examples/riscv-full/.rddf-line.yaml::members`；
`examples/stream-riscv-mini` → `examples/riscv-mini/.rddf-line.yaml::members`；
`examples/CMakeLists.txt` += `add_subdirectory`；重生成 `.rddf/checks/product-lines.md`（`gen_product_lines.py`）；
判据 = `verify_product_lines.sh` C1/C2/C3 绿 + `verify_no_duplicate_rv32i_headers.sh` C1b 不点名 +
`product_lines.py --counts` 可列新 target。

**锚点表（before→after · 逐项带复算命令 · 占位也占位）**：

| 锚点 | before | after（计划） | 复算 |
|---|---|---|---|
| `CTEST_TOTAL`（lib/full/mini 分桶） | 290/8/2 | +新 target 数逐项 | `ctest -N -L base \| tail -1` 等 |
| `VERILATOR_E2E_TOTAL` | lib=87/mini=1/full=1 | +标签批 | `ctest -N -L verilator_e2e \| tail -1` |
| `DUAL_BACKEND_PARITY_TOTAL / PAIRS` | 74(+full=1) / 340 | 按新 dual 文件/调用 | 脚本输出 |
| `EXAMPLES_TEST_SOURCES` | mini=26/full=8 | +新 tests | 口径见 AGENTS 注 |
| `EXPECTED_EXEMPT_HEADERS` | **43** | **44**（+`stream_interconnect_full.h`） | `verify_example_only_headers.sh` |
| tsv `REGISTERED_TARGETS/SOC/HIER` | 16/2/2 | +新行逐项 | `verify_examples_rtl_sim_coverage.sh` ① |
| 「examples 的 main() 程序」 | 34 | +新 TB | `grep -rl '^int main' examples --include='*.cpp' \| wc -l` |
| `CH_TRACKED_EXAMPLE_TARGETS` | 30 | +新 tracked target | `examples/CMakeLists.txt` |

**RTL 产物登记链三项**：tsv 两行（`kind=target` 自发行 `interp_checks>0` + `kind=hier` 行 `interp_checks=-`，
`generated=no` + note 写手写理由）；`examples-rtl-expectations.md` 新节（手推端口表 + `min_checks` 等式 + 变异）；
coverage ① 守恒（覆盖行或落选 `reason`+`return_condition`）。
**端口命名护栏波及**：`verify_port_naming.sh` 会**按 struct 展开** `__io(...)` 内端口结构体成员 ⇒
新 wrapper 的 30 字段腿全部过「具名」判据；`verify_hierarchical_port_naming.sh` N2a/N2b 同步复核（进 tasks 清单）。

## 7. 前置 spike（T0 · ✅ 已执行 2026-12-10 · 结论 = **D3.1 形态可行**）

spike（`/tmp/opencode/stream-spike/spike_t0.cpp` · 不入仓）= `ch_layer` 子件 `__io` 内含
`FullMasterPorts`/`FullSlavePorts` + 引擎 build + 平面 dummy slave：

- **仿真面**：mapped 腿 `arready=1`（引擎接受）；`toVerilogHierarchical` → `ok=1` · 3 module（非退化）·
  结构体腿端口（`m0_awaddr`/`s0_arready`…）在层次化产物中可见；
- **发射器卫生**：故意漏 tie 7 根结构体内输入 ⇒ 发射被 ADR-072 D1-f **点名拒绝**（「undriven descendant input
  ×7」）⇒ 反证发射器对结构体腿端口**有判别力**（文本护栏失明担忧不成立）；补全 tie 后 `ok=1`。

**⇒ 按 §1 形态推进（不触发回退分支）**。两条 builder 义务（spike 实测教训，进 tasks）：
1. 每个新组件 MUST 带 `void create_ports() override { new (io_storage_) io_type; }`——`__io` 宏只定义
   `io_type`+storage+`io()` 访问器，**不** placement-new；漏写 ⇒ `io()` 读未初始化存储 ⇒ **SIGSEGV**（spike 首跑实测）；
2. 结构体腿的全部后代输入 MUST 显式驱动/tie（发射门逐根点名，tie 表以 §3 契约为准）。

## 8. builder 移交清单（rev b ×9 · 随 change tasks 执行）

1. `stream_interconnect_s6.h:13-17` + `stream_interconnect.h:14-15` 陈旧「ERR 未实现」注释同步；
2. `rv32i_mem_map.h:114-119` s2 挂死描述加 dated 限定（「legacy full SoC 装配语义」）；
3. `include/axi4/AGENTS.md` 须知：「取指冻结」→「按 ADR-071 v1.3 陷入/trap loop」+ Ports(30)/Signals(32 含 prot) 区分；
4. `.rddf/handoffs/next-session-2026-12-09-stream-bus.md` 同源「取指冻结」句加勘误指针；
5. `verify_example_only_headers` 登记表 +1（`stream_interconnect_full.h`）+ `EXPECTED 43→44`；
6. `stream_interconnect_lite.h:7,92`「Full 30 字段」→「Ports 30 / Signals 32」措辞；
7. `rv32i_full_core_top.h:12`「`i_*`（30 根）」→ **29**（与同文件 `:195` 声明注释一致）；
8. 根 `AGENTS.md:57`「IP 级 = 核复合体 · 34 端口」→ 51/53 口径（**只改数字行**——根 AGENTS 已 59,607 B > WARN 56 KiB，禁加流水）；
9. `EngineMS` 增 `kM/kS` 编译期纯常量 + `public-api-surface.md` 登记 + T0 spike 结论回填本文。

## 9. IP 级第二形态 —— `StreamFullCoreTop`（ADR-090 · 2026-12-15）

> 决策权威 = `docs/adr/ADR-090-stream-full-core-ip-form.md`（本文只展开落点，不复制论证）。
> ⚠️ `Rv32iFullCoreTop` 仍**零 TCM**（ADR-077 S4c-3a 逐字不动）；本形态是 ADR-088 D2 点名的
> **附加 IP 级装配单元**，不改判旧核、不是新 SoC 根（不走 `kind=soc` / ADR-077 D4′ 枚举）。

- **形态**：新 IP 级顶层 `StreamFullCoreTop`（`examples/stream-full-core/`）= 原样复用的
  `Rv32iFullCoreTop`（117 口 · **零改动**）+ 内部 I/D-TCM（`TcmAxiSlave<32,32,kTcmAddrWidth>` + 内联 `ch_mem`）
  + 薄 wrapper `StreamFullCoreIc`（`EngineMS` + `FullAdapter` · 无新适配器类型）。
  **不是 117 口 drop-in**（旧 117 口核产品与 `tb_rv32i_full_core` 并存零改动）。
  激励驱动 = **三模式**（默认 C++ / `--emit-rtl` / `--emit-rtl --hierarchical`），独立 SV TB 自带
  `prog_*` **字索引**装载序列（不是 SoC 级的绝对字节地址）；`rtl-hierarchical-output` 的「8 module」
  条款不约束本形态（非核复合体/非 SoC 根；层次化判据 = ≥2 module 且含根 `top`）。
- **根端口面（自有 67 · 产物 69）**：`ext_rst`(1) + `prog_we/prog_addr/prog_data`(3 · 写内部 I-TCM ·
  `prog_addr` = **字索引**（低 `kTcmAddrWidth` 位，高位截断回绕为已知边界）· 优先于 AXI 写 ·
  装载期 `ext_rst=1`; `dtcm_init` 是 D-TCM 唯一预装载路径) + `obs_*`(11)/`dbg_*`(17) 直通 +
  `axil_*`(19 直通根口 · 不进引擎) + `dma_*`(16 直通根口 → 核内共口 mux m1 · ADR-084 D1=B 不变)
  + 框架 2。`d_*`/`i_*` 移出根口（变内部通道）；不新增 `line_id`/`store_count`/`writeback_count`。
  构造函数沿用可选 `itcm_init`/`dtcm_init`（route A · 默认空）。
- **静态输入边界**：IP 级无 MMIO 从设备 ⇒ TB/集成方 MUST 把 `axil_*` 8 输入 tie 0 且程序 MUST NOT 访问 MMIO
  （核 pre-cache 分流直送 `axil_*`；`AxilMmioMaster` 等 `axil_awready/wready/arready` 等从设备应答，恒 0
  ⇒ 流水线永久冻结，不是 DECERR）；无 DMA 时
  `dma_*` 11 输入（`dma_aw_addr/id/len/size/burst/valid` + `dma_w_data/strb/last/valid` + `dma_b_ready`）
  MUST 显式 tie 0（未驱动输入是未定义值）。
- **引擎与表**：`StreamFullCoreIc` `__io` = `rst_n`(1) + `FullMasterPorts` `m0{"m0_"}`（30 字段 · D 腿）
  + `m1{"m1_"}`（30 字段 · I 腿）+ `FullSlavePorts` `itcm{"itcm_"}`/`dtcm{"dtcm_"}`（各 30 字段）；
  `EngineMS<2,2,32,4,32,4,StreamFullCoreDesc>`；窗表 `{kItcm→s0, kDtcm→s1}`（N==S==2 · 逐窗
  `static_assert` == 库层表 · 复用 `FullWindowDesc` 守卫 · `N==kS` + N<S/N>S 编译反例 —— 扩展
  `scripts/verify_stream_ic_compile_guards.sh` 为产品表驱动双产品，token
  `stream-full-core-ic-guard-n-lt-s` / `stream-full-core-ic-guard-n-gt-s` + P1/P2 自测）。未命中
  （经 m0/m1 到达的 `kDram`/`kReserved`/其它非 MMIO 地址）⇒ 引擎 ERR
  ⇒ **DECERR**；取指未映射按 ADR-071 v1.3 陷入。⚠️ **程序级 MMIO 不经引擎**（pre-cache → `axil_*` 根口）；
  wrapper 腿部直驱探针在 MMIO 地址上未命中仍得 DECERR。IP 形态**不含**
  `AxiDma`/`AxiDmaLiteRegs`/L2/DRAM/MMIO 外设（数据面写通道仍由 `dma_*` 根口暴露；整机语义用 SoC 级第一形态）。
- **腿契约**：沿用 §3.1/§3.2/§3.4（D 腿：`awid/wid/arid` tie 0 · `bready` tie 1 · len/size/burst 转接 ·
  `bid/bresp/bvalid/rid` 不接；I 腿：`wid` tie 0 其余全转接；TCM 从腿：`bid/rid` 真回显；
  ⚠️ `FullSlavePorts` **不含 `rst_n`** ⇒ `itcm_/dtcm_` 的 29 根 AXI + `TcmAxiSlave.rst_n` 由顶层单独驱动）。
- **复位**：`ext_rst` 高有效 → 本层单次取反 `rst_n = !ext_rst` 同窗喂 `ic` + 两 `TcmAxiSlave`（I3）；
  wrapper `rst_n` 登记 + 在途复位/B 代际测试（同 A5/I3）。
- **T0 纪律**：新组件 MUST 写 `create_ports()` override placement-new；结构体腿全部后代输入显式驱动/tie。
- **归线/登记**：member = `riscv-full` 线；`examples/CMakeLists.txt` += subdirectory；重生成
  `product-lines.md`；tsv 两行（`tb_stream_full_core` `kind=target` · `stream-full-core-hier` `kind=hier`）；
  期望源 `#stream-full-core-rv32i-core`（手推端口表 69 + 判据）；`hier_r8p_expectations.py` 新增 tuple；
  `.rddf/checks/stream-golden-manifest.md` 追加**独立小节**（不得插入 §2/§3 差分判定输入）登记「IP 级第二形态」
  （2 窗 `{kItcm,kDtcm}` · 其余全未映射 ⇒ 与 SoC 级 4 窗差异逐段列）。
- **判据**：ADR-090 V1–V7（端口面+根直通接线 / 表守卫 / 路由+DECERR+陷入+DMA-ID+写出落点 / 复位 /
  三模式产物 / 手推+变异 / 存量零回归）；ADR-088 D5 legacy 差分对本形态不适用（无独立可跑孪生）。

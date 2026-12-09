# stream-bus 产品线设计 —— 适配器契约 · 地址表 · 装配形态

> **性质** = 架构主题文档（ADR-088 **Accepted** 的落地形态展开，决策与判据以 ADR 为准，本文不复制其论证）。
> **载体**：ADR-088（`docs/adr/ADR-088-stream-bus-product-line.md`）· 关联 change `backlog: stream-interface-hw-and-soc-2026-12`。
> **不变式**：不改 IP 内部；不改 legacy full SoC；引擎/端口结构体/`LiteAdapter` 原样复用。

## 1. 总拓扑（stream full SoC）

```
Rv32iFullCoreTop(117 口 · 冻结线外可复用)
 ├─ d_*(22) ──► FullAdapter·M腿 ──┐
 ├─ i_*(29 · 共口mux s面) ─► FullAdapter·M腿 ─┤   StreamFullIc(ch_layer · 薄 wrapper · D3.1)
 ├─ axil_*(19 · MMIO pre-cache 分流) ─► LiteAdapter·M腿 ─┤   EngineMS<3,4,32,4,32,4,Desc>
 └─ dma_*(16 · 不上引擎 · ADR-084 不变)                   │
                                                          │
 SoC 级 ── s0 itcm_*(30) ◄─ FullAdapter·S腿 ◄── TcmAxiSlave(I-TCM)+ch_mem
       ── s1 dtcm_*(30) ◄─ FullAdapter·S腿 ◄── TcmAxiSlave(D-TCM)+ch_mem
       ── s2 l2_*(30)   ◄─ FullAdapter·S腿 ◄── FullSocL2(私有 DRAM 下游不变)
       ── s3 dma_*(19)  ◄─ LiteAdapter·S腿 ◄── AxiDmaLiteRegs
 AxiDma(数据面)：写 → core dma_*（共口 mux）；读 → srcslave 直连（与 legacy 同型）
```

引擎参数：`M=3 {m0=d, m1=i, m2=axil}`，`S=4 {s0=I-TCM, s1=D-TCM, s2=L2, s3=dma_regs}`，
`AW=32, IDW=4, DW=32, NB=4`。**混合腿规则**：所有 M/S 先归一到 `FullMasterSignals`/`FullSlaveSignals`
局部对象（Full 腿走新 `FullAdapter`，Lite 腿走既有 `LiteAdapter`），再 `std::array<FMS*,M>` 喂
`EngineMS::build(ma, sa, desc, rst_n)`——同型形态已由 fixture `b2_reset.cpp:29-40` 实证。

## 2. stream SoC 地址表（`stream_full_soc_map.h`）

| 下标 | 段 | base | 从口 | 相对 legacy 的差异 |
|---|---|---|---|---|
| w0 | `kItcm` | `0x8000_0000` | s0 I-TCM | 同 |
| w1 | `kDtcm` | `0x8001_0000` | s1 D-TCM | 同 |
| w2 | `kDram` | `0xF001_0000` (16 KiB) | s2 L2 | 下标从 3 → 2（删表不改段） |
| w3 | `kDma` | `0x8010_6000` (4 KiB) | s3 dma_regs | **差异②**：MMIO 段从 Lite 互联迁入引擎表 |
| — | `kReserved` `0xF000_0000` | **不进表** | — | **差异①**：legacy=路由 s2 挂死 / stream=引擎 ERR ⇒ DECERR（ADR-088 D3） |
| — | 其余 7 个 MMIO 段 / 全部其它地址 | 不进表 | — | 两线均 DECERR（legacy=4×4 error responder / stream=引擎 ERR 档） |

编译期义务（单一真相链）：
1. 逐段 `static_assert(StreamMap::windows[i].base/size == riscv::k*…)`（形态 = `full_soc_interconnect_map.h:47-58`）；
2. **`static_assert(FullWindowDesc<StreamMap>::N == 4)`**（N==S 硬不变量 · ADR-088 D3；`S` 取 `decltype(eng)::S` 或本 TU 常量）；
3. 反例 TU ×2（`N<S` / `N>S`）编译必红（V8，投毒自证）；
4. 重叠/合法性 = 复用 `FullWindowDesc` 类作用域守卫，**禁第二份判据**；
5. 差异①②逐条登记进 golden manifest（`.rddf/checks/stream-golden-manifest.md`，新建）。

## 3. 逐腿适配器契约

### 3.0 `FullAdapter`（新头 `include/axi4/stream_interconnect_full.h` · 库层）

模板参数与 `FullMasterSignals` 同（`AW,IDW,DW,NB`）；四象限静态函数 `master_in/master_out/slave_in/slave_out`。
时序铁律（同 `LiteAdapter`，`stream_interconnect_lite.h:115-119`）：**inputs 在 `build` 前**
（`fs.x = lp.x.impl()`，普通信号 `=` = 节点 rebind）；**outputs 在 `build` 后**
（`lp.x <<= fs.x.impl()`）。Full 腿与 Lite 腿唯一差异：**len/size/burst/ID 是转接不是 tie**，且
`FullMasterPorts` 无 prot 字段 ⇒ signals 的 `awprot/arprot` 在本适配器 **tie 0**（引擎对 prot 有
`if constexpr(requires)` 守卫，`stream_interconnect_s6.h:152,345`，无消费者 ⇒ 语义无损）。
落点：`include/**` 新头 ⇒ MUST 同步登记 `verify_example_only_headers` 豁免表（库侧零消费者 · 与 s6 同型，锚点数 +1）。

### 3.1 m0 = 核 D-L1 腿（`d_*` 22 根 → `FullMasterSignals`）

| signals 字段 | 来源 | 形态 |
|---|---|---|
| `awaddr/awvalid/wdata/wstrb/wlast/wvalid/araddr/arvalid/rready` | `d_*` 同名 | **转接** |
| `awlen/awsize/awburst/arlen/arsize/arburst` | `d_awlen(恒0)/d_awsize/d_awburst/d_arlen(恒3)/d_arsize/d_arburst` | **转接**（⚠ 误 tie `arlen=0` ⇒ 4-beat 行填充退化 ⇒ 挂死级 · V4 反例） |
| `awid/arid/wid` | — | **tie 0**（D-L1 无 ID） |
| `bready` | — | **tie 1**（无 B 通道；`b_fire=act&bv&bready`，`s6.h:197` ⇒ tie 0 ⇒ act 永不清 · V4 反例） |
| `awprot/arprot` | — | tie 0 |
| `awready/wready/arready` | → `d_awready/d_wready/d_arready` | 转接（out 侧） |
| `rdata/rresp/rlast/rvalid` | → `d_rdata/d_rresp/d_rlast/d_rvalid` | 转接 |
| `bid/bresp/bvalid/rid` | 无消费者 | **悬空**（不接） |

### 3.2 m1 = 核 I 腿（`i_*` 29 根 · 共口 mux s 面 → `FullMasterSignals`）

除以下差异外全字段同名转接：`wid` **tie 0**（mux s 面无 W 数据 ID）；`bid/bresp/bvalid → i_bid/i_bresp/i_bvalid`、
`rid → i_rid`（mux 消费）；`bready ← i_bready` 转接（**非** tie —— I 侧有 B 通道）。`awprot/arprot` tie 0。

### 3.3 m2 = 核 axil 腿（19 根 · **复用 `LiteAdapter::master_in/out` 零改动**）

tie 语义已归档合规（`awlen=0/awsize=3/wlast=1/ids=0`）；本线不新增判据，回归由 V7 承担。

### 3.4 s0/s1 = `TcmAxiSlave<32,32,kTcmAddrWidth>`（28 总线根 → `FullSlaveSignals`）

`*_addr/*_id/*_len/*_size/*_burst/*_valid/*_ready/r_*/w_*/b*` 与 signals 一一对应（下划线名 ↔ 无下划线名，逐字段表进 tasks）；
`fs.bid = lp.bid.impl()`（真回显，**不像 LiteAdapter tie 0**）；`awprot/arprot` 无消费者 ⇒ 引擎侧值忽略；
TCM 侧（`tcm_addr/write/wdata/strbe/valid/rdata`）+ `ch_mem` 装载/读回逻辑**逐字照抄 legacy SoC**（含 `prog_*` 优先 mux、RMW 字节道、`sread` 1 拍）。

### 3.5 s2 = `FullSocL2`（30 上游根 → `FullSlaveSignals`）

同 3.4 形态（名字段 `aw_addr…` ↔ `awaddr…`）；L2 私有 DRAM 下游、复位、替换策略**零改动**；
恒 OKAY 行为（`full_soc_l2.h:232,308`）= 已映射段既有语义。

### 3.6 s3 = `AxiDmaLiteRegs`（19 根 · **复用 `LiteAdapter::slave_in/out` 零改动**）

`rlast=1` 单拍、`bid/rid` tie 0 语义与 legacy Lite 互联腿一致；DECERR 形态差异见 §2 差异③。

## 4. 复位与端口面

- 根面 = **对齐 legacy 9 根**（`ext_rst/prog_we/prog_addr/prog_data/store_count/writeback_count/line_id/+既有2观测量`），
  差分 harness 可直接共享；V3 总线探针 = `ch_layer` wrapper 的 `__io` 腿口（`sim.get_port_value(ic.io().m0.rresp)` 形态），**不扩根面**。
- `rst_n` 链：`ext_rst`（高有效复位根口）→ 各 ch_layer 子件 `rst_n <<= !io().ext_rst`（**单次取反在 SoC 层**，
  wrapper 内不再取反）→ `EngineMS::build(..., ch_bool(io().rst_n.impl()))`（`StreamFullIc` 自带根级 `rst_n` 输入口）。
- `StreamFullIc`/`StreamFullSocTop` 落 `examples/stream-full-soc/`；`FullAdapter` 落 `include/axi4/`（§3.0）。

## 5. `StreamRiscvMini`（IP 级第三形态 · 交付次序后置）

最小可信形态（全部复用 §3 适配器与 §2 表派生规则）：

```
Rv32iPipeline + InstrTCM(I 侧直连 · 1 拍 sread 不变 · 无取指 cache)
             + DCacheSync ─► FullAdapter·M腿 ─► EngineMS<1,2,32,4,32,4>
             + AxilMmioMaster（axil 仍为根口 · IP 级无 MMIO 从设备 · 不上引擎）
             s0 = TcmAxiSlave(D-TCM) · s1 = TcmAxiSlave(srcmem 测试段 · 供 DMA 读源对偶/DECERR 判据)
```

- 表 = `{kDtcm, kSrc}`，N=S=2 ✓；I-TCM 不在引擎面（直连）。
- 根面 = 同 `Rv32iCoreTop` 34 根逐字同集（drop-in · mini TB/harness 直接复用）⇒ 差分 = 「内部换 stream 装配后的终值等价」，判据 = V9。
- ⚠️ D 侧 `DCacheSync→TcmAxiSlave` 直连改经引擎：**停顿拍数会变**（引擎仲裁插入），按 D5「终值 + 稳定 + 超时」非逐拍。

## 6. TB / 产物面 / 判据-suite 布局

| 资产 | 位置 | 判据映射 |
|---|---|---|
| `tb_stream_full_soc.cpp`（默认 C++ 判据 / `--emit-rtl` / `--emit-rtl --hierarchical` / `--firmware-init` 四模式） | `examples/stream-full-soc/` | V2/V3/V6 |
| `tb_stream_full_soc.sv`（独立 TB · 两形态共用 · 端口期望集 = 手推 9 根） | 同上 | V6 |
| `test_stream_full_diff.cpp`（共享语料 × manifest golden 差分 + 读回哨兵 + 末 store 变异） | `examples/stream-full-soc/tests/` | V2 |
| `test_stream_full_decerr.cpp`（4-beat DECERR 穿透 wrapper + trap-loop 联动 + 写保持 B） | 同上 | V3 |
| `test_full_adapter_fields.cpp`（每 tie/len 字段行为反例 · 判别式探针显式 PASS/FAIL） | `tests/` 或 examples tests | V4 |
| `stream_ic_n_lt_s.cpp` / `stream_ic_n_gt_s.cpp`（编译必红反例） | `examples/stream-full-soc/tests/`（负例走 build-expect-fail 脚本位） | V8 |
| `.rddf/checks/stream-golden-manifest.md`（基线 commit · 程序/固件哈希 · 观测矩阵 · 差异登记 · 允许变更面） | `.rddf/checks/` | V1/V2 |
| mini 变体 TB/tests（同型四模式 + drop-in 34 根） | `examples/stream-riscv-mini/` | V9 |

ctest 锚点：新 target 需同步 `AGENTS.md` `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` / `EXAMPLES_TEST_SOURCES`（各桶按实际增减）。

## 7. builder 移交清单（非本设计义务 · 随 change tasks 执行）

1. `stream_interconnect_s6.h:13-17` + `stream_interconnect.h:14-15` 陈旧「ERR 未实现」注释同步；
2. `rv32i_mem_map.h:114-119` s2 挂死描述加 dated 限定（「legacy full SoC 装配语义」）；
3. `include/axi4/AGENTS.md`「stream 产品线开发须知」两处过时表述订正：**「取指冻结」→「按 ADR-071 v1.3 陷入/trap loop」**；「30 字段」口径补 Ports(30)/Signals(32 含 prot) 区分；
4. `.rddf/handoffs/next-session-2026-12-09-stream-bus.md` 同源「取指冻结」句加勘误指针（指向本设计与 ADR-071 v1.3）；
5. `verify_example_only_headers` 登记表 +1（`stream_interconnect_full.h`）与 `EXPECTED_EXEMPT_HEADERS` 锚点同步。

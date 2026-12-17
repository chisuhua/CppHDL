# ADR-090 —— stream-bus 产品线 IP 级第二形态：full 核复合体的本地 stream 装配（`StreamFullCoreTop`）

- **Status**: **Accepted**（2026-12-15 起草；oracle 1 轮 APPROVE（0 BLOCKER · 10 SHOULD_FIX 已处置）；critic 1 轮 REJECT（1 BLOCKER + 6 SHOULD_FIX 已处置）→ 第 2 轮窄复审 **APPROVE_WITH_CONDITIONS**（mergeable: yes · BLOCKER 闭合 · 0 新 BLOCKER · 3 SHOULD_FIX + 2 NIT 已记录并处置）；审稿流水见指针文件）
- **Date**: 2026-12-15
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-088（D2 点名「IP 级第二形态 · full 核复合体 `Rv32iFullCoreTop` · 117 端口面的 stream 装配」；D2 同时把「新顶层端口取舍」归设计步，本篇据 D2/D4 把拓扑与端口取舍定死）· ADR-077 D1（两级顶层分工；S4c-3a 的「核复合体零 TCM」逐字不动）· ADR-078 D1（产品线归线）· ADR-087（stream 引擎）· ADR-084 D1=B（共口 mux；DMA 数据面腿不上引擎）· ADR-081（窗口表不重叠守卫）· ADR-071 v1.3（未映射取指 ⇒ 陷入）
- **关联 change**: `openspec/changes/archive/2026-12-16-stream-full-core-ip-form-2026-12/`（2026-12-16 归档）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7（另 A8 = 登记 / 文档 / 回滚；逐条见归档 change `proposal.md` 的 Acceptance）
- **审稿指针**: `.rddf/reviews/ADR-090-stream-full-core-ip-form.md`（oracle/critic 过程记录在此，正文不复制）

---

## 1. 背景与问题

ADR-088 D2 把 stream-bus 产品线的装配范围定为三形态：

- **SoC 级**（第一形态）= `StreamFullSocTop`（已交付 + 归档 · 9 端口 · 含 L2/DRAM/DMA/line_id）；
- **IP 级第二形态** = full 核复合体 `Rv32iFullCoreTop` 的 stream 装配（**从未设计、从未实现**）；
- **IP 级第三形态** = mini 线 stream 变体 `StreamRiscvMiniTop`（已交付 · 53 端口 · D-TCM 进引擎）。

full 线的 IP 级顶层（`Rv32iFullCoreTop` · 117 端口）自「完整核纯化」（C-B5a a1）起**零 TCM**
（ADR-077 S4c-3a 的形态事实逐字不动）：其 `d_*`（22 · D-L1 主口）与 `i_*`（29 · 共口 mux 的 s 面）
是对外主口；**按 legacy SoC 级现状**，I/D-TCM 与 L2/DRAM 都归 SoC 级（本形态另见 D1：把 I/D-TCM
收进 IP 级装配单元，**不改判旧核**）；`axil_*`（19）是 MMIO 主口；`dma_*`（16）是 DMA
写通道入口；另有 `ext_rst` + obs/dbg 28 根。

「117 端口面的 stream 装配」不能照搬 mini 的 drop-in 做法（mini 核自带 D-TCM，引擎可直接插入
`dcache ↔ TcmAxiSlave` 之间，同端口面替换）：full 核**没有本地从口**可接引擎的 S 腿。本 ADR 是
ADR-088 D2 点名的「附加 IP 级装配形态」——**不改判旧核、不是新 SoC 根**（不触发 ADR-077 D4′ 的
SoC 根枚举/`kind=soc` 归属），只裁定：

本 ADR 裁定五件事：① 新顶层重装配 vs 117 端口 drop-in；② 引擎位置 / M·S 腿数 / 地址窗表；
③ 新顶层根端口面（保留/新增/移出）；④ `axil_*`、`dma_*` 在 IP 级的处理（是否进引擎）；
⑤ 未映射访问与复位契约如何沿用 ADR-088 既有判据。

## 2. 决策

### 2.1 **D1** —— 形态 = 新顶层 `StreamFullCoreTop`（IP 级「核复合体 + 本地 I/D-TCM + 单引擎」）

- 新建 **`examples/stream-full-core/`** 与顶层 **`StreamFullCoreTop`**（IP 级，ADR-077 D1 的核复合体层）：
  - `Rv32iFullCoreTop`（117 端口）**原样复用、零改动**（不改写 IP 内部 · ADR-088 D2 约束）；
  - 本顶层的**本地从口** = I-TCM + D-TCM 各一件：`TcmAxiSlave<32,32,kTcmAddrWidth>` + inline `ch_mem`（与 `StreamFullSocTop` 的 TCM 装配同构）；
  - 新薄 wrapper **`StreamFullCoreIc`**（`EngineMS` + `FullAdapter`，复用同一套适配器契约，**不新增适配器类型**）把核的 D/I 主腿接到上述两个本地 TCM 从口；
  - **不含** L2/DRAM、`AxiDma`、`AxiDmaLiteRegs`、MMIO 外设、SoC 追踪计数器、`line_id`（它们属 SoC 级第一形态 `StreamFullSocTop` 的职责）。
- **不是 117 端口 drop-in**：旧 `Rv32iFullCoreTop` 117 端口产品与 `tb_rv32i_full_core` **零改动**，两者**并存**（同「并行轨、旧产品冻结」口径）。`117 端口面` 在本形态中的含义 = 被装配的**内核模块**的端口面（原封不动）；新顶层**根端口面**由 D2 重新裁定（ADR-088 D2「新顶层端口取舍归设计步」）。
- 归线 = 既有 **riscv-full** 产品线（追加 member `examples/stream-full-core`，不新开第三条产品线）。

### 2.2 **D2** —— 根端口面 = 核的 117 面里「非内存主口」保留 + IP 级固件装载口（67 自有 / 产物 69）

| 组 | 根端口 | 数量 | 语义 |
|---|---|---:|---|
| 复位 | `ext_rst` | 1 | 高有效（与 `Rv32iFullCoreTop` 同极性） |
| 固件装载 | `prog_we` / `prog_addr` / `prog_data` | 3 | 写**内部 I-TCM**；`prog_addr` = **字索引**（低 `kTcmAddrWidth` 位取自 `prog_addr`，高位忽略 —— 与 IP 级 `StreamRiscvMiniTop` 及 `full_core_harness.h` 同口径）；优先于 AXI 写；装载期 `ext_rst` MUST 保持 1 |
| 观测 / 诊断 | `obs_*`(11) + `dbg_*`(17) | 28 | 从 `Rv32iFullCoreTop` 同名同向同位宽直通（IP 级可观测面） |
| MMIO 主口 | `axil_*` | 19 | 直通根口（**不进引擎**：IP 级无 MMIO 从设备；同第三形态 mini 的规则） |
| DMA 写通道 | `dma_*` | 16 | 直通根口 → 核内共口 mux m1（**ADR-084 D1=B 不变**；DMA 数据面腿不上引擎） |
| **自有合计** | | **67** | |
| 框架 | `default_clock` / `default_reset` | 2 | 框架端口（非 `__io` 声明）⇒ **产物端口表 = 69** |

- **移出根口**：`d_*`(22) 与 `i_*`(29) —— 它们在本形态中变为内部 `core → StreamFullCoreIc → TCM` 通道。
- **不新增**：`line_id` / `store_count` / `writeback_count`（SoC 级根自有 · ADR-077 D1 观测盲区口径）。
- 构造函数沿用兄弟顶层的可选初值约定：`StreamFullCoreTop(parent, name, itcm_init = {}, dtcm_init = {})`
  （route A · 默认空 = 无初值 · 端口表零变化；`dtcm_init` 是 D-TCM 唯一预装载路径，`prog_*` 只写 I-TCM）。
- **未接线/静态输入边界**：IP 级无 MMIO 从设备时，TB/集成方 MUST 把 `axil_*` 的 8 根输入显式 tie 0 且**程序 MUST NOT 访问 MMIO**（核 pre-cache 分流会把 MMIO 地址直送 `axil_*` 根口；`AxilMmioMaster` 等 `axil_awready/wready/arready` 等从设备应答，无从设备恒 0 ⇒ 流水线永久冻结，不是 DECERR）；IP 级无 DMA 时，`dma_*` 的 11 根输入（`dma_aw_addr/id/len/size/burst/valid` + `dma_w_data/strb/last/valid` + `dma_b_ready`）MUST 显式 tie 0（未驱动输入是未定义值）。
- `prog_addr` 越界（≥ 2^kTcmAddrWidth 字）按低位截断回绕（继承 mini/harness 先例，写为已知边界；TB 只装载范围内字索引）。

### 2.3 **D3** —— 引擎与地址表：`M=2 {d, i} → S=2 {I-TCM, D-TCM}`，窗表 `{kItcm, kDtcm}`

- **`StreamFullCoreIc` 端口结构（写死 · 与 `StreamFullIc`/`StreamMiniIc` 同型）**：
  - `__io` = 根级 `ch_in<ch_bool> rst_n`（1）+ `FullMasterPorts<32,4,32,4>` `m0{"m0_"}`（D 腿）·
    `m1{"m1_"}`（I 腿）+ `FullSlavePorts<32,4,32,4>` `itcm{"itcm_"}` · `dtcm{"dtcm_"}`
    —— 四个端口结构体各为 **30 字段**（`FullMasterPorts`/`FullSlavePorts` 定义见 `stream_interconnect.h`）；
  - 端口结构体在 `__io` 内、inputs 在 `EngineMS::build` 前、outputs 在 build 后（ADR-088 D4 铁律）；
  - `EngineMS<2, 2, 32, 4, 32, 4, StreamFullCoreDesc>`（AW=32 · IDW=4 · DW=32 · NB=4）。
  - ⚠️ `FullSlavePorts` 的 30 字段**不含 `rst_n`**：`itcm_/dtcm_` 腿的 30 字段接 `TcmAxiSlave` 的
    29 根 AXI 侧端口（`wid` 无消费者不接）；`rst_n` 是 `TcmAxiSlave` 的独立端口，由顶层用
    同一 `rst_n = !ext_rst` 单独驱动（与 `ic.rst_n` 同表达式）；**wrapper 没有第二个根级 `rst_n` 之外的复位端口**。
- **顶层连接表（D2 移出根口后必须逐根写明）**：
  - m0（从核 `d_*` 22 根）：`awaddr/awlen/awsize/awburst/awvalid/wdata/wstrb/wlast/wvalid` 与
    `araddr/arlen/arsize/arburst/arvalid`、`rready` 逐根转接；`awid/wid/arid` **tie 0**；`bready` **tie 1**；
    回到核的 `awready/wready/arready/rdata/rresp/rlast/rvalid` 逐根转接；m0 的 `bid/bresp/bvalid/rid`
    输出**不接**（核 D-L1 无消费者）。
  - m1（从核 `i_*` 29 根）：`aw*` / `w*` / `b*` / `ar*` / `r*` 全字段转接（含 `bid/bresp/bvalid/rid/bready`）；`wid` **tie 0**。
  - s0/s1（`itcm_/dtcm_` → `TcmAxiSlave`）：30 字段中 29 根 AXI 信号与 `TcmAxiSlave` 同名映射
    （`awaddr↔aw_addr` 等）；`wid` 输出不接；`bid/rid` 由 `TcmAxiSlave` 真回显（**非 tie 0**）。
  - 逐字段腿契约沿用设计文档 §3.1/§3.2/§3.4（不另立表）。
- 地址表 `StreamFullCoreMap` = `[{kItcm}, {kDtcm}]`（下标 == 从口：w0→s0 I-TCM · w1→s1 D-TCM）；
  - 逐窗 `static_assert` == 库层表 `rv32i_mem_map.h`（ADR-081 D1 派生口径，禁第二份地址真相）；
  - 重叠/合法性 = 复用 `FullWindowDesc` 类作用域守卫（禁第二份判据）；
  - **`N == EngineMS::kS`**（S 从引擎 `kS` 常量派生）+ `N<S`/`N>S` 编译失败反例（专属 token）。
- **未映射语义（仅指经 m0/m1 到达引擎的地址）**：
  - 窗表外地址（`kDram` / `kReserved` / 其它非 MMIO 地址）不进表 ⇒ 引擎 ERR 档自应答 **DECERR**
    （读 = `arlen+1` 拍逐拍 DECERR + 末拍 `rlast` + ID 回显；写 = 末 W 后保持型 B；总线不挂死）。
  - 取指未映射（I-L1 → `i_*` → m1）按 ADR-071 v1.3 陷入（非冻结/非挂死）；数据侧 DECERR 的
    ISA 不可见（D-L1 不消费 `r_resp`）属 ADR-088 D3 已知边界，本形态沿用。
  - **MMIO 程序访问不经引擎**：核 pre-cache 分流把 MMIO 地址直送 `axil_*` 根口；IP 级无 MMIO 从设备
    ⇒ 见 D2 边界（TB/集成方 tie 0 且程序 MUST NOT 访问 MMIO；否则静默冻结，**不是** DECERR）。
    可经引擎观察的 MMIO 地址仅出现在 wrapper 腿部直驱探针（探针在 m0/m1 上送 MMIO 地址 ⇒ 未映射 ⇒ DECERR）
    或 `dma_*` 写通道（若其目标落 MMIO 段则未映射 ⇒ DECERR）。
  - IP 级第二形态**不含 L2/DRAM** ⇒ 落在 `kDram` 的数据访问是未映射（数据侧 DECERR 静默边界）；
    需要 DRAM/L2/DMA 控制面的整机程序使用 SoC 级第一形态 `StreamFullSocTop`（本形态不承担）。
- `axil_*` 与 `dma_*` 不进引擎（D2）；`dma_*` 写通道经核内共口 mux（m1）→ 核 `i_*` → 本引擎 → I-TCM，
  与 `StreamFullSocTop` 的 DMA 写入路径同型（ADR-084 D1=B 零改动）。

### 2.4 **D4** —— 复位：`ext_rst` 高有效 · 本层单次取反 · wrapper/slave/engine 同窗

- 本顶层 `rst_n <<= !ext_rst` **单次取反**，同一表达式喂 `StreamFullCoreIc.rst_n` 与两个 `TcmAxiSlave.rst_n`
  （I3 同窗复位）；`StreamFullCoreIc` 内不再取反，直接将其 `rst_n` 喂 `EngineMS::build(..., rst_n)`。
- `StreamFullCoreIc` 的根级 `rst_n` 进 `.rddf/checks/input-port-required-registry.md`（主动登记；
  R2 反向只扫 `include/**` 的既有边界照旧写明），并配**对交付 wrapper 本身**的在途复位 + B 代际测试
  （与 `StreamFullIc` 的 A5/I3 同型）。

### 2.5 **D5** —— 命名 / 落点 / 归线与登记链

| 工件 | 落点 |
|---|---|
| 顶层 / wrapper / 地址表 | `examples/stream-full-core/src/{stream_full_core_top.h,stream_full_core_ic.h,stream_full_core_map.h}` |
| 激励驱动（三模式：默认验证 + `--emit-rtl` / `--emit-rtl --hierarchical`） | `examples/stream-full-core/tb_stream_full_core.cpp` |
| 独立 SV TB（手写 · 两形态共用 · 端口名具名 · **自带 `prog_*` 装载序列（字索引）**） | `examples/stream-full-core/tb_stream_full_core.sv` |
| 判据 tests + compile-fail 反例 | `examples/stream-full-core/tests/` · `examples/stream-full-core/compile_fail/stream_full_core_ic_n_lt_s.cpp` · `..._n_gt_s.cpp` |
| 编译守卫驱动 | **扩展** `scripts/verify_stream_ic_compile_guards.sh` 为双产品：**产品表驱动**（`PRODUCTS=(id, cf_dir, map_include, token_lt, token_gt)`）+ 判据循环（保留 SoC 的 G1–G3 + 自测；新增新 map 正例 + N<S/N>S 反例，token `stream-full-core-ic-guard-n-lt-s` / `stream-full-core-ic-guard-n-gt-s` + 逐产品生成的 P1/P2 自测；**不得复制粘贴第二段**；不新建 CI 入口） |
| 地址语义差异登记 | `.rddf/checks/stream-golden-manifest.md` **追加独立小节（如 §7 · 不得插入 §2/§3 差分判定输入）** 登记「IP 级第二形态（ADR-090）」（2 窗 `{kItcm,kDtcm}` · `kDram`/`kDma`/`kReserved`/MMIO 未映射 · 与 SoC 级 4 窗差异逐段列；原登记仅覆盖 SoC 级第一形态 · 本形态不参与 legacy 差分） |
| 归线 | `examples/riscv-full/.rddf-line.yaml::members` += `examples/stream-full-core`；`examples/CMakeLists.txt` += `add_subdirectory`；重生成 `.rddf/checks/product-lines.md` |
| 产物登记 | `.rddf/checks/examples-rtl-sim-targets.tsv` 两行（`tb_stream_full_core` · `kind=target` + `stream-full-core-hier` · `kind=hier`，`generated=no` + 手写理由） |
| 期望源 | `.rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core`（手推端口表 69 + 判据） |
| R8′ 手推 tuple | `scripts/lib/hier_r8p_expectations.py`（`stream-full-core-hier`） |
| 端口 / 复位护栏 | 全部新端口具名；wrapper 进 `input-port-required-registry`；`verify_port_naming` / `verify_hierarchical_port_naming` / `verify_rst_n_wiring` 过 |

- 锚点（`CTEST_TOTAL`（riscv-full 桶）/ `EXAMPLES_TEST_SOURCES` / tsv `REGISTERED_TARGETS`·`REGISTERED_HIER`）按新增
  target / 源逐项 before→after 同步（由 change tasks 复算；本 ADR 不预写具体数字）。
- `line_id` 不新增（IP 级无此端口；既有 stream SoC 的 `line_id=3` 不动）。
- **T0 两条 builder 纪律**（设计 §7 实测教训）：新组件 MUST 写 `void create_ports() override { new (io_storage_) io_type; }`；
  结构体腿的全部后代输入 MUST 显式驱动/tie（发射门逐根点名）。
- 新目录须纳入既有重复头/产品线扫描面（`verify_no_duplicate_rv32i_headers.sh` 归线链；`verify_example_test_wiring.sh` 等按登记执行）。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 形态总览 | **A 新 IP 级顶层 `StreamFullCoreTop` = 核复合体 + 内部 I/D-TCM + M2/S2 引擎**（本篇） | ✅ **采纳** | 引擎获得真实本地从口；117 核零改动；与 mini 第三形态并列补齐 ADR-088 D2 的第二形态；不复用 SoC 根自有面，保留 IP 级可观测/MMIO/DMA 根口 |
| 形态总览 | **B 117 端口 drop-in** | ❌ 拒 | 117 面**没有本地 TCM 从口**：要接内部 TCM 就必增/改端口 ⇒ 本就不是 drop-in；若保留 `d_*/i_*` 作根口则引擎变成对外部 SoC 的二次路由，`FullWindowDesc`（下标==从口、`N==S`）无法表达外部多段映射，且外部 SoC 路由/ERR 语义被扭曲 |
| 形态总览 | **C 直接复用 SoC 级 `StreamFullSocTop` 当 IP 形态** | ❌ 拒 | SoC 根只有 9 口（`obs/dbg/axil/dma` 全部不可见），违反 ADR-077 D1 两级分工；且与第一形态重复 |
| 形态总览 | **D 不补此形态**（只保留 SoC + mini） | ❌ 拒 | ADR-088 D2 明文列在范围内；stream 产品线在 full 线 IP 级缺 RTL 产品能力 |
| 端口取舍 | **A 保留 obs/dbg/axil/dma + 新增 IP 级 `prog_*`；去掉 d_*/i_* 根口**（本篇） | ✅ **采纳** | IP 级最小自洽：本地 TCM 进 IP ⇒ 内存主口内部化；`prog_*` 是 IP 级装载通道（mini 先例）；`dma_*` 保留 ⇒ 与 legacy 117 核/SoC 的 DMA 写契约对齐（ADR-084 共口 mux 不换主，16 根成本可接受）；`axil_*` 根口 ⇒ IP 级无 MMIO 从设备 |
| 端口取舍 | **B 去掉 `dma_*` / 或保留 `d_*/i_*` 根口** | ❌ 拒 | 去 `dma_*` 是端口取舍（不改 ADR-084 核内事实）但会失去 DMA 写 I-TCM 的既有契约对齐；保留 `d_*/i_*` 与内部 TCM 并存实质把外部存储路由纳入 IP，属另一形态范围（接近 L2/DRAM 进 IP） |
| 引擎配置 | **A M=2 {d,i} / S=2 {I-TCM,D-TCM}，窗 `{kItcm,kDtcm}`；axil 不进引擎**（本篇） | ✅ **采纳** | 与 stream SoC 的 D/I 腿契约同源且不需要 MMIO 从口；窗表最短且 N==S=2；DECERR 边界清楚 |
| 引擎配置 | **B M=3（加 axil）/ S=3（预留 MMIO 从口）** | ❌ 拒 | 本形态范围裁定 IP 级不含 MMIO 从设备（与 mini 同型）⇒ 第三从腿无消费者、要虚构 MMIO 窗；未来若要外接 MMIO 从设备需新增端口并另立决策 |
| 引擎配置 | **C 把 L2/DRAM 也装配进 IP 形态（S=3）** | ❌ 拒 | L2 属 SoC 级（legacy `examples/riscv-full-soc` 资产）；拖进 IP 会把第一形态的职责重复一遍，且 IP 级判定面被 SoC 容器稀释 |

## 4. 后果 / 代价

**正面**：
- stream-bus 产品线补齐 ADR-088 D2 的**三形态**：SoC 级（9 口）+ full IP 级（67 自有/69 产物）+ mini IP 级（53 口）；
  同一套 `EngineMS` + `FullAdapter`/`LiteAdapter` 契约，无新适配器类型。
- 未映射访问在 IP 内即得 DECERR（不再依赖外部 SoC 互连），取指未映射的 trap 语义与第一形态一致。
- `Rv32iFullCoreTop`（117 口）与 `tb_rv32i_full_core` 零改动 ⇒ 既有 IP 产品/判据无回归。
- 本地 I/D-TCM 让 IP 级可独立跑程序 + 独立产物（扁平/层次化 + 手写 SV TB），与 mini IP 级对齐。

**负面 / 代价**：
- **重复维护**：新顶层/IC/map/TB/tests/登记与锚点，且 TCM 装配与 `StreamFullSocTop` 同构但**不共享实现**
  （照既有「example 侧装配不抽公共库」先例）。
- **端口面与 legacy 117 口不同集**（67 自有 / 69 产物）：集成方不能把新顶层直接替换旧核而不改接线；
  两产品并存本身已由 ADR-088 并行轨口径接受。
- **IP 形态不含 L2/DRAM 与 MMIO 从设备**：依赖 `kDram` 的数据访问落 DECERR；程序级 MMIO 访问经
  `axil_*` 根口且无从设备时会静默冻结（TB 须 tie 0 且程序 MUST NOT 访问 MMIO）；整机语义用 SoC 级第一形态。
- 新增登记面（tsv 两行 / 期望源 / R8′ tuple / 归线 / 锚点）必须逐项同步，否则产物覆盖护栏红。

**风险与已知边界**：
- 腿 tie/转接错误（`bready=1`、`awlen/arlen` 转接、ID 回显）⇒ V3/V6 行为判据 + 变异自证覆盖；
- 窗表/N==S 错位（哨兵错位 ⇒ 静默错路由）⇒ 逐窗派生断言 + `N==kS` + N<S/N>S 编译反例（V2）；
- 复位不同窗或 wrapper 二次取反 ⇒ D4 单次取反 + 在途复位/代际判据（V4）；
- **数据侧 DECERR 的 ISA 不可见**与 **取指未映射 ⇒ 陷入/trap loop**（ADR-071 v1.3）沿用 ADR-088 D3/D6 口径；
- `prog_*` 为**字地址**语义，与 SoC 级的**绝对字节地址**（Q1=①′）不同 ⇒ 文档/测试逐字写明，防混用；
  `prog_addr` 高位截断回绕为已知边界；引擎按事务**首地址**译码，跨窗边界 burst 由 `TcmAxiSlave` 取低位
  回绕（继承 SoC 既有边界，非本次新引入）；
- `axil_*` / `dma_*` 未接线输入是未定义值（不是 0）⇒ D2 显式 tie 义务 + V3/V1 接线判据。

**回滚路径**：
- 删除 `examples/stream-full-core/` + 归线 member / CMake 行 / tsv 两行 / 期望源节 / R8′ tuple 条目
  + 编译守卫脚本的新增产品段 + `stream-golden-manifest.md` 的「IP 级第二形态」独立小节
  + `input-port-required-registry` 的 wrapper 行 + 回退 `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` 锚点
  + 重生成 `product-lines.md` ⇒ legacy 117 口核与 SoC 级/mini 级 stream 产品**零变化**；
- 引擎/适配器/库层无改动（回滚仅删新产品资产）。

## 5. Verification（前瞻验收判据 —— 可勾选；实施后逐条回填 · AC 映射见元数据）

> **2026-12-17 回填**：V1–V6 已满足并勾选（关联 change 已归档；验收 PASS，0 fail；AC-1 的命名差异已由
> 本 ADR D2 承接，AC-6 的 DMA 跨窗边界已由 post-archive T10 补测）。**V7 保持不勾选**：全量
> `ctest -L base` 与 `verify_example_test_wiring.sh` C3 尚未完整重跑（未把「未跑」当通过）——
> 残余风险见 `.rddf/reviews/stream-post-archive-recheck-2026-12-16.md` §2.3。

> **差分口径**：ADR-088 D5 的 legacy golden 差分对**本形态不适用**（legacy 117 口核零 TCM、无独立可跑的
> 孪生产品；`full_core_harness.h` 是 test-only 装配）。判据由**手推期望 + 变异自证 + 行为等式**承接；
> 若 change 增设与 `FullCoreHarness` 的同程序终值对照，须先用共享语料本体并保持手推期望同源（不得替代本判据）。

- [x] **V1 端口面与复用边界**：`StreamFullCoreTop` 自有 67 / 产物 69（框架 2）的端口表**手推**且机械核对
  （名 / 方向 / 位宽）；`Rv32iFullCoreTop` 与 `tb_rv32i_full_core` diff 为空；无新增适配器类型
  （复用 `FullAdapter`/引擎）；顶层无 `d_*`/`i_*`/`line_id` 等 D2 移出/不新增端口；**根直通接线判据**：
  obs/dbg 代表性信号随运行变化（行为证据）、dma 16 根由 V3 的 DMA 写判据覆盖（行为证据）；
  **axil 19 根按 D2 默认配置（无 MMIO 从设备）判**：8 根输入 MUST 已显式 tie 0（不得为未驱动）、
  11 根输出在无 MMIO 访问时 MUST 恒不活跃 —— 以结构检查 + 发射器 undriven 检查判定
  （**不要求** TB 从设备驱动下的行为证据；若另做该模式须按 V3 的限定执行，本形态参考 TB 默认不启用）。
- [x] **V2 表与编译期守卫**：`StreamFullCoreMap` 两窗逐窗 `static_assert ==` 库层 `kItcm`/`kDtcm`；
  `static_assert(StreamFullCoreDesc::N == StreamFullCoreEngine::kS)`；扩展后的
  `scripts/verify_stream_ic_compile_guards.sh` **产品表驱动**（不得复制粘贴第二段）覆盖：
  SoC 正例+反例原样 + 新 map 正例编译过 + `examples/stream-full-core/compile_fail/stream_full_core_ic_n_lt_s.cpp` /
  `..._n_gt_s.cpp` 编译必红且 stderr 含专属 token（`stream-full-core-ic-guard-n-lt-s` /
  `stream-full-core-ic-guard-n-gt-s`），并含逐产品生成的 P1/P2 自测（恒真投毒 / token 涂抹必红）；
  反例 TU MUST 含 `static_assert(sizeof(Dut) > 0, "")` 以强制实例化（ADR-081 D1′：仅类型别名不为
  `FullWindowDesc` 类作用域 `static_assert` 求值）；脚本挂 CI + guard-reachability 双向登记（不新建入口）。
- [x] **V3 路由 / DECERR / 陷入 / 接线（穿透交付 wrapper 与顶层）**：
  - 映射语义：手推固件在 `StreamFullCoreTop` 上跑通（I-TCM 取指经 I 腿→引擎→s0；D-TCM 写/读经 D 腿→引擎→s1；
    终值/自环/写回值手推，不抄仿真）；
  - **写出落点证据（继承 ADR-088 D5 + 设计 I6）**：每条写路径 MUST 有落点证据 —— 首选 test-only 总线监视
    （ic `m0`/`m1` 的 AW 握手地址 + W 数据握手）；次选带下界/超时的轮询读回；**禁依赖紧邻 store 后的
    load 读回**；V6 含「删末次 store 的 W 拍 ⇒ 红」变异；
  - **DMA 写路径 + ID 回显**：经 `StreamFullCoreTop.dma_*` 发起非零 `dma_aw_id` 的 burst 写 I-TCM ⇒
    落点（程序读回/总线监视）成立且 `dma_b_id == dma_aw_id`；wrapper 级映射写/读以非零 ID 验证
    TCM 从腿 `bid`/`rid` 真回显（非 tie 0）；
  - 未映射 DECERR：经 `StreamFullCoreIc` 真实腿部对未映射地址（`kDram`/`kReserved`/其它非 MMIO 段）
    做 4-beat 读（`arlen=3` ⇒ 4 拍逐拍 DECERR · 末拍 `rlast` · ID 回显）与写（末 W 后保持型 B）；
    总线无挂死；
  - 取指未映射（**钉死地址与期望**：程序用 `csrrw` 写 `mtvec = 0xF000_0000`（`kReserved` 基址），
    再 `jalr` 跳 `0xF000_1000`（未映射））：经 `StreamFullCoreTop` 核级子件观测
    `dbg_illegal_reason == 2` + `mcause == 2` + 稳态 `mepc == 0xF000_0000`（ADR-071 v1.3 ·
    复用 P6-3 判据框架；`mtvec` 来源 = 程序写 CSR，不是默认值），运行期无 `[FATAL]`；
  - **构造初值路径**：非空 `itcm_init`/`dtcm_init` 至少一条 C++ 判据覆盖（预装载读回/取指），空默认零变化；
  - **静态输入边界（本形态参考 TB 默认配置 = 无 MMIO 从设备）**：TB 对 `axil_*` 8 输入 tie 0 且
    程序不含 MMIO 访问（核对程序字表）；无 DMA 时 `dma_*` 11 输入 tie 0（核对驱动表）。
    若某判据另挂 AXI-Lite 从设备，该配置须显式声明由从设备驱动 8 输入（不得 tie 0）且固件访问 MMIO；
    本形态默认参考 TB 不启用该配置。
- [x] **V4 复位**：`StreamFullCoreIc` 的 `rst_n` 登记（`.rddf/checks/input-port-required-registry.md` +
  派生清单）；对交付 wrapper 本身做在途复位 + B 代际判据；`ext_rst` 单次取反、同窗驱动
  `ic` + 两 `TcmAxiSlave`（含 `verify_rst_n_wiring` / `verify_input_port_required_registry` 护栏绿）。
- [x] **V5 产物面**：TB MUST 支持**三模式**（默认 C++ 验证 / `--emit-rtl` / `--emit-rtl --hierarchical` ·
  与设计 §6 的「SV TB 自带 `prog_*` 装载 ⇒ 无需 firmware-init」一致）；两种发射产物经**同一份独立 SV TB**
  `tb_stream_full_core.sv` + 固定判据集（显式 `checks/fails` 打印 `RESULT: checks=N fails=0`）；
  SV TB 的 `prog_*` 装载序列 MUST 按**字索引**编码（**不是** SoC 级的绝对字节地址，不得照抄
  `tb_stream_full_soc.sv`）；顶层端口表 == 手推 69；层次化非退化（≥2 module 且含根 `top`）；
  **作用域说明**：`rtl-hierarchical-output` 的「8 module」条款只约束核复合体交付，本形态既非核复合体
  也非 SoC 根 ⇒ **不受该数字约束**（同 ADR-077 D1 对 SoC 根的 dated 处置；关联 change 的 spec delta /
  记录须落下该作用域澄清）；tsv 两行 + 期望源节 + R8′ tuple + 归线/product-lines/coverage 三项登记守恒。
- [x] **V6 手推期望与变异自证**：所有期望值手推（禁抄仿真）；至少覆盖
  「错误窗表/删一个映射 ⇒ 红」「`d` 腿 `ar_len` 误 tie ⇒ 红」「`bready` 误 tie ⇒ 红」
  「TCM 从腿 `bid/rid` 误 tie 0 ⇒ 红」「删任一 `dma_*` 根接线 ⇒ 红」「删末次 store W 拍 ⇒ 红」
  「复位连线取反/断开 ⇒ 红」等变异，还原后全量重建再判绿（变异清单落 change 侧）；
  编译反例 P1/P2 自测随 `verify_stream_ic_compile_guards.sh --self-test` 通过。
- [ ] **V7 存量零回归**：`ctest -L base`（按 `AGENTS.md` 锚点）· `verify_examples_rtl_sim.sh` ·
  `verify_examples_rtl_sim_coverage.sh` · `verify_hierarchical_rtl.sh` ·
  `verify_stream_ic_compile_guards.sh` · `verify_product_lines.sh` ·
  `verify_riscv_soc_core_ports.sh --line riscv-full`（及 `--line riscv-mini`）·
  `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_port_naming.sh` ·
  `verify_hierarchical_port_naming.sh` · `verify_no_duplicate_rv32i_headers.sh` · `verify_example_test_wiring.sh` 绿；
  `StreamFullSocTop` / `StreamRiscvMiniTop` / legacy 117 口核行为与产物不变。
  （`verify_port_naming` 需按结构体展开新 wrapper 的 30 字段腿 —— 设计 §6 已预期。）

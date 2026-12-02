# Design — full 线 DMA boot 闭环（C-B4）

## 1. 口径与事实（开工前已核）

| # | 事实 | 证据 |
|---|---|---|
| F1 | `AxiLiteCrossbar` 是**共享库组件**，`kNumSlaves = 6` 是**类内硬编码**（不是模板参数） | `include/axi4/axi_lite_crossbar.h:57` |
| F2 | 唯一实例化点是 **mini 的 SoC 顶层**（+ 它自己的单测）；full 线**尚未**实例化 | `examples/riscv-soc/src/rv32i_soc_top.h:161` · `tests/test_axi_lite_crossbar.cpp:54` |
| F3 | full 核 **无任何 AXI4-Lite 主口**（34 端口 = 框架 2 + 自有 32 = 4 IN + 28 OUT） | `examples/riscv-full/AGENTS.md:59-110` |
| F4 | mini 核**有** 19 根 `axil_*` 主口 + pre-cache MMIO 分流（G-9），其实现在 example-only 头里 | `examples/riscv-mini/src/rv32i_core_top.h:115-149` · `examples/riscv-mini/src/axil_mmio_master.h` |
| F5 | `AxiDma` 是 AXI4 **full master**（46 端口 · 7 态 FSM），控制面是**裸线** `reg_*`/`status_*`/`irq` | `include/axi4/peripherals/axi_dma.h:22-45` |
| F6 | `AxiDma` 的测试 **11 个断言全部只查 `name()`** ⇒ 零行为判别力 | `tests/test_axi_dma.cpp:36-171` |
| F7 | `AxiDmaLiteRegs` **不存在** | `grep -rn AxiDmaLiteRegs` 零命中 |
| F8 | 库层地址表已有 `kDma` 段（mini 的 `SocCrossbarMap` 已把它映射到 `kErr`，注释写「设备在 S4c」） | `include/cpu/riscv/rv32i_mem_map.h:102` · `examples/riscv-soc/src/rv32i_soc_top.h:63,99` |
| F9 | 核复合体的 I-TCM 是 **`DataTCM`**（带 AXI 写口）⇒ DMA 写 I-TCM 有落点 | `examples/riscv-full/src/rv32i_full_core_top.h:133-135` |

> **口径订正（相对我上一条口头表述）**：`AxiLiteCrossbar` **不属于 riscv-mini** —— 它是 `include/axi4/` 的共享组件。
> ADR-078 说的「D10 是 mini 线的唯一回归面」指的是**回归面**（mini 的 SoC 产物端口表会变），**不是归属**。

## 2. 分批（C1 → C7，每批一个提交且各自站住绿）

| 批 | 内容 | 判据锚点 | 依赖 |
|---|---|---|---|
| **C1** | **D12**：`AxiDma` 行为判据（+ 判据暴露的缺陷修在同批） | AC1 | — |
| **C2** | **D10**：`AxiLiteCrossbar` 2×6 → **2×7** + mini 的 s6 tie-off + capability | AC2 · AC7 | — |
| **C3** | **D6**：`AxiDmaLiteRegs`（新外设）+ 单测 | AC3 | — |
| **C4** | 核 MMIO 通道：`AxilMmioMaster` 上移 + full 核 pre-cache 分流 + 19 根主口（34 → 53） | AC4 | — |
| **C5** | 装配：mux `m1` → 核端口（53 → 69）+ full-soc 接 crossbar/`AxiDma`/源内存 + 端口面登记 | AC5 · AC7 | C2 C3 C4 |
| **C6** | 端到端：一级固件配置 DMA ⇒ 搬运 ⇒ 核取指执行 | AC6 | C5 |
| **C7** | 收口：全量验证 + 验收 + 文档 + 归档 | AC8 · AC9 | C1..C6 |

> **为什么 C1/C2/C3/C4 互不依赖**：C1 只动 `AxiDma` 与其测试；C2 只动 crossbar 与其测试 + mini 的实例化点；
> C3 只加一个新外设；C4 只动 full 核 + 一个头的位置。⇒ ⇒ 四批可任意顺序，但**必须各自绿**再进 C5。

## 3. 关键设计决策

### 3a. `AxiDma` 的现状推导与 C1 的目标契约

**从源码逐步推**（`include/axi4/peripherals/axi_dma.h` · 参数 `ADDR=32 DATA=32 ID=4 MAX_BURST_LEN=16`）：

1. `addr_inc` 恒为 `MAX_BURST_BYTES`（= 64）⇒ 每 burst 推进 64 字节，与「本 burst 实际字节数」无关；
2. `bytes_in_burst = (burst_len + 1) * NUM_BYTES`，`bytes_rem` 只在 `b_hs` 时递减 ⇒ 语义是「按**写完成**消费」；
3. `state` 的下一值链在 **`DONE` 态落到默认分支 `5`（`WR_RESP`）** ⇒ 推导：完成一次事务后回到 `WR_RESP`，
   而该态只有 `b_hs` 才能离开 ⇒ ⇒ **若从设备不再回 B（典型情况：B 已被消费）⇒ FSM 永久停在 `WR_RESP`**，
   `status_busy` 恒 1、第二次事务永远起不来；
4. `curr_raddr->next = select(start, src_addr, …)` 而 `src_addr->next = select(start, reg_src_addr, …)`
   ⇒ **同一拍取的是 `src_addr` 的旧值** ⇒ 推导：首次事务的读地址 = 复位值 **0**（不是 `reg_src_addr`），
   之后每条事务都用**上一条**的地址 ⇒ ⇒ 地址「慢一事务」；
5. `arvalid` / `awvalid` 在**数据相位**仍为高（`select(is_rd_data, select(rlast, false, true), false)`），
   而 `araddr` / `awaddr` 在非地址相位被驱成 **0** ⇒ 推导：从设备可能接受一个 **地址 0 的幻影 AR/AW**；
6. `rready` 在出错时被拉低（`select(err_flag, false, true)`）⇒ `rlast` 永不到 ⇒ 读相位停在 `RD_DATA`
   （这是「出错由 `rvalid & rresp!=0` 触发后**不再收数据**」的设计，需要在契约里写清它如何退出）。

> ⚠️ 以上是**源码推导**，C1 MUST 用判据实测确认。**实测与推导不一致时以实测为准**（本项目既有纪律：
> 「两后端一致不是正确性证据」⇒ 推导也是）。凡实测确认的缺陷 ⇒ 修在同批，并在 tasks.md 登记「实测 vs 推导」。

#### 3a′ 实测结果（C1 批 · 2026-12-02）

**取证方式**：把 C1 新写的 8 组行为判据（16 个 TEST_CASE = 8 × 双后端）跑在**旧实现**上
（`git show <父提交>:include/axi4/peripherals/axi_dma.h`）⇒ ⇒ **14 / 16 失败**（仅 2 个通过）。

| # | §3a 推导 | 实测 | 判据 |
|---|---|---|---|
| ① | `DONE` 态落回 `WR_RESP` ⇒ 完成后再也无法启动 | ✅ 成立（第 2 次 `reg_start` 无效） | B6 / B8 红 |
| ② | `curr_raddr` / `curr_waddr` 取寄存器旧值 ⇒ 首次事务地址为 0 | ✅ 成立 | B1 / B2 / B6 红（`ar_log[0].first == 0`） |
| ③ | 数据相位 `arvalid` / `awvalid` 仍高而地址被驱成 0（幻影请求） | ✅ 成立 | 由 B1/B2 的 `aw_log`/`ar_log` 数量暴露 |
| ④ | **更根本**：整个 burst 只缓存**最后一拍**读数据 ⇒ 多拍 burst 的 W 数据全错 | ✅ 成立（B1 的 `w_log` 4 个字全等于最后 1 个） | B1 / B2 红 |
| ⑤ | 读错误在 `err_flag` 已置位后才判完成 ⇒ **仍会写目标** | ✅ 成立（B3 的 `aw_log` 非空） | B3 红 |
| ⑥ | 完成路径的 `status_done` 是**单拍**且 `busy` 粘住 | ✅ 成立 | B8 红 |
| ⑦ | `reg_stop` 语义（FSM 回 `DONE`） | 原实现基本可用 | B5 通过（2 个通过之一）|
| ⑧ | 复位契约 | 原实现可用 | B7 通过（2 个通过之一）|

**结论**：`AxiDma` 的缺陷不止「4 条」而是 **6 条**，其中 ④（store-and-forward 缺失）是**结构性**的 ——
逐拍修补无法同时满足「多拍 burst 正确」与「读错误不写目标」两条契约（见文件头的论证）
⇒ ⇒ **采用 store-and-forward 重写**（缓冲深度 = `MAX_BURST_LEN` 字），并保留原有的端口面与
`reg_*` / `status_*` / `irq` 语义。旧实现的 11 条 `name()` 断言**全部删除**（不是注释掉）。

**C1 要落的目标契约**（写入 `axi-dma-boot` capability）：

- 地址在 **`start` 拍就位**（`curr_raddr = reg_src_addr` / `curr_waddr = reg_dst_addr`），不慢一事务；
- **无幻影**：`arvalid` 只在读地址相、`awvalid` 只在写地址相为高；`wvalid` 只在写数据相；
- FSM **完成即回 `IDLE`**；`status_done` / `status_error` 为**粘滞位**（下一次 `start` 清零）；
  `status_busy` = 事务进行中；
- 出错（`rresp`/`bresp != OKAY`）⇒ **不再写目标**（读错误时不得把脏数据写进 `dst`）且 `status_error` 置位；
- `reg_stop` ⇒ 事务终止并置 `status_error`（= 「被中止」），FSM 回 `IDLE`；
- 复位（`rst_n` 低）⇒ FSM 回 `IDLE`、全部状态寄存器回复位值，**不影响** `reg_*` 之外的接口面。

### 3b. `AxiDmaLiteRegs` 的寄存器映射（**手推** · 落 capability）

基址 = crossbar 的 `s6` 窗口基址（库层 `riscv::kDma.base`）；窗口内的**字偏移**：

| 偏移 | 名字 | 写 | 读 |
|---|---|---|---|
| `0x00` | `CTRL` | bit0 = **start**（写 1 产生**单拍**脉冲）、bit1 = **stop**（写 1 产生单拍脉冲）；其余位忽略 | 恒 **0**（控制位不可回读 ⇒ 无「写进去却没生效」的假象） |
| `0x04` | `STATUS` | 忽略（**写不改变任何状态，读回 0 语义见下**）⇒ 写 `STATUS` 回 **OKAY** 且无副作用 | `{27'b0, irq, error, done, busy}`（bit0 busy · bit1 done · bit2 error · bit3 irq） |
| `0x08` | `SRC_ADDR` | 32 位整字写（`wstrb` 按字节生效） | 读回最近写入值 |
| `0x0C` | `DST_ADDR` | 同上 | 同上 |
| `0x10` | `LENGTH` | 同上（字节数） | 同上 |
| `0x14`–`0x1F` | — | **DECERR**（不写） | **DECERR**（`rdata` 不提供语义） |

- **写副作用**只落在 `CTRL` 的 start/stop 两位（**单拍脉冲**，由 AW+W 握手时锁存的地址与数据决定）；
- `reg_start` 的脉冲必须在 `AxiDma` 处于 `IDLE` 时**至少被看到一拍** ⇒ 脉冲宽度 = 1 个时钟；
- **未映射 ⇒ DECERR** 而不是静默忽略（`axi-slave-conformance` 的同族要求）。

### 3c. crossbar 2×7 的内部改动点（**逐点清点**）

| # | 位置 | 改动 |
|---|---|---|
| 1 | `kNumSlaves` | 6 → 7 |
| 2 | `kNumRoutes` / `kErrRoute` / `kRouteW` | 派生（`kErrRoute = 7` · `kRouteW = compute_idx_width(8) = 3`） |
| 3 | 端口面 | 追加 **19 根** `s6_*`（11 输出 + 8 输入，与 s0..s5 逐字同型） |
| 4 | 内部数组 / 循环 | 所有 `std::array<…, kNumSlaves>` 与 `for (i < kNumSlaves)` 自动覆盖（逐个核对无硬编码 6） |
| 5 | 文档头 | 「2×6」→「2×7」 |
| 6 | 测试 fixture | `set7/get7` · `slv_*` 助手扩到 7 · `CrossTestMap` **8 窗口**（s0..s6 @ `0x0000..0x6000`，ERR @ `0x7000`）· 判据 12 → **14 对** |
| 7 | 变异 | 新增「s6 窗口 target 指向 s5」⇒ 14 对里 s6 的那一对必红 |

### 3d. full 核的 MMIO 旁路（复刻 mini 的 G-9，**不复制实现**）

1. `AxilMmioMaster` 从 `examples/riscv-mini/src/` **上移到 `include/axi4/`**（第二处复用 ⇒ 升为库组件；
   与 `SocTraceCounter` 的上移触发条件同型）。mini 侧只改 `#include` 路径 ⇒ 端口面与行为逐字不变。
2. full 核：`addr_in_mmio`（**派生自 `riscv::kMmioBase` / `kMmioBytes` 的硬件比较器**，与 mini 同源）、
   `data_req & !addr_in_mmio` 才进 D-L1、`data_ready` 是**两条路径的 mux 后的单节点**、
   **读数据 mux 的选择线 MUST 是与 M2 元数据同门控锁存的寄存器**（mini 在 2026-11-24 critic BLOCKER
   修过的那个「用当拍 `addr_in_mmio` ⇒ 静默错值」的坑 —— 本批**直接照抄结论**，不重踩）。
3. 核级 TB MUST 把 19 根 `axil_*` 的 8 根输入显式 tie 0（`verify_rst_n_wiring` / 输入端口纪律）。

### 3e. 端口面账（**逐个数字可复算**）

**核复合体（`Rv32iFullCoreTop`）**

| 阶段 | 自有 IN | 自有 OUT | 自有小计 | 含框架 2 |
|---|---:|---:|---:|---:|
| 现在 | 4 | 28 | 32 | **34** |
| + `axil_*` 19（IN 8 / OUT 11） | 12 | 39 | 51 | **53** |
| + DMA 写通道 16（IN 11 / OUT 5） | 23 | 44 | 67 | **69** |

- DMA 侧 16 根 = `mux.m1` 的 AW(6 IN + 1 OUT) + W(4 IN + 1 OUT) + B(3 OUT + 1 IN)；
  **`m1_ar_*` / `m1_r_*` 仍核内 tie-off**（ADR-084 Q0：DMA 的读源不指向 I-TCM）。

**full-soc 根**：`9 → 9`（**不变**）—— DMA 的源与目标都在 SoC 内，不新增根端口（见 §3f）。

### 3f. 「源内存」为什么放 SoC 内而不是根端口

ADR-084 **Q0** 的裁决是「写目标 I-TCM · 源在 **I-TCM 之外**」。两种落法：

| 方案 | 代价 | 判定 |
|---|---|---|
| A：DMA 的 AR/R 引成**根端口**（16 根） | 根端口 9 → 25；独立 Verilog TB 与 RTL 期望源同批大改；C-B5 又要拆掉 | ❌ 代价高且**两次**改产物面 |
| **B：SoC 内「源内存」= `TcmAxiSlave` + `DataTCM`（`init_data` = 源镜像）** | 2 个 module（~30 行接线）；根端口**不变** | ✅ **采用** |

- B 的 `DataTCM` 是**独立于 I-TCM 的另一块内存** ⇒ 满足「源不在 I-TCM」；
- C-B5 上线 L2/DRAM 时 MUST **用 full 互连 + L2/DRAM 取代源内存**（在 C-B5 的 change 里登记取代关系）；
- 风险：`TcmAxiSlave` 把地址掩到低 `kTcmAddrWidth` 位 ⇒ `SRC_ADDR` 的**高位不参与译码** —— 在本批
  无害（SoC 内只有一块源内存），但 MUST 在 capability 里写成**已知边界**（否则读者会以为高位有意义）。

### 3g. boot 链（两级固件）与判据手推

```
itcm_init（内存初值）= 一级固件（bootloader，~10 条）
        │  ① sw CTRL.start 之前先写 SRC/DST/LENGTH
        ▼
   AxiDmaLiteRegs ──reg_*──▶ AxiDma ──AR/R──▶ 源内存（DataTCM，init = 二级镜像）
                                 └──AW/W/B──▶ 核的 DMA 口 → mux.m1 → TcmAxiSlave(I) → I-TCM
        │  ② 轮询 STATUS.busy（或 done）
        ▼
   一级固件 jal 到二级镜像的入口 ⇒ 二级固件执行（写一个可观测的 store / 写回）
```

**判据手推**（C6）：

- 一级固件必须先把 `SRC_ADDR` / `DST_ADDR` / `LENGTH` 写完，**再**写 `CTRL.start`（写序即是语义）；
- `LENGTH` > 0 且 ≤ 二级镜像长度 ⇒ 二级固件全部就位；
- 二级固件写一次 `sw` ⇒ `store_count == 一级的 store 数 + 1`（**按事件次数**口径，手推具体值）；
- `writeback_count` == 两条固件的写回指令数之和（`jal` 的 rd = x0 ⇒ 不计）。

### 3h. C5 装配（**已落地** · 2026-12-02）—— 形态与三条实测裁决

**落地形态**（`examples/riscv-full-soc/src/rv32i_full_soc_top.h` · 根端口面 **9 不变**）：

```
core.axil_*  ⇄  lite(m0)            crossbar 2×7（FullSocCrossbarMap：8 窗口 = 库层 8 段）
lite(s0..s5) →  tie-off            本批无其它外设 ⇒ kErr 自应答 DECERR
lite(s6)     ⇄  dma_regs            AxiDmaLiteRegs（D6 的 5 字寄存器面 · 19 根直连）
dma_regs     →  dma                 9 根控制面（start/stop/src/dst/len + 3 status + irq）
dma(AR/R)    ⇄  srcslave            TcmAxiSlave ← 源记忆体（SoC 内联 ch_mem · sread 1 拍）
dma(AW/W/B)  →  core.dma_*          → 核内共口 mux 的 m1 → I-TCM（ADR-084 D1=B / Q0）
```

**裁决 ①「`<<=` 的方向律」**（**踩过** · 由 10 条发射器 ERROR 暴露）：本仓 4 个
`operator<<=` 重载各带 CHREQUIRE（`include/core/io.h`）：

| 形态 | CHREQUIRE | 语义 |
|---|---|---|
| `in <<= out` | receiver's parent **≠** 当前模块 | 子模块的输入 ← 当前模块的输出 |
| `in <<= in` | **driver** 的 parent **==** 当前模块 | 子模块输入 ← 当前模块的输入（**直通**） |
| `out <<= in` / `out <<= out` | **receiver** 的 parent **==** 当前模块 | 当前模块的输出 ← 内部信号 |

⇒ ⇒ **跨模块连线 MUST 写成「消费者（`ch_in`）<<= 生产者（`ch_out`）」**。
初版把 **B/R 响应通道**按「谁面向谁」的直觉写成 `lite.m0_bresp <<= core.axil_bresp`
⇒ ⇒ 那是 `out <<= in` ⇒ 触发 CHREQUIRE（6 条）+ 响应通道**从未被驱动**（18 个
`undriven descendant input`，含 `axil_bresp/bvalid/rdata/rresp/rvalid`、`dma_b_ready`、
`lite.m0_rready`）。

**裁决 ②「未用通道的输入 MUST 逐根 tie」**：`srcslave` 是 `TcmAxiSlave`，写侧虽不用，
但 `aw_addr/aw_id/aw_len/aw_size/aw_burst/w_data/w_strb/w_last` **仍是输入端口**
⇒ ⇒ 只 tie `aw_valid`/`w_valid` 会让 8 根读**未定义值**且层次化发射直接判红
（`undriven descendant input` · ADR-072 D1-f）。⇒ ⇒ 本批 11 根写侧输入**全部**显式 tie。

**裁决 ③「源记忆体的形态」**（**从 design 原案改判**）：原案是 `TcmAxiSlave` + `DataTCM`
**子组件**；实测 `DataTCM` 作为 SoC 的**直接子件**会打坏层次化发射器：
① `ch_module` 子件的端口**不可**由父层驱动（6 条 `receiver must be a port of the current
module`）② 改 `ch_layer<T, Args…>` + 构造实参亦不行（该层 `describe()` 失去「当前组件」
上下文 ⇒ 同样 6 条 ERROR + 24 未驱动）⇒ ⇒ 改为 **SoC 内联 `ch_mem`**（局部对象 ⇒ 端口是
本模块内部信号）+ **`ch_layer<TcmAxiSlave>`** 从口服务它（从口端口可由父层驱动 —— 与 mini
的 6 个外设同型）⇒ ⇒ 读口 `sread`（**1 拍**，与从口 `r_pending` 对齐）。

**变异自证（2 条 · 各自必红）**：

| # | 变异 | 判据 | 实测 |
|---|---|---|---|
| M7a | 删掉 `srcslave.w_last` 的 tie-off | 层次化发射 | `1 undriven descendant input` + exit 1 |
| M7b | `core.axil_bresp <<= lite.m0_bresp` 写回 `lite.m0_bresp <<= core.axil_bresp` | 层次化发射 | 1 条 CHREQUIRE ERROR + `top_core_axil_bresp` 未驱动 + exit 1 |

⚠️ 原计划的 **M7**（`FullSocCrossbarMap` 的 `kDma` target 写回 `kErr`）**挪到 C6**：
它要靠「一级固件经 MMIO 配置 DMA」才会被观测到，而本批还没有该用例（无判据 ⇒ 无效变异）。

### 3i. C6 端到端判据的形态（**已落地** · 2026-12-02）

**固件（两级 · 手推）**：

```
一级（I-TCM word 0 起 · `prog_*` 装载 · **13 条**）：
  lui x5,0x80106 · addi x6,0 · sw x6,8(x5)      # SRC  = 0
  addi x7,0,0x100 · sw x7,12(x5)                # DST  = 0x100
  addi x8,0,16    · sw x8,16(x5)                # LEN  = 16 字节
  addi x9,0,1     · sw x9,0(x5)                 # CTRL.start
  loop: lw x10,4(x5) · andi x11,x10,2 · beq x11,x0,loop
  jal x0,0x100
二级（源记忆体 word 0..3 ⇒ DMA 搬进 I-TCM 0x100..0x10F）：
  sw x9,0x100(x0)   # 唯一的二级 store 事件
  jal x0,0          # 自环 ⇒ 计数稳定
  nop · nop
```

**判据（11 断言）**：`store_count == **5**`（一级 4 + 二级 1 · 与轮询拍数无关）·
`writeback_count >= 7`（下界 · 理由见 `tasks.md §6 T6.2`）· 装载期两计数为 0 ·
单调不减 · 尾段不再增长 · `line_id == 2`。

**为什么 `store_count` 是承重的**：一级的 4 条 `sw` 打的是 **MMIO** ⇒ 同样计入 store 事件
（C4 的 `test_full_mmio` 同口径）⇒ ⇒ 5 这个数**同时**证明「MMIO 写成功」「DMA 搬成」
「跳转发生」「二级真的执行」；`4` 或 `6` 都必红。

**I-L1 无 invalidate 的边界**：二级镜像放在 **0x100**（一级执行期间**从未**取过的 line）
⇒ 不出现「缓存里是旧镜像」；若二级要覆盖**已缓存**区域 ⇒ 需要 I-cache 失效（**本 change 不做**）。

## 4. 风险 / 缓解

| 风险 | 缓解 |
|---|---|
| `AxiDma` 的推导缺陷不止 §3a 列出的 4 条 ⇒ C1 失控 | C1 的判据**先写**（ADR-078 R4），逐类观测；实测优先于推导；发现的缺陷逐条登记 |
| 改共享 crossbar 打坏 mini | AC7 的**源码级取证**（四条既有判据全绿）+ 全量 ctest + `verify_examples_rtl_sim` |
| 核端口 34 → 69 的登记面漏项 | 端口面锚点有多条护栏（C6 快照 / V1/V2/V3 / 契约表 / `public-api-surface`）⇒ 漏一项必红 |
| 4 个批次的判据互不覆盖 ⇒ 装配批才暴露 | C5 之前每批各自带单测；C6 端到端是**独立**判据（不依赖前面各批的单测通过） |
| 「源内存」被误当成 C-B5 的最终形态 | §3f 明文登记取代关系 + capability 的已知边界 |

## 5. 已知边界（**写给读者，不是欠账**）

- **DMA 读源高位不参与译码**（§3f）—— 本批 SoC 内只有一块源内存 ⇒ 无歧义；C-B5 换成 L2/DRAM 时重新定义；
- **无 bus timeout / watchdog**（ADR-084 Q3）—— 停摆上界由 burst 长度保证；
- **`irq` 只到核边界外**（S5 才实施），本批 `AxiDma.irq` 只在 `STATUS.irq` 位可读；
- **full 线的取指仍走「I-L1 → 共口 mux」**（ADR-084 D1=B）—— DMA 写入期间取指被串行阻塞，
  这是**已裁的代价**（ADR-084 §2.5 ⑥「读被写挡」），不是缺陷。

## 6. C4 批新发现的缺陷（**待裁决** · 2026-12-02）

**一句话**：full 线在 **MMIO store 完成的那一拍之后**，会**重放一次同一条 store**
（`alu_result = 0`、`rs2_data` 不变）⇒ 该重放落在 `addr = 0` ⇒ 不进 MMIO 段 ⇒
**写进 D-TCM 字 0**。

**证据**：`tasks.md §9` 的逐拍 trace（`examples/riscv-full/tests/test_full_mmio.cpp`）。

**为什么不是本批引入的旁路公式错**：
- c17 那拍 `addr_in_mmio=1` ⇒ `dcache.req=0`（MMIO 写**没有**进 D-L1）✓
- 污染来自 c18 的**重放**，其 `alu_result` 已经是 0（地址变形），与本批改动的两个表达式无关
  （`dcache.req` 的取反项、`data_ready_calc` 的两路 mux 都只在「地址已错」之后被动响应）。

**为什么 mini 没有**：`test_rv32i_core_mmio` 断言 `stores == 1` 且地址正确。
⇒ ⇒ 差异面 = **取指 fork / stall-flush**（`FullIfStage` + `rv32i_full_pipeline.h`），
C-B3 在这一面已经查过一处缺陷（`!ready_d1`）。

**裁决（2026-12-02 · 用户选 A）**：在本批内定位并修复。**结果**：

- **① 已修复**：`include/cpu/pipeline/rv32i_full_pipeline.h` 加 `mem_stall_d1` 并把 `exmem_en`
  改成 `valid_out & !mem_stall & !mem_stall_d1` ⇒ ⇒ **释放沿让 EX/MEM 保持**（该指令已在 MEM 级完成，
  MUST NOT 被再锁存一次）。根因 = 反压期间 ID/EX 与 EX/MEM **同时持有同一条指令**。
  ⇒ 修前 store 事件 4 条（含 `(0x0, 0xA5)`）、D-TCM 字 0 被污染；修后 **3 条精确**、字 0 干净。
- **② 已登记待另立**：MMIO **读**仍会在释放沿后再发一次同地址同值的 AR（`ar_count = 2`）。
  读是幂等的 ⇒ 不污染状态，但浪费一次事务。⚠️ 本批**试过**「释放拍给 ID/EX 装气泡」⇒
  **把真正的 `lw` 吃掉**（`ar_count = 0`）⇒ 说明 ID/IF 相位比 ① 复杂，需单独波形分析
  ⇒ ⇒ 判据写 `ar_count >= 1` + 地址正确 + 用例内注明原因（**不假绿**），详见 `tasks.md §9 ②`。
- ⚠️ **只改 full 线 fork**：共享 `pipeline/rv32i_pipeline.h` **零 diff**（mini 未受影响 —— 它没有该现象）。

⚠️ **2026-12-02（C6 批）该修法已被取代**：`mem_stall_d1` 门控会在「反压开始时指令**已站在 EX**」
的形态下**丢掉**那条指令（实测 `addi x8,16` 丢失 ⇒ 后继 store 的 `wdata=0`）。
⇒ 改用「**已发射**」互锁 `exmem_issued`（`freeze` 恢复与共享件逐字相同）⇒ ⇒ 不重发射、不丢指令。
根因与修法见 `tasks.md §11 ②`。

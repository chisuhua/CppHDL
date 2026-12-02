# AGENTS.md - RV32I **full 产品线**（IP 级目录）

Child of root `AGENTS.md`.

> ⚠️ **本目录 = `riscv-full` 线的 **IP 级**（核复合体）**
> ⇒ ⇒ 兄弟目录 `examples/riscv-full-soc/` = 同一线的 **SoC 级**（两级顶层 · ADR-077 D1）。
> ⇒ ⇒ **产品线的唯一真相** = `examples/riscv-full/.rddf-line.yaml`（marker）。
> ⇒ ⇒ 派生登记面 = `.rddf/checks/product-lines.md`（**MUST NOT 手改**）。

## OVERVIEW

`riscv-full` 是与 `riscv-mini` **并列的第二条产品线**（ADR-078 D1）：

| 产品线 | IP 级 | SoC 级 | 取指路径 | 外设 / 互连 |
|---|---|---|---|---|
| `riscv-mini` | `examples/riscv-mini` | `examples/riscv-soc` | **TCM 直连** | 有（AXI4-Lite MMIO 段 + Lite 互联） |
| `riscv-full`（本目录） | **`examples/riscv-full`** | `examples/riscv-full-soc` | **AXI4-full 总线**（I-L1 → 共口 mux → 从口 → I-TCM） | **无**（外设 / 互连 / DMA 归 C-B4 / C-B5） |

⇒ ⇒ **两线的微架构共享 `include/cpu/**`**；full 线只**新增**一个取指 fork
（`Rv32iFullPipeline` + `FullIfStage`，ADR-079 D1）⇒ ⇒ 共享件**一字不改**。

⚠️ **本线尚不是完整 SoC**（ADR-078 D8 的分批表）：
**b2**（核装配 + 两级顶层 + 产物面）已落地 · **S4c-2**（DMA boot）· **S4c-3**（full 互连 + L2/DRAM）**未做**。

## STRUCTURE

```
examples/riscv-full/
├── .rddf-line.yaml           # 产品线 marker（**唯一真相** · ADR-078 D8）
├── CMakeLists.txt            # `test_rv32i_full_core`（Catch2 · 进 CTest）
├── README.md                 # 分批表与现状（散文视图）
├── src/
│   └── rv32i_full_core_top.h # 核 IP 顶层（`Rv32iFullCoreTop` · **无 main**）
│                             #   I 侧 = ICacheSync → TcmAxiPortMux(m0) → TcmAxiSlave → DataTCM
│                             #   D 侧 = DCacheSync → TcmAxiSlave → DataTCM
│                             #   DMA 侧 = **核内 tie-off**（真实接入 = C-B4）
└── tests/
    └── test_rv32i_full_core.cpp  # 端到端取指 smoke（1 用例 / 7 断言）
```

## RUN

```bash
# ① 构建 + 跑核级判据（CTest）
cmake --build build --target test_rv32i_full_core -j$(nproc)
ctest --test-dir build -R test_rv32i_full_core --output-on-failure

# ② SoC 级产品单元（两级顶层 · 8 条手推判据）
build/examples/riscv-full-soc/tb_riscv_full_soc
#   ⇒ RESULT: checks=8 fails=0

# ③ RTL 产物面（扁平 / 层次化 · 发射入口 = TB 自身）
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --out out/flat --emit-hygiene
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --hierarchical --out out/hier --emit-hygiene
#   ⇒ 独立 TB = examples/riscv-full-soc/tb_riscv_full_soc.sv（手写 · 两形态共用）
#   ⇒ 期望源 = .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc
```

## 核 IP 的 **34 端口契约表**（产品端口面 · **本文件 = 单一真相源**）

> 这是「核 = 可替换 IP」的**唯一物证**，也是 full 线 S4c-2 / S4c-3（DMA boot / full 互连）
> 的**变更基线**。
> ⚠️ **归属**：本表描述的是**核**（`Rv32iFullCoreTop`）⇒ ⇒ 契约表住在**核的家**
> （本文件）⇒ ⇒ SoC 侧只**引用**它（`examples/riscv-full-soc/`）。
> ⇒ ⇒ **单一真相源 = 本表**（护栏 `scripts/verify_riscv_soc_core_ports.sh --line riscv-full`
> 的 V1/V2 从**本表**解析，并与 full 线 SoC 产物里的核 module 比对（V1 逐字逐序 ·
> V2 条数 **34** · V3 与 `verify_no_duplicate_rv32i_headers.sh` 的 **C6 逐线快照**三方闭环）。
> ⚠️ **端口名是产物名**（带实例路径前缀 `top_core_`）⇒ ⇒ 期望表由护栏从**本表**解析
> 并与产物比对。
> ⚠️ **核自有 32 条与 C6 的 per-line 快照逐字一致**（生成时已机械校验）⇒
> 改核端口会**同时**打红 C6 与本表 ⇒ 强制重算。

| # | 端口（产物名） | 方向 | 位宽 | 归属 |
|---|---|---|---|---|
| 1 | `default_clock` | INPUT | 1 | 框架 |
| 2 | `default_reset` | INPUT | 1 | 框架 |
| 3 | `top_core_ext_rst` | INPUT | 1 | 核自有 |
| 4 | `top_core_prog_we` | INPUT | 1 | 核自有 |
| 5 | `top_core_prog_addr` | INPUT | 32 | 核自有 |
| 6 | `top_core_prog_data` | INPUT | 32 | 核自有 |
| 7 | `top_core_axil_awready` | INPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 8 | `top_core_axil_wready` | INPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 9 | `top_core_axil_bresp` | INPUT | 2 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 10 | `top_core_axil_bvalid` | INPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 11 | `top_core_axil_arready` | INPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 12 | `top_core_axil_rdata` | INPUT | 32 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 13 | `top_core_axil_rresp` | INPUT | 2 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 14 | `top_core_axil_rvalid` | INPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 15 | `top_core_obs_instr_addr` | OUTPUT | 32 | 核自有 |
| 16 | `top_core_obs_data_addr` | OUTPUT | 32 | 核自有 |
| 17 | `top_core_obs_data_write_data` | OUTPUT | 32 | 核自有 |
| 18 | `top_core_obs_data_write_en` | OUTPUT | 1 | 核自有 |
| 19 | `top_core_obs_perf_cycles` | OUTPUT | 48 | 核自有 |
| 20 | `top_core_obs_perf_instructions` | OUTPUT | 48 | 核自有 |
| 21 | `top_core_obs_perf_branch_count` | OUTPUT | 32 | 核自有 |
| 22 | `top_core_obs_perf_branch_mispredict` | OUTPUT | 32 | 核自有 |
| 23 | `top_core_obs_perf_load_use_stalls` | OUTPUT | 32 | 核自有 |
| 24 | `top_core_obs_perf_control_stalls` | OUTPUT | 32 | 核自有 |
| 25 | `top_core_dbg_id_instr` | OUTPUT | 32 | 核自有 |
| 26 | `top_core_dbg_id_pc` | OUTPUT | 32 | 核自有 |
| 27 | `top_core_dbg_id_valid` | OUTPUT | 1 | 核自有 |
| 28 | `top_core_dbg_id_is_branch` | OUTPUT | 1 | 核自有 |
| 29 | `top_core_dbg_id_is_load` | OUTPUT | 1 | 核自有 |
| 30 | `top_core_dbg_id_is_store` | OUTPUT | 1 | 核自有 |
| 31 | `top_core_dbg_branch_taken` | OUTPUT | 1 | 核自有 |
| 32 | `top_core_dbg_wb_write_en` | OUTPUT | 1 | 核自有 |
| 33 | `top_core_dbg_wb_write_data` | OUTPUT | 32 | 核自有 |
| 34 | `top_core_dbg_wb_rd_addr` | OUTPUT | 5 | 核自有 |
| 35 | `top_core_dbg_exmem_alu_result` | OUTPUT | 32 | 核自有 |
| 36 | `top_core_dbg_exmem_imm` | OUTPUT | 32 | 核自有 |
| 37 | `top_core_dbg_exmem_rs2_data` | OUTPUT | 32 | 核自有 |
| 38 | `top_core_obs_data_rdata` | OUTPUT | 32 | 核自有 |
| 39 | `top_core_dbg_exmem_valid` | OUTPUT | 1 | 核自有 |
| 40 | `top_core_dbg_mem_valid_out` | OUTPUT | 1 | 核自有 |
| 41 | `top_core_dbg_load_use_detected` | OUTPUT | 1 | 核自有 |
| 42 | `top_core_dbg_illegal_reason` | OUTPUT | 2 | 核自有 |
| 43 | `top_core_axil_awaddr` | OUTPUT | 32 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 44 | `top_core_axil_awprot` | OUTPUT | 2 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 45 | `top_core_axil_awvalid` | OUTPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 46 | `top_core_axil_wdata` | OUTPUT | 32 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 47 | `top_core_axil_wstrb` | OUTPUT | 4 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 48 | `top_core_axil_wvalid` | OUTPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 49 | `top_core_axil_bready` | OUTPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 50 | `top_core_axil_araddr` | OUTPUT | 32 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 51 | `top_core_axil_arprot` | OUTPUT | 2 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 52 | `top_core_axil_arvalid` | OUTPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |
| 53 | `top_core_axil_rready` | OUTPUT | 1 | 核自有（MMIO 通道 · C-B4 C4 批） |

⇒ **53** = 框架 2（`default_clock` / `default_reset`）+ 核自有 **51**（**12 INPUT + 39 OUTPUT**）。
⚠️ **2026-12-02（C-B4 C4 批）**：34 → **53**（+19 根 AXI4-Lite 主口 = G-9 裁决在 full 线的落地）；
C5 批还会再 +16（mux `m1` 的 DMA 写通道引成核端口）⇒ 届时本表 53 → **69**。

## IP 集成契约（**复用方必读**）

> 上面的端口表管「**有哪些针脚**」；本节管「**用它们时的语义**」。
> ⇒ ⇒ 换 SoC / 接新宿主时 MUST 先读本节（**端口表不足以开工**）。

| 契约 | 内容 | 判据载体 |
|---|---|---|
| ⚠️ **本表的首列 MUST NOT 是纯数字**：护栏按 `^\| *[0-9]+ *\|` 识别**端口表**（V1/V2 的期望源）⇒ ⇒ 数字编号行会被误当成端口行。 |
| **端口面** | **34** = 框架 2 + 核自有 32（**4 IN + 28 OUT**）· 单一真相 = 上面的端口表 | `verify_riscv_soc_core_ports.sh --line riscv-full` V1/V2/V3 · C6 的 per-line 快照 |
| **复位** | `ext_rst` **高有效**（核内流水线 / D-L1 / mux / 从口**同极性**；mux 与从口用 `!ext_rst` ⇒ ⇒ **同窗口**，ADR-084 §2.2）；框架另有一条 `default_reset`（`ch_reg` INIT）⇒ ⇒ 装载固件期 MUST 保持 `ext_rst = 1`（否则计数器被装载污染） | 核级判据（`test_rv32i_full_core.cpp`）· SoC 级 8 条判据 |
| **固件装载** | `prog_we` / `prog_addr`（**字地址**）/ `prog_data` ⇒ ⇒ 写 **I-TCM**（`DataTCM` 的 AXI 侧写口）· 装载**优先**于 AXI 写（装载期从口被背压）⇒ ⇒ **固件 MUST 在 `ext_rst` 释放前装载完** | `examples/riscv-full-soc/tb_riscv_full_soc.sv`（C3「装载期两计数保持 0」） |
| **取指路径** | **AXI4-full**：I-L1（`ICacheSync`）→ 共口 mux（`TcmAxiPortMux`，m0 = 取指）→ `TcmAxiSlave`(I) → I-TCM · 地址 = **字节地址**（从口内部换算成 TCM 字地址）⇒ ⇒ **本层不做地址换算** | `test_rv32i_full_core.cpp`（端到端取指） |
| **无 MMIO** | D 侧**全部**访问走 D-L1 → D-TCM（**无 MMIO 窗口** ⇒ ⇒ 地址 0 的 `sw` **不**被分流）⇒ ⇒ 本线**不得**沿用 mini 的 `axil_mmio_master.h`（那是 mini 线的 example-only 头） | `design.md` §3b ③ |
| **无 DMA** | mux 的 m1（DMA 侧）**核内 tie-off**（恒无请求）⇒ ⇒ **未引成核端口**（零死端口）⇒ ⇒ 真实接入 = **C-B4** | `design.md` §3b ② · T2.5 |
| **事件语义** | `obs_data_write_en` = **store 提交事件**（单拍脉冲）· `dbg_wb_write_en` = **写回事件**（`rd != x0` 才计）⇒ ⇒ 计数 == 事件**次数**，不是时长 | SoC 级 C4 / C5（手推 `store_count == 1` / `writeback_count == 1`） |
| **观测盲区** | SoC 级**看不到**核的 `dbg_*` / `obs_*`（**不是**顶层端口 · ADR-072 D1）⇒ ⇒ SoC 级只能靠根自有的两个计数 ⇒ ⇒ 核级判据在本目录 | `examples/riscv-full-soc/`（根自有 7） |

## WHERE TO LOOK

| Task | Location |
|---|---|
| 核 IP 顶层（装配） | `src/rv32i_full_core_top.h` |
| 流水线 fork（取指侧） | `include/cpu/pipeline/rv32i_full_pipeline.h` · `include/cpu/pipeline/stages/full_if_stage.h` |
| 共口 mux（2:1 单事务串行） | `include/axi4/tcm_axi_port_mux.h`（ADR-084 D1/D2） |
| TCM 从口 | `include/axi4/tcm_axi_slave.h` |
| I-L1 / D-L1 | `include/cpu/cache/i_cache_sync.h` · `include/cpu/cache/d_cache_sync.h` |
| 核级判据 | `tests/test_rv32i_full_core.cpp` |
| SoC 级顶层 + 产物面 | `examples/riscv-full-soc/`（`src/rv32i_full_soc_top.h` · `tb_riscv_full_soc.cpp` · `tb_riscv_full_soc.sv`） |
| 期望源（RTL 侧） | `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` |
| 产品线 marker（唯一真相） | `.rddf-line.yaml`（本目录） |

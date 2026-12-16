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
| `riscv-full`（本目录） | **`examples/riscv-full`** | `examples/riscv-full-soc` | **AXI4-full 总线**（I-L1 → 共口 mux → **SoC 级 full 互连** → I-TCM 从口） | **有**（AXI4-Lite MMIO 段 + Lite 互联 **2×7** + DMA · C-B4；**full 互连 `AxiInterconnect4x4`** · C-B5a） |

⇒ ⇒ **两线的微架构共享 `include/cpu/**`**；full 线只**新增**一个取指 fork
（`Rv32iFullPipeline` + `FullIfStage`，ADR-079 D1）⇒ ⇒ 共享件**一字不改**。

⚠️ **本线仍不是完整 SoC**（ADR-078 D8 的分批表）：
**b2**（核装配 + 两级顶层 + 产物面）已落地 · **S4c-2**（DMA boot · C-B4）**已落地**
· **S4c-3 的 a 批**（**核纯化** + **SoC 级 AXI4-full 互连** `AxiInterconnect4x4` · C-B5a）**在飞**
⇒ ⇒ **仍缺 S4c-3 的 b 批**（**L2 + DRAM** + `AxiToAxiLite` 的剩余用途 · C-B5b）。

## STRUCTURE

```
examples/riscv-full/
├── .rddf-line.yaml           # 产品线 marker（**唯一真相** · ADR-078 D8）
├── CMakeLists.txt            # `test_rv32i_full_core`（Catch2 · 进 CTest）
├── README.md                 # 分批表与现状（散文视图）
├── src/
│   └── rv32i_full_core_top.h # 核 IP 顶层（`Rv32iFullCoreTop` · **无 main** · **零 TCM**）
│                             #   I 侧 = ICacheSync → TcmAxiPortMux(m0/m1) → `i_*` 核端口（29 根）
│                             #   D 侧 = DCacheSync → `d_*` 核端口（22 根 · write-through · 无 B）
│                             #   DMA 侧 = **核端口已引出**（16 根 DMA 写通道 · C-B4 C5 批）
│                             #   ⚠️ I/D-TCM **不在核内**（C-B5a a1 批 · 归 `examples/riscv-full-soc`）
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
# IP 级（`Rv32iFullCoreTop` · 117 端口 · 扁平 / 层次化）
build/examples/riscv-full/tb_rv32i_full_core --emit-rtl --out out/core-flat --emit-hygiene
build/examples/riscv-full/tb_rv32i_full_core --emit-rtl --hierarchical --out out/core-hier --emit-hygiene
# SoC 级（`Rv32iFullSocTop` · 9 端口 · 扁平 / 层次化）
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --out out/flat --emit-hygiene
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --hierarchical --out out/hier --emit-hygiene
#   ⇒ 独立 TB = examples/riscv-full-soc/tb_riscv_full_soc.sv（手写 · 两形态共用）
#   ⇒ 期望源 = .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc
```

## 核 IP 的 **117 端口契约表**（产品端口面 · **本文件 = 单一真相源**）

> 这是「核 = 可替换 IP」的**唯一物证**，也是 full 线 S4c-2 / S4c-3（DMA boot / full 互连）
> 的**变更基线**。
> ⚠️ **归属**：本表描述的是**核**（`Rv32iFullCoreTop`）⇒ ⇒ 契约表住在**核的家**
> （本文件）⇒ ⇒ SoC 侧只**引用**它（`examples/riscv-full-soc/`）。
> ⇒ ⇒ **单一真相源 = 本表**（护栏 `scripts/verify_riscv_soc_core_ports.sh --line riscv-full`
> 的 V1/V2 从**本表**解析，并与 full 线 SoC 产物里的核 module 比对（V1 逐字逐序 ·
> V2 条数 **117** · V3 与 `verify_no_duplicate_rv32i_headers.sh` 的 **C6 逐线快照**三方闭环）。
> ⚠️ **端口名是产物名**（带实例路径前缀 `top_core_`）⇒ ⇒ 期望表由护栏从**本表**解析
> 并与产物比对。
> ⚠️ **核自有 115 条与 C6 的 per-line 快照逐字一致**（生成时已机械校验）⇒
> 改核端口会**同时**打红 C6 与本表 ⇒ 强制重算。

| # | 端口（产物名） | 方向 | 位宽 | 归属 |
|---|---|---|---|---|
| 1 | `default_clock` | INPUT | 1 | 框架 |
| 2 | `default_reset` | INPUT | 1 | 框架 |
| 3 | `top_core_ext_rst` | INPUT | 1 | 核自有 |
| 4 | `top_core_axil_awready` | INPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 5 | `top_core_axil_wready` | INPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 6 | `top_core_axil_bresp` | INPUT | 2 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 7 | `top_core_axil_bvalid` | INPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 8 | `top_core_axil_arready` | INPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 9 | `top_core_axil_rdata` | INPUT | 32 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 10 | `top_core_axil_rresp` | INPUT | 2 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 11 | `top_core_axil_rvalid` | INPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 12 | `top_core_dma_aw_addr` | INPUT | 32 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 13 | `top_core_dma_aw_id` | INPUT | 4 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 14 | `top_core_dma_aw_len` | INPUT | 4 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 15 | `top_core_dma_aw_size` | INPUT | 3 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 16 | `top_core_dma_aw_burst` | INPUT | 2 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 17 | `top_core_dma_aw_valid` | INPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 18 | `top_core_dma_w_data` | INPUT | 32 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 19 | `top_core_dma_w_strb` | INPUT | 4 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 20 | `top_core_dma_w_last` | INPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 21 | `top_core_dma_w_valid` | INPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 22 | `top_core_dma_b_ready` | INPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 23 | `top_core_d_arready` | INPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 24 | `top_core_d_awready` | INPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 25 | `top_core_d_wready` | INPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 26 | `top_core_d_rdata` | INPUT | 32 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 27 | `top_core_d_rresp` | INPUT | 2 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 28 | `top_core_d_rlast` | INPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 29 | `top_core_d_rvalid` | INPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 30 | `top_core_i_awready` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 31 | `top_core_i_wready` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 32 | `top_core_i_bid` | INPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 33 | `top_core_i_bresp` | INPUT | 2 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 34 | `top_core_i_bvalid` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 35 | `top_core_i_arready` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 36 | `top_core_i_rdata` | INPUT | 32 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 37 | `top_core_i_rid` | INPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 38 | `top_core_i_rresp` | INPUT | 2 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 39 | `top_core_i_rlast` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 40 | `top_core_i_rvalid` | INPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 41 | `top_core_obs_instr_addr` | OUTPUT | 32 | 核自有 |
| 42 | `top_core_obs_data_addr` | OUTPUT | 32 | 核自有 |
| 43 | `top_core_obs_data_write_data` | OUTPUT | 32 | 核自有 |
| 44 | `top_core_obs_data_write_en` | OUTPUT | 1 | 核自有 |
| 45 | `top_core_obs_perf_cycles` | OUTPUT | 48 | 核自有 |
| 46 | `top_core_obs_perf_instructions` | OUTPUT | 48 | 核自有 |
| 47 | `top_core_obs_perf_branch_count` | OUTPUT | 32 | 核自有 |
| 48 | `top_core_obs_perf_branch_mispredict` | OUTPUT | 32 | 核自有 |
| 49 | `top_core_obs_perf_load_use_stalls` | OUTPUT | 32 | 核自有 |
| 50 | `top_core_obs_perf_control_stalls` | OUTPUT | 32 | 核自有 |
| 51 | `top_core_dbg_id_instr` | OUTPUT | 32 | 核自有 |
| 52 | `top_core_dbg_id_pc` | OUTPUT | 32 | 核自有 |
| 53 | `top_core_dbg_id_valid` | OUTPUT | 1 | 核自有 |
| 54 | `top_core_dbg_id_is_branch` | OUTPUT | 1 | 核自有 |
| 55 | `top_core_dbg_id_is_load` | OUTPUT | 1 | 核自有 |
| 56 | `top_core_dbg_id_is_store` | OUTPUT | 1 | 核自有 |
| 57 | `top_core_dbg_branch_taken` | OUTPUT | 1 | 核自有 |
| 58 | `top_core_dbg_wb_write_en` | OUTPUT | 1 | 核自有 |
| 59 | `top_core_dbg_wb_write_data` | OUTPUT | 32 | 核自有 |
| 60 | `top_core_dbg_wb_rd_addr` | OUTPUT | 5 | 核自有 |
| 61 | `top_core_dbg_exmem_alu_result` | OUTPUT | 32 | 核自有 |
| 62 | `top_core_dbg_exmem_imm` | OUTPUT | 32 | 核自有 |
| 63 | `top_core_dbg_exmem_rs2_data` | OUTPUT | 32 | 核自有 |
| 64 | `top_core_obs_data_rdata` | OUTPUT | 32 | 核自有 |
| 65 | `top_core_dbg_exmem_valid` | OUTPUT | 1 | 核自有 |
| 66 | `top_core_dbg_mem_valid_out` | OUTPUT | 1 | 核自有 |
| 67 | `top_core_dbg_load_use_detected` | OUTPUT | 1 | 核自有 |
| 68 | `top_core_dbg_illegal_reason` | OUTPUT | 2 | 核自有 |
| 69 | `top_core_axil_awaddr` | OUTPUT | 32 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 70 | `top_core_axil_awprot` | OUTPUT | 2 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 71 | `top_core_axil_awvalid` | OUTPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 72 | `top_core_axil_wdata` | OUTPUT | 32 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 73 | `top_core_axil_wstrb` | OUTPUT | 4 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 74 | `top_core_axil_wvalid` | OUTPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 75 | `top_core_axil_bready` | OUTPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 76 | `top_core_axil_araddr` | OUTPUT | 32 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 77 | `top_core_axil_arprot` | OUTPUT | 2 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 78 | `top_core_axil_arvalid` | OUTPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 79 | `top_core_axil_rready` | OUTPUT | 1 | 核自有（MMIO 主口 · C-B4 C4 批） |
| 80 | `top_core_dma_aw_ready` | OUTPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 81 | `top_core_dma_w_ready` | OUTPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 82 | `top_core_dma_b_id` | OUTPUT | 4 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 83 | `top_core_dma_b_resp` | OUTPUT | 2 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 84 | `top_core_dma_b_valid` | OUTPUT | 1 | 核自有（DMA 写通道 · C-B4 C5 批） |
| 85 | `top_core_d_araddr` | OUTPUT | 32 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 86 | `top_core_d_arlen` | OUTPUT | 4 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 87 | `top_core_d_arsize` | OUTPUT | 3 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 88 | `top_core_d_arburst` | OUTPUT | 2 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 89 | `top_core_d_arvalid` | OUTPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 90 | `top_core_d_awaddr` | OUTPUT | 32 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 91 | `top_core_d_awlen` | OUTPUT | 4 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 92 | `top_core_d_awsize` | OUTPUT | 3 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 93 | `top_core_d_awburst` | OUTPUT | 2 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 94 | `top_core_d_awvalid` | OUTPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 95 | `top_core_d_wdata` | OUTPUT | 32 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 96 | `top_core_d_wstrb` | OUTPUT | 4 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 97 | `top_core_d_wlast` | OUTPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 98 | `top_core_d_wvalid` | OUTPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 99 | `top_core_d_rready` | OUTPUT | 1 | 核自有（D 侧 AXI4-full 主口 · C-B5a a1 批） |
| 100 | `top_core_i_awaddr` | OUTPUT | 32 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 101 | `top_core_i_awid` | OUTPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 102 | `top_core_i_awlen` | OUTPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 103 | `top_core_i_awsize` | OUTPUT | 3 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 104 | `top_core_i_awburst` | OUTPUT | 2 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 105 | `top_core_i_awvalid` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 106 | `top_core_i_wdata` | OUTPUT | 32 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 107 | `top_core_i_wstrb` | OUTPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 108 | `top_core_i_wlast` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 109 | `top_core_i_wvalid` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 110 | `top_core_i_bready` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 111 | `top_core_i_araddr` | OUTPUT | 32 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 112 | `top_core_i_arid` | OUTPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 113 | `top_core_i_arlen` | OUTPUT | 4 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 114 | `top_core_i_arsize` | OUTPUT | 3 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 115 | `top_core_i_arburst` | OUTPUT | 2 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 116 | `top_core_i_arvalid` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |
| 117 | `top_core_i_rready` | OUTPUT | 1 | 核自有（I 侧 AXI4-full 主口 · C-B5a a1 批） |

⇒ **117** = 框架 2（`default_clock` / `default_reset`）+ 核自有 **115**（**38 INPUT + 77 OUTPUT**）。
⚠️ **2026-12-02（C-B4 C4 批）**：34 → **53**（+19 根 AXI4-Lite 主口 = G-9 裁决在 full 线的落地）；
⚠️ **2026-12-02（C-B4 C5 批）**：53 → **69**（+16 根 DMA 写通道 = 共口 mux 的 `m1` 面 AW/W/B 引成核端口 ⇒ ⇒ DMA 的**读**源不指向 I-TCM（ADR-084 Q0）⇒ ⇒ m1 的 AR/R 面仍核内 tie-off）。
⚠️ **2026-12-02（C-B5a a1 批 · 用户裁决「完整核纯化」）**：69 → **117** ——
**核零 TCM**（I-TCM / D-TCM 移出到 SoC 级）⇒ ⇒ 端口面重算：
`-3`（`prog_we` / `prog_addr` / `prog_data` 随装载口归 SoC 根）+ **+22**（D 侧 AXI4-full 主口 = D-L1 的 AXI4 面：AR 6 + R 5 + AW 6 + W 5 · **无 ID / 无 B** 因 D-L1 是 write-through）+ **+29**（I 侧 AXI4-full 主口 = 共口 mux 的 `s` 面：AW 7 + W 5 + B 4 + AR 7 + R 6 · **有 ID**）= 69 − 3 + 22 + 29 = **117**。
⚠️ 归**核自有**的 115 条里，`d_*` / `i_*` 两组**是本批新增**；`itcm` / `dtcm` / `islave` / `dslave` 四个子件**已从核内删除**（它们的端口不入核端口面）。

## IP 集成契约（**复用方必读**）

> 上面的端口表管「**有哪些针脚**」；本节管「**用它们时的语义**」。
> ⇒ ⇒ 换 SoC / 接新宿主时 MUST 先读本节（**端口表不足以开工**）。

| 契约 | 内容 | 判据载体 |
|---|---|---|
| ⚠️ **本表的首列 MUST NOT 是纯数字**：护栏按 `^\| *[0-9]+ *\|` 识别**端口表**（V1/V2 的期望源）⇒ ⇒ 数字编号行会被误当成端口行。 |
| **端口面** | **117** = 框架 2 + 核自有 115（**38 IN + 77 OUT**）· 单一真相 = 上面的端口表 | `verify_riscv_soc_core_ports.sh --line riscv-full` V1/V2/V3 · C6 的 per-line 快照 |
| **复位** | `ext_rst` **高有效**（核内流水线 / D-L1 / mux / 从口**同极性**；mux 与从口用 `!ext_rst` ⇒ ⇒ **同窗口**，ADR-084 §2.2）；框架另有一条 `default_reset`（`ch_reg` INIT）⇒ ⇒ 装载固件期 MUST 保持 `ext_rst = 1`（否则计数器被装载污染） | 核级判据（`test_rv32i_full_core.cpp`）· SoC 级 8 条判据 |
| **固件装载**（C-B5a a1 批迁移） | `prog_we` / `prog_addr`（**字地址**）/ `prog_data` 现在是 **SoC 根**端口（核**不再有**装载口）⇒ ⇒ 写 **SoC 级 I-TCM**（`TcmAxiSlave` 的 TCM 面）· 装载**优先**于 AXI 写（**由 SoC 侧的写口 mux 表达** ⇒ 装载期到达的 AXI 写被屏蔽；从口的 TCM 侧**没有** backpressure 输入 —— 从不被读取的 `tcm_ready` 已于 2026-12-03 · C-B8 c2 移除）⇒ ⇒ **固件 MUST 在 `ext_rst` 释放前装载完** | `examples/riscv-full-soc/tb_riscv_full_soc.sv`（C3「装载期两计数保持 0」） |
| **取指路径**（C-B5a a1 批） | **AXI4-full**：I-L1（`ICacheSync`）→ 共口 mux（`TcmAxiPortMux`，m0 = 取指 / m1 = DMA 写）→ **`i_*` 核端口（29 根 · 有 ID）** → **SoC 级 full 互连**（m1 → `s0`）→ `TcmAxiSlave`(I) → I-TCM · 地址 = **字节地址**（互连按**全局地址**选窗口 ⇒ ⇒ 取指地址 MUST 落在 `kItcm` 段内） | `test_rv32i_full_core.cpp`（端到端取指 · 经 `full_core_harness.h`） |
| **D 侧数据通道**（C-B5a a1 批新增） | **AXI4-full**：D-L1（`DCacheSync` · **write-through**）→ **`d_*` 核端口（22 根 · 无 ID / 无 B）** → **SoC 级 full 互连**（m0 → `s1`）→ `TcmAxiSlave`(D) → D-TCM · ⚠️ 互连 m0 的 `bready` MUST tie 1（D-L1 不等写响应 · 否则从口的写响应永不被消费 ⇒ 写通道挂死） | `test_rv32i_full_core.cpp` · `test_full_mmio.cpp`（D-TCM 写/读回路） |
| **MMIO 通道**（C-B4 C4 批） | 核有 **19 根 `axil_*` 主口**（`axil_aw*` / `axil_w*` / `axil_b*` / `axil_ar*` / `axil_r*`）⇒ ⇒ 核内 **pre-cache 分流**（**MMIO 段不进 D-L1** ⇒ ⇒ MMIO store **不**污染 D-TCM）⇒ ⇒ 本线**仍不得**沿用 mini 的 `axil_mmio_master.h`（那是 mini 线的 example-only 头） | `examples/riscv-full/tests/test_full_mmio.cpp`（14 断言） |
| **DMA 通道**（C-B4 C5 批） | 共口 mux 的 **m1 面 AW/W/B 引成 16 根核端口**（`dma_aw*` / `dma_w*` / `dma_b_*`）⇒ ⇒ **m1 的 AR/R 面仍核内 tie-off**（DMA 的**读**源不指向 I-TCM · ADR-084 Q0）⇒ ⇒ DMA 的**读**通道走 SoC 侧（源记忆体 → `AxiDma` → I-TCM 从口） | `examples/riscv-full-soc/tests/test_dma_boot.cpp`（11 断言 · 端到端 boot 闭环） |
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

## stream-bus IP 级第二形态（`examples/stream-full-core/` · ADR-090）

> 同一条 full 产品线的 **stream-bus 装配形态**（IP 级第二形态 · 归本线 `members`）：
> `StreamFullCoreTop` = 原样 `Rv32iFullCoreTop`（117 口零改动）+ 内部 I/D-TCM +
> 薄 wrapper `StreamFullCoreIc`（`EngineMS<2,2,...>` · M={m0=D腿,m1=I腿} → S={s0=I-TCM,s1=D-TCM}）。
> 根端口面 = **69**（自有 67 = 23 输入 / 44 输出 + 框架 2）；**不是** 117 口 drop-in
> （旧 117 口核产品与 `tb_rv32i_full_core` 并存零改动）。

```bash
# 判据（唯一 Catch2 源：S1 + T1–T10 · A1–A4 · T10 = DMA 跨 TCM 窗边界 burst）
cmake --build build --target test_stream_full_core -j$(nproc)
ctest --test-dir build -R test_stream_full_core --output-on-failure

# 默认验证 / 扁平产物 / 层次化产物（发射入口 = TB 自身 · 无 --firmware-init）
build/examples/stream-full-core/tb_stream_full_core
build/examples/stream-full-core/tb_stream_full_core --emit-rtl --out out/sfc-flat --emit-hygiene
build/examples/stream-full-core/tb_stream_full_core --emit-rtl --hierarchical --out out/sfc-hier --emit-hygiene
#   ⇒ RESULT: checks=12 fails=0（C++）/ checks=17 fails=0（独立手写 SV TB · 两形态共用）
```

- **`prog_addr` = 字索引**（低 `kTcmAddrWidth` 位 · 高位截断回绕）—— **不是** SoC 级的绝对字节地址；
  装载期 `ext_rst=1`（`prog_*` 写内部 I-TCM · 优先于 AXI 写 · 不写 D-TCM）。
- **静态输入边界**：IP 级无 MMIO 从设备 ⇒ 集成方 MUST 把 `axil_*` 8 输入 tie 0 且程序 MUST NOT 访问 MMIO；
  无 DMA 时 `dma_*` 11 输入 tie 0。DMA 写路径经核内共口 mux（`rst_n = !ext_rst`）⇒ 仅 `ext_rst=0` 期间可用。
- **窗表** `{kItcm,kDtcm}`（2 窗）⇒ 表外地址经引擎 ERR 得 **DECERR**；取指未映射按 ADR-071 v1.3 陷入。
- 判据 = `tests/test_stream_full_core.cpp` · 期望源 = `.rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core` ·
  设计 §9 + ADR-090。

## stream-bus SoC 级第一形态（`examples/stream-full-soc/` · ADR-088）

> 同一 full 线的 stream-bus **SoC 级第一形态**（归本线 `members`）：`StreamFullSocTop`（根端口 **9** ·
> `line_id=3` · `EngineMS<3,4,...>` · 4 窗 `{kItcm,kDtcm,kDram,kDma}` · MMIO 入引擎 · `kReserved` 不进表 ⇒ DECERR）。
> 判据/发射入口 = `examples/stream-full-soc/{tb_stream_full_soc.cpp,tb_stream_full_soc.sv}`（三模式 · 根端口 9）
> + `tests/{test_stream_full_diff,test_stream_full_decerr,test_stream_full_trap,test_stream_ic_reset}.cpp`；
> 设计 = `docs/architecture/stream-bus-product-line-design.md` §1/§2/§6。

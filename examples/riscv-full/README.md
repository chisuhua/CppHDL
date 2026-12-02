# `examples/riscv-full/` —— **full 产品线**（IP 级目录 · ADR-078）

> ⚠️ **本目录已不是「空壳」**：S4c-0 的抽象 + S4c-1 的取指 fork + **b2 的核装配**
> （change `rv32i-full-soc-assembly-2026-12` · C-B3 · C1–C5 已落地）⇒ ⇒
> **本目录 = 该线的 IP 级（核复合体）**。
>
> **ADR-078**（`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` · Accepted）
> 把平台形态裁为**双产品线**：
>
> | 产品线 | 成员目录（IP 级 / SoC 级） | 状态 |
> |---|---|---|
> | `riscv-mini` | `examples/riscv-mini` / `examples/riscv-soc` | **冻结保留**（旧名不改 · ADR-078 D1） |
> | `riscv-full` | **`examples/riscv-full`（本目录）** / `examples/riscv-full-soc` | **S4c-0 起**逐批填入（核 + SoC 顶层已就位） |
>
> **分批表（唯一权威）= ADR-078 的 D8**：
>
> | 批 | 内容 |
> |---|---|
> | **S4c-0** | 产品线抽象（marker + 元护栏 + 护栏参数化）+ **本线的空壳** |
> | S4c-1 | 取指接口 **fork**（D14）+ `i_cache_sync.h` 两处升级（burst fill + 读选 lane · D7）+ I-L1 接入 ⇒ ⇒ **本目录的核在此建立** |
> **b2**（C-B3） | **核装配**（I-L1 → 共口 mux → `TcmAxiSlave` → I/D-TCM）+ **两级顶层** + **产物面**（扁平 / 层次化 RTL + 独立 Verilog TB） |
> | S4c-2 | `AxiDmaLiteRegs` + DMA boot 闭环（C-B4） |
> | S4c-3 | full 互连（`AxiInterconnect4x4` + `AxiToAxiLite`）+ L2 / DRAM（C-B5）—— **a 批**（核纯化 + 互连）在飞 · **b 批**（L2 / DRAM）未建 |

## 本目录的 marker

`examples/riscv-full/.rddf-line.yaml` 是**该产品线的唯一真相**（标识 / 成员目录 / 关联 ADR /
关联 capability）⇒ ⇒ 中央登记面（`.rddf/checks/product-lines.md`）是**从它派生**的派生物。

⚠️ **改产品线的任何身份信息 MUST 改 marker**（不是改派生物）⇒ ⇒
`scripts/gen_product_lines.py --check` 会检出陈旧 ⇒ ⇒ 元护栏 C1 报红。

## 现在的状态

- **IP 级（本目录）** = `src/rv32i_full_core_top.h`（`Rv32iFullCoreTop` · **零 TCM**）
  ⇒ ⇒ 流水线 fork（`Rv32iFullPipeline`）+ `ICacheSync` + **共口 mux**（`TcmAxiPortMux` ·
  ADR-084 D1 = B）+ `DCacheSync` + **两条 AXI4-full 主口**（`i_*` 29 根 / `d_*` 22 根）；
  ⚠️ **I/D-TCM 已移出**（C-B5a a1 批 · 归 `examples/riscv-full-soc`）；
  判据 = `tests/test_rv32i_full_core.cpp` 等三条（经 `tests/full_core_harness.h` 的最小装配）。
- **SoC 级**（`examples/riscv-full-soc/`）= `src/rv32i_full_soc_top.h`（`Rv32iFullSocTop`）
  ⇒ ⇒ 根端口面 **9**（框架 2 + 根自有 7）+ 产物面（`tb_riscv_full_soc` 发扁平 / 层次化 RTL
  + 独立 TB `tb_riscv_full_soc.sv` · 8 条手推判据）
  + **SoC 级 I/D-TCM**（`TcmAxiSlave` + 内联 `ch_mem`）+ **full 互连 `AxiInterconnect4x4`**
  （m0 = 核 D 侧 · m1 = 核 I 侧 · s0 = I-TCM · s1 = D-TCM · s2/s3 = b 批预留）。
- ✅ **已有**（C-B4）：**AXI4-Lite MMIO 段**（核 **19 根 `axil_*` 主口** + pre-cache 旁路 ⇒ MMIO 不进 D-L1）
  + **Lite 互联 2×7**（`AxiLiteCrossbar`）+ **DMA**（`AxiDmaLiteRegs` + `AxiDma` ⇒ **boot 闭环**：
  MMIO 配置 → DMA 把镜像搬进 I-TCM → 核跳转后执行 ⇒ `test_dma_boot` 11 断言）
  ⇒ ⇒ **仍缺**：**L2 / DRAM**（+ `AxiToAxiLite` 的剩余用途）
  ⇒ ⇒ **本线仍不是完整 SoC**（**C-B5b / S4c-3 的 b 批**待做；a 批的核纯化 + full 互连已落地）。

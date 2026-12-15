# `examples/riscv-full/` —— **riscv-full 产品线 · IP 级**（RV32I full-line 核复合体）

> 本目录是 `riscv-full` 产品线的 **IP 级**（核复合体）。
> 兄弟目录 `examples/riscv-full-soc/` = 同一线的 **SoC 级**（两级顶层 · `ADR-077 D1`）。
> 产品线的唯一真相 = `.rddf-line.yaml`（marker）；本文件是面向使用者的散文视图，
> 端口契约与集成语义的**权威**见 `AGENTS.md`（含 **117 端口契约表**）。

## 这是什么

`riscv-full` 是与 `riscv-mini` **并列的第二条产品线**（`ADR-078 D1`）：

| 产品线 | IP 级（核） | SoC 级 | 取指路径 |
|---|---|---|---|
| `riscv-mini` | `examples/riscv-mini` | `examples/riscv-soc` | **TCM 直连** |
| `riscv-full` | **`examples/riscv-full`（本目录）** | `examples/riscv-full-soc` | **AXI4-full 总线** |

两条线**共享** `include/cpu/**` 的微架构；full 线只**新增**一个取指 fork
（`Rv32iFullPipeline` + `FullIfStage` · `ADR-079 D1`）⇒ 共享件一字不改。

本目录的核（`Rv32iFullCoreTop`）是 **IP 级**：流水线 + I-L1 + 共口 mux + D-L1 +
MMIO 主口，**零 TCM**（I/D-TCM 归 SoC 级，用户裁决 2026-12-02「完整核纯化」）。

> **ADR-078**（`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` · Accepted）
> 把平台形态裁为双产品线并给出分批表（D8）；本线按批逐步填满。

## 模块拓扑（IP 级 · 核复合体）

```
                ┌──────────────────────────── Rv32iFullCoreTop ──────────────────────────────────┐
                │                                                                                │
  I 侧（取指 · AXI4-full 读）                                                                    │
  ┌──────────────────────────────────────────────────────────────────────────────────────────┐   │
  │ Rv32iFullPipeline ──instr_addr──► ICacheSync(I-L1) ──AR/R──► TcmAxiPortMux.m0 (只读)     │   │
  │      ▲   └─── instr_data / instr_ready ◄── ICacheSync.data/ready                         │   │
  │                                                             mux(2:1 单事务串行)          │   │
  │ dma_* (16: AW/W/B) ───────────────────────────────► TcmAxiPortMux.m1 (DMA 写·AR/R tie)   │   │
  │                                                             s 面 ──► 核端口 i_* (29,有ID)────┼──► SoC full 互连 m1 → s0 → I-TCM
  └──────────────────────────────────────────────────────────────────────────────────────────┘   │
                │                                                                                │
  D 侧（数据 · 按地址 addr_in_mmio 分流）                                                        │
  ┌─────────────────────────────────────────────────────────────────────────────────────────┐    │
  │ pipeline.data_addr / data_req / data_write_data / data_strbe                            │    │
  │    ├─ addr ∉ MMIO 段 ─► DCacheSync(D-L1 · write-through) ─AW/W/AR/R─► d_* (22,无ID/无B)─┼────┼──► SoC full 互连 m0 → s1 → D-TCM
  │    └─ addr ∈ MMIO 段 ─► AxilMmioMaster ─────────────────────AXI4-Lite─► axil_* (19)─────┼────┼──► SoC Lite 互联 → 外设
  │ 回流水线: data_read_data ◄─ select(rd_path_mmio, mmio.prdata, dcache.rdata)             │    │
  │           data_ready     ◄─ (!req) | select(addr_in_mmio, mmio.ready, dcache.ready)     │    │
  └─────────────────────────────────────────────────────────────────────────────────────────┘    │
                │                                                                                │
  观测 obs_* (11) / 诊断 dbg_* (17)  ◄── 由 pipeline 引出 ──────────────────────────────────────────► 核级判据
  复位: pipeline.rst = ext_rst · mux.rst_n = !ext_rst · mmio_master.rst = ext_rst                │
                └────────────────────────────────────────────────────────────────────────────────┘
```

关键结构性质：

- **I 侧（取指）**：`Rv32iFullPipeline.instr_addr` → `ICacheSync`（I-L1，`req = !ext_rst` 门控）
  → 共口 mux 的 **m0**（只读 AR/R）→ mux 的 **s** 面 → **核端口 `i_*`**；
  `ICacheSync.data/ready` 回送 `pipeline.instr_data/instr_ready`（**双向环路**）。
  取指走 **AXI4-full 读通道**（16 B line，4 beat × 4 B，**字节地址**）。
  mux 的 **m1** 接 **DMA 写通道 `dma_*`**（AW/W/B），m1 的 AR/R 面 **tie-off**（DMA 读源不指向 I-TCM）。
- **D 侧（数据 · 按地址分流）**：pipeline 的 `data_addr/data_req/data_write_data/data_strbe`
  按 `addr_in_mmio`（∈ `kMmioBase..+kMmioBytes`）分流：
  · **∉ MMIO 段** → `DCacheSync`（**write-through**）→ **核端口 `d_*`**（无 ID、无 B）；
  · **∈ MMIO 段** → `AxilMmioMaster` → **核端口 `axil_*`**（19 根 AXI4-Lite）。
  读数据/就绪经 `select` 回流水线（`data_read_data` / `data_ready`）。
  D-L1 的 AXI4 面**无 ID、无 B 通道** ⇒ SoC 侧 MUST 把互连 m0 面的 `bready` **tie 1**
  （否则从口的写响应永不被消费 ⇒ 写通道挂死）。
- **MMIO 旁路**：MMIO 请求 (`data_req & addr_in_mmio`) **不进 D-L1**（pre-cache 旁路），
  段边界派生自 `include/cpu/riscv/rv32i_mem_map.h`。
- **固件装载**：`prog_we/prog_addr/prog_data` **不在核内**（随 TCM 归 SoC 根）；
  核端口面**没有**这三根 ⇒ 固件 MUST 在 `ext_rst` 释放前装载完（与 mini 同约束）。

### 核端口面分解（117 = 框架 2 + 核自有 115）

| 组 | 根数 | 说明 |
|---|---:|---|
| 框架 | 2 | `default_clock` / `default_reset` |
| `ext_rst` | 1 | 核自有复位 · **高有效**（与 mini 同极性） |
| `obs_*` | 11 | 观测（指令/数据地址、写事件、性能计数、`obs_data_rdata`） |
| `dbg_*` | 17 | 诊断（ID/EX-MEM/WB 级、分支、非法原因等） |
| `axil_*` | 19 | AXI4-Lite MMIO 主口 |
| `dma_*` | 16 | DMA 写通道（mux m1 的 AW/W/B） |
| `d_*` | 22 | D 侧 AXI4-full 主口（无 ID / 无 B） |
| `i_*` | 29 | I 侧 AXI4-full 主口（含 4 位 ID · 共口 mux 的 s 面） |

> 完整的 **117 行端口契约表**（逐行方向 / 位宽 / 归属）以 `AGENTS.md` 为单一真相源，
> 由 `scripts/verify_riscv_soc_core_ports.sh --line riscv-full` 解析校验。改核端口前必读。

### SoC 级接线（`examples/riscv-full-soc/` · 简图）

```
SoC 根 (9 根端口) ─┬─ 核 Rv32iFullCoreTop
                   ├─ full 互连 AxiInterconnect4x4
                   │    m0 = 核 D 侧 → s1 = D-TCM
                   │    m1 = 核 I 侧 → s0 = I-TCM
                   │    (s2/s3 = b 批预留)
                   ├─ SoC 级 I/D-TCM: TcmAxiSlave + 内联 ch_mem
                   └─ 2×7 AXI4-Lite 互联 + DMA(AxiDma + AxiDmaLiteRegs) + L2/DRAM
```

> SoC 级端口面、DMA boot 闭环、L2/DRAM 判据等详情见 `examples/riscv-full-soc/README.md`。

## 目录结构

```
examples/riscv-full/
├── .rddf-line.yaml                    # 产品线 marker（唯一真相 · ADR-078 D8）
├── src/
│   └── rv32i_full_core_top.h          # 核 IP 顶层（Rv32iFullCoreTop · 无 main · 零 TCM）
├── tb_rv32i_full_core.cpp             # IP 级产品 TB（验证 + RTL 发射入口）
├── tb_rv32i_full_core.sv              # IP 级独立 Verilog TB（手写 · 两形态共用）
├── tests/
│   ├── full_core_harness.h            # 核级判据的最小装配（核 + SoC 级 I/D-TCM + ch_mem）
│   ├── test_rv32i_full_core.cpp       # 端到端取指 smoke
│   ├── test_full_line_fetch_divergence.cpp  # 两线取指时序分叉的可观测性
│   └── test_full_mmio.cpp             # 核级 MMIO 通道（主口 + 读回 + 旁路）
├── CMakeLists.txt
├── README.md                          # 本文件
└── AGENTS.md                          # 权威：117 端口契约表 / IP 集成契约
```

## 构建与运行

```bash
# 构建核级判据 / IP 级 RTL 产品
cmake --build build --target test_rv32i_full_core tb_rv32i_full_core -j$(nproc)

# ① 核级判据（CTest）
ctest --test-dir build -R 'test_rv32i_full_core|test_full_line_fetch_divergence|test_full_mmio' --output-on-failure

# ①' IP 级 RTL 产品单元（`Rv32iFullCoreTop` · 零 TCM · 117 端口 · 扁平 / 层次化）
#    · 默认 = 验证模式（解释器路径 · 7 条手推判据 ⇒ `RESULT: checks=7 fails=0`）
#    · `--emit-rtl [--hierarchical]` = 发射入口（TB 自身）· 独立 SV TB = `tb_rv32i_full_core.sv`
build/examples/riscv-full/tb_rv32i_full_core
build/examples/riscv-full/tb_rv32i_full_core --emit-rtl --out out/core-flat --emit-hygiene
build/examples/riscv-full/tb_rv32i_full_core --emit-rtl --hierarchical --out out/core-hier --emit-hygiene

# ② SoC 级产品单元（在两级的上面一层 · 8 条手推判据）
cmake --build build --target tb_riscv_full_soc -j$(nproc)
build/examples/riscv-full-soc/tb_riscv_full_soc
#   ⇒ RESULT: checks=8 fails=0

# ③ RTL 产物面（扁平 / 层次化 · 发射入口 = SoC 级 TB 自身）
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --out out/flat --emit-hygiene
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --hierarchical --out out/hier --emit-hygiene
#   独立 TB = examples/riscv-full-soc/tb_riscv_full_soc.sv（手写 · 两形态共用）
#   期望源 = .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc
```

> ⚠️ 改了 `src/**` 或 `include/**` 后，跑 `ctest` 前 MUST **全量重建**
> （`ctest` 不会自动重编 ⇒ 只重建被点名 target 时其余跑旧二进制 ⇒ 假绿）。

## 测试集（本目录三条 Catch2 · 进 CTest）

| Target | 判据 | 为什么需要 |
|---|---|---|
| `test_rv32i_full_core` | 端到端取指 smoke：装载固件 → 释放复位 → 取指链路真的通 | 核顶层的最小消费者（ZERO-DEBT「no orphan」）；覆盖 full 线与 mini 的**唯一结构性差异**链路（FullIfStage → I-L1 → mux → I 从口 → I-TCM） |
| `test_full_line_fetch_divergence` | 存在某拍 mini 的 `dbg_id_valid == 1` 而 full 的 == 0 | 证明两线取指时序**真的分叉**（`ADR-078 R3`：不声称等价）；若分叉不可观测，共享件改动会同时改两线 ⇒ 漂移看不见 |
| `test_full_mmio` | 核级 AXI4-Lite 主口工作 + 读数据回路 + MMIO **不进** D-L1（反向：D-TCM 字 0 仍为 0） | MMIO 旁路若缺失，MMIO store 会被 D-TCM 别名污染（实测会红） |

> 核级判据经 `tests/full_core_harness.h` 的**最小装配**跑（核 + SoC 级 I/D-TCM 从口 +
> `ch_mem`；不含 Lite 互联 / DMA / 源内存）。三者均为**解释器路径**，不是双后端。
> 双后端 parity 在 SoC 级（`examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp`）。

### 测试拓扑：`full_core_harness.h`（核级最小装配）

核（`Rv32iFullCoreTop`）**零 TCM** ⇒ 核级判据必须自带一层 TCM 装配才能跑。
`FullCoreHarness` 就是这层 **test-only** 装配（**不是** SoC 顶层，也不进产品产物）：

```
  ch::ch_device<full_test::FullCoreHarness>  +  Simulator
  ┌───────────────────────── FullCoreHarness（test-only 最小装配）───────────────────────────┐
  │ ch_in:  ext_rst · prog_we / prog_addr / prog_data                                        │
  │                                                                                          │
  │   Rv32iFullCoreTop  "core"                                                               │
  │     pipeline → I-L1 → 共口 mux ──► i_*  (29 根, 含 ID)                                   │
  │     D-L1 (write-through)        ──► d_*  (22 根, 无 ID / 无 B)                           │
  │     AxilMmioMaster             ──► axil_* (19 根)  ──────────────► TB 的 AXI4-Lite 从设备│
  │        │ i_*                │ d_*                                                        │
  │        ▼                    ▼                                                            │
  │   TcmAxiSlave "islave"   TcmAxiSlave "dslave"   (dslave.bready = 1 : D-L1 无 B 通道)     │
  │        │  ◄─ prog_* 装载      │                                                          │
  │        ▼   (优先于 AXI 写·    ▼                                                          │
  │   ch_mem "itcm" (I-TCM)  ch_mem "dtcm" (D-TCM)   ← SoC 级 TCM（核外）                    │
  │                                                                                          │
  │   obs_* / dbg_*（10 根透出） ─────────────────────────────────────► TB 观测（核级判据）  │
  └──────────────────────────────────────────────────────────────────────────────────────────┘
```

要点：

- 核的 `i_*` / `d_*` 直接接 **SoC 级 I/D-TCM 从口**（`TcmAxiSlave` + 内联 `ch_mem`），
  **不经互连**（核级判据只看核，不需要路由）；与 SoC 顶层的 TCM 装配**同构**。
- `prog_*` 装载写 **I-TCM**（由写口 mux 表达，**优先**于 AXI 写；字节写 = 读-改-写）。
- `axil_*` 19 根**直出**到 TB 的 AXI4-Lite 从设备（SoC 里它接 Lite 互联）。
- `obs_*` / `dbg_*` 透出（SoC 级是观测盲区 · `ADR-072 D1`）⇒ 核级判据在此落地。
- `test_full_line_fetch_divergence` 还会把 **mini 的 `Rv32iCoreTop`** 一并装上做
  取指时序对比（两核并排，判 `dbg_id_valid` 分叉）。

## 集成契约要点（复用方必读 · 详见 `AGENTS.md`）

| 契约 | 内容 |
|---|---|
| **复位** | `ext_rst` **高有效**（核内流水线 / D-L1 / mux / 从口同极性）；装载固件期 MUST 保持 `ext_rst=1` |
| **取指路径** | AXI4-full：I-L1 → 共口 mux(m0) → `i_*` → SoC 互连(m1→s0) → I-TCM；地址 = **字节地址**（落在 `kItcm` 段内） |
| **D 侧** | AXI4-full：D-L1（write-through）→ `d_*` → SoC 互连(m0→s1) → D-TCM；互连 `bready` MUST tie 1 |
| **MMIO** | 核 **19 根 `axil_*`** 主口 + pre-cache 分流 ⇒ MMIO store **不**进 D-L1、不污染 D-TCM |
| **DMA** | 共口 mux m1 的 AW/W/B 引成 16 根核端口；m1 的 AR/R 核内 tie-off（DMA 读源在 SoC 侧） |
| **事件语义** | `obs_data_write_en` = store 提交事件（单拍脉冲）；`dbg_wb_write_en` = 写回事件（`rd!=x0` 才计） |
| **观测盲区** | SoC 根**看不到**核 `dbg_*` / `obs_*`（非顶层端口 · `ADR-072 D1`）⇒ 核级判据只能在本目录 |

## 现在的状态 / 分批进度

分批表（唯一权威 = `ADR-078 D8`）：

| 批 | 内容 | 状态 |
|---|---|---|
| **S4c-0** | 产品线抽象（marker + 元护栏 + 护栏参数化）+ 本线空壳 | 已完成 |
| **S4c-1** | 取指接口 fork（D14）+ I-L1 接入 | 已完成（本目录的核在此建立） |
| **b2（C-B3）** | 核装配 + 两级顶层 + 产物面（扁平/层次化 RTL + 独立 Verilog TB） | C1–C5 已落地 |
| **S4c-2** | `AxiDmaLiteRegs` + DMA boot 闭环（C-B4） | 已落地（`test_dma_boot`） |
| **S4c-3 a 批** | 核纯化（零 TCM）+ full 互连 `AxiInterconnect4x4`（C-B5a） | 已落地 |
| **S4c-3 b 批** | L2 / DRAM（C-B5b）+ `AxiToAxiLite` 剩余用途 | L2 / DRAM 已实现（组件 + 路由判据），归档收尾中；详情见 SoC 级 README |

> ⚠️ **状态以 ADR-078 与本目录/SoC 目录的实物为准**；本表是散文视图，可能滞后。

## 产品线 marker

`examples/riscv-full/.rddf-line.yaml` 是**该产品线的唯一真相**（标识 / 成员目录 /
关联 ADR / 关联 capability）⇒ 中央登记面（`.rddf/checks/product-lines.md`）是**从它派生**。
⚠️ **改产品线身份信息 MUST 改 marker**（不是改派生物）⇒ `scripts/gen_product_lines.py --check` 会检出陈旧。

## 延伸阅读

| 想了解 | 位置 |
|---|---|
| **117 端口契约表** / IP 集成契约 | `AGENTS.md`（本目录 · 单一真相源） |
| 分级 / 分批 / 现状（散文视图） | `examples/riscv-full/README.md`（本文件）· `examples/riscv-full-soc/README.md` |
| 取指 fork 与共享件边界 | `include/cpu/pipeline/rv32i_full_pipeline.h` · `include/cpu/pipeline/stages/full_if_stage.h` |
| 共口 mux（2:1 单事务串行） | `include/axi4/tcm_axi_port_mux.h`（`ADR-084`） |
| I-L1 / D-L1 | `include/cpu/cache/i_cache_sync.h` · `include/cpu/cache/d_cache_sync.h` |
| RV32I 微架构与契约明细 | `docs/architecture/rv32i-microarchitecture.md` |
| 双产品线决策 / 分批表 | `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` |
| RTL 期望源（SoC 级产物） | `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` |

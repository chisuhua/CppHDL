# `examples/riscv-full-soc/` —— **riscv-full 产品线 · SoC 级**（RV32I full-line SoC）

> 本目录是 `riscv-full` 产品线的 **SoC 级**（两级顶层的上面一级 · `ADR-077 D1`）。
> **IP 级**（核复合体）在同线的 `examples/riscv-full/`（见其 `README.md` / `AGENTS.md`）。
> 产品线的唯一真相 = `examples/riscv-full/.rddf-line.yaml`（marker）。

## 这是什么

把 full 线的**核复合体**（`Rv32iFullCoreTop` · 零 TCM · 117 端口）+ **SoC 级 I/D-TCM**
+ **AXI4-full 互连**（`AxiInterconnect4x4`）+ **L2 / DRAM** + **2×7 AXI4-Lite 互联**
+ **DMA**（`AxiDma` + `AxiDmaLiteRegs`）装配成 **SoC 根** `Rv32iFullSocTop`。

> ⚠️ 本目录 **MUST NOT 复制任何微架构实现**（`ADR-077 D1`）—— 只做实例化与连线。

## 模块拓扑（SoC 级 · `Rv32iFullSocTop`）

```
  SoC 根端口面 = 9（框架 2 + 根自有 7：ext_rst · prog_* · store/writeback_count · line_id）
  ┌──────────────────────────────── Rv32iFullSocTop ───────────────────────────────────────┐
  │  Rv32iFullCoreTop "core"  (IP 级 · 零 TCM · i_* 29 / d_* 22 / axil_* 19 / dma_* 16)    │
  │    i_* ─┐   d_* ─┐   axil_* ─┐    dma_* ◄── AxiDma（写: AW/W/B）                       │
  │         ▼        ▼           ▼                                                         │
  │  AxiInterconnect4x4（full · 共用 FullSocInterconnectMap 窗口表）                       │
  │    m1 → s0 = I-TCM (TcmAxiSlave + ch_mem)    ← 核 i_* 与 DMA 写都落到这里              │
  │    m0 → s1 = D-TCM (TcmAxiSlave + ch_mem)                                              │
  │    w2 (0xF000_0000 预留) → s2                                                          │
  │    w3 (0xF001_0000 主存) → s3 = L2 (FullSocL2) → DRAM (ch_mem)                         │
  │    d 侧 bready tie 1（D-L1 write-through 无 B 通道）                                   │
  │                                                                                        │
  │  axil_* → MemMappedFabric 2×7（fabric 装配层）→ s6 = AxiDmaLiteRegs；其余段 → DECERR / 外设  │
  │  AxiDma 读源 = SoC 内源记忆体；写经 core.dma_* → mux m1 → i_* → s0 = I-TCM（boot 闭环）│
  │                                                                                        │
  │  Rv32iFullCoreTop ─ obs_data_write_en / dbg_wb_write_en ─► SocTraceCounter             │
  │  根自有输出: store_count · writeback_count · line_id                                   │
  └────────────────────────────────────────────────────────────────────────────────────────┘
```

关键设计点：

- **根端口面 = 9** = 框架 2 + 根自有 7：`ext_rst` · `prog_we/prog_addr/prog_data`
  （固件装载后门 · `ADR-077 D3`）· `store_count` / `writeback_count` · `line_id`（产品线身份）。
- **取指 / 数据走 AXI4-full 总线**（区别于 mini 线的 TCM 直连）：
  I-L1 → 共口 mux → `i_*` → full 互连(m1→s0) → I-TCM；D-L1（write-through）→ `d_*` → full 互连(m0→s1) → D-TCM。
- **观测面 = 根自有语义**：核的 `dbg_*` / `obs_*` **不是**顶层端口（`ADR-072 D1`）。
- **跨线复用 `SocTraceCounter`**（`examples/riscv-soc/src/soc_trace_counter.h` · 通用观测基建）。
- **L2 / DRAM**：主存段（w3）经 `FullSocL2`（write-through · 16 B 行 · 无 dirty）到 DRAM。

> ⚠️ 本线**仍在分批推进**（权威 = `ADR-078 D8`）：核装配 + 两级顶层 + 产物面、DMA boot、
> full 互连、L2 / DRAM 已实现（部分收尾归档中）；是否「完整 SoC」以 ADR-078 为准。

## 目录结构

```
examples/riscv-full-soc/
├── src/
│   ├── rv32i_full_soc_top.h        # SoC 根（Rv32iFullSocTop · 无 main）
│   ├── full_soc_interconnect_map.h # full 互连的窗口表（判据探针共用 · 单一真相）
│   └── full_soc_l2.h               # SoC 级 L2（ADR-086）
├── tb_riscv_full_soc.cpp           # 激励驱动 + 发射入口（验证 / 扁平 / 层次化）
├── tb_riscv_full_soc.sv            # 独立 Verilog TB（手写 · 两形态共用）
└── tests/
    ├── test_rv32i_full_soc.cpp          # SoC 根判据（根自有两计数）
    ├── test_dma_boot.cpp                # DMA boot 端到端闭环
    ├── test_full_interconnect.cpp       # full 互连窗口路由 + DECERR + 读后写序
    ├── test_full_soc_dual_parity.cpp    # 双后端根端口逐拍 parity（verilator_e2e）
    ├── test_full_soc_l2.cpp             # SoC 级 L2 组件判据（J1–J8）
    ├── full_interconnect_probe.h        # 互连探针（test-only · 透出主/从口选通）
    ├── full_*program.h / *_probe.h      # 手推固件镜像 / 判据辅助头
    └── （core 级判据复用 ../../riscv-full/tests/full_core_harness.h）
```

核复合体的 **117 端口契约表**与集成契约住在核的家：`examples/riscv-full/AGENTS.md`。

## 构建与运行

```bash
# SoC 级产品单元（8 条手推判据）
cmake --build build --target tb_riscv_full_soc -j$(nproc)
build/examples/riscv-full-soc/tb_riscv_full_soc
#   ⇒ RESULT: checks=8 fails=0

# 扁平 / 层次化 RTL 产物（发射入口 = TB 自身）
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --out out/flat --emit-hygiene
build/examples/riscv-full-soc/tb_riscv_full_soc --emit-rtl --hierarchical --out out/hier --emit-hygiene
#   独立 TB = tb_riscv_full_soc.sv（手写 · 两形态共用）
#   期望源 = .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc
```

⚠️ 改了 `src/**` 或 `include/**` 后，跑 `ctest` 前 MUST **全量重建**。

## 测试集（进 CTest）

```bash
cmake --build build -j$(nproc)
ctest --test-dir build -R 'test_rv32i_full_soc|test_dma_boot|test_full_interconnect|test_full_soc_l2' --output-on-failure
ctest --test-dir build -R test_full_soc_dual_parity --output-on-failure   # 双后端 · 串行
```

| Target | 判据 | 测试拓扑 |
|---|---|---|
| `test_rv32i_full_soc` | SoC 根：根自有 `store_count` / `writeback_count` | `ch_device<Rv32iFullSocTop>` |
| `test_dma_boot` | MMIO 配置 → DMA 搬镜像进 I-TCM → 核跳转执行（端到端） | `ch_device<Rv32iFullSocTop, itcm_init, dtcm_init, src_init>` |
| `test_full_interconnect` | full 互连窗口路由 + DECERR + 读后写序（5 用例） | `InterconnectProbe`（4 用例）+ `FullCoreHarness`（1 用例） |
| `test_full_soc_dual_parity` 🔷 | interpreter / verilator 逐拍根端口 parity | `ch_device<Rv32iFullSocTop>` ×2 |
| `test_full_soc_l2` | SoC 级 L2：写穿 / 取行 / 命中 / 作废（J1–J8 · 7 用例） | `L2Harness`（L2 + RecordingDram） |

### 测试拓扑 ①：SoC 根（`ch_device<Rv32iFullSocTop>`）

核级判据之外的端到端判据都用**完整 SoC 根**（`dbg_*`/`obs_*` 在 SoC 级是盲区 ⇒ 只看根自有计数）：

```
  ch::ch_device<riscv_soc::Rv32iFullSocTop>  +  Simulator
  ┌───────────────────────── SoC 级 DUT ────────────────────────────┐
  │ TB ── ext_rst=1 / prog_*=… / (src_init / itcm_init / dtcm_init) │
  │ TB ◄── store_count · writeback_count · line_id                  │
  │ 释放 ext_rst=0 ⇒ 跑固件 ⇒ 比对根自有计数                        │
  └─────────────────────────────────────────────────────────────────┘
```

### 测试拓扑 ②：full 互连探针（`InterconnectProbe`）

SoC 根只有 9 根端口 ⇒ 看不到互连「哪一路被选中」⇒ 判据落在**互连层**。
探针 = `AxiInterconnect4x4` + **SoC 真实用的同一份窗口表**，从口一律 **tie 0（无响应）**：

```
  ch::ch_device<full_probe::InterconnectProbe>  +  Simulator
  ┌───────────────── InterconnectProbe（test-only）────────────────────┐
  │ TB ─ m0_{aw,ar,w}* / m0_{b,r}ready ─► AxiInterconnect4x4           │
  │            (共用 FullSocInterconnectMap · 与产品同源)              │
  │        s0..s3_{aw,ar,w}valid ◄─ 观测「哪一路被选中」               │
  │        s0..s3 其余输入 tie 0     m0_{awready,rdata,...} ◄─ 观测    │
  │  判据：                                                            │
  │   · kItcm(0x8000…) → s0  · kDtcm → s1                              │
  │   · 未映射(MMIO 段) → 互连自带 error responder ⇒ DECERR + ID 回显  │
  │   · 预留 0xF000_0000 → s2 无响应（不是 DECERR）                    │
  │   · 主存 0xF001_0000 → s3 无响应（b1 中间态）                      │
  └────────────────────────────────────────────────────────────────────┘
```

### 测试拓扑 ③：L2 harness（`L2Harness` = `FullSocL2` + `RecordingDram`）

L2 的判据观测**下游私有链路**（L2 ↔ DRAM，不经互连）⇒ 用「记录型 DRAM」测试替身：

```
  ch::ch_device<L2Harness>  +  Simulator
  ┌────────────────────────── L2Harness（test-only）────────────────────────────┐
  │ TB ─ AXI4 从口（上游 · 测试驱动）─► FullSocL2 ─私有链路─► RecordingDram     │
  │                                      │ mem_req/we/addr/wdata/wstrb          │
  │                                      ◄ mem_rdata                            │
  │ TB ◄─ obs_wr_now/addr/data · obs_rd_now （DRAM 侧读写事件观测）             │
  │  判据：J1 写穿 / J2 取行 / J3 命中 / J4 写后作废重取 / J5-J8 异拍·同拍·偏移 │
  └─────────────────────────────────────────────────────────────────────────────┘
```

### 测试拓扑 ④：复用核级 `FullCoreHarness`

`test_full_interconnect` 的「D 侧读后写序」用例直接用 **核级最小装配**
`full_test::FullCoreHarness`（定义在 `../../riscv-full/tests/full_core_harness.h`）：
`Rv32iFullCoreTop` + I/D-TCM 从口 + `ch_mem`（核零 TCM ⇒ 判据需自装 TCM）。
其详细拓扑见 `examples/riscv-full/README.md` 的「测试拓扑：full_core_harness.h」。

## 期望值与纪律

- 期望值出处 = `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc`，**手推**，
  禁从仿真输出转录。
- ⚠️ **「两后端一致」不是正确性证据**：解释器与 Verilog codegen 由同一份 C++ 生成 ⇒
  同构缺陷两边一致地错 ⇒ 两侧期望值 MUST 各自手推（C++ TB 与 `.sv` TB 各自写死同一组字面量）。
- 双后端 / L2 判据前需装 **verilator submodule**（非 `apt install`）：
  `bash scripts/init-submodules.sh` + `cmake --build build --target verilator`。

## 延伸阅读

| 想了解 | 位置 |
|---|---|
| 分级 / 分批 / 现状（IP 级 + 产品线） | `examples/riscv-full/README.md` · `examples/riscv-full/AGENTS.md` |
| 核 117 端口契约 / 集成契约 | `examples/riscv-full/AGENTS.md` |
| 核级测试拓扑 `FullCoreHarness` | `examples/riscv-full/README.md` |
| full 线决策（双产品线 / 范围 / 分批表） | `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` |
| L2 / DRAM 地址语义 | `docs/adr/ADR-086-*.md` |
| SoC 期望源（手推） | `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` |

# `examples/riscv-soc/` —— **riscv-mini 产品线 · SoC 级**（RV32I SoC 平台）

> 本目录是 `riscv-mini` 产品线的 **SoC 级**（两级顶层的上面一级 · `ADR-077 D1`）。
> **IP 级**（核复合体）在同线的 `examples/riscv-mini/`。
> 产品线的唯一真相 = `examples/riscv-mini/.rddf-line.yaml`（marker）。
> 规则/契约权威 = `AGENTS.md`。

## 这是什么

把 **核复合体**（`Rv32iCoreTop` · 53 端口）+ **观测 IP**（`SocTraceCounter`）+
**2×6 AXI4-Lite 互联**（**通用互连装配层 fabric** 的 `MemMappedFabric` · ADR-101 D4 继任者 · 2026-12-29 由 legacy `AxiLiteCrossbar` 迁入）+ **6 个 MMIO 外设**（GPIO/UART/TIMER/SPI/I2C/PWM）
装配成 **SoC 根** `Rv32iSocTop`。

> ⚠️ 本目录 **MUST NOT 复制任何微架构实现**（`ADR-077 D1`）—— 只做实例化与连线。

## 模块拓扑（SoC 级 · `Rv32iSocTop`）

```
  SoC 根端口面 = 10（框架 2 + 根自有 8）
  ┌─────────────────────────────── Rv32iSocTop ───────────────────────────────┐
  │ ch_in:  ext_rst · prog_we/prog_addr/prog_data · gpio_in                    │
  │ ch_out: store_count · writeback_count · gpio_out                           │
  │                                                                            │
  │   Rv32iCoreTop "core"  (IP 级 · 含 I/D-TCM + MMIO 主口)                      │
  │        │ axil_* (19 根 MMIO 主口)                                            │
  │        ▼                                                                    │
  │   MemMappedFabric  2×6  (m0 = 核 MMIO · m1 = DMA 预留 tie 0)               │
  │     s0     s1     s2      s3     s4     s5                                     │
  │      │      │      │       │      │      │                                  │
  │    GPIO   UART   TIMER    SPI    I2C    PWM                                 │
  │      │                                                                      │
  │   gpio_out / gpio_in  ─────────────────────────► 根自有输出                  │
  │                                                                            │
  │   Rv32iCoreTop ── obs_data_write_en ──► SocTraceCounter ──► store_count      │
  │                └─ dbg_wb_write_en   ──► (两级计数)      └─► writeback_count  │
  └────────────────────────────────────────────────────────────────────────────┘
```

关键设计点：

- **根端口面 = 10** = 框架 2（`default_clock` / `default_reset`）+ 根自有 8
  （`ext_rst` · `prog_we/addr/data` · `store_count` / `writeback_count` · `gpio_out` / `gpio_in`）。
- **观测面 = 根自有语义**：后代的 `dbg_*` / `obs_*` **不是**顶层端口（`ADR-072 D1`），
  所以 SoC 级只能靠根自己累计并上抬的两个计数（`SocTraceCounter` 累计 `store` / `writeback`
  两个**单拍事件**）⇒ 核级内部观测在 `../riscv-mini`。
- **地址映射派生自库层地址表**：`SocCrossbarMap` 用 `static_assert` 逐段钉死「窗口 == 库层表」
  （`include/cpu/riscv/rv32i_mem_map.h`），禁止手写基址字面量。
- **无死从口**：CLINT / DMA 段当前映射到 `kErr`（访问得 DECERR 而非挂死）；互联 m1 / s6 面 tie 0。
- **层次化**：`Rv32iCoreTop` 与 `SocTraceCounter` 两处 `ch_layer<T>` ⇒ 发射产物恒加 `--hierarchical`。

### 产品面（手推 · 禁从产物推导）

| 项 | 值 | 出处 |
|---|---|---|
| 产物 module 集 | **见单一真相源** `.rddf/checks/soc-rtl-expectations.md#riscv-soc`（当前 17） | `src/soc_product_face.h` `product_modules()` |
| 顶层端口 | **10** = 框架 2 + 根自有 8 | `soc_product_face.h` |
| 变化观测量 | **2**（`store_count` / `writeback_count`） | `rtl-soc-output` 签批要求 ≥2 |
| 手推计数 | `store_count == 2` · `writeback_count == 6` | 期望源 |

> ⚠️ 两个计数的手推值 **MUST 不同** ⇒ 否则事件源接反时观测值不变 ⇒ 判据恒绿。

## 目录结构

```
examples/riscv-soc/
├── src/
│   ├── rv32i_soc_top.h        # SoC 根（Rv32iSocTop · 无 main）
│   ├── soc_trace_counter.h    # 观测 IP（两事件 16 位饱和计数）
│   └── soc_product_face.h     # 产品面常量（module 集 / 端口数 · 单一真相）
├── tb_riscv_soc.cpp           # 激励驱动 + 发射入口（三模式）
├── tb_riscv_soc.sv            # 独立 Verilog TB（手写 · generated=no 终态）
├── CMakeLists.txt
└── AGENTS.md                  # 权威：两级顶层分工 / 产品面 / 已知边界
```

核复合体的 **53 端口契约表**住在核的家：`examples/riscv-mini/AGENTS.md`，本目录只引用。

## 构建与运行

```bash
cmake --build build --target tb_riscv_soc -j$(nproc)

# ① 默认 = 解释器路径 + 手推断言（A1–A8）
build/examples/riscv-soc/tb_riscv_soc
#   ⇒ RESULT: checks=9 fails=0

# ② 发射 RTL（恒加 --hierarchical）
build/examples/riscv-soc/tb_riscv_soc --emit-rtl --hierarchical --out out/hier

# ②' 从 ELF 派生的镜像装载（方案 a：零 prog_* 写 ⇒ ch_mem::init_data）
build/tools/rv32i-fw-dump --in fw.elf --format mem-split --out out/fwimg
build/examples/riscv-soc/tb_riscv_soc --firmware out/fwimg
#   ⇒ 打印协议行 SOC-FIRMWARE-TRACE: store_count=… writeback_count=…

# ③ 四件套自检（module 集 / 顶层端口+未驱动 / lint / 双形态逐拍 + 篡改自证）
build/examples/riscv-soc/tb_riscv_soc --check-products --out out/chk
#   ⇒ PRODUCTS-CHECK: PASS
```

⚠️ **fail-closed**：默认模式收到未知参数 ⇒ exit 2；发射模式缺 `--out` ⇒ exit 2。
> 本 target **不进 CTest**（产品级 TB · 由 `scripts/verify_examples_rtl_sim.sh` 跑）。

## 测试 / 自检拓扑

本目录**没有** Catch2 单元测试；判据全部经 `tb_riscv_soc`（激励驱动 + 发射入口）。
两种拓扑：

### 拓扑 ①：默认验证模式（`ch_device<Rv32iSocTop>`）

```
  ch::ch_device<riscv_soc::Rv32iSocTop>  +  Simulator
  ┌──────────────────────── SoC 级 DUT（自足）────────────────────────┐
  │ TB ── ext_rst=1（装载期）/ prog_*=… / gpio_in=0 ──► Rv32iSocTop    │
  │ TB ◄── store_count / writeback_count / gpio_out（A1–A8 手推断言）   │
  │ 释放 ext_rst=0 ⇒ 跑 12 字程序 ⇒ 比对两计数 + gpio_out              │
  └────────────────────────────────────────────────────────────────────┘
```

### 拓扑 ②：`--check-products` 四件套自检

```
  发射产物（扁平 + 层次化，两形态逐拍比对）
   ① 产物 module 集 == product_modules()（手推 · 17）
   ② 顶层端口 == 10 + 无未驱动端口
   ③ lint（verilator --lint-only）
   ④ 扁平 vs 层次化 逐拍等价 + 篡改自证（投毒必红）
```

## 期望值与判据

- 程序编码 / 手推计数 / 变异自证 / 盲区 = `.rddf/checks/soc-rtl-expectations.md#riscv-soc`（单一真相）。
- 四件套的**规则侧**在库层 `ch::rtl_emit::check_products`；本 TB 只提供「值」。

## 已知边界

- SoC 级**看不到**核的内部信号（`dbg_*` / `obs_*` 非顶层端口）⇒ 核级判据只在 `../riscv-mini`。
- 层次化只覆盖顶层可见行为 ⇒ 子树内部 `ch_out` 不可观测。
- `prog_*` 是**运行期后门**（`ADR-077 D3` 长期保留）⇒ 真实芯片形态的装载路径未定义。
- `--check-products` 的 lint / 双形态依赖 verilator ⇒ CI 证据仅 Ubuntu（`ADR-035`）。

## 延伸阅读

| 想了解 | 位置 |
|---|---|
| 两级顶层分工 / 产品面 / 边界 | `AGENTS.md`（本目录） |
| 核端口表 / 集成契约 | `examples/riscv-mini/AGENTS.md` |
| SoC 期望源（手推） | `.rddf/checks/soc-rtl-expectations.md#riscv-soc` |
| 跑 ELF 固件 | `examples/riscv-mini/RUNNING-ELF.md` |

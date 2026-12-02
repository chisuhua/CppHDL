# Proposal: full 线 **DMA boot 闭环**（C-B4 = S4c-2）

> **架构依据**：`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md`
> （**D6** `AxiDmaLiteRegs` · **D8** 的 S4c-2 行 · **D10** crossbar 2×6→**2×7** · **D11** 数据面不经 full 互连 ·
> **D12** `AxiDma` 行为测试 MUST 先行 · **R4** 行为测试就位前 MUST NOT 把 DMA 行为写进 AC）
> · `docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**D1 = B** 共口 mux · **Q0** 写目标 I-TCM / 源在 I-TCM 之外 · **Q1/Q3**）
> · `docs/adr/ADR-077-...`（D1 两级顶层 · D3 `prog_*` 长期保留 · **G-9** 外设住 SoC 层 + 核引 AXI4-Lite 主口）
> **母 improvement**：`.rddf/improvements/rv32i-soc-platform-2026-11.md` 的 **ACs4-3**（DMA 装载后核能取指）
> **前置（全部满足）**：C-B1 裁决（ADR-084 Accepted）· C-B2 归档（b1 取指 fork）· **C-B3 归档**（核装配 + 共口 mux + SoC 顶层 + 产物面）
> **性质**：新产品线功能闭环（改**共享库组件** + 改**核端口面** + 新外设 + 端到端判据）—— **本 change 是 C-B4 唯一改动 mini 线回归面的批次（D10）**

## Why

full 线现在**能取指、能访存到 D-TCM**，但**没有任何运行期装载路径**：

- ADR-077 D3 登记的「**真实装载路径未定义**」仍然成立 —— 目前唯一装固件的办法是 `prog_*` 后门 / 内存初值；
- `AxiDma` 已经存在（`include/axi4/peripherals/axi_dma.h` · AXI4 full master · 7 态 FSM），但：
  - 它**只能靠裸线 `reg_*` 驱动**（`include/axi4/peripherals/axi_dma.h:36-38`）⇒ ⇒ CPU **无法经 MMIO 配置**（ADR-078 事实 ⑧）；
  - 它的测试**零行为判别力**（`tests/test_axi_dma.cpp` 的 11 个断言**全部只查 `name()`**）⇒ ⇒ 现状是
    「`AxiDma` 的 FSM / burst 切分 / 错误路径**从未被任何判据观测过**」（ADR-078 事实 ⑨ · **R4**）；
- full 核 **没有任何 AXI4-Lite 主口**（34 端口 = 框架 2 + 自有 32，C-B3 `design.md §3b ③` 已登记「无 MMIO」）
  ⇒ ⇒ 即使 `AxiDmaLiteRegs` 存在，CPU 也**够不到**它；
- `AxiLiteCrossbar` 的从口数是**类内硬编码 6**（`include/axi4/axi_lite_crossbar.h:57`）⇒ ⇒ full-soc 要挂 DMA 寄存器面
  就**必须**扩到 2×7（ADR-078 **D10** · 已裁「扩共享组件」而非另写一份 Lite 互连）。

⇒ ⇒ 本 change 的目标 = **让 CPU 用 `sw` 把 DMA 配置起来，DMA 把镜像写进 I-TCM，核从 I-TCM 取指执行** ——
即 ADR-077 D3 那个「未定义项」的**第一个实现路径**。

## What Changes

1. **`tests/test_axi_dma.cpp`（重写）**：`AxiDma` 行为判据 —— 单 burst 完整握手序列 / 多 burst 切分与地址步进 /
   尾 burst（长度非 burst 整数倍）/ 读错误 / 写错误 / `reg_stop` / 复位与再启动 / `status_*` 与 `irq`（**D12**）。
   ⚠️ **实施期若判据暴露 FSM 缺陷 ⇒ MUST 修在同批**（本项目对「测试暴露的缺陷」的既有处置）。
2. **`include/axi4/axi_lite_crossbar.h`（改）**：`kNumSlaves` 6 → **7** + **19 根具名 `s6_*` 端口** + 内部按 7 的数组/循环
   + `kErrRoute`/`kRouteW` 派生 + 文档（**D10**）。
3. **`tests/test_axi_lite_crossbar.cpp`（改）**：fixture `set7/get7` · `CrossTestMap` → **8 窗口**（s0..s6 + ERR，ERR 迁 `0x7000`）
   · 判据 **12 → 14 对**（2 master × 7 slave）· 变异自证补齐。
4. **`examples/riscv-soc/src/rv32i_soc_top.h`（改）**：mini 的 crossbar 实例化点补 **19 根 `s6_*` tie-off**
   （11 输出无消费者 + 8 输入 tie 常量）—— **D10 是 mini 线唯一回归面**（产物端口表变化被接受）。
5. **`include/axi4/peripherals/axi_dma_lite_regs.h`（新增）**：`AxiDmaLiteRegs` —— AXI4-Lite 从口寄存器窗口
   （`CTRL` / `STATUS` / `SRC_ADDR` / `DST_ADDR` / `LENGTH`，写副作用 + 读回语义 + 未映射 `DECERR`，**映射表手推**·**D6**）。
6. **`include/axi4/axil_mmio_master.h`（从 `examples/riscv-mini/src/` 上移）**：第二处复用 ⇒ 升为共享库组件
   （`SocTraceCounter` 同一条纪律）；mini 侧只改 `#include` 路径 + `example-only-headers` 登记同步。
7. **`examples/riscv-full/src/rv32i_full_core_top.h`（改）**：**pre-cache MMIO 旁路** + 核级 **AXI4-Lite 主口 19 根**
   （核端口 **34 → 53**）+ **mux 的 m1 侧从 tie-off 改为核端口**（DMA 写通道 **16 根** · 核端口 **53 → 69**）。
8. **`examples/riscv-full-soc/src/rv32i_full_soc_top.h`（改）**：实例化 `AxiLiteCrossbar`（**2×7** · s0..s5 tie-off ·
   **s6 = `AxiDmaLiteRegs`**）+ `AxiDma` + **源内存**（`TcmAxiSlave` + `DataTCM`，`init_data` = 源镜像）；
   接线：CPU `axil_*` → crossbar `m0`；`AxiDma` 的 **AW/W/B** → 核的 DMA 口；`AxiDma` 的 **AR/R** → 源内存。
9. **`examples/riscv-full-soc/tests/test_dma_boot.cpp`（新增）**：**「DMA 装载后核能取指」**端到端判据 ——
   一级固件（`itcm_init`）用 `sw` 配置 DMA ⇒ DMA 把二级镜像从源内存搬进 I-TCM ⇒ 核 `jal` 过去执行 ⇒ 计数达手推值。
10. **capability 同步**：`axi-interconnect-routing`（2×6 → 2×7 · MODIFIED）· 新增 `axi-dma-boot`（`AxiDma` 行为 + 寄存器映射 + boot 链）。
11. **登记面**：核端口契约表（34 → 69）· `verify_no_duplicate_rv32i_headers.sh` 的 C6 逐线快照 · `public-api-surface.md`
    · `input-port-required-registry.md` · `product_line_scope.tsv` · RTL 期望源（module 集 + 根端口面）· 5 个全局锚点。

## Out of Scope

- **full 互连**（`AxiInterconnect4x4` + `AxiToAxiLite` + L2/DRAM）= **C-B5**（ADR-078 D11「不经 full 互连」在本批**仍然成立**）；
  本批的「源内存」是 **C-B5 之前的临时落点**（C-B5 MUST 用 full 互连 + L2/DRAM 取代它，并登记取代关系）。
- 不改 `include/cpu/**` 的共享件（`rv32i_pipeline.h` / 各 stage / cache）；
- 不改 mini 线的**行为**与**顶层/核 module 端口表**（D10 的 crossbar 从口面变化是**唯一**例外）；
- 不引入 bus timeout / watchdog（ADR-084 Q3 的「停摆上界靠 burst 长度」不变）；
- 不实施 IRQ（`irq` 仍只到核边界外，S5 另立）。

## 验收标准

- [ ] **AC1（D12 · `AxiDma` 行为）** `tests/test_axi_dma.cpp` 的判据**全部是行为断言**（**零** `name()` 断言），至少覆盖：
      ① 单 burst 的 AW/W/B 与 AR/R **完整握手序列**（含 `arlen`/`awlen`/`arsize`/`arburst` 的值）；
      ② 多 burst 切分（每 burst ≤ `MAX_BURST_LEN`）与 `curr_raddr`/`curr_waddr` 的步进；
      ③ 尾 burst（`length` 非 burst 整数倍）的 `len` 与 `wlast`/`rlast` 收尾；
      ④ 读错误（`rresp != OKAY`）⇒ `status_error` 置位且**不写**目标；
      ⑤ 写错误（`bresp != OKAY`）⇒ `status_error` 置位；
      ⑥ `reg_stop` ⇒ 停在 `DONE`；⑦ 复位后再启动（**同一实例第二次事务**）成功；
      ⑧ `status_busy` / `status_done` / `status_error` / `irq` 的相位与保持语义。
      **变异自证 ≥ 2 条**（如「burst 切分恒等于总长度」/「出错时仍推进 wr_addr」）⇒ 各自必红。
- [ ] **AC2（D10 · crossbar 2×7）** `kNumSlaves == 7` 且 **14 对**（2×7）(master,slave) 读写全覆盖；
      `s6_*` 为 **19 根具名**端口；`kErrRoute == 7`；`CrossTestMap` 为 **8 窗口**（s0..s6 + ERR）；
      **mini 源**的 s6 面 19 根 tie-off 就位（11 输出无消费者 + 8 输入 tie 常量）；capability 同步「× 7」。
- [ ] **AC3（D6 · `AxiDmaLiteRegs`）** 寄存器映射**手推表**落 capability，且单测逐条覆盖每个寄存器的
      **写副作用 / 读回值 / 未映射地址 DECERR**；AW 与 W 相位分离 + `bvalid`/`rvalid` 保持到 `bready`/`rready`
      （`axi-slave-conformance` 的五件套形态）。
- [ ] **AC4（核 MMIO 通道）** full 核有 **19 根 `axil_*` 主口**（核端口 34 → 53）；**MMIO 段不进 D-L1**
      （判据：MMIO store 后 D-TCM 同偏移**未被写**）；分流判据派生自库层地址表（`rv32i-mmio-channel` 同契约）；
      `AxilMmioMaster` 上移后**两线共用**（mini 只改 include 路径，行为与端口逐字不变）。
- [ ] **AC5（装配 + 端口面）** 核的 mux `m1` 侧由核端口驱动（**16 根** · 核端口 53 → 69）；full-soc 实例化
      2×7 crossbar（s0..s5 tie-off · s6 = `AxiDmaLiteRegs`）+ `AxiDma` + 源内存；**根端口面不变（9）**；
      核端口契约表 + C6 快照 + RTL 期望源（module 集 / 端口表）全部同批更新。
- [ ] **AC6（端到端 · 母 ACs4-3）** 一级固件经 `sw` 配置 DMA ⇒ DMA 把二级镜像搬进 I-TCM ⇒ 核跳转后执行
      ⇒ `store_count` / `writeback_count` 达**手推值**（期望值 MUST 手推，禁抄仿真输出）。
      **变异 ≥ 2 条**（如「DMA 不置 start」/「mux 不给 DMA 授权」）⇒ 各自必红。
- [ ] **AC7（mini 零回归）** 除 D10 的 crossbar 产物端口表变化外，mini 的**顶层端口表** + **`Rv32iCoreTop` module 端口表**
      + 行为逐字不变：`tb_rv32i_soc`、`rv32i_rtl_sim_env.sh`、`verify_rv32i_official_rtl.sh`、
      `verify_full_fetch_isolation.sh`、`verify_riscv_soc_core_ports.sh --line riscv-mini` 全绿（**源码级取证**）。
- [ ] **AC8（治理面）** 5 个全局锚点重算 + `verify_product_lines` / `verify_guard_reachability` /
      `verify_public_api_visibility` / `verify_input_port_required_registry` / `verify_no_duplicate_rv32i_headers` /
      `verify_examples_rtl_sim` 全绿；文档（`AGENTS.md` 两处端口表 · `docs/CHANGELOG.md` · `docs/adr` 无变更）同步。
- [ ] **AC9（遗留清扫）** 本 change 范围内**零** TODO / 半截实现 / 临时日志 / skip 的测试；
      `AxiDma` 的旧 `name()` 断言**全部删除**（不是注释掉）。

## 用户可见变更

**新增公开符号**：`axi4::AxiDmaLiteRegs`（`include/axi4/peripherals/axi_dma_lite_regs.h`）·
`axi4::AxiDmaLiteRegs::kWindowBytes`（段大小 = **4 KiB** · 公开常量）· `riscv::Rv32iFullSocTop`
（`examples/riscv-full-soc/src/rv32i_full_soc_top.h` · example-only 头）。
⇒ ⇒ 迁移 = **无**（纯新增）· 登记面 = `.rddf/checks/public-api-surface.md` 的「新增公开符号」表。

**行为变更（符号已在，改的是语义）**：

| 符号 | 变更 |
|---|---|
| `axi4::AxiDma`（`include/axi4/peripherals/axi_dma.h`） | **按 ADR-078 D12 重写**为 store-and-forward（读错误 MUST NOT 污染目标 · 状态位相位与保持语义 · burst 切分按**实际搬运字节数**步进）⇒ ⇒ 旧的 `name()` 断言**全部删除**（行为判据取代）⇒ 迁移 = 读回旧的 `name()` 期望值的下游**需改判据** |
| `axi4::AxiLiteCrossbar`（`include/axi4/axi_lite_crossbar.h`） | `kNumSlaves` **6 → 7**（**D10**）⇒ 端口面 **+19 根**具名（`s6_*`）⇒ ⇒ **两条产品线的产物端口表都变**（mini 侧 `s6` 面 19 根 tie-off）⇒ 迁移 = 端口名硬编码的下游需加 `s6_*` |
| `axi4::AxiDmaLiteRegs`（C6 批修） | 地址译码从「**整条 32 位地址**全等比较」改为「**窗口内偏移**」（`addr & (kWindowBytes−1)`）⇒ ⇒ 上游互联**不剥离基址** ⇒ ⇒ 同一从设备在**任意 4 KiB 对齐基址**下命中同一组偏移 |

**mini 线行为不变**：mini 的**顶层端口表** + `Rv32iCoreTop` module 端口表 + 行为逐字不变
（判据 = AC7 的四条 + `verify_full_fetch_isolation` 的 R1/R2/R3）⇒ ⚠️ **D10 例外**：crossbar 的
产物端口表**两条线都增** 19 根 `s6_*`（ADR-078 D10 的明示例外）。

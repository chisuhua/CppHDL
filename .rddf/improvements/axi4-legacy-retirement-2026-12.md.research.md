---
name: axi4-legacy-retirement-2026-12.research
priority: P1
source: 用户 2026-12-25 裁决（目标 A+B 都要，分两条独立 change）；oracle 架构审查（ses_d59ec8ed2ffe44CRni7qF6cV1Q · 判定 REJECT「三合一 + 整体搬迁」原案）
phase: phase-6
category: architecture
type: research
状态依据: >-
  **非提案**（24 头资产矩阵 + 依赖闭包 + 角色裁决 + 公开面/护栏登记的**调研备忘录**）——
  调研结论已被 oracle 审查采纳为「legacy 替换/退役」工作项的输入；本文件是**记录件**，
  随主 improvement `axi4-legacy-retirement-2026-12.md` 引用而保留。
状态: 已完成
created_at: 2026-12-25
evidence: grep:include/axi4/**/*.h
---

# include/axi4 资产矩阵 — legacy 退役工作项的调研备忘录

**日期**: 2026-12-25
**作者**: build-agent（general 角色）
**父 improvement**: `axi4-legacy-retirement-2026-12.md`（待立项 · 目标 B）
**姊妹 improvement**: `stream-component-library-2026-12.md`（待立项 · 目标 A）
**上游依据**: oracle 架构审查（REJECT「三合一 + 整体搬迁」原案）· ADR-088 · ADR-090 · ADR-092 · ADR-094 · ADR-099

---

## A1. 24 头资产矩阵

判据口径：
- **库侧消费者** = 消费者落在 `include/**` 或 `src/**`（护栏 `verify_example_only_headers.sh` 的 R2 口径）；
- **依赖（出边）** = 该头 `#include` 的仓内头；
- **角色类** = 见 A3 裁决表。

| 头 | LOC | 角色类 | 依赖（出边·仓内） | 库侧消费者 | tests | examples 消费者 |
|---|---|---|---|---|---|---|
| `axi4_full.h` | 599 | 4 参考型 legacy | `axi_resp.h` · `byte_lane.h` | — | 4 | —（但被 `peripherals/axi_dma.h` 依赖 ⇒ **不可先退**） |
| `axi4_lite_slave.h` | 215 | 4 参考型 legacy | `byte_lane.h` | — | 5 | `axi4/axi4_lite_example_top.h` · `axi4/axi_soc_example_top.h` · `axi4/phase3a_top.h` |
| `axi4_lite_matrix.h` | 562 | 4 参考型 legacy | `interconnect_common.h` | — | 1 | `axi4/axi_soc_example_top.h` |
| `axi_to_axilite.h` | 341 | 4 参考型 legacy | — | — | 0 | `axi4/phase3a_top.h` |
| `axil_mmio_master.h` | 217 | 3 在役核侧主设备 | — | — | 0 | `riscv-full/src/rv32i_full_core_top.h` · `riscv-mini/src/rv32i_core_top.h` · `stream-riscv-mini/src/stream_riscv_mini_top.h` + 2 tests |
| `axi_interconnect_4x4.h` | 1104 | 3 在役 golden 互联 | `interconnect_common.h` | — | 2 | `riscv-full-soc/src/rv32i_full_soc_top.h` + 1 test |
| `axi_lite_crossbar.h` | 828 | 3 在役 golden 互联 | `interconnect_common.h` | — | 2 | `riscv-full-soc/src/rv32i_full_soc_top.h` · `riscv-soc/src/rv32i_soc_top.h` |
| `tcm_axi_slave.h` | 220 | 3 在役 TCM 契约 | — | — | 1 | 7 个 examples（`riscv-full` / `riscv-mini` / `stream-full-core` / `stream-full-soc` / `stream-riscv-mini` 顶层） |
| `tcm_axi_port_mux.h` | 265 | 3 在役 TCM 契约 | — | — | 1 | `riscv-full/src/rv32i_full_core_top.h` |
| `stream_interconnect.h` | 161 | 2 在役 stream-bus | `interconnect_common.h` | — | 10 | 5 个 examples（`stream-full-core` / `stream-full-soc` / `stream-riscv-mini`） |
| `stream_interconnect_s6.h` | 432 | 2 在役 stream-bus | `stream_interconnect.h` | — | 6 | 5 个 examples |
| `stream_interconnect_lite.h` | 175 | 2 在役 stream-bus | `stream_interconnect_s6.h` | — | 11 | `stream-full-soc/src/stream_full_ic.h` |
| `stream_interconnect_full.h` | 149 | 2 在役 stream-bus | `stream_interconnect_lite.h` | — | 1 | 3 个 examples |
| `interconnect_common.h` | 150 | 1 共享契约 | `axi_resp.h` | — | 2 | 3 个 examples（`riscv-full-soc` / `stream-full-core` / `stream-full-soc` 的 map 头） |
| `axi_resp.h` | 34 | 1 共享契约 | — | — | 0 | —（仅被 `axi4_full.h` + `interconnect_common.h` 引用） |
| `byte_lane.h` | 108 | 0 中立工具 | — | **`include/cpu/cache/d_cache_sync.h`** · **`include/cpu/pipeline/rv32i_tcm.h`** | 0 | 5 个 examples |
| `peripherals/axi_dma.h` | 218 | 5 AXI 外设（含主端数据面） | `axi4_full.h` | — | 1 | `riscv-full-soc` · `stream-full-soc` 顶层 |
| `peripherals/axi_dma_lite_regs.h` | 225 | 5 AXI 外设 | `byte_lane.h` | — | 1 | `riscv-full-soc` · `stream-full-soc` 顶层 |
| `peripherals/axi_gpio.h` | 200 | 5 AXI 外设 | `byte_lane.h` | — | 3 | `axi4/axi_soc_example_top.h` · `riscv-soc` 顶层 |
| `peripherals/axi_uart.h` | 387 | 5 AXI 外设 | `byte_lane.h` | — | 3 | `axi4/axi_soc_example_top.h` · `riscv-soc` 顶层 |
| `peripherals/axi_spi.h` | 454 | 5 AXI 外设 | `byte_lane.h` | — | 3 | `riscv-soc` 顶层 |
| `peripherals/axi_i2c.h` | 371 | 5 AXI 外设 | `byte_lane.h` | — | 3 | `riscv-soc` 顶层 |
| `peripherals/axi_pwm.h` | 316 | 5 AXI 外设 | `byte_lane.h` | — | 4 | `riscv-soc` 顶层 |
| `peripherals/axi_timer.h` | 199 | 5 AXI 外设 | `byte_lane.h` | — | 3 | `riscv-soc` 顶层 |

### A1.1 汇总事实

1. **库侧消费者仅 1 个头**：`byte_lane.h`（被 `include/cpu/**` 的 2 个头消费）⇒ 其余 23 个头的库侧消费者 = 0。
2. **在役产品面消费者集中在两类**：
   - **stream-bus 产品线**（`stream-full-core` / `stream-full-soc` / `stream-riscv-mini`）⇒ 依赖类 2 的 4 个头 + 类 1 的 `interconnect_common.h`；
   - **riscv-full / riscv-mini / riscv-soc 产品线** ⇒ 依赖类 3 的 5 个头 + 类 5 的外设。
3. **`examples/axi4/` 是自闭的示例族**：`axi4_lite_example_top.h` / `axi_soc_example_top.h` / `phase3a_top.h` 三个顶层 + 类 4 的 4 个头 ⇒ **类 4 与 examples/axi4/ 构成一个可整体参考化的闭合组**。
4. **`axi4_full.h` 是该闭合组的例外**：它被在役的 `peripherals/axi_dma.h` 依赖 ⇒ **不可与类 4 其它三个头同批退**（否则要连带退在役 DMA ⇒ ⇒ 违反「在役资产不降级」）。
5. **共享闭包**：`interconnect_common.h` ← `axi_resp.h`，且被类 2（`stream_interconnect.h`）与类 3（`axi_interconnect_4x4.h` / `axi_lite_crossbar.h`）**共同**依赖 ⇒ 类 1 不可随任一类整体搬。

---

## A2. 角色裁决表（5 类）

| 类 | 资产 | 判据（可复核） | 处置 |
|---|---|---|---|
| **0** 中立工具 | `byte_lane.h` | 协议无关（WSTRB 掩码）；但被 `include/cpu/**` 消费 | 抽到协议无关库层（优先 `chlib`）；`include/axi4/byte_lane.h` 迁移期保留**兼容转发**。**不得**进 examples / `ch-dev` |
| **1** 共享契约 | `interconnect_common.h` · `axi_resp.h` | 被类 2 + 类 3 共同依赖（§A1.1-5） | 留库；若要拆，须先解耦类 2/3 的依赖 |
| **2** 在役 stream-bus | `stream_interconnect{,_s6,_lite,_full}.h` | ADR-087/088/090 产品面；5 个 examples 顶层在用 | **留库**。❌ 不得降级为 example —— ADR-090 只裁定**产品 wrapper** 落 examples，**引擎与适配器是库层资产** |
| **3** 在役 golden / TCM / 核侧 | `axi_interconnect_4x4.h` · `axi_lite_crossbar.h` · `tcm_axi_slave.h` · `tcm_axi_port_mux.h` · `axil_mmio_master.h` | ADR-084 / ADR-088 golden / 两条产品线核顶层在用 | 迁移完成前**保留** |
| **4** 参考型 legacy | `axi4_lite_slave.h` · `axi4_lite_matrix.h` · `axi_to_axilite.h` | 消费者 = `examples/axi4/` 的 3 个顶层 + tests ⇒ example 级 | **第一批可退**：与 `examples/axi4/` 一起参考化 ⇒ 依赖闭包完整（出边落在类 0 / 类 1，均留库） |
| **4′** 参考型 legacy（**排除**） | `axi4_full.h` | 被在役 `peripherals/axi_dma.h` 依赖 | **不可同批退**（见 §A1.1-4）⇒ 留待 DMA 继任完成后单独裁决 |
| **5** AXI 外设 | `peripherals/*` 8 个 | 被产品线顶层装配（`riscv-soc` / `riscv-full-soc` / `stream-full-soc`） | 走 `ch-dev` **原生重实现**（ADR-099 路线）；⚠️ DMA 含**主端数据面** ⇒ 不属「从端设备库」⇒ 需独立设计；`ch-dev` 当前只有 RAM slave + regblock ⇒ **不构成 8 外设的替换覆盖** |

---

## A3. 公开面与护栏登记（退役的连带义务）

| 项 | 事实 | 连带动作 |
|---|---|---|
| 安装面 | `CMakeLists.txt:282` = `install(DIRECTORY include/ DESTINATION include/cpp-hdl)` ⇒ `include/axi4/**` 24 头**全部随包安装** | 移出 = **安装面移除** ⇒ 跨仓下游 `#include "axi4/..."` 直接编译失败 |
| 公开 API 活账 | `.rddf/checks/public-api-surface.md` 已登记：`axi4::EngineMS` · `axi4::FullAdapter` · `axi4::TcmAxiSlave`（`rst_n` / B 通道 / `tcm_ready` 移除条目）· `axi4::AxiDmaLiteRegs` · `axi4::TcmAxiPortMux` · `axi4::AxiDma` · `axi4::axi_window_overlap` 系列 · `AxiLiteMatrix2x2` 窗口表 | 实际移除时才登记「已移除/改名」+ 机器探针（活账要求被登记符号确实已不存在）；**兼容转发仍在时只能登记「已弃用」** |
| example-only 登记表 | `.rddf/checks/example-only-headers.tsv`（脚本锚点 `EXPECTED=69`）登记了 17 条 axi4 条目 | 每退一批 ⇒ 同批减表 + 同步锚点。⚠️ 该表是**豁免/ratchet 机制**，**不是**「搬走队列」（59–83 行含 `ch-dev` / `ch-cpu` / `interconnect` 等在役公共库头） |
| 路径硬编码护栏 | 8 个脚本引用 `include/axi4`：`verify_tcm_axi_slave_bvalid.sh` · `verify_tcm_axi_slave_rst_n.sh` · `verify_axi_window_overlap_guard.sh` · `verify_interconnect_window_guard.sh` · `verify_rst_n_wiring.sh` · `verify_port_naming.sh` · `verify_ch_dev_no_forbidden_dep.sh` · `verify_hierarchical_p8.sh` | 每退一批 ⇒ 同批改路径 + 复核各自 `--self-test` |
| ADR 约束 | ADR-094:28-44 明文「旧 `include/axi4/**` 冻结，不删不迁」，并把「后续是否淘汰旧实现」留给**另立 ADR**；ADR-092:207 / ADR-094:170,181 的 protected diff = `include/axi4/**` | 退役 ⇒ 需**修订 ADR-094**（解除「不迁」）+ 同步 ADR-092 的 protected diff 承诺 |
| 跨仓下游 | issue #28 实测：下游 ChipForge 曾因公开符号消失直接编译失败 | 退役须附**跨仓迁移指引**（进 CHANGELOG + 活账「已移除/改名」节） |

---

## A4. 可分批的最小闭包（按依赖闭包切，非按目录切）

| 批次 | 内容 | 依赖闭包是否完整 | 退场后的公开面 | 连带义务 |
|---|---|---|---|---|
| **B1** | `axi4_lite_slave.h` + `axi4_lite_matrix.h` + `axi_to_axilite.h` ⇒ `examples/axi4/legacy/` | ✅ 出边落 `byte_lane.h`（类 0）/ `interconnect_common.h`（类 1）⇒ **均留库** | `AxiLiteSlave` · `AxiLiteMatrix2x2` · `AxiLiteToAxiAdapter` · `AxiToAxiLiteConverter` | example-only 表 −3 条 + 锚点 69→66；`examples/axi4/` 3 个顶层的 include 路径改写；活账登记「已移除/改名」+ 探针 |
| **B2** | `byte_lane.h` 中立化（实现抽到协议无关层 + `include/axi4/byte_lane.h` 兼容转发） | ✅ | 不变（转发保留） | `include/cpu/**` 的 2 个消费者改 include；活账登记「已弃用」；护栏新增「转发存在时不得删」判据 |
| **B3** | 外设继任（8 个 AXI 外设 ⇒ `ch-dev` 原生重实现，逐个） | 需按外设逐个切；DMA 需独立设计 | `AxiLiteGpio` / `AxiLiteUart` / … | 每退一个 ⇒ 产品线顶层装配改接；`ch-dev` 边界表需扩（当前只覆盖 RAM slave + regblock） |
| **B4** | 类 2/3 在役资产退役（stream-bus 引擎 / golden crossbar / TCM） | 依赖类 1 拆解 | `axi4::EngineMS` / `FullAdapter` / `LiteAdapter` / `TcmAxiSlave` / `TcmAxiPortMux` / `AxiInterconnect4x4` / `AxiLiteCrossbar` | **需先完成 B3 + 拆类 1 共享闭包**；产品线顶层改接新层；ADR-094 修订 |
| — | `axi4_full.h`（类 4′） | — | `Axi4Slave` | **待 B3 的 DMA 继任完成后**单独裁决 |

**依赖顺序**：B1 ∥ B2（互不依赖，可并行）⇒ B3（依赖 B2 完成外设的 byte-lane 中立化）⇒ B4（依赖 B3 + 类 1 拆解）。

---

## A5. 结论（供 improvement 草稿引用）

1. **「整体搬 `include/axi4/**` 到 examples/」不可行** —— 类 2/3/5 是在役产品资产，类 1 是共享闭包，`byte_lane.h` 有真库侧消费者，`axi4_full.h` 被在役 DMA 依赖。
2. **可立即执行且闭包完整的第一批 = B1（3 个头）+ B2（`byte_lane` 中立化）** ⇒ 两者零行为变更、零产品线影响（只动 `examples/axi4/` 的 3 个顶层 + `include/cpu/**` 的 2 个 include）。
3. **「退休 legacy AXI」的真瓶颈不是搬文件，而是继任能力**：8 个外设无替代（`ch-dev` 只有 2 个组件）· class 2 的 stream-bus 引擎无新层替身（ADR-092 D1 明文「不包装旧引擎」）· 类 3 的 golden crossbar 无新层替身（ADR-094 独立重实现的是**协议适配器**，不是**crossbar**）⇒ ⇒ 退役必须与「补齐继任能力」同期，否则产品线无落点。
4. **A 目标（stream Component 库）不依赖 B**：它的边界已由本矩阵确定（禁依赖 `axi4` / `interconnect/proto` / CPU / SoC）⇒ ⇒ 可并行推进。

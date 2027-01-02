---
kind: registry
subject: input-port-required-registry
evidence: probe:scripts/verify_input_port_required_registry.sh
---

# 登记表：**必需端口**（未驱动 ⇒ 静默失效）的分诊表（D2-A · 2026-11-03 裁决）

> ⚠️ **为什么要有它**：根 `AGENTS.md §ANTI-PATTERNS` 登记的义务「**新增**组件输入
> 端口 ⇒ 全部实例化点 MUST 显式驱动」只覆盖**新增**端口 ⇒ ⇒ **存量**端口里那些
> 「未驱动就静默失效」的**没有**任何护栏 ⇒ ⇒ 而 2026-10-28 的 spike 结论是
> 「**通用状态型护栏不可行**」（运行期无法识别端口身份 ⇒ 诊断不可行动）⇒ ⇒
> 剩下的可行路线 = **先分诊，再对「已知必需端口」立护栏**。
>
> ⚠️ **本表只收两类风险**（**裁决 D2-A** ⇒ 只收**已有实测证据**的两类 ⇒ ⇒
> **不做全仓普查**：B8 的教训 = 「全仓普查义务不可达成 ⇒ 落地即全红 ⇒ 必被放弃」）。
>
> ⚠️ **本表是组件清单的**唯一真相源** ⇒ ⇒ `scripts/verify_rst_n_wiring.sh`
> 的组件清单**从本表读**（不再硬编码）⇒ ⇒ 消除「两处清单漂移」这个**静默失效**面。

## 风险等级（两类）

| 等级 | 未驱动的后果 | 实测证据 |
|---|---|---|
| **永久复位** | `ch_in<ch_bool> rst_n` 读回 **0** ⇒ 组件**恒在复位** ⇒ 写永不落地、读恒 0 ⇒ ⇒ **整个测试空洞**（编译过、仿真过、exit 0）| `tests/test_axi_rst_n_guard.cpp`（双后端）—— 故意不驱动 `rst_n` ⇒ 断言「无 B/R 响应 + 寄存器保持初值」|
| **写入放大** | `ch_in<ch_uint<4>> strbe` 读回**全 1** ⇒ 写路径按**整字**落盘 ⇒ ⇒ **碰巧通过**（断言只看最终字）⇒ ⇒ 跨后端行为可能分叉 | `include/cpu/pipeline/rv32i_tcm.h` 的 `strbe` 注释 + `include/cpu/cache/i_cache_prefetch.h:104` 的登记 + capability `rv32i-isa-semantics` |

## 登记表（`组件` · `端口` · `风险等级` · `判别性用例`）

| 组件 | 端口 | 风险等级 | 判别性用例 |
|---|---|---|---|
| `TcmAxiSlave` | `rst_n` | 永久复位 | `tests/test_tcm_axi_slave.cpp` |
| `StreamFullIc` | `rst_n` | 永久复位 | `examples/stream-full-soc/tests/test_stream_ic_reset.cpp` |
| `StreamFullCoreIc` | `rst_n` | 永久复位 | `examples/stream-full-core/tests/test_stream_full_core.cpp` |
| `StreamMiniIc` | `rst_n` | 永久复位 | `examples/stream-riscv-mini/tests/test_stream_riscv_mini.cpp` |
| `TcmAxiPortMux` | `rst_n` | 永久复位 | `tests/test_tcm_axi_port_mux.cpp` |
| `AxiLiteCrossbar` | `rst_n` | 永久复位 | `tests/test_axi_lite_crossbar.cpp` |
| `AxiLiteSlave` | `rst_n` | 永久复位 | `tests/test_axi_lite_slave_conformance.cpp` |
| `Axi4Slave` | `rst_n` | 永久复位 | `tests/test_axi4_full_burst.cpp` |
| `AxiToAxiLiteConverter` | `rst_n` | 永久复位 | `examples/axi4/phase3a_top.h` |
| `AxiLiteGpio` | `rst_n` | 永久复位 | `tests/test_axi_gpio_behavior.cpp` |
| `AxiLiteUart` | `rst_n` | 永久复位 | `tests/test_axi_uart_behavior.cpp` |
| `AxiLiteTimer` | `rst_n` | 永久复位 | `tests/test_axi_timer_behavior.cpp` |
| `AxiLitePwm` | `rst_n` | 永久复位 | `tests/test_axi_pwm_behavior.cpp` |
| `AxiLiteI2c` | `rst_n` | 永久复位 | `tests/test_axi_i2c_behavior.cpp` |
| `AxiLiteSpi` | `rst_n` | 永久复位 | `tests/test_axi_spi_behavior.cpp` |
| `AxiDma` | `rst_n` | 永久复位 | `tests/test_axi_dma.cpp` |
| `AxiDmaLiteRegs` | `rst_n` | 永久复位 | `tests/test_axi_dma_lite_regs.cpp` |
| `AxiInterconnect4x4` | `rst_n` | 永久复位 | `tests/test_axi_interconnect_4x4.cpp` |
| `MemMappedFabric` | `rst_n` | 永久复位 | `tests/test_interconnect_fabric.cpp` |
| `AxiLiteMatrix2x2` | `rst_n` | 永久复位 | `tests/test_axi_lite_matrix_2x2.cpp` |
| `AxiLiteTop` | `rst_n` | 永久复位 | `examples/axi4/tests/test_verif_axi4_lite.cpp` |
| `AxiSocTop` | `rst_n` | 永久复位 | `examples/axi4/tb_axi_soc_example.cpp` |
| `AxiLiteTestMaster` | `rst_n` | 永久复位 | `examples/axi4/tests/test_axi_lite_test_master.cpp` |
| `DataTCM` | `strbe` | 写入放大 | `tests/test_rv32i_timing_dual.cpp` |
| `ChCpuCore` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChCpuCsr` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChCpuPc` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChIfStage` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChIdStage` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChExStage` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChMemStage` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChWbStage` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChDataUnit` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChFetchUnit` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChPcRegT` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChFetchUnitT` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChDataUnitT` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChIfStageT` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChIdStageT` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `ChExStageT` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `ChMemStageT` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `ChWbStageT` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `ChCpuCoreT` | `rst_n` | 永久复位 | `tests/test_ch_cpu.cpp` |
| `ChCpuMemBridge` | `rst_n` | 永久复位 | `tests/test_ch_cpu_mem_bridge.cpp` |
| `NocRouter` | `rst_n` | 永久复位 | `tests/test_noc_router.cpp` |
| `NocMesh2D` | `rst_n` | 永久复位 | `tests/test_noc_router.cpp` |
| `ChStreamDCache` | `rst_n` | 永久复位 | `tests/test_ch_cache.cpp` |
| `ChStreamICache` | `rst_n` | 永久复位 | `tests/test_ch_cache.cpp` |
| `ChMemMappedRamSlave` | `rst_n` | 永久复位 | `tests/test_ch_dev.cpp` |
| `ChMemMappedRegBlock` | `rst_n` | 永久复位 | `tests/test_ch_dev.cpp` |
| `ChGpio` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp` |
| `ChUart` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp` |
| `ChTimer` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp` |
| `ChPwm` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp` |
| `ChI2c` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp` |
| `ChSpi` | `rst_n` | 永久复位 | `examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp` |
| `ChDma` | `rst_n` | 永久复位 | `tests/test_ch_dev_dma_engine.cpp` |
| `Rv32iSystemState` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `Rv32iExceptionUnit` | `rst_n` | 永久复位 | `include/ch-cpu/riscv/rv32i_compat.h` |
| `DCacheSync` | `strbe` | 写入放大 | `tests/chlib/test_cache_sync.cpp` |
| `ChRiscvMiniSocTop` | `rst_n` | 永久复位 | `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` |
| `ChRiscvSocAxi4LiteWrapper` | `rst_n` | 永久复位 | `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` |
| `ChRiscvSocApbWrapper` | `rst_n` | 永久复位 | `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` |

## ⚠️ 已知缺口（**如实登记** ⇒ 不编造判别性用例）

| 组件 | 端口 | 现状 | 为什么不是笔误 |
|---|---|---|---|
| — | — | **已关闭（2026-12-02）**：`AxiDma` 的 `rst_n` 缺口已由 change `rv32i-full-dma-boot-2026-12` 的 C1 批关闭 —— `tests/test_axi_dma.cpp` 重写为**行为判据**（`ch::ch_device` + `Simulator` + 逐拍驱动 `rst_n`，B7 用例专门判「复位后仍能完成事务」）⇒ 本行保留为**历史记录**，不再计入缺口 | 关闭判据 = 上表该行已改为真实指针（R3 双向核验通过）|

⚠️ **本表拒绝「编造指针」**：把 `tests/test_axi_dma.cpp` 写成 `AxiDma` 的判别性用例会让 R3 **假绿**
（该文件确实提到组件名）⇒ ⇒ 那正是本表要治的病（`chlib` 的 `fwft_fifo` / `sequence` 同型）。

⚠️ **缺口「被补上」的判据口径**（2026-11-03 收窄后放宽，实测过）：R3 判「缺口是否仍然存在」用
**「文件提到该组件 + 有测试台级 `set_input_value(...<port>...)`」**，**不**要求经 `ch_device`
实例化 —— 因为 `AxiDma` 的用法是**直接构造**（`AxiDma<32,32,4,16> dma(nullptr,"dma");`，
实测 `tests/test_axi_dma.cpp` 里 `ch_device`/`ch_module` 出现 **0** 次）⇒ ⇒ 用「实例化」判据会让
「补上覆盖」这件事**永远看不见** ⇒ ⇒ 缺口行永久过时。
⇒ 反向仍**保守**：wrapper 的 `io().<port> <<=` **不**算关闭缺口（转发 ≠ 行为覆盖）⇒ 宁可漏报。


## 设计豁免（无 `rst_n` 端口 · 非解析段）

> ⚠️ 本小节**不是**登记表行（4 列表行会被解析器当作需验证组件 ⇒ 组件没有 `ch_in<rst_n>`
> 会触发 R1 红）。此处的条目是**设计豁免**：组件按设计不持有 `rst_n` 端口，由现状测试指针背书。

- `ChCpuRegfile`（`ChRegfileT<Rv32iIsa>` · `include/ch-cpu/core/regfile.h`）：**无 `rst_n` 端口**
  —— 架构寄存器不随复位清零（ISA 可接受，ADR-096 D4）；现状测试指针 =
  `tests/test_ch_cpu.cpp` 的 `ch-cpu V2 regfile` 用例（x0 硬零 + WB→ID 写透）。

## 通用豁免机制（**窄 + 可见**）

形如：

```
// input_port_guard: intentionally-undriven <port>
```

- **窄**：文件名 MUST 含 `guard`（与既有 `rst_n_guard: intentionally-unwired` 同一纪律
  ⇒ ⇒ 往普通测试文件塞标记**不豁免**）；
- **可见**：CI MUST 打印 `::notice` 点名被豁免的文件（豁免**不是**静默的）；
- **旧标记兼容**：`rst_n_guard: intentionally-unwired` 继续有效（既有护栏在用）。

### ⚠️ 两个**输入口径相反**（已于 2026-11-03 实测修复）

| 判断 | 用哪份文本 | 为什么 |
|---|---|---|
| 「这个端口被驱动了吗」 | **剥注释后**的代码 | 注释里写 `set_input_value(...strbe...)` **不是**驱动 ⇒ 一段说明性注释就能让判据假绿 |
| 「这个文件豁免了吗」 | **未剥注释**的原文 | 标记**本身写在注释里** ⇒ 拿剥注释后的文本匹配**恒不命中** |

🔴 **这条曾经是坏的**：初版两处都用剥注释后的文本 ⇒ ⇒ 豁免机制**从未生效过**，
而**没有任何用例**能发现（无文件用它 ⇒ 无红无绿）⇒ 与 `fwft_fifo` / `stream_arbiter_sequence`
的「名字 over-promise」同型。现由 `scripts/lib/input_port_registry.py selftest-exemption`
（**7** 条纯函数级断言）钉住：该自检在修复前**会红**（已实测），并由 wrapper 的
`--self-test` 调用。


## 两条护栏的分工（**单一实现点**）

| 护栏 | 负责 | 不负责 |
|---|---|---|
| `scripts/verify_rst_n_wiring.sh` | **永久复位**类的**驱动检测**（per-TEST-CASE 粒度 + wrapper 转发 + helper 识别）| 不负责「哪些端口是必需的」（= 本表）|
| `scripts/verify_input_port_required_registry.sh` | **本表的双向校验**（登记 ⊆ 实际端口 · 实际端口 ⊆ 登记 · 判别性用例存在 · **写入放大**类的 file 级驱动网）+ **写入放大**类的驱动检测 | 不重复实现「永久复位」类的 per-case 检测（⇒ 避免两份实现漂移）|

## ⚠️ R2 扫描边界注记（**诚实登记 · 2026-12-16**）

`scripts/lib/input_port_registry.py::r2` 的**反向扫描根 = `include/**` only** ⇒ examples 侧声明了
`ch_in<ch_bool> rst_n` 的 wrapper（如 `StreamFullIc` / `StreamFullCoreIc` / `StreamMiniIc` / 未来的新 wrapper）
**不会被 R2 自动抓**。它们靠**主动登记**（本表行）+ R3 判别性用例指针承重；新增 examples wrapper
MUST 仍主动登记，不得以「R2 扫不到」为由留空。此口径与设计文档
`docs/architecture/stream-bus-product-line-design.md` §4 的「已知边界（写进登记表注记）」同源。

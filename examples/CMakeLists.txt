# examples/CMakeLists.txt
#
# `examples/` 的**聚合入口**。
#
# ⚠️ **为什么这个文件存在**：`examples/` 下的每个子目录各自有 CMakeLists.txt，
# 而**运行护栏**（`run_all_ported_tests.sh`）需要知道「**哪些 example 被跟踪**」。
# 若该集合散落在多处（脚本里硬编码 28 行 / 各子目录的 `add_executable` /
# `grep '^int main'` 的 32 个源文件），就会出现**新增即漏**的静默缺口
# —— 新 example 注册进 CMake 却忘了加进护栏 ⇒ 它**从未被运行**却看起来
# 「有覆盖」（与 `samples-regression-guard-2026-10` 治的病同型）。
#
# ⇒ **单一来源**：`CH_TRACKED_EXAMPLE_TARGETS` 同时驱动
#   ① 构建侧的聚合 target `all-examples`（本文件末尾）
#   ② 运行侧的护栏 `run_all_ported_tests.sh`
#      （它 `sed` 解析本文件的 `set(CH_TRACKED_EXAMPLE_TARGETS …)` 块，
#        范式对齐 `scripts/run_all_samples.sh:95-99` 解析
#        `samples/CMakeLists.txt` 的 `CH_SAMPLE_TARGETS`）
#
# ⚠️ **未被跟踪**的 main() 程序 / 测试二进制 MUST 登记进
# `examples/disabled_examples.txt`（带理由 + 归位条件）⇒ 「新增即漏」不再静默。
#
# ⚠️ `all-examples` **MUST 只含被跟踪的那 48 个** —— 不可整目录收编：
# `examples/riscv-mini/` 另有 14 个 Catch2 测试 target（+1 个只构建不注册，见
# `examples/disabled_examples.txt`），`examples/verilator/` 另有 3 个 demo。
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# 被运行护栏跟踪的 example target 列表 = 回归护栏 run_all_ported_tests.sh
# 的覆盖集合。
#
# 格式：一行一个 target 名（与 target 同名 ⇒ 二进制名 = target 名）。
# `# PHASE:` 注释是**展示用**的分段标记，护栏会原样打印成小节标题。
# ---------------------------------------------------------------------------
set(CH_TRACKED_EXAMPLE_TARGETS
    # PHASE: Phase 1: 基础移植验证
    tb_counter_simple_example
    tb_counter_example
    tb_fifo_stream_example
    tb_uart_tx_example
    tb_uart_rx_example

    # PHASE: Phase 2: 核心组件
    tb_pwm_example
    tb_gpio_example
    spi_controller_example
    i2c_controller_example
    timer_example

    # PHASE: Phase 2: 高级外设
    vga_controller_example
    ws2812_controller_example
    tb_quadrature_encoder_example
    sigma_delta_dac_example

    # PHASE: Phase 1-3: 辅助组件
    width_adapter_example
    assert_example
    phase1c_test

    # PHASE: Phase 3: Stream 组件
    tb_stream_mux_demo
    tb_stream_demux_demo
    tb_stream_arbiter_demo
    tb_stream_fork_demo
    tb_stream_safe_select_demo

    # PHASE: Phase 3A: AXI4 总线
    tb_axi4_lite_example
    tb_axi_soc_example
    tb_phase3a_example

    # PHASE: RISC-V Mini
    rv32i_phase1_test
    rv32i_phase2_test
    rv32i_phase3_test

    # PHASE: RISC-V Mini · SoC 产品面（三角色分离 · 与 axi4 / stream 同型）
    tb_rv32i_soc

    # PHASE: RV32I SoC 平台 · SoC 级产品单元（ADR-077 D1 · 两级顶层）
    tb_riscv_soc

    # PHASE: RV32I 平台 · **full 产品线**（ADR-078 · S4c-0 · 空壳 · 零功能）
    # ⚠️ 该 target **无 RTL 产物** ⇒ ⇒ 落选登记在
    #    `.rddf/checks/examples-rtl-sim-exclusions.tsv`（理由 = 无 RTL 产物 · RTL 从 S4c-1 起）
    tb_riscv_full_soc
    # riscv-full 产品线 · IP 级（核复合体）产品单元（ADR-077 D1 · ADR-078）
    tb_rv32i_full_core
    # stream-bus 产品线（ADR-088 · change stream-interface-hw-and-soc-2026-12 · b4）
    tb_stream_full_soc
    # stream-bus 产品线 · mini 线变体（ADR-088 D2 · change stream-interface-hw-and-soc-2026-12 · b6.5-①）
    tb_stream_riscv_mini
    # stream-bus 产品线 · IP 级第二形态（ADR-090 · change stream-full-core-ip-form-2026-12）
    tb_stream_full_core

    # PHASE: stream-native CPU 族（ADR-096 · change `ch-cpu-stream-native-2026-12`）
    tb_ch_riscv_mini
    # ch-riscv mini SoC（ADR-099 · change `ch-riscv-mini-soc-2026-12`）
    tb_ch_riscv_mini_soc

    # PHASE: 通用互连层真实协议示例集（ADR-094 / ADR-095）
    tb_ic_axi4_full_example
    tb_ic_axi4_lite_example
    tb_ic_apb_example
    tb_ic_wishbone_classic_example
    tb_ic_wishbone_pipelined_example
    tb_ic_ahb_lite_example
    tb_ic_avalon_mm_example
    tb_ic_tilelink_ul_example
    tb_ic_tilelink_uh_example
    tb_ic_axi4_stream_example
    tb_ic_tilelink_c_example
    tb_ic_chi_example
)

# ---------------------------------------------------------------------------
# 各示例子目录（从根 CMakeLists.txt 迁入 —— 见根文件
# `if(CPPHDL_BUILD_EXAMPLES)` 块内的 `add_subdirectory(examples)`）。
#
# ⚠️ 二进制目录与迁移前**完全一致**（`build/examples/<相对路径>/`），
#    因为 `add_subdirectory(examples)` 的 binary dir 就是 `build/examples`。
# ---------------------------------------------------------------------------

# SpinalHDL 移植示例
add_subdirectory(spinalhdl-ported/counter)
add_subdirectory(spinalhdl-ported/uart)
add_subdirectory(spinalhdl-ported/fifo)
add_subdirectory(spinalhdl-ported/width_adapter)
add_subdirectory(spinalhdl-ported/pwm)
add_subdirectory(spinalhdl-ported/gpio)
add_subdirectory(spinalhdl-ported/spi)
add_subdirectory(spinalhdl-ported/i2c)
add_subdirectory(spinalhdl-ported/timer)
add_subdirectory(spinalhdl-ported/assert)
add_subdirectory(spinalhdl-ported/phase1c)
add_subdirectory(spinalhdl-ported/uart_rx)
add_subdirectory(spinalhdl-ported/vga)
add_subdirectory(spinalhdl-ported/ws2812)
add_subdirectory(spinalhdl-ported/quadrature_encoder)
add_subdirectory(spinalhdl-ported/sigma_delta_dac)

# Phase 3: Stream 组件
add_subdirectory(stream)

# Phase 4: Verilator 仿真后端示例 (ADR-035)
add_subdirectory(verilator)

# Phase 3: AXI4 总线系统
add_subdirectory(axi4)

# Phase 3A: RISC-V SoC
# add_subdirectory(riscv)  # Deprecated, use riscv-mini
add_subdirectory(riscv-mini)  # Phase B: API 兼容,已启用

# RV32I SoC 平台：SoC 级产品单元（ADR-077 D1 · 核复合体仍住 riscv-mini）
add_subdirectory(riscv-soc)

# RV32I 平台 · **full 产品线**（ADR-078 · S4c-0 · **空壳** · 零功能）
# ⚠️ 该目录的 target **不进** `CH_TRACKED_EXAMPLE_TARGETS` 的「产品程序」之外的角色：
#    `tb_riscv_full_soc` 是产品级可执行（进跟踪集合）· `test_rv32i_full_soc` 是 Catch2 判据（进 CTest）。
add_subdirectory(riscv-full-soc)

# stream-bus 产品线（ADR-088 并行轨 · change `stream-interface-hw-and-soc-2026-12`）
# ⚠️ 归线 = riscv-full 线 members（`.rddf-line.yaml`）⇒ 其 ctest target 计 riscv-full 桶。
add_subdirectory(stream-full-soc)

# stream-bus 产品线 · mini 线 stream 变体（ADR-088 · b6 · 归线 riscv-mini）
add_subdirectory(stream-riscv-mini)

# stream-bus 产品线 · IP 级第二形态（ADR-090 · 归线 riscv-full）
add_subdirectory(stream-full-core)

# RV32I 平台 · **full 产品线** · **IP 级目录**（ADR-078 · change
# `rv32i-full-soc-assembly-2026-12` · C2 批）
# ⚠️ 当前只有**核装配的端到端 smoke**（`test_rv32i_full_core` · 进 CTest）；
#    产品级可执行（`tb_rv32i_full`）在 C3 批随 SoC 级顶层接线一起落地。
add_subdirectory(riscv-full)

# 通用互连层真实协议示例集（ADR-095）
add_subdirectory(interconnect)

# stream-native CPU 族示例（ADR-096 · D3）
add_subdirectory(ch-riscv-mini)

# ch-riscv SoC 共享组装层 + mini SoC 示例（ADR-099 · change `ch-riscv-mini-soc-2026-12`）
add_subdirectory(ch-riscv-soc-common)
add_subdirectory(ch-riscv-mini-soc)

# ch-dev / ch-cache 器件级完整业务场景（**独立 change** `ch-verif-dev-cache-scenarios-2026-12`
# · **与 ADR-105 解耦** —— 不依赖流族新能力 ⇒ 不计入 ADR-105 表 B 求和）：
# 器件真值表 / 预装载图案驱动 ⇒ 期望与激励同源（禁抄仿真输出）。
add_subdirectory(ch-dev)
add_subdirectory(ch-cache)

# ---------------------------------------------------------------------------
# 聚合 target：一次构建全部**被跟踪**的 example。
#
# 镜像 samples 侧既有的 `all-samples`（samples/CMakeLists.txt 末尾）——
# CI job 用它构建护栏所需的全部二进制，避免构建整个测试套件。
# ---------------------------------------------------------------------------
add_custom_target(all-examples)
add_dependencies(all-examples ${CH_TRACKED_EXAMPLE_TARGETS})

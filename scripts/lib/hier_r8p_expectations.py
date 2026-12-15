#!/usr/bin/env python3
"""hier_r8p_expectations.py —— R8′ 的**手推**顶层端口期望集（每单元一条 tuple）。

⚠️ **本文件的字面量 MUST 手推**（禁从产物输出抄/反推：抄了 = 判据自证 ⇒ 恒绿）。
    每条 tuple 的推导指针写在各 `# ↳` 注释里；规则统一为：
      · 端口名 = `top_<C++ 成员名>`（ADR-075 E1）
      · 顺序 = `__io` 的**声明顺序**（框架 2 根在前：`default_clock` / `default_reset`）
      · 方向/位宽 = `ch_in`/`ch_out` 的模板实参

⚠️ 键 = `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `target` 列（`kind=hier` 行），**逐字**。
"""

# ── riscv-mini（53 根）──────────────────────────────────────────────────────
# ↳ 推导源 = `examples/riscv-mini/src/rv32i_core_top.h` 的 `__io`（12 in + 39 out）
#   + 框架 2 ⇒ 声明顺序即端口顺序（S4a 起 +19 根 `axil_*`）
_RISCV_MINI = [
    # 框架基础设施（2）
    ("default_clock", "INPUT", 1),
    ("default_reset", "INPUT", 1),
    # 根自有输入（4 · `__io` 声明顺序）
    ("top_ext_rst", "INPUT", 1),
    ("top_prog_we", "INPUT", 1),
    ("top_prog_addr", "INPUT", 32),
    ("top_prog_data", "INPUT", 32),
    # 根自有输入（S4a 追加 8 根 · `axil_*` 的 in 面）
    ("top_axil_awready", "INPUT", 1),
    ("top_axil_wready", "INPUT", 1),
    ("top_axil_bresp", "INPUT", 2),
    ("top_axil_bvalid", "INPUT", 1),
    ("top_axil_arready", "INPUT", 1),
    ("top_axil_rdata", "INPUT", 32),
    ("top_axil_rresp", "INPUT", 2),
    ("top_axil_rvalid", "INPUT", 1),
    # 根自有输出（28 · `__io` 声明顺序）
    ("top_obs_instr_addr", "OUTPUT", 32),
    ("top_obs_data_addr", "OUTPUT", 32),
    ("top_obs_data_write_data", "OUTPUT", 32),
    ("top_obs_data_write_en", "OUTPUT", 1),
    ("top_obs_perf_cycles", "OUTPUT", 48),
    ("top_obs_perf_instructions", "OUTPUT", 48),
    ("top_obs_perf_branch_count", "OUTPUT", 32),
    ("top_obs_perf_branch_mispredict", "OUTPUT", 32),
    ("top_obs_perf_load_use_stalls", "OUTPUT", 32),
    ("top_obs_perf_control_stalls", "OUTPUT", 32),
    ("top_dbg_id_instr", "OUTPUT", 32),
    ("top_dbg_id_pc", "OUTPUT", 32),
    ("top_dbg_id_valid", "OUTPUT", 1),
    ("top_dbg_id_is_branch", "OUTPUT", 1),
    ("top_dbg_id_is_load", "OUTPUT", 1),
    ("top_dbg_id_is_store", "OUTPUT", 1),
    ("top_dbg_branch_taken", "OUTPUT", 1),
    ("top_dbg_wb_write_en", "OUTPUT", 1),
    ("top_dbg_wb_write_data", "OUTPUT", 32),
    ("top_dbg_wb_rd_addr", "OUTPUT", 5),
    ("top_dbg_exmem_alu_result", "OUTPUT", 32),
    ("top_dbg_exmem_imm", "OUTPUT", 32),
    ("top_dbg_exmem_rs2_data", "OUTPUT", 32),
    ("top_obs_data_rdata", "OUTPUT", 32),
    ("top_dbg_exmem_valid", "OUTPUT", 1),
    ("top_dbg_mem_valid_out", "OUTPUT", 1),
    ("top_dbg_load_use_detected", "OUTPUT", 1),
    ("top_dbg_illegal_reason", "OUTPUT", 2),
    # 根自有输出（S4a 追加 11 根 · `axil_*` 的 out 面）
    ("top_axil_awaddr", "OUTPUT", 32),
    ("top_axil_awprot", "OUTPUT", 2),
    ("top_axil_awvalid", "OUTPUT", 1),
    ("top_axil_wdata", "OUTPUT", 32),
    ("top_axil_wstrb", "OUTPUT", 4),
    ("top_axil_wvalid", "OUTPUT", 1),
    ("top_axil_bready", "OUTPUT", 1),
    ("top_axil_araddr", "OUTPUT", 32),
    ("top_axil_arprot", "OUTPUT", 2),
    ("top_axil_arvalid", "OUTPUT", 1),
    ("top_axil_rready", "OUTPUT", 1),
]

# ── riscv-full-soc（9 根）──────────────────────────────────────────────────
# ↳ 推导源 = `examples/riscv-full-soc/src/rv32i_full_soc_top.h` 的 `__io`：
#   ext_rst(1) · prog_we(1) · prog_addr(32) · prog_data(32)
#   · store_count(16) · writeback_count(16) · line_id(32)  ⇒ + 框架 2 = 9
_RISCV_FULL_SOC = [
    ("default_clock", "INPUT", 1),
    ("default_reset", "INPUT", 1),
    ("top_ext_rst", "INPUT", 1),
    ("top_prog_we", "INPUT", 1),
    ("top_prog_addr", "INPUT", 32),
    ("top_prog_data", "INPUT", 32),
    ("top_store_count", "OUTPUT", 16),
    ("top_writeback_count", "OUTPUT", 16),
    ("top_line_id", "OUTPUT", 32),
]

# ── stream-full-soc（9 根）────────────────────────────────────────────────
# ↳ 推导源 = `examples/stream-full-soc/src/stream_full_soc_top.h` 的 `__io`：
#   与 legacy full SoC **逐字同集**（ADR-088 D5 · 差分 harness 共享）
_STREAM_FULL_SOC = [
    ("default_clock", "INPUT", 1),
    ("default_reset", "INPUT", 1),
    ("top_ext_rst", "INPUT", 1),
    ("top_prog_we", "INPUT", 1),
    ("top_prog_addr", "INPUT", 32),
    ("top_prog_data", "INPUT", 32),
    ("top_store_count", "OUTPUT", 16),
    ("top_writeback_count", "OUTPUT", 16),
    ("top_line_id", "OUTPUT", 32),
]

# ── stream-mini（53 根）───────────────────────────────────────────────────
# ↳ 推导源 = 与 `riscv-mini` **逐字同集**（drop-in 变体 · 核的 53 根产品端口面）
#   ⇒ **复用同一列表对象**，不复制第二份（复制即漂移源）
_STREAM_MINI = _RISCV_MINI

# ── riscv-full · IP 级（117 根）────────────────────────────────────────────
# ↳ 推导源 = `examples/riscv-full/src/rv32i_full_core_top.h` 的 `__io` 声明顺序
#   （框架 2 在前；输入/输出按 `__io` 声明顺序 · 与 `examples/riscv-full/AGENTS.md`
#   的 117 行契约表逐字一致：38 INPUT + 77 OUTPUT + 框架 2）
_RISCV_FULL_CORE = [
    ("default_clock", "INPUT", 1),
    ("default_reset", "INPUT", 1),
    ("top_ext_rst", "INPUT", 1),
    ("top_axil_awready", "INPUT", 1),
    ("top_axil_wready", "INPUT", 1),
    ("top_axil_bresp", "INPUT", 2),
    ("top_axil_bvalid", "INPUT", 1),
    ("top_axil_arready", "INPUT", 1),
    ("top_axil_rdata", "INPUT", 32),
    ("top_axil_rresp", "INPUT", 2),
    ("top_axil_rvalid", "INPUT", 1),
    ("top_dma_aw_addr", "INPUT", 32),
    ("top_dma_aw_id", "INPUT", 4),
    ("top_dma_aw_len", "INPUT", 4),
    ("top_dma_aw_size", "INPUT", 3),
    ("top_dma_aw_burst", "INPUT", 2),
    ("top_dma_aw_valid", "INPUT", 1),
    ("top_dma_w_data", "INPUT", 32),
    ("top_dma_w_strb", "INPUT", 4),
    ("top_dma_w_last", "INPUT", 1),
    ("top_dma_w_valid", "INPUT", 1),
    ("top_dma_b_ready", "INPUT", 1),
    ("top_d_arready", "INPUT", 1),
    ("top_d_awready", "INPUT", 1),
    ("top_d_wready", "INPUT", 1),
    ("top_d_rdata", "INPUT", 32),
    ("top_d_rresp", "INPUT", 2),
    ("top_d_rlast", "INPUT", 1),
    ("top_d_rvalid", "INPUT", 1),
    ("top_i_awready", "INPUT", 1),
    ("top_i_wready", "INPUT", 1),
    ("top_i_bid", "INPUT", 4),
    ("top_i_bresp", "INPUT", 2),
    ("top_i_bvalid", "INPUT", 1),
    ("top_i_arready", "INPUT", 1),
    ("top_i_rdata", "INPUT", 32),
    ("top_i_rid", "INPUT", 4),
    ("top_i_rresp", "INPUT", 2),
    ("top_i_rlast", "INPUT", 1),
    ("top_i_rvalid", "INPUT", 1),
    ("top_obs_instr_addr", "OUTPUT", 32),
    ("top_obs_data_addr", "OUTPUT", 32),
    ("top_obs_data_write_data", "OUTPUT", 32),
    ("top_obs_data_write_en", "OUTPUT", 1),
    ("top_obs_perf_cycles", "OUTPUT", 48),
    ("top_obs_perf_instructions", "OUTPUT", 48),
    ("top_obs_perf_branch_count", "OUTPUT", 32),
    ("top_obs_perf_branch_mispredict", "OUTPUT", 32),
    ("top_obs_perf_load_use_stalls", "OUTPUT", 32),
    ("top_obs_perf_control_stalls", "OUTPUT", 32),
    ("top_dbg_id_instr", "OUTPUT", 32),
    ("top_dbg_id_pc", "OUTPUT", 32),
    ("top_dbg_id_valid", "OUTPUT", 1),
    ("top_dbg_id_is_branch", "OUTPUT", 1),
    ("top_dbg_id_is_load", "OUTPUT", 1),
    ("top_dbg_id_is_store", "OUTPUT", 1),
    ("top_dbg_branch_taken", "OUTPUT", 1),
    ("top_dbg_wb_write_en", "OUTPUT", 1),
    ("top_dbg_wb_write_data", "OUTPUT", 32),
    ("top_dbg_wb_rd_addr", "OUTPUT", 5),
    ("top_dbg_exmem_alu_result", "OUTPUT", 32),
    ("top_dbg_exmem_imm", "OUTPUT", 32),
    ("top_dbg_exmem_rs2_data", "OUTPUT", 32),
    ("top_obs_data_rdata", "OUTPUT", 32),
    ("top_dbg_exmem_valid", "OUTPUT", 1),
    ("top_dbg_mem_valid_out", "OUTPUT", 1),
    ("top_dbg_load_use_detected", "OUTPUT", 1),
    ("top_dbg_illegal_reason", "OUTPUT", 2),
    ("top_axil_awaddr", "OUTPUT", 32),
    ("top_axil_awprot", "OUTPUT", 2),
    ("top_axil_awvalid", "OUTPUT", 1),
    ("top_axil_wdata", "OUTPUT", 32),
    ("top_axil_wstrb", "OUTPUT", 4),
    ("top_axil_wvalid", "OUTPUT", 1),
    ("top_axil_bready", "OUTPUT", 1),
    ("top_axil_araddr", "OUTPUT", 32),
    ("top_axil_arprot", "OUTPUT", 2),
    ("top_axil_arvalid", "OUTPUT", 1),
    ("top_axil_rready", "OUTPUT", 1),
    ("top_dma_aw_ready", "OUTPUT", 1),
    ("top_dma_w_ready", "OUTPUT", 1),
    ("top_dma_b_id", "OUTPUT", 4),
    ("top_dma_b_resp", "OUTPUT", 2),
    ("top_dma_b_valid", "OUTPUT", 1),
    ("top_d_araddr", "OUTPUT", 32),
    ("top_d_arlen", "OUTPUT", 4),
    ("top_d_arsize", "OUTPUT", 3),
    ("top_d_arburst", "OUTPUT", 2),
    ("top_d_arvalid", "OUTPUT", 1),
    ("top_d_awaddr", "OUTPUT", 32),
    ("top_d_awlen", "OUTPUT", 4),
    ("top_d_awsize", "OUTPUT", 3),
    ("top_d_awburst", "OUTPUT", 2),
    ("top_d_awvalid", "OUTPUT", 1),
    ("top_d_wdata", "OUTPUT", 32),
    ("top_d_wstrb", "OUTPUT", 4),
    ("top_d_wlast", "OUTPUT", 1),
    ("top_d_wvalid", "OUTPUT", 1),
    ("top_d_rready", "OUTPUT", 1),
    ("top_i_awaddr", "OUTPUT", 32),
    ("top_i_awid", "OUTPUT", 4),
    ("top_i_awlen", "OUTPUT", 4),
    ("top_i_awsize", "OUTPUT", 3),
    ("top_i_awburst", "OUTPUT", 2),
    ("top_i_awvalid", "OUTPUT", 1),
    ("top_i_wdata", "OUTPUT", 32),
    ("top_i_wstrb", "OUTPUT", 4),
    ("top_i_wlast", "OUTPUT", 1),
    ("top_i_wvalid", "OUTPUT", 1),
    ("top_i_bready", "OUTPUT", 1),
    ("top_i_araddr", "OUTPUT", 32),
    ("top_i_arid", "OUTPUT", 4),
    ("top_i_arlen", "OUTPUT", 4),
    ("top_i_arsize", "OUTPUT", 3),
    ("top_i_arburst", "OUTPUT", 2),
    ("top_i_arvalid", "OUTPUT", 1),
    ("top_i_rready", "OUTPUT", 1),
]

EXPECTED = {
    "riscv-mini-rv32i-soc-hier": _RISCV_MINI,
    "riscv-full-rv32i-core-hier": _RISCV_FULL_CORE,
    "riscv-full-rv32i-soc-hier": _RISCV_FULL_SOC,
    "stream-full-rv32i-soc-hier": _STREAM_FULL_SOC,
    "stream-mini-rv32i-soc-hier": _STREAM_MINI,
}

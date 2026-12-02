// examples/riscv-full/tests/full_core_harness.h
//
// **full 线核级判据的被测装配**（test-only · **不是**产品头）
//
// ⚠️ **为什么需要它**（C-B5a a1 批 · change `rv32i-full-interconnect-2026-12`）：
//   用户裁决 2026-12-02「**完整核纯化**」⇒ ⇒ 核（`Rv32iFullCoreTop`）**零 TCM**：
//   I-TCM / D-TCM 移到 **SoC 级**。
//   ⇒ ⇒ 核级判据（取指 smoke / 两线取指分叉 / MMIO 通道）**必须带一层 TCM 装配**才能跑
//   ⇒ ⇒ 本头就是那层**最小装配**（核 + SoC 级 I/D-TCM 从口 + `ch_mem`），
//   并把它要看/要驱动的信号**透出成根端口**。
//
// ⚠️ **它不是 SoC 顶层**（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`）的复制品：
//   差异是 **① 没有 Lite 互联 / DMA / 源内存**（核级判据不需要）
//   **② MMIO 主口 19 根直接透出**给 TB 的从设备（SoC 里它接 Lite 互联）
//   **③ 观测/诊断口透出**（SoC 里它们是内部信号 ⇒ ADR-072 D1 的观测盲区）。
//   ⇒ ⇒ 两处的 TCM 装配是**同构**的（都在 `describe()` 里内联 `ch_mem` + `TcmAxiSlave`）。
//
// ⚠️ **本文件只在 `tests/` 里被 include** ⇒ 不进产品产物、不进 `examples-rtl-*` 期望源。

#pragma once

#include "ch.hpp"
#include "component.h"

#include "axi4/byte_lane.h"
#include "axi4/tcm_axi_slave.h"
#include "rv32i_full_core_top.h"

#include <cstdint>
#include <vector>

namespace full_test {

using namespace ch::core;

/// 被测装配：**核（零 TCM）+ SoC 级 I/D-TCM**
class FullCoreHarness : public ch::Component {
public:
    __io(
        // ---- 复位 / 装载（与核顶层同极性；装载写 **SoC 级 I-TCM**）----
        ch_in<ch_bool>      ext_rst{"ext_rst"};
        ch_in<ch_bool>      prog_we{"prog_we"};
        ch_in<ch_uint<32>>  prog_addr{"prog_addr"};
        ch_in<ch_uint<32>>  prog_data{"prog_data"};

        // ---- MMIO 主口（核 → TB 的 AXI4-Lite 从设备 · 19 根直连）----
        ch_out<ch_uint<32>> axil_awaddr{"axil_awaddr"};
        ch_out<ch_uint<2>>  axil_awprot{"axil_awprot"};
        ch_out<ch_bool>     axil_awvalid{"axil_awvalid"};
        ch_in<ch_bool>      axil_awready{"axil_awready"};
        ch_out<ch_uint<32>> axil_wdata{"axil_wdata"};
        ch_out<ch_uint<4>>  axil_wstrb{"axil_wstrb"};
        ch_out<ch_bool>     axil_wvalid{"axil_wvalid"};
        ch_in<ch_bool>      axil_wready{"axil_wready"};
        ch_in<ch_uint<2>>   axil_bresp{"axil_bresp"};
        ch_in<ch_bool>      axil_bvalid{"axil_bvalid"};
        ch_out<ch_bool>     axil_bready{"axil_bready"};
        ch_out<ch_uint<32>> axil_araddr{"axil_araddr"};
        ch_out<ch_uint<2>>  axil_arprot{"axil_arprot"};
        ch_out<ch_bool>     axil_arvalid{"axil_arvalid"};
        ch_in<ch_bool>      axil_arready{"axil_arready"};
        ch_in<ch_uint<32>>  axil_rdata{"axil_rdata"};
        ch_in<ch_uint<2>>   axil_rresp{"axil_rresp"};
        ch_in<ch_bool>      axil_rvalid{"axil_rvalid"};
        ch_out<ch_bool>     axil_rready{"axil_rready"};

        // ---- 观测 / 诊断（核内部信号 · SoC 级是观测盲区 ⇒ 这里透出）----
        ch_out<ch_uint<32>> obs_instr_addr{"obs_instr_addr"};
        ch_out<ch_uint<32>> obs_data_addr{"obs_data_addr"};
        ch_out<ch_uint<32>> obs_data_write_data{"obs_data_write_data"};
        ch_out<ch_bool>     obs_data_write_en{"obs_data_write_en"};
        ch_out<ch_uint<48>> obs_perf_instructions{"obs_perf_instructions"};
        ch_out<ch_uint<32>> obs_data_rdata{"obs_data_rdata"};
        ch_out<ch_bool>     dbg_id_valid{"dbg_id_valid"};
        ch_out<ch_uint<32>> dbg_id_instr{"dbg_id_instr"};
        ch_out<ch_uint<32>> dbg_id_pc{"dbg_id_pc"};
        ch_out<ch_uint<2>>  dbg_illegal_reason{"dbg_illegal_reason"};
    )

    FullCoreHarness(ch::Component *parent = nullptr,
                    const std::string &name = "full_core_harness",
                    const std::vector<uint32_t> &itcm_init = {},
                    const std::vector<uint32_t> &dtcm_init = {})
        : ch::Component(parent, name), itcm_init_(itcm_init), dtcm_init_(dtcm_init) {}

    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using Core = riscv_full::Rv32iFullCoreTop;
        constexpr unsigned kAw = Core::kTcmAddrWidth;

        ch::ch_layer<Core> core{"core", "Rv32iFullCoreTop"};
        ch::ch_layer<axi4::TcmAxiSlave<32, 32, kAw>> islave{"islave", "TcmAxiSlave"};
        ch::ch_layer<axi4::TcmAxiSlave<32, 32, kAw>> dslave{"dslave", "TcmAxiSlave"};
        // ⚠️ TCM 存储 = **内联 `ch_mem`**（`ch_layer<DataTCM>` 会打坏层次化发射器）
        ch_mem<ch_uint<32>, 1u << kAw> itcm(itcm_init_, "itcm");
        ch_mem<ch_uint<32>, 1u << kAw> dtcm(dtcm_init_, "dtcm");

        islave.io().rst_n <<= !io().ext_rst;
        dslave.io().rst_n <<= !io().ext_rst;

        // ---- 核的 D 侧 ↔ SoC 级 D-TCM（直连 · 无互连：本装配只服务核级判据）----
        dslave.io().ar_addr  <<= core.io().d_araddr;
        dslave.io().ar_id    <<= ch_uint<4>(0_d);
        dslave.io().ar_len   <<= core.io().d_arlen;
        dslave.io().ar_size  <<= core.io().d_arsize;
        dslave.io().ar_burst <<= core.io().d_arburst;
        dslave.io().ar_valid <<= core.io().d_arvalid;
        core.io().d_arready  <<= dslave.io().ar_ready;
        core.io().d_rdata    <<= dslave.io().r_data;
        core.io().d_rresp    <<= dslave.io().r_resp;
        core.io().d_rlast    <<= dslave.io().r_last;
        core.io().d_rvalid   <<= dslave.io().r_valid;
        dslave.io().r_ready  <<= core.io().d_rready;

        dslave.io().aw_addr  <<= core.io().d_awaddr;
        dslave.io().aw_id    <<= ch_uint<4>(0_d);
        dslave.io().aw_len   <<= core.io().d_awlen;
        dslave.io().aw_size  <<= core.io().d_awsize;
        dslave.io().aw_burst <<= core.io().d_awburst;
        dslave.io().aw_valid <<= core.io().d_awvalid;
        core.io().d_awready  <<= dslave.io().aw_ready;
        dslave.io().w_data   <<= core.io().d_wdata;
        dslave.io().w_strb   <<= core.io().d_wstrb;
        dslave.io().w_last   <<= core.io().d_wlast;
        dslave.io().w_valid  <<= core.io().d_wvalid;
        core.io().d_wready   <<= dslave.io().w_ready;
        // ⚠️ D-L1 是 **write-through**（无 B 通道）⇒ 写响应直接吞掉
        dslave.io().bready <<= ch_bool(true);

        // ---- 核的 I 侧（共口 mux 的 s 面）↔ SoC 级 I-TCM ----
        islave.io().aw_addr  <<= core.io().i_awaddr;
        islave.io().aw_id    <<= core.io().i_awid;
        islave.io().aw_len   <<= core.io().i_awlen;
        islave.io().aw_size  <<= core.io().i_awsize;
        islave.io().aw_burst <<= core.io().i_awburst;
        islave.io().aw_valid <<= core.io().i_awvalid;
        core.io().i_awready  <<= islave.io().aw_ready;
        islave.io().w_data   <<= core.io().i_wdata;
        islave.io().w_strb   <<= core.io().i_wstrb;
        islave.io().w_last   <<= core.io().i_wlast;
        islave.io().w_valid  <<= core.io().i_wvalid;
        core.io().i_wready   <<= islave.io().w_ready;
        core.io().i_bid      <<= islave.io().bid;
        core.io().i_bresp    <<= islave.io().bresp;
        core.io().i_bvalid   <<= islave.io().bvalid;
        islave.io().bready   <<= core.io().i_bready;

        islave.io().ar_addr  <<= core.io().i_araddr;
        islave.io().ar_id    <<= core.io().i_arid;
        islave.io().ar_len   <<= core.io().i_arlen;
        islave.io().ar_size  <<= core.io().i_arsize;
        islave.io().ar_burst <<= core.io().i_arburst;
        islave.io().ar_valid <<= core.io().i_arvalid;
        core.io().i_arready  <<= islave.io().ar_ready;
        core.io().i_rdata    <<= islave.io().r_data;
        core.io().i_rid      <<= islave.io().r_id;
        core.io().i_rresp    <<= islave.io().r_resp;
        core.io().i_rlast    <<= islave.io().r_last;
        core.io().i_rvalid   <<= islave.io().r_valid;
        islave.io().r_ready  <<= core.io().i_rready;

        // ---- 装载（`prog_*` 写 SoC 级 I-TCM · **优先**于 AXI 写）----
        ch_bool prog_active(io().prog_we.impl());
        auto itcm_waddr = select(prog_active, bits<kAw - 1, 0>(io().prog_addr),
                                 islave.io().tcm_addr);
        auto itcm_wwrite = select(prog_active, ch_bool(true), islave.io().tcm_write);
        auto itcm_wdata = select(prog_active, io().prog_data, islave.io().tcm_wdata);
        auto itcm_wstrbe = select(prog_active, ch_uint<4>(0xF_h), islave.io().tcm_strbe);
        auto itcm_wvalid = select(prog_active, ch_bool(true), islave.io().tcm_valid);
        // 字节写 = **读-改-写**（`ch_mem::write` 只写整字）
        ch_uint<32> itcm_old;
        itcm_old <<= itcm.aread(itcm_waddr);
        auto itcm_lane = axi4::detail::byte_lane_mask<32>(itcm_wstrbe);
        auto itcm_merge = axi4::detail::byte_lane_apply<32, 32>(itcm_old, itcm_wdata, itcm_lane);
        itcm.write(itcm_waddr, itcm_merge, itcm_wvalid & itcm_wwrite);
        auto itcm_rd = itcm.sread(itcm_waddr, ch_bool(itcm_wvalid.impl()));
        islave.io().tcm_rdata <<= itcm_rd;
        islave.io().tcm_ready <<= !prog_active;

        // ---- SoC 级 D-TCM 的 TCM 侧（无装载口）----
        ch_uint<32> dtcm_old;
        dtcm_old <<= dtcm.aread(dslave.io().tcm_addr);
        auto dtcm_lane = axi4::detail::byte_lane_mask<32>(dslave.io().tcm_strbe);
        auto dtcm_merge =
            axi4::detail::byte_lane_apply<32, 32>(dtcm_old, dslave.io().tcm_wdata, dtcm_lane);
        dtcm.write(dslave.io().tcm_addr, dtcm_merge,
                   dslave.io().tcm_valid & dslave.io().tcm_write);
        auto dtcm_rd = dtcm.sread(dslave.io().tcm_addr, ch_bool(dslave.io().tcm_valid.impl()));
        dslave.io().tcm_rdata <<= dtcm_rd;
        dslave.io().tcm_ready <<= ch_bool(true);

        // ---- 核的其余输入 / 透出 ----
        core.io().ext_rst <<= io().ext_rst;

        core.io().axil_awready <<= io().axil_awready;
        core.io().axil_wready  <<= io().axil_wready;
        core.io().axil_bresp   <<= io().axil_bresp;
        core.io().axil_bvalid  <<= io().axil_bvalid;
        core.io().axil_arready <<= io().axil_arready;
        core.io().axil_rdata   <<= io().axil_rdata;
        core.io().axil_rresp   <<= io().axil_rresp;
        core.io().axil_rvalid  <<= io().axil_rvalid;
        io().axil_awaddr  <<= core.io().axil_awaddr;
        io().axil_awprot  <<= core.io().axil_awprot;
        io().axil_awvalid <<= core.io().axil_awvalid;
        io().axil_wdata   <<= core.io().axil_wdata;
        io().axil_wstrb   <<= core.io().axil_wstrb;
        io().axil_wvalid  <<= core.io().axil_wvalid;
        io().axil_bready  <<= core.io().axil_bready;
        io().axil_araddr  <<= core.io().axil_araddr;
        io().axil_arprot  <<= core.io().axil_arprot;
        io().axil_arvalid <<= core.io().axil_arvalid;
        io().axil_rready  <<= core.io().axil_rready;

        io().obs_instr_addr        <<= core.io().obs_instr_addr;
        io().obs_data_addr         <<= core.io().obs_data_addr;
        io().obs_data_write_data   <<= core.io().obs_data_write_data;
        io().obs_data_write_en     <<= core.io().obs_data_write_en;
        io().obs_perf_instructions <<= core.io().obs_perf_instructions;
        io().obs_data_rdata        <<= core.io().obs_data_rdata;
        io().dbg_id_valid          <<= core.io().dbg_id_valid;
        io().dbg_id_instr          <<= core.io().dbg_id_instr;
        io().dbg_id_pc             <<= core.io().dbg_id_pc;
        io().dbg_illegal_reason    <<= core.io().dbg_illegal_reason;
    }
};

}  // namespace full_test

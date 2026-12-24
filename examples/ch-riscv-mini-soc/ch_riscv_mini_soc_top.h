#pragma once
// examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h
//
// mini 档 ch-riscv SoC 根（ADR-099 D1/D5/D7）。
// · 拓扑 = MemMappedCore<M=2,S=3>（s0 RAM / s1 MMIO / s2 对外扩展窗口）
// · 根自有观测量 = SoC 自有（不是核内 dbg_*/obs_* 直通）
#include "ch_riscv_soc_compat.h"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "ch_soc_direct_path.h"
#include "ch_riscv_soc_core.h"
#include "ch_riscv_soc_axi4_lite_wrapper.h"
#include "ch_riscv_soc_port_wiring.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"

#include <string>

namespace ch::ch_riscv_mini_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

class ChRiscvMiniSocTop : public ch::Component {
    using Seam = ch::ch_riscv_soc::ChSocDirectPath<32, 1, 32, 4>;
    using CoreT = ch::ch_riscv_soc::ChRiscvSocCore<Seam, Seam>;
    using WrapT = ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> prog_we{"prog_we"};
        ch_in<ch_uint<32>> prog_addr{"prog_addr"};
        ch_in<ch_uint<32>> prog_data{"prog_data"};
        ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
        ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
        ch_out<ch_bool> obs_data_err{"obs_data_err"};
        ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
        ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
        ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
        ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
        ch::interconnect::proto::Axi4LiteSlavePorts<32, 32, 4> axi{"axi_"};
    )

    ChRiscvMiniSocTop(ch::Component *parent = nullptr,
                      const std::string &name = "ch_riscv_mini_soc_top")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // 共享 core inline（其内部 >64-bit stage payload 不进顶层端口面）；
        // 协议薄 wrapper 成层（层次化产物 = 2 module：top + wrapper）。
        ch::ch_module<CoreT> core{"core"};
        ch::ch_layer<WrapT> wrapper{"axi_wrapper", "ChRiscvSocAxi4LiteWrapper"};
        core.io().rst_n <<= rst_n;
        wrapper.io().rst_n <<= rst_n;

        core.io().prog_we <<= ch_bool(io().prog_we.impl());
        core.io().prog_addr <<= ch_uint<32>(io().prog_addr.impl());
        core.io().prog_data <<= ch_uint<32>(io().prog_data.impl());

        // 共享 core 的 s2（请求出 / 应答入）↔ 薄 wrapper 的 canonical 侧
        ch::ch_riscv_soc::detail::wire_slave_ports_to_master_ports(
            core.io().s2, wrapper.io().core_side);

        // 薄 wrapper 协议引脚 ↔ 根协议引脚（同向 pass-through）
        auto &w = wrapper.io().axi;
        io().axi.awaddr <<= ch_uint<32>(w.awaddr.impl());
        io().axi.awsize <<= ch_uint<3>(w.awsize.impl());
        io().axi.awprot <<= ch_uint<3>(w.awprot.impl());
        io().axi.awvalid <<= ch_bool(w.awvalid.impl());
        w.awready <<= ch_bool(io().axi.awready.impl());
        io().axi.wdata <<= ch_uint<32>(w.wdata.impl());
        io().axi.wstrb <<= ch_uint<4>(w.wstrb.impl());
        io().axi.wvalid <<= ch_bool(w.wvalid.impl());
        w.wready <<= ch_bool(io().axi.wready.impl());
        io().axi.bready <<= ch_bool(w.bready.impl());
        w.bresp <<= ch_uint<2>(io().axi.bresp.impl());
        w.bvalid <<= ch_bool(io().axi.bvalid.impl());
        io().axi.araddr <<= ch_uint<32>(w.araddr.impl());
        io().axi.arsize <<= ch_uint<3>(w.arsize.impl());
        io().axi.arprot <<= ch_uint<3>(w.arprot.impl());
        io().axi.arvalid <<= ch_bool(w.arvalid.impl());
        w.arready <<= ch_bool(io().axi.arready.impl());
        io().axi.rready <<= ch_bool(w.rready.impl());
        w.rdata <<= ch_uint<32>(io().axi.rdata.impl());
        w.rresp <<= ch_uint<2>(io().axi.rresp.impl());
        w.rvalid <<= ch_bool(io().axi.rvalid.impl());

        // 根自有观测（SoC 自有量 · 非核内信号直通）
        io().obs_retire_count <<= ch_uint<32>(core.io().obs_retire_count.impl());
        io().obs_fetch_err <<= ch_bool(core.io().obs_fetch_err.impl());
        io().obs_data_err <<= ch_bool(core.io().obs_data_err.impl());
        io().obs_opcode_err <<= ch_bool(core.io().obs_opcode_err.impl());
        io().obs_tohost_valid <<= ch_bool(core.io().obs_tohost_valid.impl());
        io().obs_tohost_addr <<= ch_uint<32>(core.io().obs_tohost_addr.impl());
        io().obs_tohost_data <<= ch_uint<32>(core.io().obs_tohost_data.impl());
    }
};

} // namespace ch::ch_riscv_mini_soc

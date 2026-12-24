#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_ip_block.h
//
// ip_block helper（**内部件 · 不是产品** ⇒ 不进 ADR-077 D4′ 枚举）：
// `ChCpuCoreT` + 每腿一个 `ChCpuMemBridge` + `opcode_err` 汇总。
#include "ch_riscv_soc_compat.h"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "ch-cpu/core/mem_bridge.h"
#include "ch-cpu/core/pipeline_core.h"
#include "ch-cpu/riscv/rv32i_isa.h"
#include "interconnect/canonical/mem_mapped.h"
#include "ch_riscv_soc_port_wiring.h"

#include <string>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::ch_cpu::ChCpuMemBridge;
using ch::ch_cpu::ChCpuCoreT;
using ch::ch_cpu::Rv32iIsa;
using ch::ch_cpu::wire_stream;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChRiscvSocIpBlock : public ch::Component {
    using CoreT = ChCpuCoreT<Rv32iIsa, AW, IDW, DW, SW>;
    using IBridgeT = ChCpuMemBridge<AW, IDW, DW, SW, false>;
    using DBridgeT = ChCpuMemBridge<AW, IDW, DW, SW, true>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // 两腿的 canonical 主端侧接口（出请求 / 收应答）
        ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW> i_fabric{"i_fabric_"};
        ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW> d_fabric{"d_fabric_"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
        ch_out<ch_uint<32>> obs_instret{"obs_instret"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> data_err{"data_err"};
    )

    ChRiscvSocIpBlock(ch::Component *parent = nullptr,
                      const std::string &name = "ch_riscv_soc_ip_block")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        ch::ch_module<CoreT> core{"core"};
        ch::ch_module<IBridgeT> ibridge{"ibridge"};
        ch::ch_module<DBridgeT> dbridge{"dbridge"};

        core.io().rst_n <<= rst_n;
        ibridge.io().rst_n <<= rst_n;
        dbridge.io().rst_n <<= rst_n;

        // 核 I 腿 ↔ I 桥
        wire_stream(core.io().i_a, ibridge.io().a_in);
        wire_stream(ibridge.io().r_out, core.io().i_r);
        // 核 D 腿 ↔ D 桥
        wire_stream(core.io().d_a, dbridge.io().a_in);
        wire_stream(core.io().d_dw, dbridge.io().dw.dw_in);
        wire_stream(dbridge.io().r_out, core.io().d_r);

        // 两桥的 fabric 侧 = ip_block 的 canonical 端口面（逐字段同向 pass-through）
        detail::pass_slave_ports_aligned(ibridge.io().fabric, io().i_fabric);
        detail::pass_slave_ports_aligned(dbridge.io().fabric, io().d_fabric);

        // 违例观测汇总（核 opcode_err OR 两桥 opcode_err）
        io().opcode_err <<= ch_bool(core.io().opcode_err.impl()) |
                            ch_bool(ibridge.io().opcode_err.impl()) |
                            ch_bool(dbridge.io().opcode_err.impl());
        io().obs_instret <<= ch_uint<32>(core.io().obs_instret.impl());
        io().fetch_err <<= ch_bool(core.io().fetch_err.impl());
        io().data_err <<= ch_bool(core.io().data_err.impl());
    }
};

} // namespace ch::ch_riscv_soc

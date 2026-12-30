// tests/ch_verif_test_support.h
//
// 测试侧夹具（**不是库的一部分**）：canonical MemMapped 直通回路 DUT、
// 手动对端驱动 helper、双后端 marker helper。
#pragma once

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "dual_backend_fixture.h"
#include "simulator.h"

#include "ch-verif/ch_verif.h"
#include "interconnect/canonical/mem_mapped.h"

#include <cstdint>
#include <cstdio>
#include <string>

namespace ch_verif_test {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
namespace canonical = ch::interconnect::canonical;

/// 直通回路 DUT：`up` = 从端侧（Driver 绑）· `down` = 主端侧（Responder 绑）。
/// 请求面 up(ch_in) → down(ch_out)；应答面 down(ch_in) → up(ch_out)。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedLoopDut : public ch::Component {
public:
    using UpPorts = canonical::MemMappedMasterPorts<AW, IDW, DW, SW>;
    using DownPorts = canonical::MemMappedSlavePorts<AW, IDW, DW, SW>;

    __io(ch_in<ch_bool> rst_n{"rst_n"};
         UpPorts up{"up_"};
         DownPorts down{"down_"};)

    explicit MemMappedLoopDut(ch::Component *parent = nullptr,
                              const std::string &name = "mem_mapped_loop_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        io().down.rd_req_addr <<= ch_uint<AW>(io().up.rd_req_addr.impl());
        io().down.rd_req_opcode <<=
            ch_uint<canonical::kOpcodeWidth>(io().up.rd_req_opcode.impl());
        io().down.rd_req_size <<= ch_uint<canonical::kSizeWidth>(io().up.rd_req_size.impl());
        io().down.rd_req_len <<= ch_uint<canonical::kLenWidth>(io().up.rd_req_len.impl());
        io().down.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(io().up.rd_req_burst.impl());
        io().down.rd_req_id <<= ch_uint<IDW>(io().up.rd_req_id.impl());
        io().down.rd_req_valid <<= ch_bool(io().up.rd_req_valid.impl());
        io().up.rd_req_ready <<= ch_bool(io().down.rd_req_ready.impl());

        io().up.rd_beat_data <<= ch_uint<DW>(io().down.rd_beat_data.impl());
        io().up.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(io().down.rd_beat_resp.impl());
        io().up.rd_beat_corrupt <<= ch_bool(io().down.rd_beat_corrupt.impl());
        io().up.rd_beat_id <<= ch_uint<IDW>(io().down.rd_beat_id.impl());
        io().up.rd_beat_last <<= ch_bool(io().down.rd_beat_last.impl());
        io().up.rd_beat_valid <<= ch_bool(io().down.rd_beat_valid.impl());
        io().down.rd_beat_ready <<= ch_bool(io().up.rd_beat_ready.impl());

        io().down.wr_addr_addr <<= ch_uint<AW>(io().up.wr_addr_addr.impl());
        io().down.wr_addr_opcode <<=
            ch_uint<canonical::kOpcodeWidth>(io().up.wr_addr_opcode.impl());
        io().down.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(io().up.wr_addr_size.impl());
        io().down.wr_addr_len <<= ch_uint<canonical::kLenWidth>(io().up.wr_addr_len.impl());
        io().down.wr_addr_burst <<=
            ch_uint<canonical::kBurstWidth>(io().up.wr_addr_burst.impl());
        io().down.wr_addr_id <<= ch_uint<IDW>(io().up.wr_addr_id.impl());
        io().down.wr_addr_valid <<= ch_bool(io().up.wr_addr_valid.impl());
        io().up.wr_addr_ready <<= ch_bool(io().down.wr_addr_ready.impl());

        io().down.wr_beat_data <<= ch_uint<DW>(io().up.wr_beat_data.impl());
        io().down.wr_beat_wstrb <<= ch_uint<SW>(io().up.wr_beat_wstrb.impl());
        io().down.wr_beat_last <<= ch_bool(io().up.wr_beat_last.impl());
        io().down.wr_beat_valid <<= ch_bool(io().up.wr_beat_valid.impl());
        io().up.wr_beat_ready <<= ch_bool(io().down.wr_beat_ready.impl());

        io().up.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(io().down.wr_resp_resp.impl());
        io().up.wr_resp_corrupt <<= ch_bool(io().down.wr_resp_corrupt.impl());
        io().up.wr_resp_id <<= ch_uint<IDW>(io().down.wr_resp_id.impl());
        io().up.wr_resp_valid <<= ch_bool(io().down.wr_resp_valid.impl());
        io().down.wr_resp_ready <<= ch_bool(io().up.wr_resp_ready.impl());
    }
};

/// 该叶被内部 `<<=` 驱动的 DUT（绑定校验负例）
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class DrivenInputDut : public ch::Component {
public:
    using UpPorts = canonical::MemMappedMasterPorts<AW, IDW, DW, SW>;

    __io(ch_in<ch_bool> rst_n{"rst_n"};
         UpPorts up{"up_"};)

    explicit DrivenInputDut(ch::Component *parent = nullptr,
                            const std::string &name = "driven_input_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 内部驱动 rd_req_addr ⇒ 该叶 num_srcs() > 0
        io().up.rd_req_addr <<= ch_uint<AW>(0_d);
    }
};

template <typename PortT>
inline std::uint64_t pv(ch::Simulator &sim, const PortT &port) {
    return static_cast<std::uint64_t>(sim.get_port_value(port));
}

/// 手动对端（不绑 BFM 的一侧）空闲值
inline void loop_idle_up_inputs(ch::Simulator &sim, auto &io) {
    sim.set_input_value(io.up.rd_req_addr, 0);
    sim.set_input_value(io.up.rd_req_opcode, canonical::kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, canonical::kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.set_input_value(io.up.wr_addr_addr, 0);
    sim.set_input_value(io.up.wr_addr_opcode, canonical::kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, canonical::kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0);
    sim.set_input_value(io.up.wr_beat_wstrb, 0);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.up.wr_resp_ready, 1);
}

inline void loop_idle_down_inputs(ch::Simulator &sim, auto &io) {
    sim.set_input_value(io.down.rd_req_ready, 1);
    sim.set_input_value(io.down.rd_beat_data, 0);
    sim.set_input_value(io.down.rd_beat_resp, canonical::kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_id, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.down.wr_addr_ready, 1);
    sim.set_input_value(io.down.wr_beat_ready, 1);
    sim.set_input_value(io.down.wr_resp_resp, canonical::kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 0);
    sim.set_input_value(io.down.wr_resp_valid, 0);
}

/// verilator 半真正跑过 body 才打印（V12 marker）
inline void mark_verilator_ran() {
    if (ch_test::dual_backend::current_kind() ==
        ch_test::dual_backend::BackendKind::Verilator) {
        std::printf("DUAL_BACKEND: verilator=RAN\n");
        std::fflush(stdout);
    }
}

} // namespace ch_verif_test

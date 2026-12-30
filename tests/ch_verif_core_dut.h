// tests/ch_verif_core_dut.h
//
// 测试侧夹具（**不是库的一部分**）：2×2 canonical MemMapped Core 夹具，供
// ch-verif 的多 Driver 争用 / W-before-AW-through-Core 用例绑定。
#pragma once

#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/operators.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/core/mem_mapped_core.h"
#include "simulator.h"

#include <array>
#include <string>

namespace ch_verif_test {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
namespace canonical = ch::interconnect::canonical;

/// 2×2 Core 夹具：`m0/m1` = master-facing canonical 面（Driver 绑），
/// `s0/s1` = slave-facing canonical 面（Responder 绑）。
template <typename MapT>
class ContentionCoreDut : public ch::Component {
public:
    using MP = canonical::MemMappedMasterPorts<32, 4, 32, 4>;
    using SP = canonical::MemMappedSlavePorts<32, 4, 32, 4>;

    __io(ch_in<ch_bool> rst_n{"rst_n"};
         MP m0{"m0_"};
         MP m1{"m1_"};
         SP s0{"s0_"};
         SP s1{"s1_"};)

    explicit ContentionCoreDut(ch::Component *parent = nullptr,
                               const std::string &name = "contention_core_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using MSig = canonical::MemMappedMasterSignals<32, 4, 32, 4>;
        using SSig = canonical::MemMappedSlaveSignals<32, 4, 32, 4>;
        using Core = ch::interconnect::MemMappedCore<2, 2, 32, 4, 32, 4, MapT>;

        std::array<MSig, 2> m;
        std::array<SSig, 2> s;
        std::array<MSig *, 2> mp{&m[0], &m[1]};
        std::array<SSig *, 2> sp{&s[0], &s[1]};

#define CH_VERIF_WIRE_MP_IN(IDX)                                                 \
    do {                                                                         \
        auto &p = io().m##IDX;                                                   \
        auto &x = m[IDX];                                                        \
        x.rd_req_addr = ch_uint<32>(p.rd_req_addr.impl());                       \
        x.rd_req_opcode = ch_uint<4>(p.rd_req_opcode.impl());                    \
        x.rd_req_size = ch_uint<3>(p.rd_req_size.impl());                        \
        x.rd_req_len = ch_uint<8>(p.rd_req_len.impl());                          \
        x.rd_req_burst = ch_uint<2>(p.rd_req_burst.impl());                      \
        x.rd_req_id = ch_uint<4>(p.rd_req_id.impl());                            \
        x.rd_req_valid = ch_bool(p.rd_req_valid.impl());                         \
        x.rd_beat_ready = ch_bool(p.rd_beat_ready.impl());                       \
        x.wr_addr_addr = ch_uint<32>(p.wr_addr_addr.impl());                     \
        x.wr_addr_opcode = ch_uint<4>(p.wr_addr_opcode.impl());                  \
        x.wr_addr_size = ch_uint<3>(p.wr_addr_size.impl());                      \
        x.wr_addr_len = ch_uint<8>(p.wr_addr_len.impl());                        \
        x.wr_addr_burst = ch_uint<2>(p.wr_addr_burst.impl());                    \
        x.wr_addr_id = ch_uint<4>(p.wr_addr_id.impl());                          \
        x.wr_addr_valid = ch_bool(p.wr_addr_valid.impl());                       \
        x.wr_beat_data = ch_uint<32>(p.wr_beat_data.impl());                     \
        x.wr_beat_wstrb = ch_uint<4>(p.wr_beat_wstrb.impl());                    \
        x.wr_beat_last = ch_bool(p.wr_beat_last.impl());                         \
        x.wr_beat_valid = ch_bool(p.wr_beat_valid.impl());                       \
        x.wr_resp_ready = ch_bool(p.wr_resp_ready.impl());                       \
    } while (0)

#define CH_VERIF_WIRE_MP_OUT(IDX)                                                \
    do {                                                                         \
        auto &p = io().m##IDX;                                                   \
        auto &x = m[IDX];                                                        \
        p.rd_req_ready <<= ch_bool(x.rd_req_ready.impl());                       \
        p.rd_beat_data <<= ch_uint<32>(x.rd_beat_data.impl());                   \
        p.rd_beat_resp <<= ch_uint<3>(x.rd_beat_resp.impl());                    \
        p.rd_beat_corrupt <<= ch_bool(x.rd_beat_corrupt.impl());                 \
        p.rd_beat_id <<= ch_uint<4>(x.rd_beat_id.impl());                        \
        p.rd_beat_last <<= ch_bool(x.rd_beat_last.impl());                       \
        p.rd_beat_valid <<= ch_bool(x.rd_beat_valid.impl());                     \
        p.wr_addr_ready <<= ch_bool(x.wr_addr_ready.impl());                     \
        p.wr_beat_ready <<= ch_bool(x.wr_beat_ready.impl());                     \
        p.wr_resp_resp <<= ch_uint<3>(x.wr_resp_resp.impl());                    \
        p.wr_resp_corrupt <<= ch_bool(x.wr_resp_corrupt.impl());                 \
        p.wr_resp_id <<= ch_uint<4>(x.wr_resp_id.impl());                        \
        p.wr_resp_valid <<= ch_bool(x.wr_resp_valid.impl());                     \
    } while (0)

#define CH_VERIF_WIRE_SP_IN(IDX)                                                 \
    do {                                                                         \
        auto &p = io().s##IDX;                                                   \
        auto &x = s[IDX];                                                        \
        x.rd_req_ready = ch_bool(p.rd_req_ready.impl());                         \
        x.rd_beat_data = ch_uint<32>(p.rd_beat_data.impl());                     \
        x.rd_beat_resp = ch_uint<3>(p.rd_beat_resp.impl());                      \
        x.rd_beat_corrupt = ch_bool(p.rd_beat_corrupt.impl());                   \
        x.rd_beat_id = ch_uint<4>(p.rd_beat_id.impl());                          \
        x.rd_beat_last = ch_bool(p.rd_beat_last.impl());                         \
        x.rd_beat_valid = ch_bool(p.rd_beat_valid.impl());                       \
        x.wr_addr_ready = ch_bool(p.wr_addr_ready.impl());                       \
        x.wr_beat_ready = ch_bool(p.wr_beat_ready.impl());                       \
        x.wr_resp_resp = ch_uint<3>(p.wr_resp_resp.impl());                      \
        x.wr_resp_corrupt = ch_bool(p.wr_resp_corrupt.impl());                   \
        x.wr_resp_id = ch_uint<4>(p.wr_resp_id.impl());                          \
        x.wr_resp_valid = ch_bool(p.wr_resp_valid.impl());                       \
    } while (0)

#define CH_VERIF_WIRE_SP_OUT(IDX)                                                \
    do {                                                                         \
        auto &p = io().s##IDX;                                                   \
        auto &x = s[IDX];                                                        \
        p.rd_req_addr <<= ch_uint<32>(x.rd_req_addr.impl());                     \
        p.rd_req_opcode <<= ch_uint<4>(x.rd_req_opcode.impl());                  \
        p.rd_req_size <<= ch_uint<3>(x.rd_req_size.impl());                      \
        p.rd_req_len <<= ch_uint<8>(x.rd_req_len.impl());                        \
        p.rd_req_burst <<= ch_uint<2>(x.rd_req_burst.impl());                    \
        p.rd_req_id <<= ch_uint<4>(x.rd_req_id.impl());                          \
        p.rd_req_valid <<= ch_bool(x.rd_req_valid.impl());                       \
        p.rd_beat_ready <<= ch_bool(x.rd_beat_ready.impl());                     \
        p.wr_addr_addr <<= ch_uint<32>(x.wr_addr_addr.impl());                   \
        p.wr_addr_opcode <<= ch_uint<4>(x.wr_addr_opcode.impl());                \
        p.wr_addr_size <<= ch_uint<3>(x.wr_addr_size.impl());                    \
        p.wr_addr_len <<= ch_uint<8>(x.wr_addr_len.impl());                      \
        p.wr_addr_burst <<= ch_uint<2>(x.wr_addr_burst.impl());                  \
        p.wr_addr_id <<= ch_uint<4>(x.wr_addr_id.impl());                        \
        p.wr_addr_valid <<= ch_bool(x.wr_addr_valid.impl());                     \
        p.wr_beat_data <<= ch_uint<32>(x.wr_beat_data.impl());                   \
        p.wr_beat_wstrb <<= ch_uint<4>(x.wr_beat_wstrb.impl());                  \
        p.wr_beat_last <<= ch_bool(x.wr_beat_last.impl());                       \
        p.wr_beat_valid <<= ch_bool(x.wr_beat_valid.impl());                     \
        p.wr_resp_ready <<= ch_bool(x.wr_resp_ready.impl());                     \
    } while (0)

        CH_VERIF_WIRE_MP_IN(0);
        CH_VERIF_WIRE_MP_IN(1);
        CH_VERIF_WIRE_SP_IN(0);
        CH_VERIF_WIRE_SP_IN(1);

        Core::build(mp, sp, MapT{},
                    ch_bool(io().rst_n.impl()));

        CH_VERIF_WIRE_MP_OUT(0);
        CH_VERIF_WIRE_MP_OUT(1);
        CH_VERIF_WIRE_SP_OUT(0);
        CH_VERIF_WIRE_SP_OUT(1);

#undef CH_VERIF_WIRE_MP_IN
#undef CH_VERIF_WIRE_MP_OUT
#undef CH_VERIF_WIRE_SP_IN
#undef CH_VERIF_WIRE_SP_OUT
    }
};

/// 未被 BFM 绑定的 master-facing 面 → 空闲值（契约 §2.3 Driver 表）
template <typename Face>
inline void idle_master_face(ch::Simulator &sim, Face &p) {
    sim.set_input_value(p.rd_req_addr, 0);
    sim.set_input_value(p.rd_req_opcode, canonical::kOpGet);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, 0);
    sim.set_input_value(p.rd_req_burst, canonical::kBurstIncr);
    sim.set_input_value(p.rd_req_id, 0);
    sim.set_input_value(p.rd_req_valid, 0);
    sim.set_input_value(p.rd_beat_ready, 1);
    sim.set_input_value(p.wr_addr_addr, 0);
    sim.set_input_value(p.wr_addr_opcode, canonical::kOpPutFull);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, 0);
    sim.set_input_value(p.wr_addr_burst, canonical::kBurstIncr);
    sim.set_input_value(p.wr_addr_id, 0);
    sim.set_input_value(p.wr_addr_valid, 0);
    sim.set_input_value(p.wr_beat_data, 0);
    sim.set_input_value(p.wr_beat_wstrb, 0);
    sim.set_input_value(p.wr_beat_last, 1);
    sim.set_input_value(p.wr_beat_valid, 0);
    sim.set_input_value(p.wr_resp_ready, 1);
}

/// 未被 BFM 绑定的 slave-facing 面 → 空闲值（契约 §2.3 Responder 表）
template <typename Face>
inline void idle_slave_face(ch::Simulator &sim, Face &p) {
    sim.set_input_value(p.rd_req_ready, 1);
    sim.set_input_value(p.rd_beat_data, 0);
    sim.set_input_value(p.rd_beat_resp, canonical::kRespOkay);
    sim.set_input_value(p.rd_beat_corrupt, 0);
    sim.set_input_value(p.rd_beat_id, 0);
    sim.set_input_value(p.rd_beat_last, 1);
    sim.set_input_value(p.rd_beat_valid, 0);
    sim.set_input_value(p.wr_addr_ready, 1);
    sim.set_input_value(p.wr_beat_ready, 1);
    sim.set_input_value(p.wr_resp_resp, canonical::kRespOkay);
    sim.set_input_value(p.wr_resp_corrupt, 0);
    sim.set_input_value(p.wr_resp_id, 0);
    sim.set_input_value(p.wr_resp_valid, 0);
}

} // namespace ch_verif_test

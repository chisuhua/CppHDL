// tests/test_interconnect_tilelink_c.cpp
// TileLink TL-C 通道视图适配器行为判据（ADR-094 D2/D2b · §6.1）。
// 仅协议层通道接口（不含一致性引擎/snoop）；点对点独立通道链路。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/tilelink_c/tilelink_c_adapter.h"
#include "interconnect/proto/tilelink_c/tilelink_c_ports.h"
#include "simulator.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::proto;

namespace {

using TMP = TileLinkCMasterPorts<16, 4, 16, 2>;
using TSP = TileLinkCSlavePorts<16, 4, 16, 2>;
using TAdapter = TileLinkCAdapter<16, 4, 16, 2>;
using PA = TAdapter::PA;
using PB = TAdapter::PB;
using PC = TAdapter::PC;
using PD = TAdapter::PD;
using PE = TAdapter::PE;

class TlCDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; TMP m{"m_"}; TSP s{"s_"};
         ch_out<ch_uint<4>> dbg_a_dst{"dbg_a_dst"};
         ch_out<ch_bool> dbg_a_last{"dbg_a_last"};
         ch_out<ch_uint<4>> dbg_e_opcode{"dbg_e_opcode"};)
    TlCDut(ch::Component *parent = nullptr, const std::string &name = "tl_c_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<PA> a_in;
        ch_stream<PC> c_in;
        ch_stream<PE> e_in;
        ch_bool err_m = TAdapter::master_forward_in(io().m, a_in, c_in, e_in);
        io().dbg_a_dst <<= ch_uint<4>(a_in.payload.dst.impl());
        io().dbg_a_last <<= ch_bool(a_in.payload.last.impl());
        io().dbg_e_opcode <<= ch_uint<4>(e_in.payload.opcode.impl());
        auto fa = PacketChannelCore<PA>::build_one(a_in, rst);
        auto fc = PacketChannelCore<PC>::build_one(c_in, rst);
        auto fe = PacketChannelCore<PE>::build_one(e_in, rst);
        TAdapter::master_forward_ready(io().m, fa.push_stream, fc.push_stream, fe.push_stream);

        ch_stream<PB> b_in;
        ch_stream<PD> d_in;
        ch_bool err_s = TAdapter::slave_reverse_in(io().s, b_in, d_in);
        auto fb = PacketChannelCore<PB>::build_one(b_in, rst);
        auto fd = PacketChannelCore<PD>::build_one(d_in, rst);
        TAdapter::slave_reverse_ready(io().s, fb.push_stream, fd.push_stream);

        chlib::stream_fifo_connect_ready(fa, ch_bool(io().s.a_ready.impl()));
        chlib::stream_fifo_connect_ready(fc, ch_bool(io().s.c_ready.impl()));
        chlib::stream_fifo_connect_ready(fe, ch_bool(io().s.e_ready.impl()));
        chlib::stream_fifo_connect_ready(fb, ch_bool(io().m.b_ready.impl()));
        chlib::stream_fifo_connect_ready(fd, ch_bool(io().m.d_ready.impl()));

        ch_bool err_sf = TAdapter::slave_forward_out(io().s, fa.pop_stream, fc.pop_stream, fe.pop_stream);
        ch_bool err_mr = TAdapter::master_reverse_out(io().m, fb.pop_stream, fd.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

void clear_ports(TMP &m, TSP &s, Simulator &sim) {
    // master inputs
    sim.set_input_value(m.a_opcode, 0); sim.set_input_value(m.a_param, 0);
    sim.set_input_value(m.a_size, 2); sim.set_input_value(m.a_source, 0);
    sim.set_input_value(m.a_address, 0); sim.set_input_value(m.a_mask, 0);
    sim.set_input_value(m.a_data, 0); sim.set_input_value(m.a_corrupt, 0);
    sim.set_input_value(m.a_valid, 0); sim.set_input_value(m.b_ready, 0);
    sim.set_input_value(m.c_opcode, 0); sim.set_input_value(m.c_param, 0);
    sim.set_input_value(m.c_source, 0); sim.set_input_value(m.c_address, 0);
    sim.set_input_value(m.c_data, 0); sim.set_input_value(m.c_corrupt, 0);
    sim.set_input_value(m.c_valid, 0); sim.set_input_value(m.d_ready, 0);
    sim.set_input_value(m.e_sink, 0); sim.set_input_value(m.e_valid, 0);
    // slave inputs
    sim.set_input_value(s.a_ready, 0); sim.set_input_value(s.b_opcode, 0);
    sim.set_input_value(s.b_param, 0); sim.set_input_value(s.b_size, 2);
    sim.set_input_value(s.b_source, 0); sim.set_input_value(s.b_address, 0);
    sim.set_input_value(s.b_mask, 0); sim.set_input_value(s.b_data, 0);
    sim.set_input_value(s.b_corrupt, 0); sim.set_input_value(s.b_valid, 0);
    sim.set_input_value(s.c_ready, 0); sim.set_input_value(s.d_opcode, 0);
    sim.set_input_value(s.d_param, 0); sim.set_input_value(s.d_size, 2);
    sim.set_input_value(s.d_source, 0); sim.set_input_value(s.d_sink, 0);
    sim.set_input_value(s.d_data, 0); sim.set_input_value(s.d_denied, 0);
    sim.set_input_value(s.d_corrupt, 0); sim.set_input_value(s.d_valid, 0);
    sim.set_input_value(s.e_ready, 0);
}

} // namespace

TEST_CASE("tilelink_c - opcode map + dst const + last gen + E tie 0",
          "[interconnect][tilelink_c]") {
    STATIC_REQUIRE(kTlCDstWidth == 4);
    ch::ch_device<TlCDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_ports(io.m, io.s, sim);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // A 通道：Get (4) → canonical 4；dst 常量（L2 内填，不暴露于 TL 线）；last 生成
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_param, 1);
    sim.set_input_value(io.m.a_size, 2);
    sim.set_input_value(io.m.a_source, 2);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_mask, 0x3);
    sim.set_input_value(io.m.a_data, 0xAA);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.s.a_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.a_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.a_valid) == 1);
    REQUIRE(pv(sim, io.s.a_opcode) == 4);
    REQUIRE(pv(sim, io.dbg_a_dst) == 0);    // dst 常量（TL-C 无原生 dst）
    REQUIRE(pv(sim, io.dbg_a_last) == 1);   // last 生成
    REQUIRE(pv(sim, io.s.a_param) == 1);
    REQUIRE(pv(sim, io.s.a_size) == 2);
    REQUIRE(pv(sim, io.s.a_source) == 2);
    REQUIRE(pv(sim, io.s.a_address) == 0x1000);
    REQUIRE(pv(sim, io.s.a_mask) == 0x3);
    REQUIRE(pv(sim, io.s.a_data) == 0xAA);
    sim.set_input_value(io.s.a_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.a_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.a_valid) == 0);

    // E 通道：协议无 opcode（canonical tie 0）；sink 透传
    sim.set_input_value(io.m.e_sink, 1);
    sim.set_input_value(io.m.e_valid, 1);
    sim.set_input_value(io.s.e_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.e_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m.e_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.e_valid) == 1);
    REQUIRE(pv(sim, io.s.e_sink) == 1);
    REQUIRE(pv(sim, io.dbg_e_opcode) == 0); // E canonical opcode tie 0
    sim.set_input_value(io.s.e_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.e_ready, 0);

    // D 反向通道：AccessAck (0) + source/data 透传
    sim.set_input_value(io.s.d_opcode, 0);
    sim.set_input_value(io.s.d_size, 2);
    sim.set_input_value(io.s.d_source, 2);
    sim.set_input_value(io.s.d_sink, 0);
    sim.set_input_value(io.s.d_data, 0x1234);
    sim.set_input_value(io.s.d_denied, 0);
    sim.set_input_value(io.s.d_valid, 1);
    sim.set_input_value(io.m.d_ready, 0);
    bool d_seen = false;
    for (int i = 0; i < 20 && !d_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m.d_valid) == 1) {
            d_seen = true;
            REQUIRE(pv(sim, io.m.d_opcode) == 0);
            REQUIRE(pv(sim, io.m.d_source) == 2);
            REQUIRE(pv(sim, io.m.d_data) == 0x1234);
        } else {
            sim.tick();
        }
    }
    REQUIRE(d_seen);
    sim.set_input_value(io.m.d_ready, 1);
    sim.tick();
    sim.set_input_value(io.m.d_ready, 0);
}

TEST_CASE("tilelink_c - closed-set opcode reject (opcode_err) + channel independence",
          "[interconnect][tilelink_c][error]") {
    ch::ch_device<TlCDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_ports(io.m, io.s, sim);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 表外 opcode：C 通道 0 不在 TL-C C 命名空间（4..7）⇒ 闭集拒收
    sim.set_input_value(io.m.c_opcode, 0);
    sim.set_input_value(io.m.c_valid, 1);
    sim.set_input_value(io.s.c_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.opcode_err) == 1);
    REQUIRE(pv(sim, io.s.c_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m.c_valid, 0);
    sim.tick();

    // 通道独立性：A 正向阻塞（s.a_ready=0）时，D 反向通道仍独立推进
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_size, 2);
    sim.set_input_value(io.m.a_source, 1);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.s.a_ready, 0);  // 正向阻塞
    sim.tick();  // 进入 FIFO
    sim.set_input_value(io.m.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.a_valid) == 1);  // 正向卡住

    sim.set_input_value(io.s.d_opcode, 1);
    sim.set_input_value(io.s.d_size, 2);
    sim.set_input_value(io.s.d_source, 1);
    sim.set_input_value(io.s.d_data, 0xBEEF);
    sim.set_input_value(io.s.d_valid, 1);
    sim.set_input_value(io.m.d_ready, 0);
    sim.tick();  // 反向 push 进 FIFO
    sim.set_input_value(io.s.d_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.a_valid) == 1);  // 正向仍阻塞
    REQUIRE(pv(sim, io.m.d_valid) == 1);
    REQUIRE(pv(sim, io.m.d_data) == 0xBEEF);
    sim.set_input_value(io.m.d_ready, 1);
    sim.tick();
}

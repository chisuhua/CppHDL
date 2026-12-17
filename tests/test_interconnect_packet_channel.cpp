// tests/test_interconnect_packet_channel.cpp
//
// P0d：PacketChannel 规范 + 自定义 NoC pilot `pilot_noc` 判据（A2c）。
// 手推：
//   - ch0（含 8 位 ExtraHeader 哨兵）与 ch1 独立；ch0 阻塞不拖死 ch1；
//   - 正向通道阻塞时反向通道 `rev` 有限拍内独立推进；
//   - ExtraHeader 哨兵在反压 / 多拍下逐位保持；
//   - 最少字段通道 rev 仅 sink（+ 强制 dst/opcode/last）；
//   - Core 零感知：`include/interconnect/core/**` 无 ExtraHeader/自定义字段（由 A1 扫描守住）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "chlib/stream.h"
#include "component.h"
#include "device.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/pilot_noc/pilot_noc_adapter.h"
#include "interconnect/proto/pilot_noc/pilot_noc_ports.h"
#include "simulator.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

using MP = PilotNocMasterPorts<4, kOpcodeWidth>;
using SP = PilotNocSlavePorts<4, kOpcodeWidth>;
using PCh0 = PilotNocCh0Payload;
using PCh1 = PilotNocCh1Payload;
using PRev = PilotNocRevPayload;

class PilotNocDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; SP s0{"s0_"};)
    PilotNocDut(ch::Component *parent = nullptr, const std::string &name = "pilot_noc_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_stream<PCh0> in_ch0;
        ch_stream<PCh1> in_ch1;
        ch_stream<PRev> in_rev;
        PilotNocAdapter::master_forward_in(io().m0, in_ch0, in_ch1);
        PilotNocAdapter::slave_reverse_in(io().s0, in_rev);
        ch_bool rst = ch_bool(io().rst_n.impl());
        auto p0 = PacketChannelCore<PCh0>::build_one(in_ch0, rst);
        auto p1 = PacketChannelCore<PCh1>::build_one(in_ch1, rst);
        auto pr = PacketChannelCore<PRev>::build_one(in_rev, rst);
        stream_fifo_connect_ready(p0, ch_bool(io().s0.ch0_ready.impl()));
        stream_fifo_connect_ready(p1, ch_bool(io().s0.ch1_ready.impl()));
        stream_fifo_connect_ready(pr, ch_bool(io().m0.rev_ready.impl()));
        io().m0.ch0_ready <<= ch_bool(p0.push_stream.ready.impl());
        io().m0.ch1_ready <<= ch_bool(p1.push_stream.ready.impl());
        io().s0.rev_ready <<= ch_bool(pr.push_stream.ready.impl());
        PilotNocAdapter::slave_forward_out(io().s0, p0.pop_stream, p1.pop_stream);
        PilotNocAdapter::master_reverse_out(io().m0, pr.pop_stream);
    }
};

template <typename SimT, typename P> inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

inline void clear_mp(ch::Simulator &sim, MP &p) {
    sim.set_input_value(p.ch0_data, 0);
    sim.set_input_value(p.ch0_tag, 0);
    sim.set_input_value(p.ch0_dst, 0);
    sim.set_input_value(p.ch0_opcode, 0);
    sim.set_input_value(p.ch0_last, 0);
    sim.set_input_value(p.ch0_extra, 0);
    sim.set_input_value(p.ch0_valid, 0);
    sim.set_input_value(p.ch1_data, 0);
    sim.set_input_value(p.ch1_dst, 0);
    sim.set_input_value(p.ch1_opcode, 0);
    sim.set_input_value(p.ch1_last, 0);
    sim.set_input_value(p.ch1_valid, 0);
    sim.set_input_value(p.rev_ready, 0);
}

inline void clear_sp(ch::Simulator &sim, SP &p) {
    sim.set_input_value(p.ch0_ready, 0);
    sim.set_input_value(p.ch1_ready, 0);
    sim.set_input_value(p.rev_sink, 0);
    sim.set_input_value(p.rev_dst, 0);
    sim.set_input_value(p.rev_opcode, 0);
    sim.set_input_value(p.rev_last, 0);
    sim.set_input_value(p.rev_valid, 0);
}

} // namespace

TEST_CASE("pilot_noc - ExtraHeader sentinel under backpressure/multibeat",
          "[interconnect][packet_channel][pilot_noc]") {
    ch::ch_device<PilotNocDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_mp(sim, io.m0);
    clear_sp(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // ch0 beat A（哨兵 0xA5，last=0）：进入独立缓冲
    sim.set_input_value(io.m0.ch0_data, 0x1234);
    sim.set_input_value(io.m0.ch0_tag, 0x7);
    sim.set_input_value(io.m0.ch0_dst, 0x1);
    sim.set_input_value(io.m0.ch0_opcode, 0x2);
    sim.set_input_value(io.m0.ch0_last, 0);
    sim.set_input_value(io.m0.ch0_extra, 0xA5);
    sim.set_input_value(io.m0.ch0_valid, 1);
    sim.set_input_value(io.s0.ch0_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch0_ready) == 1);
    REQUIRE(pv(sim, io.s0.ch0_valid) == 0);
    sim.tick();

    // 反压：slave 未就绪 ⇒ ch0 缓冲满（满 ⇒ master ready=0），payload/sentinel 保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch0_ready) == 0);
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
    REQUIRE(pv(sim, io.s0.ch0_data) == 0x1234);
    REQUIRE(pv(sim, io.s0.ch0_tag) == 0x7);
    REQUIRE(pv(sim, io.s0.ch0_dst) == 0x1);
    REQUIRE(pv(sim, io.s0.ch0_opcode) == 0x2);
    REQUIRE(pv(sim, io.s0.ch0_last) == 0);
    REQUIRE(pv(sim, io.s0.ch0_extra) == 0xA5);
    sim.tick();
    // stall 期间哨兵逐位不变
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch0_extra) == 0xA5);
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);

    // 放行 beat A
    sim.set_input_value(io.s0.ch0_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
    sim.tick();
    sim.set_input_value(io.s0.ch0_ready, 0);
    sim.set_input_value(io.m0.ch0_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch0_valid) == 0);

    // beat B（哨兵 0x5A，last=1）—— 多拍末拍
    sim.set_input_value(io.m0.ch0_data, 0xCAFE);
    sim.set_input_value(io.m0.ch0_last, 1);
    sim.set_input_value(io.m0.ch0_extra, 0x5A);
    sim.set_input_value(io.m0.ch0_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch0_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.ch0_valid, 0);
    sim.set_input_value(io.s0.ch0_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
    REQUIRE(pv(sim, io.s0.ch0_extra) == 0x5A);
    REQUIRE(pv(sim, io.s0.ch0_last) == 1);
    REQUIRE(pv(sim, io.s0.ch0_data) == 0xCAFE);
    sim.tick();
}

TEST_CASE("pilot_noc - channels independent + reverse progresses while forward blocked",
          "[interconnect][packet_channel][pilot_noc]") {
    ch::ch_device<PilotNocDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_mp(sim, io.m0);
    clear_sp(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 先让 ch0 阻塞：填入一个 beat 且 slave ch0_ready=0
    sim.set_input_value(io.m0.ch0_valid, 1);
    sim.set_input_value(io.m0.ch0_data, 0x1111);
    sim.set_input_value(io.m0.ch0_extra, 0xA5);
    sim.set_input_value(io.m0.ch0_last, 1);
    sim.set_input_value(io.s0.ch0_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch0_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.ch0_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch0_ready) == 0);  // 缓冲满（阻塞）

    // ch1 独立推进（ch0 阻塞不拖死 ch1）
    sim.set_input_value(io.m0.ch1_valid, 1);
    sim.set_input_value(io.m0.ch1_data, 0x77);
    sim.set_input_value(io.m0.ch1_dst, 0x2);
    sim.set_input_value(io.m0.ch1_opcode, 0x1);
    sim.set_input_value(io.m0.ch1_last, 1);
    sim.set_input_value(io.s0.ch1_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.ch1_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.ch1_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch1_valid) == 1);
    REQUIRE(pv(sim, io.s0.ch1_data) == 0x77);
    REQUIRE(pv(sim, io.s0.ch1_dst) == 2);
    REQUIRE(pv(sim, io.s0.ch1_last) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.ch1_valid) == 0);

    // ch0 仍然阻塞（未受 ch1 推进影响）
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
    REQUIRE(pv(sim, io.s0.ch0_extra) == 0xA5);
    REQUIRE(pv(sim, io.m0.ch0_ready) == 0);

    // 正向阻塞时反向通道 rev 继续推进（有限拍内）
    sim.set_input_value(io.s0.rev_valid, 1);
    sim.set_input_value(io.s0.rev_sink, 0x5);
    sim.set_input_value(io.s0.rev_dst, 2);
    sim.set_input_value(io.s0.rev_opcode, 1);
    sim.set_input_value(io.s0.rev_last, 1);
    sim.set_input_value(io.m0.rev_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rev_ready) == 1);
    sim.tick();
    sim.set_input_value(io.s0.rev_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rev_valid) == 1);
    REQUIRE(pv(sim, io.m0.rev_sink) == 0x5);
    REQUIRE(pv(sim, io.m0.rev_dst) == 2);
    REQUIRE(pv(sim, io.m0.rev_opcode) == 1);
    REQUIRE(pv(sim, io.m0.rev_last) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rev_valid) == 0);
    // ch0 仍在阻塞
    REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
    REQUIRE(pv(sim, io.s0.ch0_extra) == 0xA5);
}

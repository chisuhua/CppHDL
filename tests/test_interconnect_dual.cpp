// tests/test_interconnect_dual.cpp
//
// P0e：三族 pilot 双后端 parity（interpreter + verilator）：
//   1) pilot_mem（合成 MemMapped）：mapped 读单拍（id/status/last/idle-clear）
//   2) AXI4-Stream（StreamLink）：握手/反压/TLAST 末拍
//   3) pilot_noc（自定义 NoC）：ch0 ExtraHeader 哨兵 + rev 反向通道
// 期望值手推；跨后端 parity 只证明两后端一致，正确性由手推期望值钉住。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/axi4_stream/axi4_stream_adapter.h"
#include "interconnect/proto/pilot_mem/pilot_mem_adapter.h"
#include "interconnect/proto/pilot_mem/pilot_mem_ports.h"
#include "interconnect/proto/pilot_noc/pilot_noc_adapter.h"
#include "interconnect/proto/pilot_noc/pilot_noc_ports.h"
#include "interconnect/window_desc.h"
#include "simulator.h"

#include <array>
#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

struct DualMapOne {
    static constexpr WindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull}};
};

class PilotMemDualDut : public ch::Component {
public:
    using MP = PilotMemMasterPorts<32, 4, 32, 4>;
    using SP = PilotMemSlavePorts<32, 4, 32, 4>;
    using Adapter = PilotMemAdapter<32, 4, 32, 4>;
    using MSig = MemMappedMasterSignals<32, 4, 32, 4>;
    using SSig = MemMappedSlaveSignals<32, 4, 32, 4>;
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; SP s0{"s0_"};)
    PilotMemDualDut(ch::Component *parent = nullptr, const std::string &name = "pilot_mem_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MSig ms;
        SSig ss;
        typename Adapter::template WSkid<1> wskid(io().m0);
        Adapter::master_in(io().m0, ms);
        wskid.drive_core_in(ms);
        Adapter::slave_in(io().s0, ss);
        std::array<MSig *, 1> ma = {&ms};
        std::array<SSig *, 1> sa = {&ss};
        MemMappedCore<1, 1, 32, 4, 32, 4, DualMapOne>::build(
            ma, sa, DualMapOne{}, ch_bool(io().rst_n.impl()));
        Adapter::master_out(io().m0, ms);
        Adapter::slave_out(io().s0, ss);
        wskid.connect_core_ready(io().m0, ms);
    }
};

class Axi4StreamDualDut : public ch::Component {
public:
    using Sink = Axi4StreamSinkPorts<32, 4>;
    using Source = Axi4StreamSourcePorts<32, 4>;
    using Adapter = Axi4StreamAdapter<32, 4>;
    __io(Sink sink{"sink_"}; Source src{"src_"};)
    Axi4StreamDualDut(ch::Component *parent = nullptr, const std::string &name = "axi4_stream_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_stream<StreamLinkBeat<32, 4>> link;
        Adapter::sink_in(io().sink, link);
        Adapter::link_to_source(link, io().src);
        Adapter::sink_out(io().sink, link);
    }
};

class PilotNocDualDut : public ch::Component {
public:
    using MP = PilotNocMasterPorts<4, kOpcodeWidth>;
    using SP = PilotNocSlavePorts<4, kOpcodeWidth>;
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; SP s0{"s0_"};)
    PilotNocDualDut(ch::Component *parent = nullptr, const std::string &name = "pilot_noc_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_stream<PilotNocCh0Payload> in_ch0;
        ch_stream<PilotNocCh1Payload> in_ch1;
        ch_stream<PilotNocRevPayload> in_rev;
        PilotNocAdapter::master_forward_in(io().m0, in_ch0, in_ch1);
        PilotNocAdapter::slave_reverse_in(io().s0, in_rev);
        ch_bool rst = ch_bool(io().rst_n.impl());
        auto p0 = PacketChannelCore<PilotNocCh0Payload>::build_one(in_ch0, rst);
        auto p1 = PacketChannelCore<PilotNocCh1Payload>::build_one(in_ch1, rst);
        auto pr = PacketChannelCore<PilotNocRevPayload>::build_one(in_rev, rst);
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

} // namespace

DUAL_BACKEND_TEST_PAIR(
    PilotMemDualDut,
    "pilot_mem: mapped single-beat read parity (id/status/last/idle-clear)",
    "[interconnect][dual][pilot_mem]", [&]() {
        auto &io = dev.instance().io();
        // idle 输入
        sim.set_input_value(io.m0.rd_cmd_addr, 0);
        sim.set_input_value(io.m0.rd_cmd_op, 0);
        sim.set_input_value(io.m0.rd_cmd_size, 2);
        sim.set_input_value(io.m0.rd_cmd_len, 0);
        sim.set_input_value(io.m0.rd_cmd_tag, 0);
        sim.set_input_value(io.m0.rd_cmd_valid, 0);
        sim.set_input_value(io.m0.rd_rsp_ready, 0);
        sim.set_input_value(io.s0.rd_cmd_ready, 0);
        sim.set_input_value(io.s0.rd_rsp_valid, 0);
        sim.set_input_value(io.m0.wr_dat_valid, 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        // 读命令：0x1000, Get, len=0, tag=5
        sim.set_input_value(io.m0.rd_cmd_addr, 0x1000);
        sim.set_input_value(io.m0.rd_cmd_op, 0);
        sim.set_input_value(io.m0.rd_cmd_len, 0);
        sim.set_input_value(io.m0.rd_cmd_tag, 5);
        sim.set_input_value(io.m0.rd_cmd_valid, 1);
        sim.set_input_value(io.s0.rd_cmd_ready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.rd_cmd_valid) == 1);
        REQUIRE(pv(sim, io.m0.rd_cmd_ready) == 1);
        sim.tick();
        sim.set_input_value(io.m0.rd_cmd_valid, 0);
        sim.set_input_value(io.s0.rd_cmd_ready, 0);

        // slave 回单拍
        sim.set_input_value(io.m0.rd_rsp_ready, 1);
        sim.set_input_value(io.s0.rd_rsp_valid, 1);
        sim.set_input_value(io.s0.rd_rsp_data, 0xDEADBEEF);
        sim.set_input_value(io.s0.rd_rsp_status, 0);
        sim.set_input_value(io.s0.rd_rsp_tag, 5);
        sim.set_input_value(io.s0.rd_rsp_eob, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
        REQUIRE(pv(sim, io.m0.rd_rsp_data) == 0xDEADBEEF);
        REQUIRE(pv(sim, io.m0.rd_rsp_tag) == 5);
        REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 1);
        sim.tick();
        sim.set_input_value(io.s0.rd_rsp_valid, 0);
        sim.set_input_value(io.s0.rd_rsp_eob, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 0);
        REQUIRE(pv(sim, io.m0.rd_rsp_data) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    Axi4StreamDualDut,
    "axi4_stream: handshake/backpressure/TLAST parity",
    "[interconnect][dual][axi4_stream]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.sink.tdata, 0);
        sim.set_input_value(io.sink.tvalid, 0);
        sim.set_input_value(io.sink.tlast, 0);
        sim.set_input_value(io.src.tready, 0);
        sim.tick();

        sim.set_input_value(io.sink.tdata, 0x22);
        sim.set_input_value(io.sink.tvalid, 1);
        sim.set_input_value(io.sink.tlast, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.src.tvalid) == 1);
        REQUIRE(pv(sim, io.src.tdata) == 0x22);
        REQUIRE(pv(sim, io.src.tlast) == 1);
        REQUIRE(pv(sim, io.sink.tready) == 0);
        sim.tick();
        sim.set_input_value(io.src.tready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.sink.tready) == 1);
        REQUIRE(pv(sim, io.src.tdata) == 0x22);
        sim.tick();
        sim.set_input_value(io.sink.tvalid, 0);
        sim.set_input_value(io.sink.tlast, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.src.tvalid) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    PilotNocDualDut,
    "pilot_noc: ch0 ExtraHeader sentinel + rev reverse-channel parity",
    "[interconnect][dual][pilot_noc]", [&]() {
        auto &io = dev.instance().io();
        // idle
        sim.set_input_value(io.m0.ch0_valid, 0);
        sim.set_input_value(io.m0.ch1_valid, 0);
        sim.set_input_value(io.m0.rev_ready, 0);
        sim.set_input_value(io.s0.ch0_ready, 0);
        sim.set_input_value(io.s0.ch1_ready, 0);
        sim.set_input_value(io.s0.rev_valid, 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        // ch0 beat 入缓冲
        sim.set_input_value(io.m0.ch0_data, 0x1234);
        sim.set_input_value(io.m0.ch0_tag, 0x7);
        sim.set_input_value(io.m0.ch0_dst, 0x1);
        sim.set_input_value(io.m0.ch0_opcode, 0x2);
        sim.set_input_value(io.m0.ch0_last, 1);
        sim.set_input_value(io.m0.ch0_extra, 0xA5);
        sim.set_input_value(io.m0.ch0_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.ch0_ready) == 1);
        sim.tick();
        sim.set_input_value(io.m0.ch0_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.ch0_valid) == 1);
        REQUIRE(pv(sim, io.s0.ch0_extra) == 0xA5);
        REQUIRE(pv(sim, io.s0.ch0_data) == 0x1234);
        sim.set_input_value(io.s0.ch0_ready, 1);
        sim.eval_combinational();
        sim.tick();
        sim.set_input_value(io.s0.ch0_ready, 0);

        // rev 反向通道
        sim.set_input_value(io.s0.rev_sink, 0x5);
        sim.set_input_value(io.s0.rev_dst, 2);
        sim.set_input_value(io.s0.rev_opcode, 1);
        sim.set_input_value(io.s0.rev_last, 1);
        sim.set_input_value(io.s0.rev_valid, 1);
        sim.set_input_value(io.m0.rev_ready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.rev_ready) == 1);
        sim.tick();
        sim.set_input_value(io.s0.rev_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.rev_valid) == 1);
        REQUIRE(pv(sim, io.m0.rev_sink) == 0x5);
        REQUIRE(pv(sim, io.m0.rev_dst) == 2);
        sim.tick();
    });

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
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "interconnect/proto/apb/apb_adapter.h"
#include "interconnect/proto/apb/apb_ports.h"
#include "interconnect/proto/wishbone_classic/wishbone_classic_adapter.h"
#include "interconnect/proto/wishbone_classic/wishbone_classic_ports.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_ports.h"
#include "interconnect/proto/ahb_lite/ahb_lite_adapter.h"
#include "interconnect/proto/ahb_lite/ahb_lite_ports.h"
#include "interconnect/proto/avalon_mm/avalon_mm_adapter.h"
#include "interconnect/proto/avalon_mm/avalon_mm_ports.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_adapter.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_ports.h"
#include "interconnect/proto/tilelink_uh/tilelink_uh_adapter.h"
#include "interconnect/proto/tilelink_uh/tilelink_uh_ports.h"
#include "interconnect/proto/tilelink_c/tilelink_c_adapter.h"
#include "interconnect/proto/tilelink_c/tilelink_c_ports.h"
#include "interconnect/proto/chi/chi_adapter.h"
#include "interconnect/proto/chi/chi_ports.h"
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
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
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
        typename Adapter::template WSkid<1> wskid(io().m0, ch_bool(io().rst_n.impl()));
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


// ── 批 1 真实协议适配器双后端 parity（ADR-094 / ADR-095）──
namespace {

using DFMP = Axi4FullMasterPorts<32, 4, 32, 4>;
using DFSP = Axi4FullSlavePorts<32, 4, 32, 4>;
using DFAdapter = Axi4FullAdapter<32, 4, 32, 4>;

class Axi4FullDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DFMP m0{"m0_"}; DFSP s0{"s0_"};)
    Axi4FullDualDut(ch::Component *parent = nullptr, const std::string &name = "axi4_full_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DFAdapter::MSig raw, core, out;
        DFAdapter::master_in(io().m0, raw);
        typename DFAdapter::template WSkid<1> wskid(io().m0, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<32, 4, 32, 4> mgate(rst);
        ch_bool bad_rd = DFAdapter::bad_rd(raw);
        ch_bool bad_wr = DFAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);
        DFAdapter::SSig sraw, score, sout;
        DFAdapter::slave_in(io().s0, sraw);
        MemMappedSlaveErrGate<32, 4, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DFAdapter::MSig *, 1> ma = {&core};
        std::array<DFAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mgate.gate_out(raw, core, out);
        DFAdapter::master_out(io().m0, out);
        DFAdapter::MSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m0, skid_view);
        ch_bool sbad_rd = DFAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = DFAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        DFAdapter::slave_out(io().s0, sout);
    }
};

using DLMP = Axi4LiteMasterPorts<32, 32, 4>;
using DLSP = Axi4LiteSlavePorts<32, 32, 4>;
using DLAdapter = Axi4LiteAdapter<32, 32, 4>;

class Axi4LiteDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DLMP m0{"m0_"}; DLSP s0{"s0_"};)
    Axi4LiteDualDut(ch::Component *parent = nullptr, const std::string &name = "axi4_lite_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DLAdapter::MSig raw, core, out;
        DLAdapter::master_in(io().m0, raw);
        typename DLAdapter::template WSkid<1> wskid(io().m0, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<32, 1, 32, 4> mgate(rst);
        ch_bool bad_rd = DLAdapter::bad_rd(raw);
        ch_bool bad_wr = DLAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);
        DLAdapter::SSig sraw, score, sout;
        DLAdapter::slave_in(io().s0, sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DLAdapter::MSig *, 1> ma = {&core};
        std::array<DLAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mgate.gate_out(raw, core, out);
        DLAdapter::master_out(io().m0, out);
        DLAdapter::MSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m0, skid_view);
        ch_bool sbad_rd = DLAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = DLAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        DLAdapter::slave_out(io().s0, sout);
    }
};

using DAMP = ApbMasterPorts<32, 32, 4>;
using DASP = ApbSlavePorts<32, 32, 4>;
using DAAdapter = ApbAdapter<32, 32, 4>;

class ApbDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DAMP m0{"m0_"}; DASP s0{"s0_"};)
    ApbDualDut(ch::Component *parent = nullptr, const std::string &name = "apb_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DAAdapter::MSig ms;
        typename DAAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        DAAdapter::SSig sraw, score, sout;
        typename DAAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DAAdapter::MSig *, 1> ma = {&ms};
        std::array<DAAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = DAAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = DAAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    Axi4FullDualDut,
    "axi4_full: single beat read parity (ar fields + id echo)",
    "[interconnect][dual][axi4_full]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.awid, 0);
        sim.set_input_value(io.m0.awaddr, 0);
        sim.set_input_value(io.m0.awlen, 0);
        sim.set_input_value(io.m0.awsize, 2);
        sim.set_input_value(io.m0.awburst, 0);
        sim.set_input_value(io.m0.awprot, 0);
        sim.set_input_value(io.m0.awvalid, 0);
        sim.set_input_value(io.m0.wdata, 0);
        sim.set_input_value(io.m0.wstrb, 0);
        sim.set_input_value(io.m0.wlast, 0);
        sim.set_input_value(io.m0.wvalid, 0);
        sim.set_input_value(io.m0.bready, 0);
        sim.set_input_value(io.m0.arid, 0);
        sim.set_input_value(io.m0.araddr, 0);
        sim.set_input_value(io.m0.arlen, 0);
        sim.set_input_value(io.m0.arsize, 2);
        sim.set_input_value(io.m0.arburst, 0);
        sim.set_input_value(io.m0.arprot, 0);
        sim.set_input_value(io.m0.arvalid, 0);
        sim.set_input_value(io.m0.rready, 0);
        sim.set_input_value(io.s0.awready, 0);
        sim.set_input_value(io.s0.wready, 0);
        sim.set_input_value(io.s0.bid, 0);
        sim.set_input_value(io.s0.bresp, 0);
        sim.set_input_value(io.s0.bvalid, 0);
        sim.set_input_value(io.s0.arready, 0);
        sim.set_input_value(io.s0.rid, 0);
        sim.set_input_value(io.s0.rdata, 0);
        sim.set_input_value(io.s0.rresp, 0);
        sim.set_input_value(io.s0.rlast, 0);
        sim.set_input_value(io.s0.rvalid, 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        sim.set_input_value(io.m0.araddr, 0x1000);
        sim.set_input_value(io.m0.arlen, 0);
        sim.set_input_value(io.m0.arsize, 2);
        sim.set_input_value(io.m0.arburst, 0);
        sim.set_input_value(io.m0.arid, 5);
        sim.set_input_value(io.m0.arvalid, 1);
        sim.set_input_value(io.s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.arvalid) == 1);
        REQUIRE(pv(sim, io.s0.araddr) == 0x1000);
        REQUIRE(pv(sim, io.s0.arid) == 5);
        REQUIRE(pv(sim, io.s0.arprot) == 0);
        REQUIRE(pv(sim, io.m0.arready) == 1);
        sim.tick();
        sim.set_input_value(io.m0.arvalid, 0);
        sim.set_input_value(io.s0.arready, 0);

        sim.set_input_value(io.m0.rready, 1);
        sim.set_input_value(io.s0.rvalid, 1);
        sim.set_input_value(io.s0.rdata, 0x1234);
        sim.set_input_value(io.s0.rresp, 0);
        sim.set_input_value(io.s0.rid, 5);
        sim.set_input_value(io.s0.rlast, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.rvalid) == 1);
        REQUIRE(pv(sim, io.m0.rdata) == 0x1234);
        REQUIRE(pv(sim, io.m0.rid) == 5);
        REQUIRE(pv(sim, io.m0.rlast) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    Axi4LiteDualDut,
    "axi4_lite: single beat read parity (size transfer + prot tie 0)",
    "[interconnect][dual][axi4_lite]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.awaddr, 0);
        sim.set_input_value(io.m0.awsize, 2);
        sim.set_input_value(io.m0.awprot, 0);
        sim.set_input_value(io.m0.awvalid, 0);
        sim.set_input_value(io.m0.wdata, 0);
        sim.set_input_value(io.m0.wstrb, 0);
        sim.set_input_value(io.m0.wvalid, 0);
        sim.set_input_value(io.m0.bready, 0);
        sim.set_input_value(io.m0.araddr, 0);
        sim.set_input_value(io.m0.arsize, 2);
        sim.set_input_value(io.m0.arprot, 0);
        sim.set_input_value(io.m0.arvalid, 0);
        sim.set_input_value(io.m0.rready, 0);
        sim.set_input_value(io.s0.awready, 0);
        sim.set_input_value(io.s0.wready, 0);
        sim.set_input_value(io.s0.bresp, 0);
        sim.set_input_value(io.s0.bvalid, 0);
        sim.set_input_value(io.s0.arready, 0);
        sim.set_input_value(io.s0.rdata, 0);
        sim.set_input_value(io.s0.rresp, 0);
        sim.set_input_value(io.s0.rvalid, 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        sim.set_input_value(io.m0.araddr, 0x1000);
        sim.set_input_value(io.m0.arsize, 2);
        sim.set_input_value(io.m0.arvalid, 1);
        sim.set_input_value(io.s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.arvalid) == 1);
        REQUIRE(pv(sim, io.s0.araddr) == 0x1000);
        REQUIRE(pv(sim, io.s0.arsize) == 2);
        REQUIRE(pv(sim, io.s0.arprot) == 0);
        sim.tick();
        sim.set_input_value(io.m0.arvalid, 0);
        sim.set_input_value(io.m0.rready, 1);
        sim.set_input_value(io.s0.rvalid, 1);
        sim.set_input_value(io.s0.rdata, 0xBEEF);
        sim.set_input_value(io.s0.rresp, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.rvalid) == 1);
        REQUIRE(pv(sim, io.m0.rdata) == 0xBEEF);
    });

DUAL_BACKEND_TEST_PAIR(
    ApbDualDut,
    "apb: setup/access read parity (two-phase + prdata)",
    "[interconnect][dual][apb]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.psel, 0);
        sim.set_input_value(io.m0.penable, 0);
        sim.set_input_value(io.m0.pwrite, 0);
        sim.set_input_value(io.m0.paddr, 0);
        sim.set_input_value(io.m0.pwdata, 0);
        sim.set_input_value(io.m0.pstrb, 0);
        sim.set_input_value(io.s0.prdata, 0);
        sim.set_input_value(io.s0.pready, 0);
        sim.set_input_value(io.s0.pslverr, 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        sim.set_input_value(io.s0.pready, 1);
        sim.set_input_value(io.s0.prdata, 0xCAFE);
        sim.set_input_value(io.m0.psel, 1);
        sim.set_input_value(io.m0.penable, 0);
        sim.set_input_value(io.m0.pwrite, 0);
        sim.set_input_value(io.m0.paddr, 0x1000);
        sim.tick();
        sim.set_input_value(io.m0.penable, 1);
        bool got = false;
        for (int i = 0; i < 40 && !got; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.pready) == 1) {
                got = true;
                REQUIRE(pv(sim, io.m0.prdata) == 0xCAFE);
            } else {
                sim.tick();
            }
        }
        REQUIRE(got);
    });


// ── 批 2 真实协议适配器双后端 parity（ADR-094 / ADR-095）──
namespace {

using DWBCMP = WishboneClassicMasterPorts<32, 32, 4>;
using DWBCSP = WishboneClassicSlavePorts<32, 32, 4>;
using DWBCAdapter = WishboneClassicAdapter<32, 32, 4>;

class WbClassicDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DWBCMP m0{"m0_"}; DWBCSP s0{"s0_"};)
    WbClassicDualDut(ch::Component *parent = nullptr, const std::string &name = "wb_classic_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DWBCAdapter::MSig ms;
        typename DWBCAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        DWBCAdapter::SSig sraw, score, sout;
        typename DWBCAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DWBCAdapter::MSig *, 1> ma = {&ms};
        std::array<DWBCAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DWBCAdapter::slave_bad_rd(score);
        ch_bool sb_w = DWBCAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

using DWBPMP = WishbonePipelinedMasterPorts<32, 32, 4>;
using DWBPSP = WishbonePipelinedSlavePorts<32, 32, 4>;
using DWBPAdapter = WishbonePipelinedAdapter<32, 32, 4>;

class WbPipeDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DWBPMP m0{"m0_"}; DWBPSP s0{"s0_"};)
    WbPipeDualDut(ch::Component *parent = nullptr, const std::string &name = "wb_pipe_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DWBPAdapter::MSig ms;
        typename DWBPAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        DWBPAdapter::SSig sraw, score, sout;
        typename DWBPAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DWBPAdapter::MSig *, 1> ma = {&ms};
        std::array<DWBPAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DWBPAdapter::slave_bad_rd(score);
        ch_bool sb_w = DWBPAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

using DAHBMP = AhbLiteMasterPorts<32, 32, 4>;
using DAHBSP = AhbLiteSlavePorts<32, 32, 4>;
using DAHBAdapter = AhbLiteAdapter<32, 32, 4>;

class AhbLiteDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DAHBMP m0{"m0_"}; DAHBSP s0{"s0_"};)
    AhbLiteDualDut(ch::Component *parent = nullptr, const std::string &name = "ahb_lite_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DAHBAdapter::MSig ms;
        typename DAHBAdapter::MasterSide mside(rst);
        mside.drive_core_in_with_data(ms, io().m0);
        DAHBAdapter::SSig sraw, score, sout;
        typename DAHBAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DAHBAdapter::MSig *, 1> ma = {&ms};
        std::array<DAHBAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DAHBAdapter::slave_bad_rd(score);
        ch_bool sb_w = DAHBAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

using DAVMP = AvalonMmMasterPorts<32, 32, 4>;
using DAVSP = AvalonMmSlavePorts<32, 32, 4>;
using DAVAdapter = AvalonMmAdapter<32, 32, 4>;

class AvalonDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DAVMP m0{"m0_"}; DAVSP s0{"s0_"};)
    AvalonDualDut(ch::Component *parent = nullptr, const std::string &name = "avalon_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DAVAdapter::MSig ms;
        typename DAVAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        DAVAdapter::SSig sraw, score, sout;
        typename DAVAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DAVAdapter::MSig *, 1> ma = {&ms};
        std::array<DAVAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DAVAdapter::slave_bad_rd(score);
        ch_bool sb_w = DAVAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

using DTULMP = TileLinkUlMasterPorts<32, 4, 32, 4>;
using DTULSP = TileLinkUlSlavePorts<32, 4, 32, 4>;
using DTULAdapter = TileLinkUlAdapter<32, 4, 32, 4>;

class TlUlDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DTULMP m0{"m0_"}; DTULSP s0{"s0_"};)
    TlUlDualDut(ch::Component *parent = nullptr, const std::string &name = "tl_ul_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DTULAdapter::MSig ms;
        typename DTULAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms, io().m0);
        DTULAdapter::SSig sraw, score, sout;
        typename DTULAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw, io().s0);
        MemMappedSlaveErrGate<32, 4, 32, 4, ch::interconnect::canonical::kRespDenied> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DTULAdapter::MSig *, 1> ma = {&ms};
        std::array<DTULAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DTULAdapter::slave_bad_rd(score);
        ch_bool sb_w = DTULAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

using DTUHAdapter = TileLinkUhAdapter<32, 4, 32, 4>;
using DTUHMP = TileLinkUhMasterPorts<32, 4, 32, 4>;
using DTUHSP = TileLinkUhSlavePorts<32, 4, 32, 4>;

class TlUhDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DTUHMP m0{"m0_"}; DTUHSP s0{"s0_"};)
    TlUhDualDut(ch::Component *parent = nullptr, const std::string &name = "tl_uh_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        DTUHAdapter::MSig ms;
        typename DTUHAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms, io().m0);
        DTUHAdapter::SSig sraw, score, sout;
        typename DTUHAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw, io().s0);
        MemMappedSlaveErrGate<32, 4, 32, 4, ch::interconnect::canonical::kRespDenied> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<DTUHAdapter::MSig *, 1> ma = {&ms};
        std::array<DTUHAdapter::SSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, DualMapOne>::build(ma, sa, DualMapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sb_r = DTUHAdapter::slave_bad_rd(score);
        ch_bool sb_w = DTUHAdapter::slave_bad_wr(score);
        sgate.wire(score, sb_r, sb_w);
        sgate.post(score, sout, sb_r, sb_w);
        sside.drive_out(io().s0, sout);
    }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    WbClassicDualDut,
    "wishbone_classic: read ack parity",
    "[interconnect][dual][wishbone_classic]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.cyc, 0); sim.set_input_value(io.m0.stb, 0);
        sim.set_input_value(io.m0.we, 0); sim.set_input_value(io.m0.adr, 0);
        sim.set_input_value(io.m0.wdata, 0); sim.set_input_value(io.m0.sel, 0);
        sim.set_input_value(io.s0.rdata, 0); sim.set_input_value(io.s0.ack, 0);
        sim.set_input_value(io.s0.err, 0); sim.set_input_value(io.s0.rty, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m0.cyc, 1); sim.set_input_value(io.m0.stb, 1);
        sim.set_input_value(io.m0.adr, 0x1000); sim.set_input_value(io.m0.sel, 0xF);
        bool seen = false;
        for (int i = 0; i < 30 && !seen; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.cyc) == 1) { seen = true; REQUIRE(pv(sim, io.s0.adr) == 0x1000); }
            else sim.tick();
        }
        REQUIRE(seen);
        sim.set_input_value(io.s0.ack, 1); sim.set_input_value(io.s0.rdata, 0xCAFE);
        sim.tick(); sim.set_input_value(io.s0.ack, 0);
        bool done = false;
        for (int i = 0; i < 20 && !done; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.ack) == 1) { done = true; REQUIRE(pv(sim, io.m0.rdata) == 0xCAFE); }
            else sim.tick();
        }
        REQUIRE(done);
    });

DUAL_BACKEND_TEST_PAIR(
    WbPipeDualDut,
    "wishbone_pipelined: read ack parity",
    "[interconnect][dual][wishbone_pipelined]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.cyc, 0); sim.set_input_value(io.m0.stb, 0);
        sim.set_input_value(io.m0.we, 0); sim.set_input_value(io.m0.adr, 0);
        sim.set_input_value(io.m0.wdata, 0); sim.set_input_value(io.m0.sel, 0);
        sim.set_input_value(io.s0.rdata, 0); sim.set_input_value(io.s0.ack, 0);
        sim.set_input_value(io.s0.err, 0); sim.set_input_value(io.s0.stall, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m0.cyc, 1); sim.set_input_value(io.m0.stb, 1);
        sim.set_input_value(io.m0.adr, 0x1000); sim.set_input_value(io.m0.sel, 0xF);
        bool seen = false;
        for (int i = 0; i < 30 && !seen; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.cyc) == 1) { seen = true; REQUIRE(pv(sim, io.s0.adr) == 0x1000); }
            else sim.tick();
        }
        REQUIRE(seen);
        sim.set_input_value(io.s0.ack, 1); sim.set_input_value(io.s0.rdata, 0xCAFE);
        sim.tick(); sim.set_input_value(io.s0.ack, 0);
        bool done = false;
        for (int i = 0; i < 20 && !done; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.ack) == 1) { done = true; REQUIRE(pv(sim, io.m0.rdata) == 0xCAFE); }
            else sim.tick();
        }
        REQUIRE(done);
    });

DUAL_BACKEND_TEST_PAIR(
    AhbLiteDualDut,
    "ahb_lite: two-phase read parity",
    "[interconnect][dual][ahb_lite]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.haddr, 0); sim.set_input_value(io.m0.htrans, 0);
        sim.set_input_value(io.m0.hwrite, 0); sim.set_input_value(io.m0.hsize, 2);
        sim.set_input_value(io.m0.hburst, 0); sim.set_input_value(io.m0.hprot, 0);
        sim.set_input_value(io.m0.hwdata, 0); sim.set_input_value(io.s0.hrdata, 0);
        sim.set_input_value(io.s0.hready, 0); sim.set_input_value(io.s0.hresp, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.s0.hready, 1); sim.set_input_value(io.s0.hrdata, 0xCAFE);
        sim.set_input_value(io.m0.haddr, 0x1000); sim.set_input_value(io.m0.htrans, 2);
        sim.tick(); sim.set_input_value(io.m0.htrans, 0);
        bool done = false;
        for (int i = 0; i < 40 && !done; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.hready) == 1 && pv(sim, io.m0.hrdata) != 0) {
                done = true; REQUIRE(pv(sim, io.m0.hrdata) == 0xCAFE);
            } else sim.tick();
        }
        REQUIRE(done);
    });

DUAL_BACKEND_TEST_PAIR(
    AvalonDualDut,
    "avalon_mm: read parity (waitrequest + readdatavalid)",
    "[interconnect][dual][avalon_mm]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.address, 0); sim.set_input_value(io.m0.read, 0);
        sim.set_input_value(io.m0.write, 0); sim.set_input_value(io.m0.writedata, 0);
        sim.set_input_value(io.m0.byteenable, 0); sim.set_input_value(io.s0.readdata, 0);
        sim.set_input_value(io.s0.readdatavalid, 0); sim.set_input_value(io.s0.waitrequest, 0);
        sim.set_input_value(io.s0.response, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m0.address, 0x1000); sim.set_input_value(io.m0.read, 1);
        sim.eval_combinational(); REQUIRE(pv(sim, io.m0.waitrequest) == 0);
        sim.tick(); sim.set_input_value(io.m0.read, 0);
        bool s_read = false;
        for (int i = 0; i < 30 && !s_read; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.read) == 1) s_read = true; else sim.tick();
        }
        REQUIRE(s_read); sim.tick();
        sim.set_input_value(io.s0.readdatavalid, 1); sim.set_input_value(io.s0.readdata, 0xCAFE);
        sim.tick(); sim.set_input_value(io.s0.readdatavalid, 0);
        bool rdv = false;
        for (int i = 0; i < 30 && !rdv; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.readdatavalid) == 1) { rdv = true; REQUIRE(pv(sim, io.m0.readdata) == 0xCAFE); }
            else sim.tick();
        }
        REQUIRE(rdv);
    });

DUAL_BACKEND_TEST_PAIR(
    TlUlDualDut,
    "tilelink_ul: Get opcode map + D response parity",
    "[interconnect][dual][tilelink_ul]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.a_opcode, 0); sim.set_input_value(io.m0.a_param, 0);
        sim.set_input_value(io.m0.a_size, 2); sim.set_input_value(io.m0.a_source, 0);
        sim.set_input_value(io.m0.a_address, 0); sim.set_input_value(io.m0.a_mask, 0);
        sim.set_input_value(io.m0.a_data, 0); sim.set_input_value(io.m0.a_corrupt, 0);
        sim.set_input_value(io.m0.a_valid, 0); sim.set_input_value(io.m0.d_ready, 0);
        sim.set_input_value(io.s0.a_ready, 0); sim.set_input_value(io.s0.d_opcode, 0);
        sim.set_input_value(io.s0.d_param, 0); sim.set_input_value(io.s0.d_size, 2);
        sim.set_input_value(io.s0.d_source, 0); sim.set_input_value(io.s0.d_data, 0);
        sim.set_input_value(io.s0.d_denied, 0); sim.set_input_value(io.s0.d_corrupt, 0);
        sim.set_input_value(io.s0.d_valid, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m0.a_opcode, 4); sim.set_input_value(io.m0.a_size, 2);
        sim.set_input_value(io.m0.a_source, 3); sim.set_input_value(io.m0.a_address, 0x1000);
        sim.set_input_value(io.m0.a_valid, 1); sim.set_input_value(io.m0.d_ready, 1);
        sim.set_input_value(io.s0.a_ready, 1);
        sim.tick(); sim.set_input_value(io.m0.a_valid, 0);
        bool s_a = false;
        for (int i = 0; i < 30 && !s_a; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.a_valid) == 1) { s_a = true; REQUIRE(pv(sim, io.s0.a_opcode) == 4); }
            else sim.tick();
        }
        REQUIRE(s_a); sim.tick();
        sim.set_input_value(io.s0.d_opcode, 1); sim.set_input_value(io.s0.d_source, 3);
        sim.set_input_value(io.s0.d_data, 0xCAFE); sim.set_input_value(io.s0.d_valid, 1);
        bool d_ok = false;
        for (int i = 0; i < 30 && !d_ok; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.d_valid) == 1) { d_ok = true; REQUIRE(pv(sim, io.m0.d_data) == 0xCAFE); REQUIRE(pv(sim, io.m0.d_opcode) == 1); }
            else sim.tick();
        }
        REQUIRE(d_ok);
    });

DUAL_BACKEND_TEST_PAIR(
    TlUhDualDut,
    "tilelink_uh: multibeat Get a_size parity",
    "[interconnect][dual][tilelink_uh]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m0.a_opcode, 0); sim.set_input_value(io.m0.a_param, 0);
        sim.set_input_value(io.m0.a_size, 2); sim.set_input_value(io.m0.a_source, 0);
        sim.set_input_value(io.m0.a_address, 0); sim.set_input_value(io.m0.a_mask, 0);
        sim.set_input_value(io.m0.a_data, 0); sim.set_input_value(io.m0.a_corrupt, 0);
        sim.set_input_value(io.m0.a_valid, 0); sim.set_input_value(io.m0.d_ready, 0);
        sim.set_input_value(io.s0.a_ready, 0); sim.set_input_value(io.s0.d_opcode, 0);
        sim.set_input_value(io.s0.d_param, 0); sim.set_input_value(io.s0.d_size, 2);
        sim.set_input_value(io.s0.d_source, 0); sim.set_input_value(io.s0.d_data, 0);
        sim.set_input_value(io.s0.d_denied, 0); sim.set_input_value(io.s0.d_corrupt, 0);
        sim.set_input_value(io.s0.d_valid, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m0.a_opcode, 4); sim.set_input_value(io.m0.a_size, 3);
        sim.set_input_value(io.m0.a_source, 4); sim.set_input_value(io.m0.a_address, 0x1000);
        sim.set_input_value(io.m0.a_valid, 1); sim.set_input_value(io.m0.d_ready, 1);
        sim.set_input_value(io.s0.a_ready, 1);
        sim.tick(); sim.set_input_value(io.m0.a_valid, 0);
        bool s_a = false;
        for (int i = 0; i < 30 && !s_a; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.a_valid) == 1) { s_a = true; REQUIRE(pv(sim, io.s0.a_size) == 3); }
            else sim.tick();
        }
        REQUIRE(s_a); sim.tick();
        sim.set_input_value(io.s0.d_opcode, 1); sim.set_input_value(io.s0.d_source, 4);
        sim.set_input_value(io.s0.d_data, 0x1111); sim.set_input_value(io.s0.d_valid, 1);
        int beats = 0;
        for (int i = 0; i < 40 && beats < 2; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.d_valid) == 1) {
                ++beats;
                if (beats == 1) REQUIRE(pv(sim, io.m0.d_data) == 0x1111);
                else REQUIRE(pv(sim, io.m0.d_data) == 0x2222);
                sim.tick();
                if (beats == 1) sim.set_input_value(io.s0.d_data, 0x2222);
            } else sim.tick();
        }
        REQUIRE(beats == 2);
    });


// ── 批 4 真实协议适配器双后端 parity（TL-C / CHI · 窄 flit 配置 ≤64 位）──
namespace {

using DTLCTMP = TileLinkCMasterPorts<16, 4, 16, 2>;
using DTLCTSP = TileLinkCSlavePorts<16, 4, 16, 2>;
using DTLCAdapter = TileLinkCAdapter<16, 4, 16, 2>;

class TlCDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DTLCTMP m{"m_"}; DTLCTSP s{"s_"};)
    TlCDualDut(ch::Component *parent = nullptr, const std::string &name = "tl_c_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<DTLCAdapter::PA> a_in;
        ch_stream<DTLCAdapter::PC> c_in;
        ch_stream<DTLCAdapter::PE> e_in;
        ch_bool err_m = DTLCAdapter::master_forward_in(io().m, a_in, c_in, e_in);
        auto fa = PacketChannelCore<DTLCAdapter::PA>::build_one(a_in, rst);
        auto fc = PacketChannelCore<DTLCAdapter::PC>::build_one(c_in, rst);
        auto fe = PacketChannelCore<DTLCAdapter::PE>::build_one(e_in, rst);
        DTLCAdapter::master_forward_ready(io().m, fa.push_stream, fc.push_stream, fe.push_stream);
        ch_stream<DTLCAdapter::PB> b_in;
        ch_stream<DTLCAdapter::PD> d_in;
        ch_bool err_s = DTLCAdapter::slave_reverse_in(io().s, b_in, d_in);
        auto fb = PacketChannelCore<DTLCAdapter::PB>::build_one(b_in, rst);
        auto fd = PacketChannelCore<DTLCAdapter::PD>::build_one(d_in, rst);
        DTLCAdapter::slave_reverse_ready(io().s, fb.push_stream, fd.push_stream);
        chlib::stream_fifo_connect_ready(fa, ch_bool(io().s.a_ready.impl()));
        chlib::stream_fifo_connect_ready(fc, ch_bool(io().s.c_ready.impl()));
        chlib::stream_fifo_connect_ready(fe, ch_bool(io().s.e_ready.impl()));
        chlib::stream_fifo_connect_ready(fb, ch_bool(io().m.b_ready.impl()));
        chlib::stream_fifo_connect_ready(fd, ch_bool(io().m.d_ready.impl()));
        ch_bool err_sf = DTLCAdapter::slave_forward_out(io().s, fa.pop_stream, fc.pop_stream, fe.pop_stream);
        ch_bool err_mr = DTLCAdapter::master_reverse_out(io().m, fb.pop_stream, fd.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

using DChiCMP = ChiMasterPorts<16, 4, 16>;
using DChiCSP = ChiSlavePorts<16, 4, 16>;
using DChiAdapter = ChiAdapter<16, 4, 16>;

class ChiDualDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; DChiCMP m{"m_"}; DChiCSP s{"s_"};)
    ChiDualDut(ch::Component *parent = nullptr, const std::string &name = "chi_dual")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<DChiAdapter::PReq> req_in;
        ch_stream<DChiAdapter::PSnp> snp_in;
        ch_bool err_m = DChiAdapter::master_forward_in(io().m, req_in, snp_in);
        auto fr = PacketChannelCore<DChiAdapter::PReq>::build_one(req_in, rst);
        auto fs = PacketChannelCore<DChiAdapter::PSnp>::build_one(snp_in, rst);
        DChiAdapter::master_forward_ready(io().m, fr.push_stream, fs.push_stream);
        ch_stream<DChiAdapter::PRsp> rsp_in;
        ch_stream<DChiAdapter::PDat> dat_in;
        ch_bool err_s = DChiAdapter::slave_reverse_in(io().s, rsp_in, dat_in);
        auto frs = PacketChannelCore<DChiAdapter::PRsp>::build_one(rsp_in, rst);
        auto fdt = PacketChannelCore<DChiAdapter::PDat>::build_one(dat_in, rst);
        DChiAdapter::slave_reverse_ready(io().s, frs.push_stream, fdt.push_stream);
        chlib::stream_fifo_connect_ready(fr, ch_bool(io().s.req_ready.impl()));
        chlib::stream_fifo_connect_ready(fs, ch_bool(io().s.snp_ready.impl()));
        chlib::stream_fifo_connect_ready(frs, ch_bool(io().m.rsp_ready.impl()));
        chlib::stream_fifo_connect_ready(fdt, ch_bool(io().m.dat_ready.impl()));
        ch_bool err_sf = DChiAdapter::slave_forward_out(io().s, fr.pop_stream, fs.pop_stream);
        ch_bool err_mr = DChiAdapter::master_reverse_out(io().m, frs.pop_stream, fdt.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    TlCDualDut,
    "tilelink_c: A channel opcode map parity",
    "[interconnect][dual][tilelink_c]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m.a_opcode, 0); sim.set_input_value(io.m.a_param, 0);
        sim.set_input_value(io.m.a_size, 2); sim.set_input_value(io.m.a_source, 0);
        sim.set_input_value(io.m.a_address, 0); sim.set_input_value(io.m.a_mask, 0);
        sim.set_input_value(io.m.a_data, 0); sim.set_input_value(io.m.a_corrupt, 0);
        sim.set_input_value(io.m.a_valid, 0); sim.set_input_value(io.m.b_ready, 0);
        sim.set_input_value(io.m.c_opcode, 0); sim.set_input_value(io.m.c_param, 0);
        sim.set_input_value(io.m.c_source, 0); sim.set_input_value(io.m.c_address, 0);
        sim.set_input_value(io.m.c_data, 0); sim.set_input_value(io.m.c_corrupt, 0);
        sim.set_input_value(io.m.c_valid, 0); sim.set_input_value(io.m.d_ready, 0);
        sim.set_input_value(io.m.e_sink, 0); sim.set_input_value(io.m.e_valid, 0);
        sim.set_input_value(io.s.a_ready, 0); sim.set_input_value(io.s.b_opcode, 0);
        sim.set_input_value(io.s.b_param, 0); sim.set_input_value(io.s.b_size, 2);
        sim.set_input_value(io.s.b_source, 0); sim.set_input_value(io.s.b_address, 0);
        sim.set_input_value(io.s.b_mask, 0); sim.set_input_value(io.s.b_data, 0);
        sim.set_input_value(io.s.b_corrupt, 0); sim.set_input_value(io.s.b_valid, 0);
        sim.set_input_value(io.s.c_ready, 0); sim.set_input_value(io.s.d_opcode, 0);
        sim.set_input_value(io.s.d_param, 0); sim.set_input_value(io.s.d_size, 2);
        sim.set_input_value(io.s.d_source, 0); sim.set_input_value(io.s.d_sink, 0);
        sim.set_input_value(io.s.d_data, 0); sim.set_input_value(io.s.d_denied, 0);
        sim.set_input_value(io.s.d_corrupt, 0); sim.set_input_value(io.s.d_valid, 0);
        sim.set_input_value(io.s.e_ready, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m.a_opcode, 4);
        sim.set_input_value(io.m.a_source, 2);
        sim.set_input_value(io.m.a_address, 0x1000);
        sim.set_input_value(io.m.a_valid, 1);
        sim.set_input_value(io.s.a_ready, 0);
        bool seen = false;
        for (int i = 0; i < 12 && !seen; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s.a_valid) == 1) { seen = true; break; }
            sim.tick();
        }
        REQUIRE(seen);
        REQUIRE(pv(sim, io.s.a_opcode) == 4);
        REQUIRE(pv(sim, io.s.a_address) == 0x1000);
        sim.set_input_value(io.m.a_valid, 0);
    });

DUAL_BACKEND_TEST_PAIR(
    ChiDualDut,
    "chi: REQ opcode map + dst=TgtID parity",
    "[interconnect][dual][chi]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.m.req_opcode, 0); sim.set_input_value(io.m.req_txnid, 0);
        sim.set_input_value(io.m.req_srcid, 0); sim.set_input_value(io.m.req_tgtid, 0);
        sim.set_input_value(io.m.req_size, 0); sim.set_input_value(io.m.req_address, 0);
        sim.set_input_value(io.m.req_data, 0); sim.set_input_value(io.m.req_valid, 0);
        sim.set_input_value(io.m.snp_opcode, 0); sim.set_input_value(io.m.snp_txnid, 0);
        sim.set_input_value(io.m.snp_srcid, 0); sim.set_input_value(io.m.snp_tgtid, 0);
        sim.set_input_value(io.m.snp_size, 0); sim.set_input_value(io.m.snp_address, 0);
        sim.set_input_value(io.m.snp_data, 0); sim.set_input_value(io.m.snp_valid, 0);
        sim.set_input_value(io.m.rsp_ready, 0); sim.set_input_value(io.m.dat_ready, 0);
        sim.set_input_value(io.s.req_ready, 0); sim.set_input_value(io.s.snp_ready, 0);
        sim.set_input_value(io.s.rsp_opcode, 0); sim.set_input_value(io.s.rsp_txnid, 0);
        sim.set_input_value(io.s.rsp_srcid, 0); sim.set_input_value(io.s.rsp_tgtid, 0);
        sim.set_input_value(io.s.rsp_data, 0); sim.set_input_value(io.s.rsp_valid, 0);
        sim.set_input_value(io.s.dat_opcode, 0); sim.set_input_value(io.s.dat_txnid, 0);
        sim.set_input_value(io.s.dat_srcid, 0); sim.set_input_value(io.s.dat_tgtid, 0);
        sim.set_input_value(io.s.dat_size, 0); sim.set_input_value(io.s.dat_data, 0);
        sim.set_input_value(io.s.dat_valid, 0);
        sim.set_input_value(io.rst_n, 0); sim.tick();
        sim.set_input_value(io.rst_n, 1); sim.tick();
        sim.set_input_value(io.m.req_opcode, 0x04);
        sim.set_input_value(io.m.req_txnid, 1);
        sim.set_input_value(io.m.req_srcid, 2);
        sim.set_input_value(io.m.req_tgtid, 3);
        sim.set_input_value(io.m.req_valid, 1);
        sim.set_input_value(io.s.req_ready, 0);
        bool seen = false;
        for (int i = 0; i < 12 && !seen; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s.req_valid) == 1) { seen = true; break; }
            sim.tick();
        }
        REQUIRE(seen);
        REQUIRE(pv(sim, io.s.req_opcode) == 0x04);
        REQUIRE(pv(sim, io.s.req_txnid) == 1);
        REQUIRE(pv(sim, io.s.req_tgtid) == 3);
        sim.set_input_value(io.m.req_valid, 0);
    });

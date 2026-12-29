// tests/test_interconnect_wishbone_pipelined.cpp
// Wishbone pipelined 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_ports.h"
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

struct MapOne {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};
using WMP = WishbonePipelinedMasterPorts<32, 32, 4>;
using WSP = WishbonePipelinedSlavePorts<32, 32, 4>;
using WAdapter = WishbonePipelinedAdapter<32, 32, 4>;
using WMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using WSSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class WbPipeDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; WMP m0{"m0_"}; WSP s0{"s0_"};
         ch_out<ch_uint<8>> dbg_rd_len{"dbg_rd_len"};
         ch_out<ch_uint<2>> dbg_rd_burst{"dbg_rd_burst"};
         ch_out<ch_uint<1>> dbg_rd_id{"dbg_rd_id"};
         ch_out<ch_uint<8>> dbg_wr_len{"dbg_wr_len"};
         ch_out<ch_bool> dbg_s_rd_corrupt{"dbg_s_rd_corrupt"};
         ch_out<ch_bool> dbg_s_wr_corrupt{"dbg_s_wr_corrupt"};
         ch_out<ch_bool> dbg_s_rd_last{"dbg_s_rd_last"};)
    WbPipeDut(ch::Component *parent = nullptr, const std::string &name = "wb_pipe_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        WMSig ms;
        typename WAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        io().dbg_rd_len <<= ch_uint<8>(ms.rd_req_len.impl());
        io().dbg_rd_burst <<= ch_uint<2>(ms.rd_req_burst.impl());
        io().dbg_rd_id <<= ch_uint<1>(ms.rd_req_id.impl());
        io().dbg_wr_len <<= ch_uint<8>(ms.wr_addr_len.impl());
        WSSig sraw, score, sout;
        typename WAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        io().dbg_s_rd_corrupt <<= ch_bool(sraw.rd_beat_corrupt.impl());
        io().dbg_s_wr_corrupt <<= ch_bool(sraw.wr_resp_corrupt.impl());
        io().dbg_s_rd_last <<= ch_bool(sraw.rd_beat_last.impl());
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<WMSig *, 1> ma = {&ms};
        std::array<WSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = WAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = WAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

class WbPipeSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; WSP s0{"s0_"};)
    WbPipeSlaveDut(ch::Component *parent = nullptr, const std::string &name = "wb_pipe_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        WMSig ms;
        mem_mapped_master_in(io().cm, ms);
        WSSig sraw, score, sout;
        typename WAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<WMSig *, 1> ma = {&ms};
        std::array<WSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = WAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = WAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT>
void clear_all(SimT &sim, WMP &m, WSP &s) {
    sim.set_input_value(m.cyc, 0);
    sim.set_input_value(m.stb, 0);
    sim.set_input_value(m.we, 0);
    sim.set_input_value(m.adr, 0);
    sim.set_input_value(m.wdata, 0);
    sim.set_input_value(m.sel, 0);
    sim.set_input_value(s.rdata, 0);
    sim.set_input_value(s.ack, 0);
    sim.set_input_value(s.err, 0);
    sim.set_input_value(s.stall, 0);
}

template <typename SimT>
void clear_cm(SimT &sim, CMasterPorts &p) {
    sim.set_input_value(p.rd_req_addr, 0);
    sim.set_input_value(p.rd_req_opcode, 0);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, 0);
    sim.set_input_value(p.rd_req_burst, 0);
    sim.set_input_value(p.rd_req_id, 0);
    sim.set_input_value(p.rd_req_valid, 0);
    sim.set_input_value(p.rd_beat_ready, 0);
    sim.set_input_value(p.wr_addr_addr, 0);
    sim.set_input_value(p.wr_addr_opcode, 1);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, 0);
    sim.set_input_value(p.wr_addr_burst, 0);
    sim.set_input_value(p.wr_addr_id, 0);
    sim.set_input_value(p.wr_addr_valid, 0);
    sim.set_input_value(p.wr_beat_data, 0);
    sim.set_input_value(p.wr_beat_wstrb, 0);
    sim.set_input_value(p.wr_beat_last, 1);
    sim.set_input_value(p.wr_beat_valid, 0);
    sim.set_input_value(p.wr_resp_ready, 0);
}

} // namespace

TEST_CASE("wishbone_pipelined - read/write ack + stall backpressure",
          "[interconnect][wishbone_pipelined]") {
    ch::ch_device<WbPipeDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    REQUIRE(pv(sim, io.dbg_rd_len) == 0);
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_wr_len) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_last) == 1);

    // 读；目标先 stall=1（反压），再 ack
    sim.set_input_value(io.m0.cyc, 1);
    sim.set_input_value(io.m0.stb, 1);
    sim.set_input_value(io.m0.we, 0);
    sim.set_input_value(io.m0.adr, 0x1000);
    sim.set_input_value(io.m0.sel, 0xF);
    sim.set_input_value(io.s0.stall, 1);
    bool seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) == 1) seen = true;
        else sim.tick();
    }
    REQUIRE(seen);
    REQUIRE(pv(sim, io.s0.adr) == 0x1000);
    REQUIRE(pv(sim, io.s0.we) == 0);
    // stall 期间给 ack 不被采样
    sim.set_input_value(io.s0.ack, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.cyc) == 1);
    sim.set_input_value(io.s0.ack, 0);
    sim.set_input_value(io.s0.stall, 0);
    sim.tick();
    // stall 撤除后 ack
    sim.set_input_value(io.s0.ack, 1);
    sim.set_input_value(io.s0.rdata, 0x4321);
    sim.tick();
    sim.set_input_value(io.s0.ack, 0);
    sim.set_input_value(io.s0.rdata, 0);
    bool ack_seen = false;
    for (int i = 0; i < 20 && !ack_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.ack) == 1) {
            ack_seen = true;
            REQUIRE(pv(sim, io.m0.rdata) == 0x4321);
        } else {
            sim.tick();
        }
    }
    REQUIRE(ack_seen);
    sim.set_input_value(io.m0.cyc, 0);
    sim.set_input_value(io.m0.stb, 0);
    sim.tick();
    sim.tick();

    // 写
    sim.set_input_value(io.m0.cyc, 1);
    sim.set_input_value(io.m0.stb, 1);
    sim.set_input_value(io.m0.we, 1);
    sim.set_input_value(io.m0.adr, 0x1000);
    sim.set_input_value(io.m0.wdata, 0xABCD);
    sim.set_input_value(io.m0.sel, 0xA);
    seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) == 1) {
            seen = true;
            REQUIRE(pv(sim, io.s0.we) == 1);
            REQUIRE(pv(sim, io.s0.wdata) == 0xABCD);
            REQUIRE(pv(sim, io.s0.sel) == 0xA);
        } else {
            sim.tick();
        }
    }
    REQUIRE(seen);
    sim.set_input_value(io.s0.ack, 1);
    sim.tick();
    sim.set_input_value(io.s0.ack, 0);
    ack_seen = false;
    for (int i = 0; i < 20 && !ack_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.ack) == 1) ack_seen = true;
        else sim.tick();
    }
    REQUIRE(ack_seen);
}

TEST_CASE("wishbone_pipelined - err mapping + slave len!=0 SlaveErr",
          "[interconnect][wishbone_pipelined][error]") {
    ch::ch_device<WbPipeDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    sim.set_input_value(io.m0.cyc, 1);
    sim.set_input_value(io.m0.stb, 1);
    sim.set_input_value(io.m0.we, 0);
    sim.set_input_value(io.m0.adr, 0x1000);
    bool seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) == 1) seen = true;
        else sim.tick();
    }
    REQUIRE(seen);
    sim.set_input_value(io.s0.err, 1);
    sim.tick();
    sim.set_input_value(io.s0.err, 0);
    bool rsp = false;
    for (int i = 0; i < 20 && !rsp; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.err) == 1) {
            rsp = true;
            REQUIRE(pv(sim, io.m0.ack) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(rsp);

    // slave 侧 len!=0 ⇒ SlaveErr（两拍）
    ch::ch_device<WbPipeSlaveDut> sdev;
    Simulator ssim(sdev.context());
    auto &sio = sdev.instance().io();
    clear_cm(ssim, sio.cm);
    ssim.set_input_value(sio.s0.rdata, 0);
    ssim.set_input_value(sio.s0.ack, 0);
    ssim.set_input_value(sio.s0.err, 0);
    ssim.set_input_value(sio.s0.stall, 0);
    ssim.set_input_value(sio.rst_n, 0);
    ssim.tick();
    ssim.set_input_value(sio.rst_n, 1);
    ssim.eval_combinational();
    ssim.set_input_value(sio.cm.rd_req_addr, 0x1000);
    ssim.set_input_value(sio.cm.rd_req_opcode, 0);
    ssim.set_input_value(sio.cm.rd_req_size, 2);
    ssim.set_input_value(sio.cm.rd_req_len, 1);
    ssim.set_input_value(sio.cm.rd_req_valid, 1);
    ssim.set_input_value(sio.cm.rd_beat_ready, 1);
    int beats = 0;
    bool last_seen = false;
    bool bus_clean = true;
    for (int i = 0; i < 30 && !last_seen; ++i) {
        ssim.eval_combinational();
        if (pv(ssim, sio.s0.cyc) != 0) bus_clean = false;
        if (pv(ssim, sio.cm.rd_beat_valid) == 1) {
            ++beats;
            REQUIRE(pv(ssim, sio.cm.rd_beat_resp) == 2);
            if (pv(ssim, sio.cm.rd_beat_last) == 1) last_seen = true;
        }
        ssim.tick();
    }
    REQUIRE(last_seen);
    REQUIRE(beats == 2);
    REQUIRE(bus_clean);
}

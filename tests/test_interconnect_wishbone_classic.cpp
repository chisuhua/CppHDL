// tests/test_interconnect_wishbone_classic.cpp
// Wishbone classic 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/wishbone_classic/wishbone_classic_adapter.h"
#include "interconnect/proto/wishbone_classic/wishbone_classic_ports.h"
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
using WMP = WishboneClassicMasterPorts<32, 32, 4>;
using WSP = WishboneClassicSlavePorts<32, 32, 4>;
using WAdapter = WishboneClassicAdapter<32, 32, 4>;
using WMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using WSSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class WbClassicDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; WMP m0{"m0_"}; WSP s0{"s0_"};
         ch_out<ch_uint<3>> dbg_rd_size{"dbg_rd_size"};
         ch_out<ch_uint<8>> dbg_rd_len{"dbg_rd_len"};
         ch_out<ch_uint<2>> dbg_rd_burst{"dbg_rd_burst"};
         ch_out<ch_uint<1>> dbg_rd_id{"dbg_rd_id"};
         ch_out<ch_uint<8>> dbg_wr_len{"dbg_wr_len"};
         ch_out<ch_bool> dbg_s_rd_corrupt{"dbg_s_rd_corrupt"};
         ch_out<ch_bool> dbg_s_wr_corrupt{"dbg_s_wr_corrupt"};
         ch_out<ch_bool> dbg_s_rd_last{"dbg_s_rd_last"};
         ch_out<ch_uint<1>> dbg_s_rd_id{"dbg_s_rd_id"};
         ch_out<ch_uint<1>> dbg_s_wr_id{"dbg_s_wr_id"};)
    WbClassicDut(ch::Component *parent = nullptr, const std::string &name = "wb_classic_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        WMSig ms;
        typename WAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        io().dbg_rd_size <<= ch_uint<3>(ms.rd_req_size.impl());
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
        io().dbg_s_rd_id <<= ch_uint<1>(sraw.rd_beat_id.impl());
        io().dbg_s_wr_id <<= ch_uint<1>(sraw.wr_resp_id.impl());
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

class WbClassicSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; WSP s0{"s0_"};)
    WbClassicSlaveDut(ch::Component *parent = nullptr, const std::string &name = "wb_classic_slave_dut")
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
    sim.set_input_value(s.rty, 0);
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

TEST_CASE("wishbone_classic - read/write ack + sel/wstrb + size/id tie",
          "[interconnect][wishbone_classic]") {
    ch::ch_device<WbClassicDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 读：m0 发起 cyc/stb    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // master 侧 canonical 缺省 tie（WB 无 size/len/burst/ID）
    REQUIRE(pv(sim, io.dbg_rd_size) == 2);
    REQUIRE(pv(sim, io.dbg_rd_len) == 0);
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_wr_len) == 0);
    // slave 侧 canonical tie（WB 无 corrupt；单拍 last=1；无 ID）
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_last) == 1);
    REQUIRE(pv(sim, io.dbg_s_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_id) == 0);

    // 读：m0 发起 cyc/stb；等待 s0 看到请求 → ack + rdata
    sim.set_input_value(io.m0.cyc, 1);
    sim.set_input_value(io.m0.stb, 1);
    sim.set_input_value(io.m0.we, 0);
    sim.set_input_value(io.m0.adr, 0x1000);
    sim.set_input_value(io.m0.sel, 0xF);
    bool seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) == 1 && pv(sim, io.s0.stb) == 1) {
            seen = true;
            REQUIRE(pv(sim, io.s0.we) == 0);
            REQUIRE(pv(sim, io.s0.adr) == 0x1000);
            REQUIRE(pv(sim, io.s0.sel) == 0xF);
        } else {
            sim.tick();
        }
    }
    REQUIRE(seen);
    sim.set_input_value(io.s0.ack, 1);
    sim.set_input_value(io.s0.rdata, 0xBEEF);
    sim.tick();
    sim.set_input_value(io.s0.ack, 0);
    sim.set_input_value(io.s0.rdata, 0);
    bool ack_seen = false;
    for (int i = 0; i < 20 && !ack_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.ack) == 1) {
            ack_seen = true;
            REQUIRE(pv(sim, io.m0.rdata) == 0xBEEF);
        } else {
            sim.tick();
        }
    }
    REQUIRE(ack_seen);
    sim.set_input_value(io.m0.cyc, 0);
    sim.set_input_value(io.m0.stb, 0);
    sim.tick();
    sim.tick();

    // 写：we=1 + wdata/sel 转接；slave ack
    sim.set_input_value(io.m0.cyc, 1);
    sim.set_input_value(io.m0.stb, 1);
    sim.set_input_value(io.m0.we, 1);
    sim.set_input_value(io.m0.adr, 0x1000);
    sim.set_input_value(io.m0.wdata, 0x1234'5678ull);
    sim.set_input_value(io.m0.sel, 0x5);
    seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) == 1) {
            seen = true;
            REQUIRE(pv(sim, io.s0.we) == 1);
            REQUIRE(pv(sim, io.s0.wdata) == 0x1234'5678ull);
            REQUIRE(pv(sim, io.s0.sel) == 0x5);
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
        if (pv(sim, io.m0.ack) == 1) {
            ack_seen = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(ack_seen);
}

TEST_CASE("wishbone_classic - err/rty response mapping",
          "[interconnect][wishbone_classic][error]") {
    ch::ch_device<WbClassicDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    auto do_read_resp = [&](int resp_kind) {
        // resp_kind: 1=err, 2=rty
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
        if (resp_kind == 1) sim.set_input_value(io.s0.err, 1);
        else sim.set_input_value(io.s0.rty, 1);
        sim.tick();
        sim.set_input_value(io.s0.err, 0);
        sim.set_input_value(io.s0.rty, 0);
        bool rsp = false;
        for (int i = 0; i < 20 && !rsp; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.m0.err) == 1 || pv(sim, io.m0.rty) == 1) rsp = true;
            else sim.tick();
        }
        REQUIRE(rsp);
        if (resp_kind == 1) {
            REQUIRE(pv(sim, io.m0.err) == 1);
            REQUIRE(pv(sim, io.m0.ack) == 0);
        } else {
            REQUIRE(pv(sim, io.m0.rty) == 1);
            REQUIRE(pv(sim, io.m0.ack) == 0);
        }
        sim.set_input_value(io.m0.cyc, 0);
        sim.set_input_value(io.m0.stb, 0);
        sim.tick();
        sim.tick();
    };
    do_read_resp(1);
    do_read_resp(2);
}

TEST_CASE("wishbone_classic - slave side len!=0 SlaveErr",
          "[interconnect][wishbone_classic][error]") {
    ch::ch_device<WbClassicSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_cm(sim, io.cm);
    sim.set_input_value(io.s0.rdata, 0);
    sim.set_input_value(io.s0.ack, 0);
    sim.set_input_value(io.s0.err, 0);
    sim.set_input_value(io.s0.rty, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_burst, 0);
    sim.set_input_value(io.cm.rd_req_id, 0);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    int beats = 0;
    bool last_seen = false;
    bool bus_clean = true;
    for (int i = 0; i < 30 && !last_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.cyc) != 0) bus_clean = false;
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            ++beats;
            REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);
            if (pv(sim, io.cm.rd_beat_last) == 1) last_seen = true;
        }
        sim.tick();
    }
    REQUIRE(last_seen);
    REQUIRE(beats == 2);
    REQUIRE(bus_clean);
}

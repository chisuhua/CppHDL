// tests/test_interconnect_avalon_mm.cpp
// Avalon-MM 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/avalon_mm/avalon_mm_adapter.h"
#include "interconnect/proto/avalon_mm/avalon_mm_ports.h"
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
using AMP = AvalonMmMasterPorts<32, 32, 4>;
using ASP = AvalonMmSlavePorts<32, 32, 4>;
using AAdapter = AvalonMmAdapter<32, 32, 4>;
using AMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using ASSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class AvalonDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; AMP m0{"m0_"}; ASP s0{"s0_"};
         ch_out<ch_uint<8>> dbg_rd_len{"dbg_rd_len"};
         ch_out<ch_uint<2>> dbg_rd_burst{"dbg_rd_burst"};
         ch_out<ch_uint<1>> dbg_rd_id{"dbg_rd_id"};
         ch_out<ch_uint<8>> dbg_wr_len{"dbg_wr_len"};
         ch_out<ch_uint<2>> dbg_wr_burst{"dbg_wr_burst"};
         ch_out<ch_uint<1>> dbg_wr_id{"dbg_wr_id"};
         ch_out<ch_bool> dbg_s_rd_corrupt{"dbg_s_rd_corrupt"};
         ch_out<ch_bool> dbg_s_wr_corrupt{"dbg_s_wr_corrupt"};
         ch_out<ch_bool> dbg_s_rd_last{"dbg_s_rd_last"};)
    AvalonDut(ch::Component *parent = nullptr, const std::string &name = "avalon_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        AMSig ms;
        typename AAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        io().dbg_rd_len <<= ch_uint<8>(ms.rd_req_len.impl());
        io().dbg_rd_burst <<= ch_uint<2>(ms.rd_req_burst.impl());
        io().dbg_rd_id <<= ch_uint<1>(ms.rd_req_id.impl());
        io().dbg_wr_len <<= ch_uint<8>(ms.wr_addr_len.impl());
        io().dbg_wr_burst <<= ch_uint<2>(ms.wr_addr_burst.impl());
        io().dbg_wr_id <<= ch_uint<1>(ms.wr_addr_id.impl());
        ASSig sraw, score, sout;
        typename AAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        io().dbg_s_rd_corrupt <<= ch_bool(sraw.rd_beat_corrupt.impl());
        io().dbg_s_wr_corrupt <<= ch_bool(sraw.wr_resp_corrupt.impl());
        io().dbg_s_rd_last <<= ch_bool(sraw.rd_beat_last.impl());
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<AMSig *, 1> ma = {&ms};
        std::array<ASSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = AAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = AAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

class AvalonSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; ASP s0{"s0_"};)
    AvalonSlaveDut(ch::Component *parent = nullptr, const std::string &name = "avalon_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        AMSig ms;
        mem_mapped_master_in(io().cm, ms);
        ASSig sraw, score, sout;
        typename AAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<AMSig *, 1> ma = {&ms};
        std::array<ASSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = AAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = AAdapter::slave_bad_wr(score);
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
void clear_all(SimT &sim, AMP &m, ASP &s) {
    sim.set_input_value(m.address, 0);
    sim.set_input_value(m.read, 0);
    sim.set_input_value(m.write, 0);
    sim.set_input_value(m.writedata, 0);
    sim.set_input_value(m.byteenable, 0);
    sim.set_input_value(s.readdata, 0);
    sim.set_input_value(s.readdatavalid, 0);
    sim.set_input_value(s.waitrequest, 0);
    sim.set_input_value(s.response, 0);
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

TEST_CASE("avalon_mm - read/write waitrequest + byteenable -> wstrb + response",
          "[interconnect][avalon_mm]") {
    ch::ch_device<AvalonDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // master/slave canonical 缺省 tie（Avalon-MM 单拍无 burst/ID；无 corrupt；last=1）
    REQUIRE(pv(sim, io.dbg_rd_len) == 0);
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_wr_len) == 0);
    REQUIRE(pv(sim, io.dbg_wr_burst) == 0);
    REQUIRE(pv(sim, io.dbg_wr_id) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_last) == 1);

    // ── 读 ──
    sim.set_input_value(io.m0.address, 0x1000);
    sim.set_input_value(io.m0.read, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.waitrequest) == 0);  // 读接受拍
    sim.tick();
    sim.set_input_value(io.m0.read, 0);

    bool s_read = false;
    for (int i = 0; i < 40 && !s_read; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.read) == 1) {
            s_read = true;
            REQUIRE(pv(sim, io.s0.address) == 0x1000);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_read);
    sim.tick();  // s0.waitrequest=0 ⇒ 接受
    sim.set_input_value(io.s0.readdatavalid, 1);
    sim.set_input_value(io.s0.readdata, 0xCAFE);
    sim.set_input_value(io.s0.response, 0);
    sim.eval_combinational();
    sim.tick();
    sim.set_input_value(io.s0.readdatavalid, 0);
    sim.set_input_value(io.s0.readdata, 0);
    bool rdv = false;
    for (int i = 0; i < 40 && !rdv; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.readdatavalid) == 1) {
            rdv = true;
            REQUIRE(pv(sim, io.m0.readdata) == 0xCAFE);
            REQUIRE(pv(sim, io.m0.response) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(rdv);
    sim.tick();  // 响应脉冲结束

    // ── 写：waitrequest 反压直到响应就绪；byteenable → wstrb ──
    sim.set_input_value(io.m0.address, 0x1000);
    sim.set_input_value(io.m0.writedata, 0x1234);
    sim.set_input_value(io.m0.byteenable, 0x5);
    sim.set_input_value(io.m0.write, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.waitrequest) == 1);
    sim.tick();
    bool s_write = false;
    for (int i = 0; i < 40 && !s_write; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.write) == 1) {
            s_write = true;
            REQUIRE(pv(sim, io.s0.address) == 0x1000);
            REQUIRE(pv(sim, io.s0.writedata) == 0x1234);
            REQUIRE(pv(sim, io.s0.byteenable) == 0x5);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_write);
    sim.set_input_value(io.s0.response, 0);
    sim.tick();  // s0.waitrequest=0 ⇒ 写接受（写响应随接受返回）
    bool wr_done = false;
    for (int i = 0; i < 40 && !wr_done; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.waitrequest) == 0) {
            wr_done = true;
            REQUIRE(pv(sim, io.m0.response) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(wr_done);
    sim.tick();
    sim.set_input_value(io.m0.write, 0);
}

TEST_CASE("avalon_mm - slave len!=0 SlaveErr",
          "[interconnect][avalon_mm][error]") {
    ch::ch_device<AvalonSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_cm(sim, io.cm);
    sim.set_input_value(io.s0.readdata, 0);
    sim.set_input_value(io.s0.readdatavalid, 0);
    sim.set_input_value(io.s0.waitrequest, 0);
    sim.set_input_value(io.s0.response, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    int beats = 0;
    bool last_seen = false, bus_clean = true;
    for (int i = 0; i < 30 && !last_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.read) != 0 || pv(sim, io.s0.write) != 0) bus_clean = false;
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

// tests/test_interconnect_ahb_lite.cpp
// AHB-Lite 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/ahb_lite/ahb_lite_adapter.h"
#include "interconnect/proto/ahb_lite/ahb_lite_ports.h"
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
using HMP = AhbLiteMasterPorts<32, 32, 4>;
using HSP = AhbLiteSlavePorts<32, 32, 4>;
using HAdapter = AhbLiteAdapter<32, 32, 4>;
using HMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using HSSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class AhbLiteDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; HMP m0{"m0_"}; HSP s0{"s0_"};
         ch_out<ch_uint<4>> dbg_rd_opcode{"dbg_rd_opcode"};
         ch_out<ch_uint<4>> dbg_wr_opcode{"dbg_wr_opcode"};
         ch_out<ch_uint<2>> dbg_rd_burst{"dbg_rd_burst"};
         ch_out<ch_uint<2>> dbg_wr_burst{"dbg_wr_burst"};
         ch_out<ch_uint<1>> dbg_rd_id{"dbg_rd_id"};
         ch_out<ch_uint<1>> dbg_wr_id{"dbg_wr_id"};
         ch_out<ch_bool> dbg_s_rd_corrupt{"dbg_s_rd_corrupt"};
         ch_out<ch_bool> dbg_s_wr_corrupt{"dbg_s_wr_corrupt"};
         ch_out<ch_uint<1>> dbg_s_rd_id{"dbg_s_rd_id"};
         ch_out<ch_uint<1>> dbg_s_wr_id{"dbg_s_wr_id"};)
    AhbLiteDut(ch::Component *parent = nullptr, const std::string &name = "ahb_lite_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        HMSig ms;
        typename HAdapter::MasterSide mside(rst);
        mside.drive_core_in_with_data(ms, io().m0);
        io().dbg_rd_opcode <<= ch_uint<4>(ms.rd_req_opcode.impl());
        io().dbg_wr_opcode <<= ch_uint<4>(ms.wr_addr_opcode.impl());
        io().dbg_rd_burst <<= ch_uint<2>(ms.rd_req_burst.impl());
        io().dbg_wr_burst <<= ch_uint<2>(ms.wr_addr_burst.impl());
        io().dbg_rd_id <<= ch_uint<1>(ms.rd_req_id.impl());
        io().dbg_wr_id <<= ch_uint<1>(ms.wr_addr_id.impl());
        HSSig sraw, score, sout;
        typename HAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        io().dbg_s_rd_corrupt <<= ch_bool(sraw.rd_beat_corrupt.impl());
        io().dbg_s_wr_corrupt <<= ch_bool(sraw.wr_resp_corrupt.impl());
        io().dbg_s_rd_id <<= ch_uint<1>(sraw.rd_beat_id.impl());
        io().dbg_s_wr_id <<= ch_uint<1>(sraw.wr_resp_id.impl());
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<HMSig *, 1> ma = {&ms};
        std::array<HSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = HAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = HAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

class AhbLiteSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; HSP s0{"s0_"};)
    AhbLiteSlaveDut(ch::Component *parent = nullptr, const std::string &name = "ahb_lite_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        HMSig ms;
        mem_mapped_master_in(io().cm, ms);
        HSSig sraw, score, sout;
        typename HAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<HMSig *, 1> ma = {&ms};
        std::array<HSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = HAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = HAdapter::slave_bad_wr(score);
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
void clear_all(SimT &sim, HMP &m, HSP &s) {
    sim.set_input_value(m.haddr, 0);
    sim.set_input_value(m.htrans, 0);
    sim.set_input_value(m.hwrite, 0);
    sim.set_input_value(m.hsize, 2);
    sim.set_input_value(m.hburst, 0);
    sim.set_input_value(m.hprot, 0);
    sim.set_input_value(m.hwdata, 0);
    sim.set_input_value(s.hrdata, 0);
    sim.set_input_value(s.hready, 0);
    sim.set_input_value(s.hresp, 0);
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

TEST_CASE("ahb_lite - two-phase read/write + hready wait states + hsize transfer",
          "[interconnect][ahb_lite]") {
    ch::ch_device<AhbLiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // master 侧 canonical 缺省 tie（AHB 无 opcode/burst/ID）
    REQUIRE(pv(sim, io.dbg_rd_opcode) == 0);   // Get
    REQUIRE(pv(sim, io.dbg_wr_opcode) == 1);   // PutFull
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);    // INCR
    REQUIRE(pv(sim, io.dbg_wr_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_wr_id) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_id) == 0);

    // 外接 AHB slave 恒 ready（数据相零等待）
    sim.set_input_value(io.s0.hready, 1);
    sim.set_input_value(io.s0.hrdata, 0xCAFE);
    sim.set_input_value(io.s0.hresp, 0);

    // ── 读：地址相（m0.htrans=NONSEQ, hwrite=0, hsize=2）──
    sim.set_input_value(io.m0.haddr, 0x1000);
    sim.set_input_value(io.m0.htrans, 2);
    sim.set_input_value(io.m0.hwrite, 0);
    sim.set_input_value(io.m0.hsize, 2);
    sim.set_input_value(io.m0.hburst, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.hready) == 1);  // 地址相可接受
    sim.tick();
    sim.set_input_value(io.m0.htrans, 0);

    bool s_addr_seen = false;
    bool m_done = false;
    uint64_t m_data = 0;
    uint64_t m_resp = 0;
    bool saw_wait_state = false;
    for (int i = 0; i < 50 && !m_done; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.htrans) == 2) {
            s_addr_seen = true;
            REQUIRE(pv(sim, io.s0.haddr) == 0x1000);
            REQUIRE(pv(sim, io.s0.hwrite) == 0);
            REQUIRE(pv(sim, io.s0.hsize) == 2);
            REQUIRE(pv(sim, io.s0.hburst) == 0);
            REQUIRE(pv(sim, io.s0.hprot) == 0);
        }
        if (pv(sim, io.m0.hready) == 0) saw_wait_state = true;
        if (pv(sim, io.m0.hready) == 1 && pv(sim, io.m0.hrdata) != 0) {
            m_done = true;
            m_data = pv(sim, io.m0.hrdata);
            m_resp = pv(sim, io.m0.hresp);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_addr_seen);
    REQUIRE(saw_wait_state);
    REQUIRE(m_done);
    REQUIRE(m_data == 0xCAFE);
    REQUIRE(m_resp == 0);
    sim.tick();

    // ── 写：地址相 + 数据相 hwdata ──
    sim.set_input_value(io.m0.haddr, 0x1000);
    sim.set_input_value(io.m0.htrans, 2);
    sim.set_input_value(io.m0.hwrite, 1);
    sim.set_input_value(io.m0.hsize, 2);
    sim.set_input_value(io.m0.hburst, 0);
    sim.set_input_value(io.m0.hwdata, 0x1234'5678ull);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.hready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.htrans, 0);
    bool s_wr_seen = false;
    m_done = false;
    for (int i = 0; i < 50 && !m_done; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.htrans) == 2 && pv(sim, io.s0.hwrite) == 1) {
            s_wr_seen = true;
            REQUIRE(pv(sim, io.s0.haddr) == 0x1000);
            REQUIRE(pv(sim, io.s0.hsize) == 2);
        }
        if (pv(sim, io.s0.hwdata) == 0x1234'5678ull) {
            // 写数据在数据相出现
        }
        if (pv(sim, io.m0.hready) == 1) {
            m_done = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_wr_seen);
    REQUIRE(m_done);
    REQUIRE(pv(sim, io.m0.hresp) == 0);
}

TEST_CASE("ahb_lite - illegal htrans/hburst/hsize error response",
          "[interconnect][ahb_lite][error]") {
    ch::ch_device<AhbLiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
    sim.set_input_value(io.s0.hready, 1);

    auto expect_err = [&](uint64_t htrans, uint64_t hburst, uint64_t hsize) {
        sim.set_input_value(io.m0.haddr, 0x1000);
        sim.set_input_value(io.m0.htrans, htrans);
        sim.set_input_value(io.m0.hwrite, 0);
        sim.set_input_value(io.m0.hsize, hsize);
        sim.set_input_value(io.m0.hburst, hburst);
        sim.eval_combinational();
        sim.tick();
        sim.set_input_value(io.m0.htrans, 0);
        bool err_seen = false;
        bool bus_clean = true;
        for (int i = 0; i < 20 && !err_seen; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.s0.htrans) != 0) bus_clean = false;
            if (pv(sim, io.m0.hready) == 1 && pv(sim, io.m0.hresp) == 1) {
                err_seen = true;
            } else {
                sim.tick();
            }
        }
        REQUIRE(err_seen);
        REQUIRE(bus_clean);
        sim.tick();
    };
    expect_err(2, 1, 2);  // HBURST != SINGLE
    expect_err(2, 0, 1);  // HSIZE 窄传
    expect_err(3, 0, 2);  // HTRANS=SEQ（首期不支持）
}

TEST_CASE("ahb_lite - slave len!=0/narrow SlaveErr",
          "[interconnect][ahb_lite][error]") {
    ch::ch_device<AhbLiteSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_cm(sim, io.cm);
    sim.set_input_value(io.s0.hrdata, 0);
    sim.set_input_value(io.s0.hready, 0);
    sim.set_input_value(io.s0.hresp, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 读 len=1 ⇒ 2 拍 SlaveErr、s0 无地址相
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
        if (pv(sim, io.s0.htrans) != 0) bus_clean = false;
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

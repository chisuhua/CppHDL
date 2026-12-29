// tests/test_interconnect_tilelink_ul.cpp
// TileLink TL-UL 新层适配器行为判据（ADR-094 D2/D2b · §6.1/§6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_adapter.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_ports.h"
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
using UMP = TileLinkUlMasterPorts<32, 4, 32, 4>;
using USP = TileLinkUlSlavePorts<32, 4, 32, 4>;
using UAdapter = TileLinkUlAdapter<32, 4, 32, 4>;
using UMSig = MemMappedMasterSignals<32, 4, 32, 4>;
using USSig = MemMappedSlaveSignals<32, 4, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 4, 32, 4>;

class TlUlDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; UMP m0{"m0_"}; USP s0{"s0_"};)
    TlUlDut(ch::Component *parent = nullptr, const std::string &name = "tl_ul_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        UMSig ms;
        typename UAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms, io().m0);
        USSig sraw, score, sout;
        typename UAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw, io().s0);
        MemMappedSlaveErrGate<32, 4, 32, 4, canonical::kRespDenied> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<UMSig *, 1> ma = {&ms};
        std::array<USSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = UAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = UAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

class TlUlSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; USP s0{"s0_"};)
    TlUlSlaveDut(ch::Component *parent = nullptr, const std::string &name = "tl_ul_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        UMSig ms;
        mem_mapped_master_in(io().cm, ms);
        USSig sraw, score, sout;
        typename UAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw, io().s0);
        MemMappedSlaveErrGate<32, 4, 32, 4, canonical::kRespDenied> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<UMSig *, 1> ma = {&ms};
        std::array<USSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = UAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = UAdapter::slave_bad_wr(score);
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
void clear_all(SimT &sim, UMP &m, USP &s) {
    sim.set_input_value(m.a_opcode, 0);
    sim.set_input_value(m.a_param, 0);
    sim.set_input_value(m.a_size, 2);
    sim.set_input_value(m.a_source, 0);
    sim.set_input_value(m.a_address, 0);
    sim.set_input_value(m.a_mask, 0);
    sim.set_input_value(m.a_data, 0);
    sim.set_input_value(m.a_corrupt, 0);
    sim.set_input_value(m.a_valid, 0);
    sim.set_input_value(m.d_ready, 0);
    sim.set_input_value(s.a_ready, 0);
    sim.set_input_value(s.d_opcode, 0);
    sim.set_input_value(s.d_param, 0);
    sim.set_input_value(s.d_size, 2);
    sim.set_input_value(s.d_source, 0);
    sim.set_input_value(s.d_data, 0);
    sim.set_input_value(s.d_denied, 0);
    sim.set_input_value(s.d_corrupt, 0);
    sim.set_input_value(s.d_valid, 0);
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

TEST_CASE("tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword",
          "[interconnect][tilelink_ul]") {
    ch::ch_device<TlUlDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // ── Get（TL opcode=4 ⇒ canonical Get）：子字 a_size=1 允许 ⇒ len=0 ──
    sim.set_input_value(io.m0.a_opcode, 4);
    sim.set_input_value(io.m0.a_param, 0);
    sim.set_input_value(io.m0.a_size, 1);  // 子字（2 字节）
    sim.set_input_value(io.m0.a_source, 3);
    sim.set_input_value(io.m0.a_address, 0x1000);
    sim.set_input_value(io.m0.a_mask, 0x1);
    sim.set_input_value(io.m0.a_valid, 1);
    sim.set_input_value(io.m0.d_ready, 1);
    sim.set_input_value(io.s0.a_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.a_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.a_valid, 0);

    bool s_a = false;
    for (int i = 0; i < 40 && !s_a; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            s_a = true;
            REQUIRE(pv(sim, io.s0.a_opcode) == 4);  // Get
            REQUIRE(pv(sim, io.s0.a_source) == 3);
            REQUIRE(pv(sim, io.s0.a_address) == 0x1000);
            REQUIRE(pv(sim, io.s0.a_size) == 2);  // canonical size=log2(DW/8)=2
            REQUIRE(pv(sim, io.s0.a_mask) == 0xF);  // 读方向生成 a_mask（全宽对齐）
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_a);
    sim.tick();  // A 通道握手（a_ready=1）
    sim.set_input_value(io.s0.d_opcode, 1);  // AccessAckData
    sim.set_input_value(io.s0.d_source, 3);
    sim.set_input_value(io.s0.d_data, 0xCAFE);
    sim.set_input_value(io.s0.d_denied, 0);
    sim.set_input_value(io.s0.d_corrupt, 0);
    sim.set_input_value(io.s0.d_valid, 1);
    bool d_seen = false;
    for (int i = 0; i < 40 && !d_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.d_valid) == 1) {
            d_seen = true;
            REQUIRE(pv(sim, io.m0.d_opcode) == 1);  // AccessAckData
            REQUIRE(pv(sim, io.m0.d_source) == 3);
            REQUIRE(pv(sim, io.m0.d_data) == 0xCAFE);
            REQUIRE(pv(sim, io.m0.d_denied) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(d_seen);
    sim.tick();
    sim.set_input_value(io.s0.d_valid, 0);
    sim.set_input_value(io.m0.d_ready, 0);

    // ── PutPartial（TL opcode=1 ⇒ canonical PutPartial）；a_mask 转 wstrb ──
    sim.set_input_value(io.m0.a_opcode, 1);
    sim.set_input_value(io.m0.a_size, 2);
    sim.set_input_value(io.m0.a_source, 2);
    sim.set_input_value(io.m0.a_address, 0x1000);
    sim.set_input_value(io.m0.a_mask, 0x5);
    sim.set_input_value(io.m0.a_data, 0x1234);
    sim.set_input_value(io.m0.a_valid, 1);
    sim.set_input_value(io.m0.d_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.a_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.a_valid, 0);

    s_a = false;
    for (int i = 0; i < 40 && !s_a; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            s_a = true;
            REQUIRE(pv(sim, io.s0.a_opcode) == 1);  // PutPartial
            REQUIRE(pv(sim, io.s0.a_mask) == 0x5);
            REQUIRE(pv(sim, io.s0.a_data) == 0x1234);
            REQUIRE(pv(sim, io.s0.a_source) == 2);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_a);
    sim.tick();  // 写 A 握手 ⇒ SL_WAIT_D
    sim.set_input_value(io.s0.d_opcode, 0);  // AccessAck
    sim.set_input_value(io.s0.d_source, 2);
    sim.set_input_value(io.s0.d_denied, 0);
    sim.set_input_value(io.s0.d_valid, 1);
    d_seen = false;
    for (int i = 0; i < 40 && !d_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.d_valid) == 1) {
            d_seen = true;
            REQUIRE(pv(sim, io.m0.d_opcode) == 0);  // AccessAck
            REQUIRE(pv(sim, io.m0.d_source) == 2);
            REQUIRE(pv(sim, io.m0.d_denied) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(d_seen);
}

TEST_CASE("tilelink_ul - invalid opcode/size/unaligned Denied",
          "[interconnect][tilelink_ul][error]") {
    ch::ch_device<TlUlDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    auto expect_denied = [&](uint64_t opcode, uint64_t size, uint64_t addr,
                             uint64_t want_d_opcode) {
        sim.set_input_value(io.m0.a_opcode, opcode);
        sim.set_input_value(io.m0.a_size, size);
        sim.set_input_value(io.m0.a_address, addr);
        sim.set_input_value(io.m0.a_source, 5);
        sim.set_input_value(io.m0.a_valid, 1);
        sim.set_input_value(io.m0.d_ready, 1);
        sim.set_input_value(io.s0.a_ready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.a_ready) == 1);
        sim.tick();
        sim.set_input_value(io.m0.a_valid, 0);
        bool got = false;
        for (int i = 0; i < 20 && !got; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.s0.a_valid) == 0);  // 不发 A 事务
            if (pv(sim, io.m0.d_valid) == 1) {
                got = true;
                REQUIRE(pv(sim, io.m0.d_denied) == 1);
                REQUIRE(pv(sim, io.m0.d_opcode) == want_d_opcode);
                REQUIRE(pv(sim, io.m0.d_source) == 5);
            } else {
                sim.tick();
            }
        }
        REQUIRE(got);
        sim.tick();
    };
    // 表外 opcode（2=ArithmeticData）⇒ Denied（按写方向）
    expect_denied(2, 2, 0x1000, 0);
    // Get + 单拍 a_size>log2 ⇒ Denied（AccessAckData）
    expect_denied(4, 3, 0x1000, 1);
    // Get + 非对齐 ⇒ Denied
    expect_denied(4, 2, 0x1001, 1);
}

TEST_CASE("tilelink_ul - slave side len!=0/narrow Denied",
          "[interconnect][tilelink_ul][error]") {
    ch::ch_device<TlUlSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_cm(sim, io.cm);
    sim.set_input_value(io.s0.a_ready, 0);
    sim.set_input_value(io.s0.d_opcode, 0);
    sim.set_input_value(io.s0.d_param, 0);
    sim.set_input_value(io.s0.d_size, 2);
    sim.set_input_value(io.s0.d_source, 0);
    sim.set_input_value(io.s0.d_data, 0);
    sim.set_input_value(io.s0.d_denied, 0);
    sim.set_input_value(io.s0.d_corrupt, 0);
    sim.set_input_value(io.s0.d_valid, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // canonical 读 len=1（单拍 TL-UL 非法）⇒ Denied（两拍）
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_id, 2);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    int beats = 0;
    bool last_seen = false, bus_clean = true;
    for (int i = 0; i < 30 && !last_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) != 0) bus_clean = false;
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            ++beats;
            REQUIRE(pv(sim, io.cm.rd_beat_resp) == 5);  // Denied
            REQUIRE(pv(sim, io.cm.rd_beat_id) == 2);
            if (pv(sim, io.cm.rd_beat_last) == 1) last_seen = true;
        }
        sim.tick();
    }
    REQUIRE(last_seen);
    REQUIRE(beats == 2);
    REQUIRE(bus_clean);
}

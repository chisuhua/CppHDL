// tests/test_interconnect_tilelink_uh.cpp
// TileLink TL-UH 新层适配器行为判据（ADR-094 D2/D2b · §6.1/§6.3/§6.4）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/tilelink_uh/tilelink_uh_adapter.h"
#include "interconnect/proto/tilelink_uh/tilelink_uh_ports.h"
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
using UMP = TileLinkUhMasterPorts<32, 4, 32, 4>;
using USP = TileLinkUhSlavePorts<32, 4, 32, 4>;
using UAdapter = TileLinkUhAdapter<32, 4, 32, 4>;
using UMSig = MemMappedMasterSignals<32, 4, 32, 4>;
using USSig = MemMappedSlaveSignals<32, 4, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 4, 32, 4>;

class TlUhDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; UMP m0{"m0_"}; USP s0{"s0_"};)
    TlUhDut(ch::Component *parent = nullptr, const std::string &name = "tl_uh_dut")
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

class TlUhSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; USP s0{"s0_"};)
    TlUhSlaveDut(ch::Component *parent = nullptr, const std::string &name = "tl_uh_slave_dut")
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

TEST_CASE("tilelink_uh - multibeat a_size<->size+len + alignment",
          "[interconnect][tilelink_uh]") {
    ch::ch_device<TlUhDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // ── 多拍读：a_size=3 ⇒ len=(1<<(3-2))-1=1（2 拍）──
    sim.set_input_value(io.m0.a_opcode, 4);
    sim.set_input_value(io.m0.a_size, 3);
    sim.set_input_value(io.m0.a_source, 4);
    sim.set_input_value(io.m0.a_address, 0x1000);
    sim.set_input_value(io.m0.a_valid, 1);
    sim.set_input_value(io.m0.d_ready, 1);
    sim.set_input_value(io.s0.a_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.a_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.a_valid, 0);

    bool s_a = false;
    for (int i = 0; i < 30 && !s_a; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            s_a = true;
            REQUIRE(pv(sim, io.s0.a_opcode) == 4);
            REQUIRE(pv(sim, io.s0.a_size) == 3);  // len_to_size(len=1)=3
            REQUIRE(pv(sim, io.s0.a_address) == 0x1000);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_a);
    sim.tick();  // A 握手

    // 从端回 2 拍 D
    sim.set_input_value(io.s0.d_opcode, 1);
    sim.set_input_value(io.s0.d_source, 4);
    sim.set_input_value(io.s0.d_denied, 0);
    sim.set_input_value(io.s0.d_corrupt, 0);
    sim.set_input_value(io.s0.d_valid, 1);
    sim.set_input_value(io.s0.d_data, 0x1111);
    int beats = 0;
    uint64_t d0 = 0, d1 = 0;
    for (int i = 0; i < 30 && beats < 2; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.d_valid) == 1) {
            ++beats;
            if (beats == 1) d0 = pv(sim, io.m0.d_data);
            else d1 = pv(sim, io.m0.d_data);
            REQUIRE(pv(sim, io.m0.d_source) == 4);
            sim.tick();
            if (beats == 1) sim.set_input_value(io.s0.d_data, 0x2222);
        } else {
            sim.tick();
        }
    }
    REQUIRE(beats == 2);
    REQUIRE(d0 == 0x1111);
    REQUIRE(d1 == 0x2222);
    sim.set_input_value(io.s0.d_valid, 0);

    // ── 多拍写：PutFull a_size=3，2 拍 A ──
    sim.set_input_value(io.m0.a_opcode, 0);
    sim.set_input_value(io.m0.a_size, 3);
    sim.set_input_value(io.m0.a_source, 1);
    sim.set_input_value(io.m0.a_address, 0x1000);
    sim.set_input_value(io.m0.a_mask, 0xF);
    sim.set_input_value(io.m0.a_data, 0xAAAA);
    sim.set_input_value(io.m0.a_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.a_ready) == 1);
    sim.tick();
    // 第二拍 A
    sim.set_input_value(io.m0.a_data, 0xBBBB);
    sim.set_input_value(io.m0.a_mask, 0xF);
    sim.set_input_value(io.m0.a_valid, 1);
    sim.set_input_value(io.s0.d_opcode, 0);
    sim.set_input_value(io.s0.d_source, 1);
    sim.set_input_value(io.s0.d_data, 0);
    sim.set_input_value(io.s0.d_denied, 0);
    sim.set_input_value(io.s0.d_valid, 1);
    bool b0 = false, b1 = false, d_ok = false;
    for (int i = 0; i < 80 && !d_ok; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            if (pv(sim, io.s0.a_data) == 0xAAAA) {
                b0 = true;
                REQUIRE(pv(sim, io.s0.a_opcode) == 0);
                REQUIRE(pv(sim, io.s0.a_size) == 3);
                REQUIRE(pv(sim, io.s0.a_mask) == 0xF);
                REQUIRE(pv(sim, io.s0.a_source) == 1);
            } else if (pv(sim, io.s0.a_data) == 0xBBBB) {
                b1 = true;
            }
        }
        if (pv(sim, io.m0.d_valid) == 1) {
            d_ok = true;
            REQUIRE(pv(sim, io.m0.d_opcode) == 0);
            REQUIRE(pv(sim, io.m0.d_source) == 1);
            REQUIRE(pv(sim, io.m0.d_denied) == 0);
            break;
        }
        sim.tick();
    }
    REQUIRE(b0);
    REQUIRE(b1);
    REQUIRE(d_ok);
}

TEST_CASE("tilelink_uh - invalid params Denied + a_mask direction",
          "[interconnect][tilelink_uh][error]") {
    ch::ch_device<TlUhDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_all(sim, io.m0, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    auto expect_denied = [&](uint64_t size, uint64_t addr) {
        sim.set_input_value(io.m0.a_opcode, 4);
        sim.set_input_value(io.m0.a_size, size);
        sim.set_input_value(io.m0.a_address, addr);
        sim.set_input_value(io.m0.a_source, 6);
        sim.set_input_value(io.m0.a_valid, 1);
        sim.set_input_value(io.m0.d_ready, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m0.a_ready) == 1);
        sim.tick();
        sim.set_input_value(io.m0.a_valid, 0);
        bool got = false;
        for (int i = 0; i < 20 && !got; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.s0.a_valid) == 0);
            if (pv(sim, io.m0.d_valid) == 1) {
                got = true;
                REQUIRE(pv(sim, io.m0.d_denied) == 1);
                REQUIRE(pv(sim, io.m0.d_source) == 6);
            } else {
                sim.tick();
            }
        }
        REQUIRE(got);
        sim.tick();
    };
    expect_denied(3, 0x1004);  // 非对齐（8 字节访问要 8 字节对齐）

    // Get 方向 a_mask 丢弃：输入 a_mask=0x1 不影响（slave 端生成 0xF）
    sim.set_input_value(io.m0.a_opcode, 4);
    sim.set_input_value(io.m0.a_size, 2);
    sim.set_input_value(io.m0.a_address, 0x1000);
    sim.set_input_value(io.m0.a_source, 3);
    sim.set_input_value(io.m0.a_mask, 0x1);  // 应被丢弃
    sim.set_input_value(io.m0.a_valid, 1);
    sim.set_input_value(io.m0.d_ready, 1);
    sim.set_input_value(io.s0.a_ready, 1);
    sim.tick();
    sim.set_input_value(io.m0.a_valid, 0);
    bool s_a = false;
    for (int i = 0; i < 20 && !s_a; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            s_a = true;
            REQUIRE(pv(sim, io.s0.a_mask) == 0xF);  // 生成而非转接
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_a);
}

TEST_CASE("tilelink_uh - slave side multi-beat response + narrow Denied",
          "[interconnect][tilelink_uh][error]") {
    ch::ch_device<TlUhSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_cm(sim, io.cm);
    sim.set_input_value(io.s0.a_ready, 1);
    sim.set_input_value(io.s0.d_opcode, 1);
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

    // canonical 多拍读 len=1 ⇒ a_size=3；从端回 2 拍 D
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_id, 4);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    bool s_a = false;
    for (int i = 0; i < 30 && !s_a; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.a_valid) == 1) {
            s_a = true;
            REQUIRE(pv(sim, io.s0.a_opcode) == 4);
            REQUIRE(pv(sim, io.s0.a_size) == 3);  // len_to_size(1)=3
            REQUIRE(pv(sim, io.s0.a_source) == 4);
        } else {
            sim.tick();
        }
    }
    REQUIRE(s_a);
    sim.tick();  // A 握手
    sim.set_input_value(io.cm.rd_req_valid, 0);
    sim.set_input_value(io.s0.d_valid, 1);
    sim.set_input_value(io.s0.d_source, 4);
    sim.set_input_value(io.s0.d_data, 0x1111);
    int beats = 0;
    bool last_seen = false;
    for (int i = 0; i < 30 && !last_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            ++beats;
            REQUIRE(pv(sim, io.cm.rd_beat_resp) == 0);
            if (beats == 2) {
                REQUIRE(pv(sim, io.cm.rd_beat_last) == 1);
                last_seen = true;
            } else {
                REQUIRE(pv(sim, io.cm.rd_beat_last) == 0);
            }
            sim.tick();
            if (beats == 1) sim.set_input_value(io.s0.d_data, 0x2222);
        } else {
            sim.tick();
        }
    }
    REQUIRE(last_seen);
    REQUIRE(beats == 2);
}

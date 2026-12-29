// tests/test_interconnect_axi4_lite.cpp
//
// AXI4-Lite 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
// 期望值手推；不引用旧 `include/axi4/**` 引擎。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "core/traits.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "interconnect/window_desc.h"
#include "simulator.h"

#include <array>
#include <cstdint>
#include <type_traits>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

struct MapOne {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using LMP = Axi4LiteMasterPorts<32, 32, 4>;
using LSP = Axi4LiteSlavePorts<32, 32, 4>;
using LAdapter = Axi4LiteAdapter<32, 32, 4>;
using LMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using LSSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class Axi4LiteDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; LMP m0{"m0_"}; LSP s0{"s0_"};
         ch_out<ch_uint<4>> dbg_rd_opcode{"dbg_rd_opcode"};
         ch_out<ch_uint<4>> dbg_wr_opcode{"dbg_wr_opcode"};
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
    Axi4LiteDut(ch::Component *parent = nullptr, const std::string &name = "axi4_lite_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        LMSig raw, core, out;
        LAdapter::master_in(io().m0, raw);
        typename LAdapter::template WSkid<1> wskid(io().m0, rst);
        wskid.drive_core_in(raw);
        io().dbg_rd_opcode <<= ch_uint<4>(raw.rd_req_opcode.impl());
        io().dbg_wr_opcode <<= ch_uint<4>(raw.wr_addr_opcode.impl());
        io().dbg_rd_size <<= ch_uint<3>(raw.rd_req_size.impl());
        io().dbg_rd_len <<= ch_uint<8>(raw.rd_req_len.impl());
        io().dbg_rd_burst <<= ch_uint<2>(raw.rd_req_burst.impl());
        io().dbg_rd_id <<= ch_uint<1>(raw.rd_req_id.impl());
        io().dbg_wr_len <<= ch_uint<8>(raw.wr_addr_len.impl());
        MemMappedMasterErrGate<32, 1, 32, 4> mgate(rst);
        ch_bool bad_rd = LAdapter::bad_rd(raw);
        ch_bool bad_wr = LAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);

        LSSig sraw, score, sout;
        LAdapter::slave_in(io().s0, sraw);
        io().dbg_s_rd_corrupt <<= ch_bool(sraw.rd_beat_corrupt.impl());
        io().dbg_s_wr_corrupt <<= ch_bool(sraw.wr_resp_corrupt.impl());
        io().dbg_s_rd_last <<= ch_bool(sraw.rd_beat_last.impl());
        io().dbg_s_rd_id <<= ch_uint<1>(sraw.rd_beat_id.impl());
        io().dbg_s_wr_id <<= ch_uint<1>(sraw.wr_resp_id.impl());
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<LMSig *, 1> ma = {&core};
        std::array<LSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);

        mgate.gate_out(raw, core, out);
        LAdapter::master_out(io().m0, out);
        LMSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m0, skid_view);

        ch_bool sbad_rd = LAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = LAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        LAdapter::slave_out(io().s0, sout);
    }
};

class Axi4LiteSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; LSP s0{"s0_"};)
    Axi4LiteSlaveDut(ch::Component *parent = nullptr, const std::string &name = "axi4_lite_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        LMSig ms;
        mem_mapped_master_in(io().cm, ms);
        LSSig sraw, score, sout;
        LAdapter::slave_in(io().s0, sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<LMSig *, 1> ma = {&ms};
        std::array<LSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = LAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = LAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        LAdapter::slave_out(io().s0, sout);
    }
};

template <typename P>
inline constexpr bool axi4_lite_has_awlen_v = requires { std::declval<P &>().awlen; };
template <typename P>
inline constexpr bool axi4_lite_has_awburst_v = requires { std::declval<P &>().awburst; };
template <typename P>
inline constexpr bool axi4_lite_has_awid_v = requires { std::declval<P &>().awid; };

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT>
void clear_master(SimT &sim, LMP &p) {
    sim.set_input_value(p.awaddr, 0);
    sim.set_input_value(p.awsize, 2);
    sim.set_input_value(p.awprot, 0);
    sim.set_input_value(p.awvalid, 0);
    sim.set_input_value(p.wdata, 0);
    sim.set_input_value(p.wstrb, 0);
    sim.set_input_value(p.wvalid, 0);
    sim.set_input_value(p.bready, 0);
    sim.set_input_value(p.araddr, 0);
    sim.set_input_value(p.arsize, 2);
    sim.set_input_value(p.arprot, 0);
    sim.set_input_value(p.arvalid, 0);
    sim.set_input_value(p.rready, 0);
}

template <typename SimT>
void clear_slave(SimT &sim, LSP &p) {
    sim.set_input_value(p.awready, 0);
    sim.set_input_value(p.wready, 0);
    sim.set_input_value(p.bresp, 0);
    sim.set_input_value(p.bvalid, 0);
    sim.set_input_value(p.arready, 0);
    sim.set_input_value(p.rdata, 0);
    sim.set_input_value(p.rresp, 0);
    sim.set_input_value(p.rvalid, 0);
}

template <typename SimT>
void clear_master_ports(SimT &sim, CMasterPorts &p) {
    sim.set_input_value(p.rd_req_addr, 0);
    sim.set_input_value(p.rd_req_opcode, 0);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, 0);
    sim.set_input_value(p.rd_req_burst, 0);
    sim.set_input_value(p.rd_req_id, 0);
    sim.set_input_value(p.rd_req_valid, 0);
    sim.set_input_value(p.rd_beat_ready, 0);
    sim.set_input_value(p.wr_addr_addr, 0);
    sim.set_input_value(p.wr_addr_opcode, 0);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, 0);
    sim.set_input_value(p.wr_addr_burst, 0);
    sim.set_input_value(p.wr_addr_id, 0);
    sim.set_input_value(p.wr_addr_valid, 0);
    sim.set_input_value(p.wr_beat_data, 0);
    sim.set_input_value(p.wr_beat_wstrb, 0);
    sim.set_input_value(p.wr_beat_last, 0);
    sim.set_input_value(p.wr_beat_valid, 0);
    sim.set_input_value(p.wr_resp_ready, 0);
}

template <typename SimT, typename DutT>
void init_lite_dut(SimT &sim, DutT &dev) {
    auto &io = dev.instance().io();
    clear_master(sim, io.m0);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
}

} // namespace

TEST_CASE("axi4_lite - single beat read/write + tie len/burst/id/last",
          "[interconnect][axi4_lite]") {
    // Ports 契约：无 len / burst / id 端口（模板上下文检测）
    STATIC_REQUIRE(!axi4_lite_has_awlen_v<LMP>);
    STATIC_REQUIRE(!axi4_lite_has_awburst_v<LMP>);
    STATIC_REQUIRE(!axi4_lite_has_awid_v<LMP>);
    STATIC_REQUIRE(!axi4_lite_has_awlen_v<LSP>);

    ch::ch_device<Axi4LiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_lite_dut(sim, dev);

    // master/slave canonical 缺省 tie（AXI4-Lite 无 len/burst/ID/corrupt；单拍 last=1）
    REQUIRE(pv(sim, io.dbg_rd_opcode) == 0);   // Get
    REQUIRE(pv(sim, io.dbg_wr_opcode) == 1);   // PutFull
    REQUIRE(pv(sim, io.dbg_rd_size) == 2);
    REQUIRE(pv(sim, io.dbg_rd_len) == 0);
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_wr_len) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_rd_last) == 1);
    REQUIRE(pv(sim, io.dbg_s_rd_id) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_id) == 0);

    // 读单拍
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arsize, 2);
    sim.set_input_value(io.m0.arprot, 3);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.arvalid) == 1);
    REQUIRE(pv(sim, io.s0.araddr) == 0x1000);
    REQUIRE(pv(sim, io.s0.arsize) == 2);
    REQUIRE(pv(sim, io.s0.arprot) == 0);
    REQUIRE(pv(sim, io.m0.arready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.set_input_value(io.s0.arready, 0);

    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.rvalid, 1);
    sim.set_input_value(io.s0.rdata, 0xBEEF);
    sim.set_input_value(io.s0.rresp, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rdata) == 0xBEEF);
    REQUIRE(pv(sim, io.m0.rresp) == 0);
    sim.tick();
    sim.set_input_value(io.s0.rvalid, 0);
    sim.set_input_value(io.m0.rready, 0);

    // 写单拍（tie len=0/burst=INCR/id=0/last=1 走单拍退化）
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awprot, 5);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.m0.wdata, 0xDEAD);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.awprot) == 0);
    REQUIRE(pv(sim, io.m0.awready) == 1);
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.m0.wvalid, 0);
    sim.set_input_value(io.s0.awready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0xDEAD);
    REQUIRE(pv(sim, io.s0.wstrb) == 0xF);
    sim.tick();
    sim.set_input_value(io.s0.wready, 0);

    sim.set_input_value(io.m0.bready, 1);
    sim.set_input_value(io.s0.bvalid, 1);
    sim.set_input_value(io.s0.bresp, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 1);
    REQUIRE(pv(sim, io.m0.bresp) == 0);
    sim.tick();
    sim.set_input_value(io.s0.bvalid, 0);
    sim.set_input_value(io.m0.bready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 0);
}

TEST_CASE("axi4_lite - size transfer + narrow SlaveErr read/write",
          "[interconnect][axi4_lite][error]") {
    ch::ch_device<Axi4LiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_lite_dut(sim, dev);

    // arsize 转接：arsize=2 → slave 观测 2
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arsize, 2);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.arsize) == 2);
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.set_input_value(io.s0.arready, 0);
    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.rvalid, 1);
    sim.set_input_value(io.s0.rdata, 0x1);
    sim.set_input_value(io.s0.rresp, 0);
    sim.tick();
    sim.set_input_value(io.s0.rvalid, 0);
    sim.set_input_value(io.m0.rready, 0);
    sim.tick();

    // 读窄传 arsize=1 ⇒ SlaveErr
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arsize, 1);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.arready) == 1);
    REQUIRE(pv(sim, io.s0.arvalid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rresp) == 2);
    REQUIRE(pv(sim, io.m0.rdata) == 0);
    sim.tick();
    sim.set_input_value(io.m0.rready, 0);

    // 写窄传 awsize=1 ⇒ B SlaveErr
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awsize, 1);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.awready) == 1);
    REQUIRE(pv(sim, io.s0.awvalid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.m0.wdata, 0x7);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wvalid, 1);
    bool pushed = false;
    for (int i = 0; i < 12 && !pushed; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.wready) == 1) {
            sim.tick();
            pushed = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(pushed);
    sim.set_input_value(io.m0.wvalid, 0);
    bool b_seen = false;
    for (int i = 0; i < 16 && !b_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m0.bvalid) == 1) {
            b_seen = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(b_seen);
    REQUIRE(pv(sim, io.m0.bresp) == 2);
}

TEST_CASE("axi4_lite - prot drop (master) + tie 0 (slave) + W-before-AW",
          "[interconnect][axi4_lite]") {
    ch::ch_device<Axi4LiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_lite_dut(sim, dev);

    // W 先于 AW：先进 skid；slave 未见 W
    sim.set_input_value(io.m0.wdata, 0x77);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 1);
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 0);  // 满反压
    sim.tick();
    sim.set_input_value(io.m0.wvalid, 0);

    // AW 到达 ⇒ 释放 W；master 侧 awprot 丢弃（slave 侧输出 tie 0）
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awprot, 7);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.awprot) == 0);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.s0.awready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0x77);
    sim.tick();
    sim.set_input_value(io.s0.wready, 0);
}

TEST_CASE("axi4_lite - slave side len!=0 SlaveErr + reset flush",
          "[interconnect][axi4_lite][error]") {
    ch::ch_device<Axi4LiteSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master_ports(sim, io.cm);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // canonical 读 len=1（单拍协议非法）⇒ slave 侧 L2 拦截 SlaveErr
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_burst, 0);
    sim.set_input_value(io.cm.rd_req_id, 1);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    bool beat0_seen = false, beat1_seen = false;
    bool bus_clean = true;
    for (int i = 0; i < 24 && !beat1_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.arvalid) != 0) bus_clean = false;
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);
            REQUIRE(pv(sim, io.cm.rd_beat_id) == 1);
            if (!beat0_seen) {
                REQUIRE(pv(sim, io.cm.rd_beat_last) == 0);
                beat0_seen = true;
            } else {
                REQUIRE(pv(sim, io.cm.rd_beat_last) == 1);
                beat1_seen = true;
            }
        }
        sim.tick();
    }
    REQUIRE(beat0_seen);
    REQUIRE(beat1_seen);
    REQUIRE(bus_clean);
}

TEST_CASE("axi4_lite - W skid reset flush drops buffered beat",
          "[interconnect][axi4_lite][w_skid]") {
    ch::ch_device<Axi4LiteDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_lite_dut(sim, dev);

    sim.set_input_value(io.m0.wdata, 0xBAD);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wvalid, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.wvalid) == 0);  // 复位已清空 skid
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
}

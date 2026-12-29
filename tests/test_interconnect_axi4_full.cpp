// tests/test_interconnect_axi4_full.cpp
//
// AXI4 Full 新层适配器行为判据（ADR-094 D1/D2 · §6.3/§6.4）。
// 期望值手推；本文件不引用旧 `include/axi4/**` 引擎。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "core/traits.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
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

using FMP = Axi4FullMasterPorts<32, 4, 32, 4>;
using FSP = Axi4FullSlavePorts<32, 4, 32, 4>;
using FAdapter = Axi4FullAdapter<32, 4, 32, 4>;
using FMSig = MemMappedMasterSignals<32, 4, 32, 4>;
using FSSig = MemMappedSlaveSignals<32, 4, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 4, 32, 4>;

class Axi4FullDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; FMP m0{"m0_"}; FSP s0{"s0_"};)
    Axi4FullDut(ch::Component *parent = nullptr, const std::string &name = "axi4_full_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        FMSig raw, core, out;
        FAdapter::master_in(io().m0, raw);
        typename FAdapter::template WSkid<1> wskid(io().m0, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<32, 4, 32, 4> mgate(rst);
        ch_bool bad_rd = FAdapter::bad_rd(raw);
        ch_bool bad_wr = FAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);

        FSSig sraw, score, sout;
        FAdapter::slave_in(io().s0, sraw);
        MemMappedSlaveErrGate<32, 4, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<FMSig *, 1> ma = {&core};
        std::array<FSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);

        mgate.gate_out(raw, core, out);
        FAdapter::master_out(io().m0, out);
        FMSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m0, skid_view);

        ch_bool sbad_rd = FAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = FAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        FAdapter::slave_out(io().s0, sout);
    }
};

// 直接从 canonical master 端口驱动 slave 侧适配器（用于触发 slave 侧窄传）
class Axi4FullSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; FSP s0{"s0_"};
         ch_out<ch_bool> dbg_s_rd_corrupt{"dbg_s_rd_corrupt"};
         ch_out<ch_bool> dbg_s_wr_corrupt{"dbg_s_wr_corrupt"};)
    Axi4FullSlaveDut(ch::Component *parent = nullptr, const std::string &name = "axi4_full_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        FMSig ms;
        mem_mapped_master_in(io().cm, ms);
        FSSig sraw, score, sout;
        FAdapter::slave_in(io().s0, sraw);
        io().dbg_s_rd_corrupt <<= ch_bool(sraw.rd_beat_corrupt.impl());
        io().dbg_s_wr_corrupt <<= ch_bool(sraw.wr_resp_corrupt.impl());
        MemMappedSlaveErrGate<32, 4, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<FMSig *, 1> ma = {&ms};
        std::array<FSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = FAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = FAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        FAdapter::slave_out(io().s0, sout);
    }
};

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT>
void clear_master(SimT &sim, FMP &p) {
    sim.set_input_value(p.awid, 0);
    sim.set_input_value(p.awaddr, 0);
    sim.set_input_value(p.awlen, 0);
    sim.set_input_value(p.awsize, 2);
    sim.set_input_value(p.awburst, 0);
    sim.set_input_value(p.awprot, 0);
    sim.set_input_value(p.awvalid, 0);
    sim.set_input_value(p.wdata, 0);
    sim.set_input_value(p.wstrb, 0);
    sim.set_input_value(p.wlast, 0);
    sim.set_input_value(p.wvalid, 0);
    sim.set_input_value(p.bready, 0);
    sim.set_input_value(p.arid, 0);
    sim.set_input_value(p.araddr, 0);
    sim.set_input_value(p.arlen, 0);
    sim.set_input_value(p.arsize, 2);
    sim.set_input_value(p.arburst, 0);
    sim.set_input_value(p.arprot, 0);
    sim.set_input_value(p.arvalid, 0);
    sim.set_input_value(p.rready, 0);
}

template <typename SimT>
void clear_slave(SimT &sim, FSP &p) {
    sim.set_input_value(p.awready, 0);
    sim.set_input_value(p.wready, 0);
    sim.set_input_value(p.bid, 0);
    sim.set_input_value(p.bresp, 0);
    sim.set_input_value(p.bvalid, 0);
    sim.set_input_value(p.arready, 0);
    sim.set_input_value(p.rid, 0);
    sim.set_input_value(p.rdata, 0);
    sim.set_input_value(p.rresp, 0);
    sim.set_input_value(p.rlast, 0);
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
void init_full_dut(SimT &sim, DutT &dev) {
    auto &io = dev.instance().io();
    clear_master(sim, io.m0);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
}

} // namespace

TEST_CASE("axi4_full - single beat read/write + id echo + tie opcode",
          "[interconnect][axi4_full]") {
    ch::ch_device<Axi4FullDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_full_dut(sim, dev);

    // ── 单拍读（AR → R）──
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arlen, 0);
    sim.set_input_value(io.m0.arsize, 2);
    sim.set_input_value(io.m0.arburst, 0);
    sim.set_input_value(io.m0.arid, 5);
    sim.set_input_value(io.m0.arprot, 3);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.arvalid) == 1);
    REQUIRE(pv(sim, io.s0.araddr) == 0x1000);
    REQUIRE(pv(sim, io.s0.arlen) == 0);
    REQUIRE(pv(sim, io.s0.arsize) == 2);
    REQUIRE(pv(sim, io.s0.arburst) == 0);
    REQUIRE(pv(sim, io.s0.arid) == 5);
    REQUIRE(pv(sim, io.s0.arprot) == 0);  // canonical 无 prot ⇒ slave 输出 tie 0
    REQUIRE(pv(sim, io.m0.arready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.set_input_value(io.s0.arready, 0);

    // slave 回 R（arprot 入向丢弃不改变语义）
    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.rvalid, 1);
    sim.set_input_value(io.s0.rdata, 0xDEAD'BEEFull);
    sim.set_input_value(io.s0.rresp, 0);
    sim.set_input_value(io.s0.rid, 5);
    sim.set_input_value(io.s0.rlast, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rdata) == 0xDEAD'BEEFull);
    REQUIRE(pv(sim, io.m0.rresp) == 0);
    REQUIRE(pv(sim, io.m0.rid) == 5);
    REQUIRE(pv(sim, io.m0.rlast) == 1);
    sim.tick();
    sim.set_input_value(io.s0.rvalid, 0);
    sim.set_input_value(io.s0.rlast, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 0);

    // ── 单拍写（AW + W → B）──
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 0);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awburst, 0);
    sim.set_input_value(io.m0.awid, 3);
    sim.set_input_value(io.m0.awprot, 5);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.m0.wdata, 0xCAFE'0001ull);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wlast, 1);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.awaddr) == 0x1000);
    REQUIRE(pv(sim, io.s0.awid) == 3);
    REQUIRE(pv(sim, io.s0.awprot) == 0);
    REQUIRE(pv(sim, io.m0.awready) == 1);
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.m0.wvalid, 0);
    sim.set_input_value(io.s0.awready, 0);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    // W skid 一拍后释放到 slave
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0xCAFE'0001ull);
    REQUIRE(pv(sim, io.s0.wstrb) == 0xF);
    REQUIRE(pv(sim, io.s0.wlast) == 1);
    sim.tick();
    sim.set_input_value(io.s0.wready, 0);

    // B 响应（id 回显）
    sim.set_input_value(io.m0.bready, 1);
    sim.set_input_value(io.s0.bvalid, 1);
    sim.set_input_value(io.s0.bresp, 0);
    sim.set_input_value(io.s0.bid, 3);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 1);
    REQUIRE(pv(sim, io.m0.bresp) == 0);
    REQUIRE(pv(sim, io.m0.bid) == 3);
    sim.tick();
    sim.set_input_value(io.s0.bvalid, 0);
    sim.set_input_value(io.m0.bready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 0);
}

TEST_CASE("axi4_full - INCR/FIXED multibeat read/write + wstrb",
          "[interconnect][axi4_full]") {
    ch::ch_device<Axi4FullDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_full_dut(sim, dev);

    // ── INCR 2 拍读 ──
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arlen, 1);
    sim.set_input_value(io.m0.arsize, 2);
    sim.set_input_value(io.m0.arburst, 0);
    sim.set_input_value(io.m0.arid, 2);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.arvalid) == 1);
    REQUIRE(pv(sim, io.s0.arlen) == 1);
    REQUIRE(pv(sim, io.s0.arburst) == 0);
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.set_input_value(io.s0.arready, 0);

    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.rvalid, 1);
    sim.set_input_value(io.s0.rdata, 0x1111);
    sim.set_input_value(io.s0.rresp, 0);
    sim.set_input_value(io.s0.rid, 2);
    sim.set_input_value(io.s0.rlast, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rdata) == 0x1111);
    REQUIRE(pv(sim, io.m0.rlast) == 0);
    sim.tick();
    sim.set_input_value(io.s0.rdata, 0x2222);
    sim.set_input_value(io.s0.rlast, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rdata) == 0x2222);
    REQUIRE(pv(sim, io.m0.rlast) == 1);
    REQUIRE(pv(sim, io.m0.rid) == 2);
    sim.tick();
    sim.set_input_value(io.s0.rvalid, 0);
    sim.set_input_value(io.s0.rlast, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 0);

    // ── FIXED 2 拍写（wstrb 转接）──
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 1);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awburst, 1);  // FIXED
    sim.set_input_value(io.m0.awid, 4);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.awlen) == 1);
    REQUIRE(pv(sim, io.s0.awburst) == 1);
    REQUIRE(pv(sim, io.m0.awready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.s0.awready, 0);

    // 拍 1：W data=0xAAAA wstrb=0x3 wlast=0
    sim.set_input_value(io.m0.wdata, 0xAAAA);
    sim.set_input_value(io.m0.wstrb, 0x3);
    sim.set_input_value(io.m0.wlast, 0);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0xAAAA);
    REQUIRE(pv(sim, io.s0.wstrb) == 0x3);
    REQUIRE(pv(sim, io.s0.wlast) == 0);
    sim.tick();

    // 拍 2：W data=0xBBBB wstrb=0xC wlast=1
    sim.set_input_value(io.m0.wdata, 0xBBBB);
    sim.set_input_value(io.m0.wstrb, 0xC);
    sim.set_input_value(io.m0.wlast, 1);
    sim.eval_combinational();
    // 上一拍已 pop ⇒ push ready 恢复
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wvalid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0xBBBB);
    REQUIRE(pv(sim, io.s0.wstrb) == 0xC);
    REQUIRE(pv(sim, io.s0.wlast) == 1);
    sim.tick();
    sim.set_input_value(io.s0.wready, 0);
}

TEST_CASE("axi4_full - W-before-AW skid + backpressure + reset flush",
          "[interconnect][axi4_full][w_skid]") {
    ch::ch_device<Axi4FullDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_full_dut(sim, dev);

    // W 先于 AW：W0 进 skid，slave 无 W
    sim.set_input_value(io.m0.wdata, 0x1234);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wlast, 1);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 1);
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
    sim.tick();
    // skid 满 ⇒ 反压
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 0);
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
    sim.tick();

    // AW 到达 ⇒ 释放 W0
    sim.set_input_value(io.m0.wvalid, 0);
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 0);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awburst, 0);
    sim.set_input_value(io.m0.awid, 6);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.awid) == 6);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.s0.awready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 1);
    REQUIRE(pv(sim, io.s0.wdata) == 0x1234);
    REQUIRE(pv(sim, io.s0.wlast) == 1);
    sim.tick();
    sim.set_input_value(io.s0.wready, 0);

    // ── 复位 flush：缓冲内未释放的 W 拍在复位后必须消失 ──
    sim.set_input_value(io.m0.wdata, 0xBAD0);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wlast, 1);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wvalid, 0);
    // 复位（清空 skid）
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 复位后首笔写：不推新 W ⇒ slave 不应看到旧 W 拍
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 0);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awburst, 0);
    sim.set_input_value(io.m0.awid, 7);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.set_input_value(io.s0.wready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 1);
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wvalid) == 0);
}

TEST_CASE("axi4_full - runtime WRAP/illegal burst SlaveErr read/write",
          "[interconnect][axi4_full][error]") {
    ch::ch_device<Axi4FullDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_full_dut(sim, dev);

    // ── 读：WRAP(2) len=1 id=7 ⇒ 2 拍 SlaveErr、末拍 last、ID 回显 ──
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arlen, 1);
    sim.set_input_value(io.m0.arsize, 2);
    sim.set_input_value(io.m0.arburst, 2);  // WRAP（非法）
    sim.set_input_value(io.m0.arid, 7);
    sim.set_input_value(io.m0.arvalid, 1);
    sim.set_input_value(io.m0.rready, 1);
    sim.set_input_value(io.s0.arready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.arready) == 1);
    REQUIRE(pv(sim, io.s0.arvalid) == 0);  // 不发总线事务
    sim.tick();
    sim.set_input_value(io.m0.arvalid, 0);
    sim.set_input_value(io.s0.arready, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.arvalid) == 0);
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rresp) == 2);  // SlaveErr
    REQUIRE(pv(sim, io.m0.rid) == 7);
    REQUIRE(pv(sim, io.m0.rlast) == 0);
    REQUIRE(pv(sim, io.m0.rdata) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 1);
    REQUIRE(pv(sim, io.m0.rresp) == 2);
    REQUIRE(pv(sim, io.m0.rid) == 7);
    REQUIRE(pv(sim, io.m0.rlast) == 1);
    sim.tick();
    sim.set_input_value(io.m0.rready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rvalid) == 0);

    // ── 写：illegal burst(3) len=1 id=9 ⇒ 排空 W 后保持型 B SlaveErr ──
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 1);
    sim.set_input_value(io.m0.awsize, 2);
    sim.set_input_value(io.m0.awburst, 3);  // 保留/非法
    sim.set_input_value(io.m0.awid, 9);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.awready) == 1);
    REQUIRE(pv(sim, io.s0.awvalid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.set_input_value(io.s0.awready, 0);

    // 排空 W 两拍（slave 不得见 W）
    sim.set_input_value(io.m0.wdata, 0x1010);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wlast, 0);
    sim.set_input_value(io.m0.wvalid, 1);
    sim.eval_combinational();
    bool pushed1 = false;
    for (int i = 0; i < 12 && !pushed1; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.wvalid) == 0);
        if (pv(sim, io.m0.wready) == 1) {
            sim.tick();
            pushed1 = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(pushed1);
    sim.set_input_value(io.m0.wdata, 0x2020);
    sim.set_input_value(io.m0.wlast, 1);
    bool pushed2 = false;
    for (int i = 0; i < 12 && !pushed2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.wvalid) == 0);
        if (pv(sim, io.m0.wready) == 1) {
            sim.tick();
            pushed2 = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(pushed2);
    sim.set_input_value(io.m0.wvalid, 0);

    // 等保持型 B
    bool b_seen = false;
    for (int i = 0; i < 16 && !b_seen; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.s0.wvalid) == 0);
        if (pv(sim, io.m0.bvalid) == 1) {
            b_seen = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(b_seen);
    REQUIRE(pv(sim, io.m0.bresp) == 2);
    REQUIRE(pv(sim, io.m0.bid) == 9);
    // 保持型：未握手前一直有效
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 1);
    REQUIRE(pv(sim, io.m0.bresp) == 2);
    sim.set_input_value(io.m0.bready, 1);
    sim.tick();
    sim.set_input_value(io.m0.bready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.bvalid) == 0);
}

TEST_CASE("axi4_full - narrow size SlaveErr read/write",
          "[interconnect][axi4_full][error]") {
    ch::ch_device<Axi4FullDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_full_dut(sim, dev);

    // 读窄传 arsize=1 != 2 ⇒ 单拍 SlaveErr
    sim.set_input_value(io.m0.araddr, 0x1000);
    sim.set_input_value(io.m0.arlen, 0);
    sim.set_input_value(io.m0.arsize, 1);
    sim.set_input_value(io.m0.arburst, 0);
    sim.set_input_value(io.m0.arid, 4);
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
    REQUIRE(pv(sim, io.m0.rlast) == 1);
    REQUIRE(pv(sim, io.m0.rid) == 4);
    sim.tick();
    sim.set_input_value(io.m0.rready, 0);

    // 写窄传 awsize=1 ⇒ B SlaveErr（id 回显）
    sim.set_input_value(io.m0.awaddr, 0x1000);
    sim.set_input_value(io.m0.awlen, 0);
    sim.set_input_value(io.m0.awsize, 1);
    sim.set_input_value(io.m0.awburst, 0);
    sim.set_input_value(io.m0.awid, 6);
    sim.set_input_value(io.m0.awvalid, 1);
    sim.set_input_value(io.s0.awready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.awready) == 1);
    REQUIRE(pv(sim, io.s0.awvalid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.awvalid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.awvalid) == 0);

    sim.set_input_value(io.m0.wdata, 0x55);
    sim.set_input_value(io.m0.wstrb, 0xF);
    sim.set_input_value(io.m0.wlast, 1);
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
    REQUIRE(pv(sim, io.m0.bid) == 6);
}

TEST_CASE("axi4_full - slave side narrow size SlaveErr + prot tie 0",
          "[interconnect][axi4_full][error]") {
    ch::ch_device<Axi4FullSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master_ports(sim, io.cm);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // canonical 读：size=1（窄传，非法）⇒ slave 侧 L2 拦截为 SlaveErr
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 1);
    sim.set_input_value(io.cm.rd_req_len, 0);
    sim.set_input_value(io.cm.rd_req_burst, 0);
    sim.set_input_value(io.cm.rd_req_id, 2);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    bool rsp_seen = false;
    bool bus_clean = true;
    for (int i = 0; i < 24 && !rsp_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.arvalid) != 0) bus_clean = false;
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            rsp_seen = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(rsp_seen);
    REQUIRE(bus_clean);
    REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);  // SlaveErr
    REQUIRE(pv(sim, io.cm.rd_beat_id) == 2);
    REQUIRE(pv(sim, io.cm.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.dbg_s_rd_corrupt) == 0);
    REQUIRE(pv(sim, io.dbg_s_wr_corrupt) == 0);
    sim.tick();
    sim.set_input_value(io.cm.rd_req_valid, 0);
    sim.set_input_value(io.cm.rd_beat_ready, 0);

    // 合法写：arprot/awprot 输出 tie 0
    sim.set_input_value(io.cm.wr_addr_addr, 0x1000);
    sim.set_input_value(io.cm.wr_addr_opcode, 1);
    sim.set_input_value(io.cm.wr_addr_size, 2);
    sim.set_input_value(io.cm.wr_addr_len, 0);
    sim.set_input_value(io.cm.wr_addr_burst, 0);
    sim.set_input_value(io.cm.wr_addr_id, 1);
    sim.set_input_value(io.cm.wr_addr_valid, 1);
    sim.set_input_value(io.s0.awready, 1);
    bool aw_seen = false;
    for (int i = 0; i < 24 && !aw_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.awvalid) == 1) {
            aw_seen = true;
            REQUIRE(pv(sim, io.s0.awprot) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(aw_seen);
}

TEST_CASE("axi4_full - ports static contract (no wid / len 8 / prot 3)",
          "[interconnect][axi4_full][ports]") {
    STATIC_REQUIRE(Axi4FullPortContract<FMP>::ok);
    STATIC_REQUIRE(Axi4FullPortContract<FSP>::ok);
    STATIC_REQUIRE(!axi4_full_has_wid_v<FMP>);
    STATIC_REQUIRE(!axi4_full_has_wid_v<FSP>);
    STATIC_REQUIRE(ch_width_v<std::remove_cvref_t<decltype(std::declval<FMP &>().awlen)>> == 8);
    STATIC_REQUIRE(ch_width_v<std::remove_cvref_t<decltype(std::declval<FMP &>().arlen)>> == 8);
    STATIC_REQUIRE(ch_width_v<std::remove_cvref_t<decltype(std::declval<FMP &>().awprot)>> == 3);
    STATIC_REQUIRE(ch_width_v<std::remove_cvref_t<decltype(std::declval<FMP &>().arprot)>> == 3);
    REQUIRE(true);
}

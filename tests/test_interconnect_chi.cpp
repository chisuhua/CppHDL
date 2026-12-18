// tests/test_interconnect_chi.cpp
// CHI 协议层四通道视图适配器行为判据（ADR-094 D2/D2b · §6.1）。
// 仅协议层包接口（不含一致性引擎/link-layer credit/retry/CRC）；点对点独立通道链路。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/chi/chi_adapter.h"
#include "interconnect/proto/chi/chi_ports.h"
#include "simulator.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::proto;

namespace {
using CMP = ChiMasterPorts<16, 4, 16>;
using CSP = ChiSlavePorts<16, 4, 16>;
using CAdapter = ChiAdapter<16, 4, 16>;
using PReq = CAdapter::PReq;
using PRsp = CAdapter::PRsp;
using PSnp = CAdapter::PSnp;
using PDat = CAdapter::PDat;

class ChiDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMP m{"m_"}; CSP s{"s_"};
         ch_out<ch_uint<7>> dbg_req_dst{"dbg_req_dst"};
         ch_out<ch_bool> dbg_req_last{"dbg_req_last"};
         ch_out<ch_bool> dbg_rsp_last{"dbg_rsp_last"};)
    ChiDut(ch::Component *parent = nullptr, const std::string &name = "chi_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<PReq> req_in;
        ch_stream<PSnp> snp_in;
        ch_bool err_m = CAdapter::master_forward_in(io().m, req_in, snp_in);
        io().dbg_req_dst <<= ch_uint<7>(req_in.payload.dst.impl());
        io().dbg_req_last <<= ch_bool(req_in.payload.last.impl());
        auto fr = PacketChannelCore<PReq>::build_one(req_in, rst);
        auto fs = PacketChannelCore<PSnp>::build_one(snp_in, rst);
        CAdapter::master_forward_ready(io().m, fr.push_stream, fs.push_stream);

        ch_stream<PRsp> rsp_in;
        ch_stream<PDat> dat_in;
        ch_bool err_s = CAdapter::slave_reverse_in(io().s, rsp_in, dat_in);
        io().dbg_rsp_last <<= ch_bool(rsp_in.payload.last.impl());
        auto frs = PacketChannelCore<PRsp>::build_one(rsp_in, rst);
        auto fdt = PacketChannelCore<PDat>::build_one(dat_in, rst);
        CAdapter::slave_reverse_ready(io().s, frs.push_stream, fdt.push_stream);

        chlib::stream_fifo_connect_ready(fr, ch_bool(io().s.req_ready.impl()));
        chlib::stream_fifo_connect_ready(fs, ch_bool(io().s.snp_ready.impl()));
        chlib::stream_fifo_connect_ready(frs, ch_bool(io().m.rsp_ready.impl()));
        chlib::stream_fifo_connect_ready(fdt, ch_bool(io().m.dat_ready.impl()));

        ch_bool err_sf = CAdapter::slave_forward_out(io().s, fr.pop_stream, fs.pop_stream);
        ch_bool err_mr = CAdapter::master_reverse_out(io().m, frs.pop_stream, fdt.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

void clear_ports(CMP &m, CSP &s, Simulator &sim) {
    sim.set_input_value(m.req_opcode, 0); sim.set_input_value(m.req_txnid, 0);
    sim.set_input_value(m.req_srcid, 0); sim.set_input_value(m.req_tgtid, 0);
    sim.set_input_value(m.req_size, 0); sim.set_input_value(m.req_address, 0);
    sim.set_input_value(m.req_data, 0); sim.set_input_value(m.req_valid, 0);
    sim.set_input_value(m.snp_opcode, 0); sim.set_input_value(m.snp_txnid, 0);
    sim.set_input_value(m.snp_srcid, 0); sim.set_input_value(m.snp_tgtid, 0);
    sim.set_input_value(m.snp_size, 0); sim.set_input_value(m.snp_address, 0);
    sim.set_input_value(m.snp_data, 0); sim.set_input_value(m.snp_valid, 0);
    sim.set_input_value(m.rsp_ready, 0); sim.set_input_value(m.dat_ready, 0);
    sim.set_input_value(s.req_ready, 0); sim.set_input_value(s.snp_ready, 0);
    sim.set_input_value(s.rsp_opcode, 0); sim.set_input_value(s.rsp_txnid, 0);
    sim.set_input_value(s.rsp_srcid, 0); sim.set_input_value(s.rsp_tgtid, 0);
    sim.set_input_value(s.rsp_data, 0); sim.set_input_value(s.rsp_valid, 0);
    sim.set_input_value(s.dat_opcode, 0); sim.set_input_value(s.dat_txnid, 0);
    sim.set_input_value(s.dat_srcid, 0); sim.set_input_value(s.dat_tgtid, 0);
    sim.set_input_value(s.dat_size, 0); sim.set_input_value(s.dat_data, 0);
    sim.set_input_value(s.dat_valid, 0);
}

} // namespace


TEST_CASE("chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels",
          "[interconnect][chi]") {
    STATIC_REQUIRE(kChiDstWidth == 7);
    ch::ch_device<ChiDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_ports(io.m, io.s, sim);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // REQ: opcode 0x04 (ReadNoSnp) → canonical 0；dst = TgtID(7)；last 生成（内部）
    sim.set_input_value(io.m.req_opcode, 0x04);
    sim.set_input_value(io.m.req_txnid, 1);
    sim.set_input_value(io.m.req_srcid, 2);
    sim.set_input_value(io.m.req_tgtid, 3);
    sim.set_input_value(io.m.req_size, 2);
    sim.set_input_value(io.m.req_address, 0x1000);
    sim.set_input_value(io.m.req_data, 0xAA);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.req_valid) == 1);
    REQUIRE(pv(sim, io.s.req_opcode) == 0x04);
    REQUIRE(pv(sim, io.s.req_txnid) == 1);
    REQUIRE(pv(sim, io.s.req_srcid) == 2);
    REQUIRE(pv(sim, io.s.req_tgtid) == 3);
    REQUIRE(pv(sim, io.dbg_req_dst) == 3);   // dst = TgtID
    REQUIRE(pv(sim, io.dbg_req_last) == 1);  // last 生成（内部）
    REQUIRE(pv(sim, io.s.req_size) == 2);
    REQUIRE(pv(sim, io.s.req_address) == 0x1000);
    REQUIRE(pv(sim, io.s.req_data) == 0xAA);
    sim.set_input_value(io.s.req_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.req_ready, 0);

    // SNP: opcode 0x01 (SnpShared) → canonical 0
    sim.set_input_value(io.m.snp_opcode, 0x01);
    sim.set_input_value(io.m.snp_txnid, 4);
    sim.set_input_value(io.m.snp_srcid, 5);
    sim.set_input_value(io.m.snp_tgtid, 6);
    sim.set_input_value(io.m.snp_valid, 1);
    sim.set_input_value(io.s.snp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.snp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m.snp_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.snp_valid) == 1);
    REQUIRE(pv(sim, io.s.snp_opcode) == 0x01);
    REQUIRE(pv(sim, io.s.snp_tgtid) == 6);
    sim.set_input_value(io.s.snp_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.snp_ready, 0);

    // RSP: opcode 0x04 (Comp) → canonical 0，反向到 master
    sim.set_input_value(io.s.rsp_opcode, 0x04);
    sim.set_input_value(io.s.rsp_txnid, 1);
    sim.set_input_value(io.s.rsp_srcid, 7);
    sim.set_input_value(io.s.rsp_tgtid, 8);
    sim.set_input_value(io.s.rsp_data, 0x1234);
    sim.set_input_value(io.s.rsp_valid, 1);
    sim.set_input_value(io.m.rsp_ready, 0);
    bool rsp_seen = false;
    for (int i = 0; i < 20 && !rsp_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m.rsp_valid) == 1) {
            rsp_seen = true;
            REQUIRE(pv(sim, io.m.rsp_opcode) == 0x04);
            REQUIRE(pv(sim, io.m.rsp_tgtid) == 8);  // dst = TgtID
            REQUIRE(pv(sim, io.dbg_rsp_last) == 1); // RSP last 生成
            REQUIRE(pv(sim, io.m.rsp_txnid) == 1);
            REQUIRE(pv(sim, io.m.rsp_data) == 0x1234);
        } else {
            sim.tick();
        }
    }
    REQUIRE(rsp_seen);
    sim.set_input_value(io.m.rsp_ready, 1);
    sim.tick();
    sim.set_input_value(io.m.rsp_ready, 0);

    // DAT: opcode 0x04 (CompData) → canonical 0
    sim.set_input_value(io.s.dat_opcode, 0x04);
    sim.set_input_value(io.s.dat_txnid, 2);
    sim.set_input_value(io.s.dat_srcid, 9);
    sim.set_input_value(io.s.dat_tgtid, 10);
    sim.set_input_value(io.s.dat_size, 2);
    sim.set_input_value(io.s.dat_data, 0x5678);
    sim.set_input_value(io.s.dat_valid, 1);
    sim.set_input_value(io.m.dat_ready, 0);
    bool dat_seen = false;
    for (int i = 0; i < 20 && !dat_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.m.dat_valid) == 1) {
            dat_seen = true;
            REQUIRE(pv(sim, io.m.dat_opcode) == 0x04);
            REQUIRE(pv(sim, io.m.dat_tgtid) == 10);
            REQUIRE(pv(sim, io.m.dat_data) == 0x5678);
        } else {
            sim.tick();
        }
    }
    REQUIRE(dat_seen);
}

TEST_CASE("chi - closed-set opcode reject + channel independence",
          "[interconnect][chi][error]") {
    ch::ch_device<ChiDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_ports(io.m, io.s, sim);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 表外 REQ opcode 0x7F ⇒ 闭集拒收（valid 不转发 + opcode_err）
    sim.set_input_value(io.m.req_opcode, 0x7F);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m.opcode_err) == 1);
    REQUIRE(pv(sim, io.s.req_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.tick();

    // 通道独立性：REQ 正向阻塞（s.req_ready=0）时 DAT 反向独立推进
    sim.set_input_value(io.m.req_opcode, 0x04);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 0);
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.req_valid) == 1);  // 正向阻塞

    sim.set_input_value(io.s.dat_opcode, 0x04);
    sim.set_input_value(io.s.dat_data, 0xBEEF);
    sim.set_input_value(io.s.dat_valid, 1);
    sim.set_input_value(io.m.dat_ready, 0);
    sim.tick();
    sim.set_input_value(io.s.dat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s.req_valid) == 1);  // 正向仍阻塞
    REQUIRE(pv(sim, io.m.dat_valid) == 1);
    REQUIRE(pv(sim, io.m.dat_data) == 0xBEEF);
    sim.set_input_value(io.m.dat_ready, 1);
    sim.tick();
}

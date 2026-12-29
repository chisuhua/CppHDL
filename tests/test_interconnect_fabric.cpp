// tests/test_interconnect_fabric.cpp
//
// fabric-assembly-layer 判据源（ADR-101 V6 · change A5–A8 / A9）：
//   · 公共可等价子集逐拍 + 载荷精确 vs legacy golden（同 TEST_CASE 双跑）
//   · 多 master 争用契约判据（不比较 grant 序列）
//   · 非等价行事务级 scoreboard / 迁移验证
//   · 边界 / 复位 / 反压
// 期望值手推（禁抄仿真输出）。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"

#include "ch.hpp"
#include "component.h"
#include "axi4/axi_interconnect_4x4.h"
#include "axi4/axi4_lite_matrix.h"
#include "interconnect/fabric/mem_mapped_fabric.h"
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "simulator.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::fabric;
using namespace ch::interconnect::proto;

namespace {

using LiteFabric =
    MemMappedFabric<2, 2, 32, 1, 32, 4, FabricLite2x2Map, Axi4LiteAdapter<32, 32, 4>>;
using FullFabric =
    MemMappedFabric<4, 4, 32, 4, 32, 4, FabricFull4x4Map, Axi4FullAdapter<32, 4, 32, 4>>;
using LegacyLite = axi4::AxiLiteMatrix2x2<32, 32>;
using LegacyFull = axi4::AxiInterconnect4x4<32, 32, 4>;

inline uint64_t pv(ch::Simulator &s, const auto &p) {
    return static_cast<uint64_t>(s.get_port_value(p));
}

using Snapshot = std::vector<std::pair<std::string, uint64_t>>;

void compare_snap(const Snapshot &x, const Snapshot &y, int cyc, const char *tag) {
    REQUIRE(x.size() == y.size());
    for (size_t i = 0; i < x.size(); ++i) {
        INFO("[" << tag << "] cyc=" << cyc << " signal=" << x[i].first);
        REQUIRE(x[i].first == y[i].first);
        REQUIRE(x[i].second == y[i].second);
    }
}

// ══════════════════════════════════════════════════════════════════
// AXI4-Lite accessors
// ══════════════════════════════════════════════════════════════════
struct LiteLegacyIo {
    ch::Simulator *sim = nullptr;
    LegacyLite::io_type *io = nullptr;
    void init_all() {
        sim->set_input_value(io->rst_n, 0);
        sim->set_input_value(io->m0_awaddr, 0); sim->set_input_value(io->m0_awprot, 0);
        sim->set_input_value(io->m0_awvalid, 0); sim->set_input_value(io->m0_wdata, 0);
        sim->set_input_value(io->m0_wstrb, 0); sim->set_input_value(io->m0_wvalid, 0);
        sim->set_input_value(io->m0_bready, 0); sim->set_input_value(io->m0_araddr, 0);
        sim->set_input_value(io->m0_arprot, 0); sim->set_input_value(io->m0_arvalid, 0);
        sim->set_input_value(io->m0_rready, 0);
        sim->set_input_value(io->m1_awaddr, 0); sim->set_input_value(io->m1_awprot, 0);
        sim->set_input_value(io->m1_awvalid, 0); sim->set_input_value(io->m1_wdata, 0);
        sim->set_input_value(io->m1_wstrb, 0); sim->set_input_value(io->m1_wvalid, 0);
        sim->set_input_value(io->m1_bready, 0); sim->set_input_value(io->m1_araddr, 0);
        sim->set_input_value(io->m1_arprot, 0); sim->set_input_value(io->m1_arvalid, 0);
        sim->set_input_value(io->m1_rready, 0);
        sim->set_input_value(io->s0_awready, 0); sim->set_input_value(io->s0_wready, 0);
        sim->set_input_value(io->s0_bresp, 0); sim->set_input_value(io->s0_bvalid, 0);
        sim->set_input_value(io->s0_arready, 0); sim->set_input_value(io->s0_rdata, 0);
        sim->set_input_value(io->s0_rresp, 0); sim->set_input_value(io->s0_rvalid, 0);
        sim->set_input_value(io->s1_awready, 0); sim->set_input_value(io->s1_wready, 0);
        sim->set_input_value(io->s1_bresp, 0); sim->set_input_value(io->s1_bvalid, 0);
        sim->set_input_value(io->s1_arready, 0); sim->set_input_value(io->s1_rdata, 0);
        sim->set_input_value(io->s1_rresp, 0); sim->set_input_value(io->s1_rvalid, 0);
    }
    void set_rst_n(uint64_t v) { sim->set_input_value(io->rst_n, v); }
    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }
    void awaddr(uint64_t v) { sim->set_input_value(io->m0_awaddr, v); }
    void awvalid(uint64_t v) { sim->set_input_value(io->m0_awvalid, v); }
    void wdata(uint64_t v) { sim->set_input_value(io->m0_wdata, v); }
    void wstrb(uint64_t v) { sim->set_input_value(io->m0_wstrb, v); }
    void wvalid(uint64_t v) { sim->set_input_value(io->m0_wvalid, v); }
    void bready(uint64_t v) { sim->set_input_value(io->m0_bready, v); }
    void araddr(uint64_t v) { sim->set_input_value(io->m0_araddr, v); }
    void arvalid(uint64_t v) { sim->set_input_value(io->m0_arvalid, v); }
    void rready(uint64_t v) { sim->set_input_value(io->m0_rready, v); }
    uint64_t awready() { return pv(*sim, io->m0_awready); }
    uint64_t wready() { return pv(*sim, io->m0_wready); }
    uint64_t bvalid() { return pv(*sim, io->m0_bvalid); }
    uint64_t arready() { return pv(*sim, io->m0_arready); }
    uint64_t rvalid() { return pv(*sim, io->m0_rvalid); }
    void s_awready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_awready, v); else sim->set_input_value(io->s1_awready, v); }
    void s_wready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_wready, v); else sim->set_input_value(io->s1_wready, v); }
    void s_arready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_arready, v); else sim->set_input_value(io->s1_arready, v); }
    void s_bvalid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_bvalid, v); else sim->set_input_value(io->s1_bvalid, v); }
    void s_bresp(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_bresp, v); else sim->set_input_value(io->s1_bresp, v); }
    void s_rvalid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rvalid, v); else sim->set_input_value(io->s1_rvalid, v); }
    void s_rdata(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rdata, v); else sim->set_input_value(io->s1_rdata, v); }
    void s_rresp(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rresp, v); else sim->set_input_value(io->s1_rresp, v); }
    uint64_t s_awvalid(int j) { return j == 0 ? pv(*sim, io->s0_awvalid) : pv(*sim, io->s1_awvalid); }
    uint64_t s_wvalid(int j) { return j == 0 ? pv(*sim, io->s0_wvalid) : pv(*sim, io->s1_wvalid); }
    uint64_t s_arvalid(int j) { return j == 0 ? pv(*sim, io->s0_arvalid) : pv(*sim, io->s1_arvalid); }
    uint64_t s_bready(int j) { return j == 0 ? pv(*sim, io->s0_bready) : pv(*sim, io->s1_bready); }
    uint64_t s_rready(int j) { return j == 0 ? pv(*sim, io->s0_rready) : pv(*sim, io->s1_rready); }
    Snapshot observe() {
        Snapshot s;
        auto add_s = [&](int j, const char *pfx) {
            std::string p = std::string("s") + std::to_string(j) + "_";
            uint64_t awv = j == 0 ? pv(*sim, io->s0_awvalid) : pv(*sim, io->s1_awvalid);
            uint64_t wv = j == 0 ? pv(*sim, io->s0_wvalid) : pv(*sim, io->s1_wvalid);
            uint64_t arv = j == 0 ? pv(*sim, io->s0_arvalid) : pv(*sim, io->s1_arvalid);
            uint64_t awaddr = j == 0 ? pv(*sim, io->s0_awaddr) : pv(*sim, io->s1_awaddr);
            uint64_t wdata = j == 0 ? pv(*sim, io->s0_wdata) : pv(*sim, io->s1_wdata);
            uint64_t wstrb = j == 0 ? pv(*sim, io->s0_wstrb) : pv(*sim, io->s1_wstrb);
            uint64_t bready = j == 0 ? pv(*sim, io->s0_bready) : pv(*sim, io->s1_bready);
            uint64_t araddr = j == 0 ? pv(*sim, io->s0_araddr) : pv(*sim, io->s1_araddr);
            uint64_t rready = j == 0 ? pv(*sim, io->s0_rready) : pv(*sim, io->s1_rready);
            s.push_back({p + "awaddr", awv ? awaddr : 0});
            s.push_back({p + "awvalid", awv});
            s.push_back({p + "wdata", wv ? wdata : 0});
            s.push_back({p + "wstrb", wv ? wstrb : 0});
            s.push_back({p + "wvalid", wv});
            s.push_back({p + "bready", bready});
            s.push_back({p + "araddr", arv ? araddr : 0});
            s.push_back({p + "arvalid", arv});
            s.push_back({p + "rready", rready});
        };
        add_s(0, "s0");
        add_s(1, "s1");
        {
            uint64_t bv = pv(*sim, io->m0_bvalid);
            uint64_t rv = pv(*sim, io->m0_rvalid);
            s.push_back({"m0_awready", pv(*sim, io->m0_awready)});
            s.push_back({"m0_bvalid", bv});
            s.push_back({"m0_bresp", bv ? pv(*sim, io->m0_bresp) : 0});
            s.push_back({"m0_arready", pv(*sim, io->m0_arready)});
            s.push_back({"m0_rvalid", rv});
            s.push_back({"m0_rdata", rv ? pv(*sim, io->m0_rdata) : 0});
            s.push_back({"m0_rresp", rv ? pv(*sim, io->m0_rresp) : 0});
        }
        return s;
    }
};

struct LiteFabricIo {
    ch::Simulator *sim = nullptr;
    LiteFabric::io_type *io = nullptr;
    auto &m() { return io->ports.template master<0>(); }
    template <int J> auto &s() { return io->ports.template slave<J>(); }
    template <unsigned I> auto &ms() { return io->ports.template master<I>(); }
    template <unsigned J> auto &ss() { return io->ports.template slave<J>(); }
    void init_all() {
        sim->set_input_value(io->rst_n, 0);
        for (int i = 0; i < 2; ++i) {
            auto &p = i == 0 ? ms<0>() : ms<1>();
            sim->set_input_value(p.awaddr, 0); sim->set_input_value(p.awsize, 2);
            sim->set_input_value(p.awprot, 0); sim->set_input_value(p.awvalid, 0);
            sim->set_input_value(p.wdata, 0); sim->set_input_value(p.wstrb, 0);
            sim->set_input_value(p.wvalid, 0); sim->set_input_value(p.bready, 0);
            sim->set_input_value(p.araddr, 0); sim->set_input_value(p.arsize, 2);
            sim->set_input_value(p.arprot, 0); sim->set_input_value(p.arvalid, 0);
            sim->set_input_value(p.rready, 0);
        }
        for (int j = 0; j < 2; ++j) {
            auto &p = j == 0 ? ss<0>() : ss<1>();
            sim->set_input_value(p.awready, 0); sim->set_input_value(p.wready, 0);
            sim->set_input_value(p.bresp, 0); sim->set_input_value(p.bvalid, 0);
            sim->set_input_value(p.arready, 0); sim->set_input_value(p.rdata, 0);
            sim->set_input_value(p.rresp, 0); sim->set_input_value(p.rvalid, 0);
        }
    }
    void set_rst_n(uint64_t v) { sim->set_input_value(io->rst_n, v); }
    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }
    void awaddr(uint64_t v) { sim->set_input_value(m().awaddr, v); }
    void awvalid(uint64_t v) { sim->set_input_value(m().awvalid, v); }
    void wdata(uint64_t v) { sim->set_input_value(m().wdata, v); }
    void wstrb(uint64_t v) { sim->set_input_value(m().wstrb, v); }
    void wvalid(uint64_t v) { sim->set_input_value(m().wvalid, v); }
    void bready(uint64_t v) { sim->set_input_value(m().bready, v); }
    void araddr(uint64_t v) { sim->set_input_value(m().araddr, v); }
    void arvalid(uint64_t v) { sim->set_input_value(m().arvalid, v); }
    void rready(uint64_t v) { sim->set_input_value(m().rready, v); }
    uint64_t awready() { return pv(*sim, m().awready); }
    uint64_t wready() { return pv(*sim, m().wready); }
    uint64_t bvalid() { return pv(*sim, m().bvalid); }
    uint64_t arready() { return pv(*sim, m().arready); }
    uint64_t rvalid() { return pv(*sim, m().rvalid); }
    void s_awready(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().awready, v) : sim->set_input_value(ss<1>().awready, v); }
    void s_wready(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().wready, v) : sim->set_input_value(ss<1>().wready, v); }
    void s_arready(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().arready, v) : sim->set_input_value(ss<1>().arready, v); }
    void s_bvalid(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().bvalid, v) : sim->set_input_value(ss<1>().bvalid, v); }
    void s_bresp(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().bresp, v) : sim->set_input_value(ss<1>().bresp, v); }
    void s_rvalid(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().rvalid, v) : sim->set_input_value(ss<1>().rvalid, v); }
    void s_rdata(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().rdata, v) : sim->set_input_value(ss<1>().rdata, v); }
    void s_rresp(int j, uint64_t v) { j == 0 ? sim->set_input_value(ss<0>().rresp, v) : sim->set_input_value(ss<1>().rresp, v); }
    uint64_t s_awvalid(int j) { return j == 0 ? pv(*sim, ss<0>().awvalid) : pv(*sim, ss<1>().awvalid); }
    uint64_t s_wvalid(int j) { return j == 0 ? pv(*sim, ss<0>().wvalid) : pv(*sim, ss<1>().wvalid); }
    uint64_t s_arvalid(int j) { return j == 0 ? pv(*sim, ss<0>().arvalid) : pv(*sim, ss<1>().arvalid); }
    uint64_t s_bready(int j) { return j == 0 ? pv(*sim, ss<0>().bready) : pv(*sim, ss<1>().bready); }
    uint64_t s_rready(int j) { return j == 0 ? pv(*sim, ss<0>().rready) : pv(*sim, ss<1>().rready); }
    Snapshot observe() {
        Snapshot s;
        auto add_s = [&](auto &p, const char *pfx) {
            std::string q = std::string(pfx);
            uint64_t awv = pv(*sim, p.awvalid);
            uint64_t wv = pv(*sim, p.wvalid);
            uint64_t arv = pv(*sim, p.arvalid);
            s.push_back({q + "_awaddr", awv ? pv(*sim, p.awaddr) : 0});
            s.push_back({q + "_awvalid", awv});
            s.push_back({q + "_wdata", wv ? pv(*sim, p.wdata) : 0});
            s.push_back({q + "_wstrb", wv ? pv(*sim, p.wstrb) : 0});
            s.push_back({q + "_wvalid", wv});
            s.push_back({q + "_bready", pv(*sim, p.bready)});
            s.push_back({q + "_araddr", arv ? pv(*sim, p.araddr) : 0});
            s.push_back({q + "_arvalid", arv});
            s.push_back({q + "_rready", pv(*sim, p.rready)});
        };
        add_s(ss<0>(), "s0");
        add_s(ss<1>(), "s1");
        {
            uint64_t bv = pv(*sim, m().bvalid);
            uint64_t rv = pv(*sim, m().rvalid);
            s.push_back({"m0_awready", pv(*sim, m().awready)});
            s.push_back({"m0_bvalid", bv});
            s.push_back({"m0_bresp", bv ? pv(*sim, m().bresp) : 0});
            s.push_back({"m0_arready", pv(*sim, m().arready)});
            s.push_back({"m0_rvalid", rv});
            s.push_back({"m0_rdata", rv ? pv(*sim, m().rdata) : 0});
            s.push_back({"m0_rresp", rv ? pv(*sim, m().rresp) : 0});
        }
        return s;
    }
};

// ══════════════════════════════════════════════════════════════════
// Lite golden driver（输入波形由 legacy(参考) 握手推进，同波形施加两侧）
// ══════════════════════════════════════════════════════════════════
template <typename A, typename B>
void lite_drive_slaves_idle(A &a, B &b) {
    for (int j = 0; j < 2; ++j) {
        a.s_awready(j, 1); b.s_awready(j, 1);
        a.s_wready(j, 1); b.s_wready(j, 1);
        a.s_arready(j, 1); b.s_arready(j, 1);
    }
}

template <typename A, typename B>
int lite_write(A &a, B &b, int slave, uint64_t addr, uint64_t data, uint64_t strb, int cyc) {
    bool awv = true, wv = true;
    bool s_aw_seen = false, s_w_seen = false, s_bvalid = false;
    bool done = false;
    a.awaddr(addr); b.awaddr(addr);
    a.wdata(data); b.wdata(data);
    a.wstrb(strb); b.wstrb(strb);
    a.bready(1); b.bready(1);
    lite_drive_slaves_idle(a, b);
    for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
        a.awvalid(awv ? 1 : 0); b.awvalid(awv ? 1 : 0);
        a.wvalid(wv ? 1 : 0); b.wvalid(wv ? 1 : 0);
        for (int j = 0; j < 2; ++j) {
            a.s_bvalid(j, (j == slave && s_bvalid) ? 1 : 0);
            b.s_bvalid(j, (j == slave && s_bvalid) ? 1 : 0);
            a.s_bresp(j, 0); b.s_bresp(j, 0);
            a.s_rvalid(j, 0); b.s_rvalid(j, 0);
        }
        a.eval(); b.eval();
        compare_snap(a.observe(), b.observe(), cyc, "lite_write");
        bool aw_hs = awv && a.awready();
        bool w_hs = wv && a.wready();
        bool slave_aw = a.s_awvalid(slave) != 0;
        bool slave_w = a.s_wvalid(slave) != 0;
        bool b_hs = a.bvalid() && true;
        if (b_hs) done = true;
        s_aw_seen = s_aw_seen || slave_aw;
        s_w_seen = s_w_seen || slave_w;
        bool assert_b = (s_aw_seen && s_w_seen) && !done;
        a.tick(); b.tick();
        if (assert_b) s_bvalid = true;
        if (s_bvalid && b_hs) s_bvalid = false;
        if (aw_hs) awv = false;
        if (w_hs) wv = false;
    }
    a.s_bvalid(slave, 0); b.s_bvalid(slave, 0);
    REQUIRE(done);
    return cyc;
}

template <typename A, typename B>
int lite_read(A &a, B &b, int slave, uint64_t addr, uint64_t rdata, int cyc) {
    bool arv = true;
    bool s_ar_seen = false, s_rvalid = false;
    bool done = false;
    a.araddr(addr); b.araddr(addr);
    a.rready(1); b.rready(1);
    lite_drive_slaves_idle(a, b);
    for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
        a.arvalid(arv ? 1 : 0); b.arvalid(arv ? 1 : 0);
        for (int j = 0; j < 2; ++j) {
            a.s_rvalid(j, (j == slave && s_rvalid) ? 1 : 0);
            b.s_rvalid(j, (j == slave && s_rvalid) ? 1 : 0);
            a.s_rdata(j, (j == slave && s_rvalid) ? rdata : 0);
            b.s_rdata(j, (j == slave && s_rvalid) ? rdata : 0);
            a.s_rresp(j, 0); b.s_rresp(j, 0);
            a.s_bvalid(j, 0); b.s_bvalid(j, 0);
        }
        a.eval(); b.eval();
        compare_snap(a.observe(), b.observe(), cyc, "lite_read");
        bool ar_hs = arv && a.arready();
        bool slave_ar = a.s_arvalid(slave) != 0;
        bool r_hs = a.rvalid() && true;
        if (r_hs) done = true;
        s_ar_seen = s_ar_seen || slave_ar;
        a.tick(); b.tick();
        if (s_ar_seen && !done) s_rvalid = true;
        if (s_rvalid && r_hs) s_rvalid = false;
        if (ar_hs) arv = false;
    }
    a.s_rvalid(slave, 0); b.s_rvalid(slave, 0);
    REQUIRE(done);
    return cyc;
}

template <typename A, typename B>
void lite_golden(A &a, B &b) {
    a.init_all(); b.init_all();
    a.set_rst_n(0); b.set_rst_n(0);
    a.eval(); b.eval();
    a.tick(); b.tick();
    a.set_rst_n(1); b.set_rst_n(1);
    a.eval(); b.eval();
    compare_snap(a.observe(), b.observe(), 0, "lite_reset");
    int cyc = 1;
    lite_drive_slaves_idle(a, b);
    cyc = lite_write(a, b, 0, 0x00001000ull, 0xDEADBEEFull, 0xAull, cyc);
    cyc = lite_read(a, b, 0, 0x00000040ull, 0x55AA55AAull, cyc);
    cyc = lite_write(a, b, 1, 0x80000110ull, 0x12345678ull, 0x3ull, cyc);
    cyc = lite_read(a, b, 1, 0x80000020ull, 0x0BADF00Dull, cyc);
    (void)cyc;
}

// ══════════════════════════════════════════════════════════════════
// AXI4 Full accessors
// ══════════════════════════════════════════════════════════════════
struct FullLegacyIo {
    ch::Simulator *sim = nullptr;
    LegacyFull::io_type *io = nullptr;
    template <unsigned I> void set_m_awaddr(uint64_t v) { if (I == 0) sim->set_input_value(io->m0_awaddr, v); else if (I == 1) sim->set_input_value(io->m1_awaddr, v); else if (I == 2) sim->set_input_value(io->m2_awaddr, v); else sim->set_input_value(io->m3_awaddr, v); }
    void init_all() {
        sim->set_input_value(io->rst_n, 0);
        // master 0..3 inputs
#define CLR_LFULL_M(N) \
        sim->set_input_value(io->m##N##_awaddr, 0); sim->set_input_value(io->m##N##_awid, 0); \
        sim->set_input_value(io->m##N##_awlen, 0); sim->set_input_value(io->m##N##_awsize, 2); \
        sim->set_input_value(io->m##N##_awburst, 0); sim->set_input_value(io->m##N##_awvalid, 0); \
        sim->set_input_value(io->m##N##_wdata, 0); sim->set_input_value(io->m##N##_wid, 0); \
        sim->set_input_value(io->m##N##_wstrb, 0); sim->set_input_value(io->m##N##_wlast, 0); \
        sim->set_input_value(io->m##N##_wvalid, 0); sim->set_input_value(io->m##N##_bready, 0); \
        sim->set_input_value(io->m##N##_araddr, 0); sim->set_input_value(io->m##N##_arid, 0); \
        sim->set_input_value(io->m##N##_arlen, 0); sim->set_input_value(io->m##N##_arsize, 2); \
        sim->set_input_value(io->m##N##_arburst, 0); sim->set_input_value(io->m##N##_arvalid, 0); \
        sim->set_input_value(io->m##N##_rready, 0);
        CLR_LFULL_M(0)
        CLR_LFULL_M(1)
        CLR_LFULL_M(2)
        CLR_LFULL_M(3)
#undef CLR_LFULL_M
        for (int j = 0; j < 4; ++j) {
            if (j == 0) { sim->set_input_value(io->s0_awready, 0); sim->set_input_value(io->s0_wready, 0); sim->set_input_value(io->s0_bid, 0); sim->set_input_value(io->s0_bresp, 0); sim->set_input_value(io->s0_bvalid, 0); sim->set_input_value(io->s0_arready, 0); sim->set_input_value(io->s0_rdata, 0); sim->set_input_value(io->s0_rid, 0); sim->set_input_value(io->s0_rresp, 0); sim->set_input_value(io->s0_rlast, 0); sim->set_input_value(io->s0_rvalid, 0); }
            else if (j == 1) { sim->set_input_value(io->s1_awready, 0); sim->set_input_value(io->s1_wready, 0); sim->set_input_value(io->s1_bid, 0); sim->set_input_value(io->s1_bresp, 0); sim->set_input_value(io->s1_bvalid, 0); sim->set_input_value(io->s1_arready, 0); sim->set_input_value(io->s1_rdata, 0); sim->set_input_value(io->s1_rid, 0); sim->set_input_value(io->s1_rresp, 0); sim->set_input_value(io->s1_rlast, 0); sim->set_input_value(io->s1_rvalid, 0); }
            else if (j == 2) { sim->set_input_value(io->s2_awready, 0); sim->set_input_value(io->s2_wready, 0); sim->set_input_value(io->s2_bid, 0); sim->set_input_value(io->s2_bresp, 0); sim->set_input_value(io->s2_bvalid, 0); sim->set_input_value(io->s2_arready, 0); sim->set_input_value(io->s2_rdata, 0); sim->set_input_value(io->s2_rid, 0); sim->set_input_value(io->s2_rresp, 0); sim->set_input_value(io->s2_rlast, 0); sim->set_input_value(io->s2_rvalid, 0); }
            else { sim->set_input_value(io->s3_awready, 0); sim->set_input_value(io->s3_wready, 0); sim->set_input_value(io->s3_bid, 0); sim->set_input_value(io->s3_bresp, 0); sim->set_input_value(io->s3_bvalid, 0); sim->set_input_value(io->s3_arready, 0); sim->set_input_value(io->s3_rdata, 0); sim->set_input_value(io->s3_rid, 0); sim->set_input_value(io->s3_rresp, 0); sim->set_input_value(io->s3_rlast, 0); sim->set_input_value(io->s3_rvalid, 0); }
        }
    }
    void set_rst_n(uint64_t v) { sim->set_input_value(io->rst_n, v); }
    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }
    // m0 signals
    void awaddr(uint64_t v) { sim->set_input_value(io->m0_awaddr, v); }
    void awid(uint64_t v) { sim->set_input_value(io->m0_awid, v); }
    void awlen(uint64_t v) { sim->set_input_value(io->m0_awlen, v); }
    void awvalid(uint64_t v) { sim->set_input_value(io->m0_awvalid, v); }
    void wdata(uint64_t v) { sim->set_input_value(io->m0_wdata, v); }
    void wstrb(uint64_t v) { sim->set_input_value(io->m0_wstrb, v); }
    void wlast(uint64_t v) { sim->set_input_value(io->m0_wlast, v); }
    void wvalid(uint64_t v) { sim->set_input_value(io->m0_wvalid, v); }
    void bready(uint64_t v) { sim->set_input_value(io->m0_bready, v); }
    void araddr(uint64_t v) { sim->set_input_value(io->m0_araddr, v); }
    void arid(uint64_t v) { sim->set_input_value(io->m0_arid, v); }
    void arlen(uint64_t v) { sim->set_input_value(io->m0_arlen, v); }
    void arvalid(uint64_t v) { sim->set_input_value(io->m0_arvalid, v); }
    void rready(uint64_t v) { sim->set_input_value(io->m0_rready, v); }
    uint64_t awready() { return pv(*sim, io->m0_awready); }
    uint64_t wready() { return pv(*sim, io->m0_wready); }
    uint64_t bvalid() { return pv(*sim, io->m0_bvalid); }
    uint64_t arready() { return pv(*sim, io->m0_arready); }
    uint64_t rvalid() { return pv(*sim, io->m0_rvalid); }
    // slave j
    void s_awready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_awready, v); else if (j == 1) sim->set_input_value(io->s1_awready, v); else if (j == 2) sim->set_input_value(io->s2_awready, v); else sim->set_input_value(io->s3_awready, v); }
    void s_wready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_wready, v); else if (j == 1) sim->set_input_value(io->s1_wready, v); else if (j == 2) sim->set_input_value(io->s2_wready, v); else sim->set_input_value(io->s3_wready, v); }
    void s_arready(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_arready, v); else if (j == 1) sim->set_input_value(io->s1_arready, v); else if (j == 2) sim->set_input_value(io->s2_arready, v); else sim->set_input_value(io->s3_arready, v); }
    void s_bvalid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_bvalid, v); else if (j == 1) sim->set_input_value(io->s1_bvalid, v); else if (j == 2) sim->set_input_value(io->s2_bvalid, v); else sim->set_input_value(io->s3_bvalid, v); }
    void s_bid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_bid, v); else if (j == 1) sim->set_input_value(io->s1_bid, v); else if (j == 2) sim->set_input_value(io->s2_bid, v); else sim->set_input_value(io->s3_bid, v); }
    void s_bresp(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_bresp, v); else if (j == 1) sim->set_input_value(io->s1_bresp, v); else if (j == 2) sim->set_input_value(io->s2_bresp, v); else sim->set_input_value(io->s3_bresp, v); }
    void s_rvalid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rvalid, v); else if (j == 1) sim->set_input_value(io->s1_rvalid, v); else if (j == 2) sim->set_input_value(io->s2_rvalid, v); else sim->set_input_value(io->s3_rvalid, v); }
    void s_rdata(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rdata, v); else if (j == 1) sim->set_input_value(io->s1_rdata, v); else if (j == 2) sim->set_input_value(io->s2_rdata, v); else sim->set_input_value(io->s3_rdata, v); }
    void s_rid(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rid, v); else if (j == 1) sim->set_input_value(io->s1_rid, v); else if (j == 2) sim->set_input_value(io->s2_rid, v); else sim->set_input_value(io->s3_rid, v); }
    void s_rresp(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rresp, v); else if (j == 1) sim->set_input_value(io->s1_rresp, v); else if (j == 2) sim->set_input_value(io->s2_rresp, v); else sim->set_input_value(io->s3_rresp, v); }
    void s_rlast(int j, uint64_t v) { if (j == 0) sim->set_input_value(io->s0_rlast, v); else if (j == 1) sim->set_input_value(io->s1_rlast, v); else if (j == 2) sim->set_input_value(io->s2_rlast, v); else sim->set_input_value(io->s3_rlast, v); }
    uint64_t s_awvalid(int j) { return j == 0 ? pv(*sim, io->s0_awvalid) : j == 1 ? pv(*sim, io->s1_awvalid) : j == 2 ? pv(*sim, io->s2_awvalid) : pv(*sim, io->s3_awvalid); }
    uint64_t s_wvalid(int j) { return j == 0 ? pv(*sim, io->s0_wvalid) : j == 1 ? pv(*sim, io->s1_wvalid) : j == 2 ? pv(*sim, io->s2_wvalid) : pv(*sim, io->s3_wvalid); }
    uint64_t s_arvalid(int j) { return j == 0 ? pv(*sim, io->s0_arvalid) : j == 1 ? pv(*sim, io->s1_arvalid) : j == 2 ? pv(*sim, io->s2_arvalid) : pv(*sim, io->s3_arvalid); }
    uint64_t s_bready(int j) { return j == 0 ? pv(*sim, io->s0_bready) : j == 1 ? pv(*sim, io->s1_bready) : j == 2 ? pv(*sim, io->s2_bready) : pv(*sim, io->s3_bready); }
    uint64_t s_rready(int j) { return j == 0 ? pv(*sim, io->s0_rready) : j == 1 ? pv(*sim, io->s1_rready) : j == 2 ? pv(*sim, io->s2_rready) : pv(*sim, io->s3_rready); }
    Snapshot observe() {
        Snapshot s;
#define OBS_LF(N) \
        { \
            std::string p = "s" #N "_"; \
            uint64_t awv = pv(*sim, io->s##N##_awvalid); \
            uint64_t wv = pv(*sim, io->s##N##_wvalid); \
            uint64_t arv = pv(*sim, io->s##N##_arvalid); \
            s.push_back({p + "awaddr", awv ? pv(*sim, io->s##N##_awaddr) : 0}); \
            s.push_back({p + "awid", awv ? pv(*sim, io->s##N##_awid) : 0}); \
            s.push_back({p + "awlen", awv ? (pv(*sim, io->s##N##_awlen) & 0xF) : 0}); \
            s.push_back({p + "awvalid", awv}); \
            s.push_back({p + "wdata", wv ? pv(*sim, io->s##N##_wdata) : 0}); \
            s.push_back({p + "wstrb", wv ? pv(*sim, io->s##N##_wstrb) : 0}); \
            s.push_back({p + "wlast", wv ? pv(*sim, io->s##N##_wlast) : 0}); \
            s.push_back({p + "wvalid", wv}); \
            s.push_back({p + "bready", pv(*sim, io->s##N##_bready)}); \
            s.push_back({p + "araddr", arv ? pv(*sim, io->s##N##_araddr) : 0}); \
            s.push_back({p + "arid", arv ? pv(*sim, io->s##N##_arid) : 0}); \
            s.push_back({p + "arlen", arv ? (pv(*sim, io->s##N##_arlen) & 0xF) : 0}); \
            s.push_back({p + "arvalid", arv}); \
            s.push_back({p + "rready", pv(*sim, io->s##N##_rready)}); \
        }
        OBS_LF(0)
        OBS_LF(1)
#undef OBS_LF
        {
            uint64_t bv = pv(*sim, io->m0_bvalid);
            uint64_t rv = pv(*sim, io->m0_rvalid);
            s.push_back({"m0_awready", pv(*sim, io->m0_awready)});
            s.push_back({"m0_bvalid", bv});
            s.push_back({"m0_bid", bv ? pv(*sim, io->m0_bid) : 0});
            s.push_back({"m0_bresp", bv ? pv(*sim, io->m0_bresp) : 0});
            s.push_back({"m0_arready", pv(*sim, io->m0_arready)});
            s.push_back({"m0_rvalid", rv});
            s.push_back({"m0_rid", rv ? pv(*sim, io->m0_rid) : 0});
            s.push_back({"m0_rdata", rv ? pv(*sim, io->m0_rdata) : 0});
            s.push_back({"m0_rresp", rv ? pv(*sim, io->m0_rresp) : 0});
            s.push_back({"m0_rlast", rv ? pv(*sim, io->m0_rlast) : 0});
        }
        return s;
    }
};

struct FullFabricIo {
    ch::Simulator *sim = nullptr;
    FullFabric::io_type *io = nullptr;
    auto &m() { return io->ports.template master<0>(); }
    template <unsigned I> auto &ms() { return io->ports.template master<I>(); }
    template <unsigned J> auto &ss() { return io->ports.template slave<J>(); }
    void init_all() {
        sim->set_input_value(io->rst_n, 0);
        for (int i = 0; i < 4; ++i) {
            auto &p = i == 0 ? ms<0>() : i == 1 ? ms<1>() : i == 2 ? ms<2>() : ms<3>();
            sim->set_input_value(p.awaddr, 0); sim->set_input_value(p.awid, 0);
            sim->set_input_value(p.awlen, 0); sim->set_input_value(p.awsize, 2);
            sim->set_input_value(p.awburst, 0); sim->set_input_value(p.awprot, 0);
            sim->set_input_value(p.awvalid, 0);
            sim->set_input_value(p.wdata, 0); sim->set_input_value(p.wstrb, 0);
            sim->set_input_value(p.wlast, 0); sim->set_input_value(p.wvalid, 0);
            sim->set_input_value(p.bready, 0);
            sim->set_input_value(p.araddr, 0); sim->set_input_value(p.arid, 0);
            sim->set_input_value(p.arlen, 0); sim->set_input_value(p.arsize, 2);
            sim->set_input_value(p.arburst, 0); sim->set_input_value(p.arprot, 0);
            sim->set_input_value(p.arvalid, 0); sim->set_input_value(p.rready, 0);
        }
        for (int j = 0; j < 4; ++j) {
            auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>();
            sim->set_input_value(p.awready, 0); sim->set_input_value(p.wready, 0);
            sim->set_input_value(p.bid, 0); sim->set_input_value(p.bresp, 0);
            sim->set_input_value(p.bvalid, 0); sim->set_input_value(p.arready, 0);
            sim->set_input_value(p.rdata, 0); sim->set_input_value(p.rid, 0);
            sim->set_input_value(p.rresp, 0); sim->set_input_value(p.rlast, 0);
            sim->set_input_value(p.rvalid, 0);
        }
    }
    void set_rst_n(uint64_t v) { sim->set_input_value(io->rst_n, v); }
    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }
    void awaddr(uint64_t v) { sim->set_input_value(m().awaddr, v); }
    void awid(uint64_t v) { sim->set_input_value(m().awid, v); }
    void awlen(uint64_t v) { sim->set_input_value(m().awlen, v); }
    void awvalid(uint64_t v) { sim->set_input_value(m().awvalid, v); }
    void wdata(uint64_t v) { sim->set_input_value(m().wdata, v); }
    void wstrb(uint64_t v) { sim->set_input_value(m().wstrb, v); }
    void wlast(uint64_t v) { sim->set_input_value(m().wlast, v); }
    void wvalid(uint64_t v) { sim->set_input_value(m().wvalid, v); }
    void bready(uint64_t v) { sim->set_input_value(m().bready, v); }
    void araddr(uint64_t v) { sim->set_input_value(m().araddr, v); }
    void arid(uint64_t v) { sim->set_input_value(m().arid, v); }
    void arlen(uint64_t v) { sim->set_input_value(m().arlen, v); }
    void arvalid(uint64_t v) { sim->set_input_value(m().arvalid, v); }
    void rready(uint64_t v) { sim->set_input_value(m().rready, v); }
    uint64_t awready() { return pv(*sim, m().awready); }
    uint64_t wready() { return pv(*sim, m().wready); }
    uint64_t bvalid() { return pv(*sim, m().bvalid); }
    uint64_t arready() { return pv(*sim, m().arready); }
    uint64_t rvalid() { return pv(*sim, m().rvalid); }
    void s_awready(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.awready, v); }
    void s_wready(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.wready, v); }
    void s_arready(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.arready, v); }
    void s_bvalid(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.bvalid, v); }
    void s_bid(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.bid, v); }
    void s_bresp(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.bresp, v); }
    void s_rvalid(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.rvalid, v); }
    void s_rdata(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.rdata, v); }
    void s_rid(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.rid, v); }
    void s_rresp(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.rresp, v); }
    void s_rlast(int j, uint64_t v) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); sim->set_input_value(p.rlast, v); }
    uint64_t s_awvalid(int j) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); return pv(*sim, p.awvalid); }
    uint64_t s_wvalid(int j) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); return pv(*sim, p.wvalid); }
    uint64_t s_arvalid(int j) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); return pv(*sim, p.arvalid); }
    uint64_t s_bready(int j) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); return pv(*sim, p.bready); }
    uint64_t s_rready(int j) { auto &p = j == 0 ? ss<0>() : j == 1 ? ss<1>() : j == 2 ? ss<2>() : ss<3>(); return pv(*sim, p.rready); }
    Snapshot observe() {
        Snapshot s;
        auto add_s = [&](auto &p, const char *pfx) {
            std::string q = std::string(pfx) + "_";
            uint64_t awv = pv(*sim, p.awvalid);
            uint64_t wv = pv(*sim, p.wvalid);
            uint64_t arv = pv(*sim, p.arvalid);
            s.push_back({q + "awaddr", awv ? pv(*sim, p.awaddr) : 0});
            s.push_back({q + "awid", awv ? pv(*sim, p.awid) : 0});
            s.push_back({q + "awlen", awv ? (pv(*sim, p.awlen) & 0xF) : 0});
            s.push_back({q + "awvalid", awv});
            s.push_back({q + "wdata", wv ? pv(*sim, p.wdata) : 0});
            s.push_back({q + "wstrb", wv ? pv(*sim, p.wstrb) : 0});
            s.push_back({q + "wlast", wv ? pv(*sim, p.wlast) : 0});
            s.push_back({q + "wvalid", wv});
            s.push_back({q + "bready", pv(*sim, p.bready)});
            s.push_back({q + "araddr", arv ? pv(*sim, p.araddr) : 0});
            s.push_back({q + "arid", arv ? pv(*sim, p.arid) : 0});
            s.push_back({q + "arlen", arv ? (pv(*sim, p.arlen) & 0xF) : 0});
            s.push_back({q + "arvalid", arv});
            s.push_back({q + "rready", pv(*sim, p.rready)});
        };
        add_s(ss<0>(), "s0");
        add_s(ss<1>(), "s1");
        {
            uint64_t bv = pv(*sim, m().bvalid);
            uint64_t rv = pv(*sim, m().rvalid);
            s.push_back({"m0_awready", pv(*sim, m().awready)});
            s.push_back({"m0_bvalid", bv});
            s.push_back({"m0_bid", bv ? pv(*sim, m().bid) : 0});
            s.push_back({"m0_bresp", bv ? pv(*sim, m().bresp) : 0});
            s.push_back({"m0_arready", pv(*sim, m().arready)});
            s.push_back({"m0_rvalid", rv});
            s.push_back({"m0_rid", rv ? pv(*sim, m().rid) : 0});
            s.push_back({"m0_rdata", rv ? pv(*sim, m().rdata) : 0});
            s.push_back({"m0_rresp", rv ? pv(*sim, m().rresp) : 0});
            s.push_back({"m0_rlast", rv ? pv(*sim, m().rlast) : 0});
        }
        return s;
    }
};

template <typename A, typename B>
void full_drive_slaves_idle(A &a, B &b) {
    for (int j = 0; j < 4; ++j) {
        a.s_awready(j, 1); b.s_awready(j, 1);
        a.s_wready(j, 1); b.s_wready(j, 1);
        a.s_arready(j, 1); b.s_arready(j, 1);
    }
}

template <typename A, typename B>
int full_write(A &a, B &b, int slave, uint64_t addr, uint64_t id, uint64_t len,
               uint64_t data, uint64_t strb, int cyc) {
    bool awv = true, wv = true;
    bool s_aw_seen = false, s_w_seen = false, s_bvalid = false;
    bool done = false;
    a.awaddr(addr); b.awaddr(addr);
    a.awid(id); b.awid(id);
    a.awlen(len); b.awlen(len);
    a.wdata(data); b.wdata(data);
    a.wstrb(strb); b.wstrb(strb);
    a.wlast(1); b.wlast(1);
    a.bready(1); b.bready(1);
    full_drive_slaves_idle(a, b);
    for (int guard = 0; guard < 40 && !done; ++guard, ++cyc) {
        a.awvalid(awv ? 1 : 0); b.awvalid(awv ? 1 : 0);
        a.wvalid(wv ? 1 : 0); b.wvalid(wv ? 1 : 0);
        for (int j = 0; j < 4; ++j) {
            a.s_bvalid(j, (j == slave && s_bvalid) ? 1 : 0);
            b.s_bvalid(j, (j == slave && s_bvalid) ? 1 : 0);
            a.s_bid(j, id); b.s_bid(j, id);
            a.s_bresp(j, 0); b.s_bresp(j, 0);
            a.s_rvalid(j, 0); b.s_rvalid(j, 0);
        }
        a.eval(); b.eval();
        compare_snap(a.observe(), b.observe(), cyc, "full_write");
        bool aw_hs = awv && a.awready();
        bool w_hs = wv && a.wready();
        bool slave_aw = a.s_awvalid(slave) != 0;
        bool slave_w = a.s_wvalid(slave) != 0;
        bool b_hs = a.bvalid() && true;
        if (b_hs) done = true;
        s_aw_seen = s_aw_seen || slave_aw;
        s_w_seen = s_w_seen || slave_w;
        bool assert_b = (s_aw_seen && s_w_seen) && !done;
        a.tick(); b.tick();
        if (assert_b) s_bvalid = true;
        if (s_bvalid && b_hs) s_bvalid = false;
        if (aw_hs) awv = false;
        if (w_hs) wv = false;
    }
    a.s_bvalid(slave, 0); b.s_bvalid(slave, 0);
    REQUIRE(done);
    return cyc;
}

template <typename A, typename B>
int full_read(A &a, B &b, int slave, uint64_t addr, uint64_t id, uint64_t len,
              uint64_t base_data, int cyc) {
    bool arv = true;
    bool s_ar_seen = false;
    int beats = 0;
    bool rvalid = false;
    bool done = false;
    a.araddr(addr); b.araddr(addr);
    a.arid(id); b.arid(id);
    a.arlen(len); b.arlen(len);
    a.rready(1); b.rready(1);
    full_drive_slaves_idle(a, b);
    const int nbeats = static_cast<int>(len) + 1;
    for (int guard = 0; guard < 60 && !done; ++guard, ++cyc) {
        a.arvalid(arv ? 1 : 0); b.arvalid(arv ? 1 : 0);
        for (int j = 0; j < 4; ++j) {
            bool active = (j == slave && rvalid);
            uint64_t d = base_data + static_cast<uint64_t>(beats);
            uint64_t last = (beats == nbeats - 1) ? 1 : 0;
            a.s_rvalid(j, active ? 1 : 0); b.s_rvalid(j, active ? 1 : 0);
            a.s_rdata(j, active ? d : 0); b.s_rdata(j, active ? d : 0);
            a.s_rid(j, id); b.s_rid(j, id);
            a.s_rresp(j, 0); b.s_rresp(j, 0);
            a.s_rlast(j, active ? last : 0); b.s_rlast(j, active ? last : 0);
            a.s_bvalid(j, 0); b.s_bvalid(j, 0);
        }
        a.eval(); b.eval();
        compare_snap(a.observe(), b.observe(), cyc, "full_read");
        bool ar_hs = arv && a.arready();
        bool slave_ar = a.s_arvalid(slave) != 0;
        bool r_hs = a.rvalid() && true;
        if (r_hs) {
            ++beats;
            if (beats == nbeats) done = true;
        }
        s_ar_seen = s_ar_seen || slave_ar;
        a.tick(); b.tick();
        if (s_ar_seen && !done) rvalid = true;
        if (rvalid && r_hs && beats == nbeats) rvalid = false;
        if (ar_hs) arv = false;
    }
    a.s_rvalid(slave, 0); b.s_rvalid(slave, 0);
    REQUIRE(done);
    return cyc;
}

template <typename A, typename B>
void full_golden(A &a, B &b) {
    a.init_all(); b.init_all();
    a.set_rst_n(0); b.set_rst_n(0);
    a.eval(); b.eval();
    a.tick(); b.tick();
    a.set_rst_n(1); b.set_rst_n(1);
    a.eval(); b.eval();
    compare_snap(a.observe(), b.observe(), 0, "full_reset");
    int cyc = 1;
    full_drive_slaves_idle(a, b);
    // single-beat write to s1 (id=7)
    cyc = full_write(a, b, 1, 0x40000100ull, 7, 0, 0xCAFEull, 0xF, cyc);
    // multi-beat read from s0 (len=3 -> 4 beats, id=5)
    cyc = full_read(a, b, 0, 0x00000100ull, 5, 3, 0x1000ull, cyc);
    // multi-beat read from s3 (len=15 -> 16 beats, id=9)
    cyc = full_read(a, b, 3, 0xC0000040ull, 9, 15, 0x2000ull, cyc);
    // single-beat write to s0 (id=3)
    cyc = full_write(a, b, 0, 0x00000200ull, 3, 0, 0x12345678ull, 0x5, cyc);
    (void)cyc;
}

} // namespace

DUAL_BACKEND_TEST_PAIR(
    LiteFabric, "fabric lite 2x2: golden vs legacy (common equivalent subset)",
    "[interconnect][fabric]", [&]() {
        auto &fio = dev.instance().io();
        ch::ch_device<LegacyLite> leg_dev;
        ch::Simulator leg_sim(leg_dev.context());
        leg_sim.set_jit_enabled(false);
        auto &lio = leg_dev.instance().io();
        LiteLegacyIo a; a.sim = &leg_sim; a.io = &lio;
        LiteFabricIo b; b.sim = &sim; b.io = &fio;
        REQUIRE(fio.rst_n.name() == "rst_n");
        REQUIRE(fio.ports.master<0>().awaddr.name() == "m0_awaddr");
        REQUIRE(fio.ports.master<1>().arvalid.name() == "m1_arvalid");
        REQUIRE(fio.ports.slave<0>().rdata.name() == "s0_rdata");
        REQUIRE(fio.ports.slave<1>().bready.name() == "s1_bready");
        sim.set_input_value(fio.rst_n, 0);
        lite_golden(a, b);
    });

DUAL_BACKEND_TEST_PAIR(
    FullFabric, "fabric full 4x4: golden vs legacy (common equivalent subset)",
    "[interconnect][fabric]", [&]() {
        auto &fio = dev.instance().io();
        ch::ch_device<LegacyFull> leg_dev;
        ch::Simulator leg_sim(leg_dev.context());
        leg_sim.set_jit_enabled(false);
        auto &lio = leg_dev.instance().io();
        FullLegacyIo a; a.sim = &leg_sim; a.io = &lio;
        FullFabricIo b; b.sim = &sim; b.io = &fio;
        REQUIRE(fio.ports.master<3>().awlen.name() == "m3_awlen");
        REQUIRE(fio.ports.slave<2>().rlast.name() == "s2_rlast");
        sim.set_input_value(fio.rst_n, 0);
        full_golden(a, b);
    });

// ══════════════════════════════════════════════════════════════════
// 契约 / 边界 / 非等价行 判据（A6①②③）
// ══════════════════════════════════════════════════════════════════
namespace {

template <typename IoT>
void fabric_lite_idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    auto &m0 = io.ports.template master<0>();
    auto &m1 = io.ports.template master<1>();
    auto &s0 = io.ports.template slave<0>();
    auto &s1 = io.ports.template slave<1>();
    sim.set_input_value(m0.awaddr, 0); sim.set_input_value(m0.awsize, 2);
    sim.set_input_value(m0.awprot, 0); sim.set_input_value(m0.awvalid, 0);
    sim.set_input_value(m0.wdata, 0); sim.set_input_value(m0.wstrb, 0);
    sim.set_input_value(m0.wvalid, 0); sim.set_input_value(m0.bready, 0);
    sim.set_input_value(m0.araddr, 0); sim.set_input_value(m0.arsize, 2);
    sim.set_input_value(m0.arprot, 0); sim.set_input_value(m0.arvalid, 0);
    sim.set_input_value(m0.rready, 0);
    sim.set_input_value(m1.awaddr, 0); sim.set_input_value(m1.awsize, 2);
    sim.set_input_value(m1.awprot, 0); sim.set_input_value(m1.awvalid, 0);
    sim.set_input_value(m1.wdata, 0); sim.set_input_value(m1.wstrb, 0);
    sim.set_input_value(m1.wvalid, 0); sim.set_input_value(m1.bready, 0);
    sim.set_input_value(m1.araddr, 0); sim.set_input_value(m1.arsize, 2);
    sim.set_input_value(m1.arprot, 0); sim.set_input_value(m1.arvalid, 0);
    sim.set_input_value(m1.rready, 0);
    sim.set_input_value(s0.awready, 0); sim.set_input_value(s0.wready, 0);
    sim.set_input_value(s0.bresp, 0); sim.set_input_value(s0.bvalid, 0);
    sim.set_input_value(s0.arready, 0); sim.set_input_value(s0.rdata, 0);
    sim.set_input_value(s0.rresp, 0); sim.set_input_value(s0.rvalid, 0);
    sim.set_input_value(s1.awready, 0); sim.set_input_value(s1.wready, 0);
    sim.set_input_value(s1.bresp, 0); sim.set_input_value(s1.bvalid, 0);
    sim.set_input_value(s1.arready, 0); sim.set_input_value(s1.rdata, 0);
    sim.set_input_value(s1.rresp, 0); sim.set_input_value(s1.rvalid, 0);
}

template <typename IoT>
void fabric_full_idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    auto clr_m = [&](auto &p) {
        sim.set_input_value(p.awaddr, 0); sim.set_input_value(p.awid, 0);
        sim.set_input_value(p.awlen, 0); sim.set_input_value(p.awsize, 2);
        sim.set_input_value(p.awburst, 0); sim.set_input_value(p.awprot, 0);
        sim.set_input_value(p.awvalid, 0);
        sim.set_input_value(p.wdata, 0); sim.set_input_value(p.wstrb, 0);
        sim.set_input_value(p.wlast, 0); sim.set_input_value(p.wvalid, 0);
        sim.set_input_value(p.bready, 0);
        sim.set_input_value(p.araddr, 0); sim.set_input_value(p.arid, 0);
        sim.set_input_value(p.arlen, 0); sim.set_input_value(p.arsize, 2);
        sim.set_input_value(p.arburst, 0); sim.set_input_value(p.arprot, 0);
        sim.set_input_value(p.arvalid, 0); sim.set_input_value(p.rready, 0);
    };
    clr_m(io.ports.template master<0>());
    clr_m(io.ports.template master<1>());
    clr_m(io.ports.template master<2>());
    clr_m(io.ports.template master<3>());
    auto clr_s = [&](auto &p) {
        sim.set_input_value(p.awready, 0); sim.set_input_value(p.wready, 0);
        sim.set_input_value(p.bid, 0); sim.set_input_value(p.bresp, 0);
        sim.set_input_value(p.bvalid, 0); sim.set_input_value(p.arready, 0);
        sim.set_input_value(p.rdata, 0); sim.set_input_value(p.rid, 0);
        sim.set_input_value(p.rresp, 0); sim.set_input_value(p.rlast, 0);
        sim.set_input_value(p.rvalid, 0);
    };
    clr_s(io.ports.template slave<0>());
    clr_s(io.ports.template slave<1>());
    clr_s(io.ports.template slave<2>());
    clr_s(io.ports.template slave<3>());
}

template <typename SimT, typename PortT>
uint64_t gv(SimT &sim, const PortT &p) {
    return static_cast<uint64_t>(sim.get_port_value(p));
}

// 部分窗口 map（只用于未映射边界判据）
struct FabricLitePartialMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'0000ull, 0x1000ull, 0u},
        {0x8000'0000ull, 0x1000ull, 1u},
    };
};
using PartialLiteFabric =
    MemMappedFabric<2, 2, 32, 1, 32, 4, FabricLitePartialMap, Axi4LiteAdapter<32, 32, 4>>;

// 带 kErr 窗口的 map（N=3, S=2；ADR-103）：0x2000 → kErr
struct FabricLiteKErrMap {
    static constexpr RoutedWindowDesc windows[3] = {
        {0x0000'0000ull, 0x1000ull, 0u},
        {0x0000'1000ull, 0x1000ull, 1u},
        {0x0000'2000ull, 0x1000ull, kErr},
    };
};
using KErrLiteFabric =
    MemMappedFabric<2, 2, 32, 1, 32, 4, FabricLiteKErrMap, Axi4LiteAdapter<32, 32, 4>>;

template <typename P>
concept HasWid = requires(P p) { p.wid; };

} // namespace

DUAL_BACKEND_TEST_PAIR(
    LiteFabric, "fabric lite 2x2: multi-master contract (per-slave concurrency, no grant-order compare)",
    "[interconnect][fabric][contract]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &m1 = io.ports.master<1>();
        auto &s0 = io.ports.slave<0>();
        auto &s1 = io.ports.slave<1>();
        fabric_lite_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // A) 异 slave 可并发
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m1.araddr, 0x80000200);
        sim.set_input_value(m1.arvalid, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, s0.arvalid) == 1);
        REQUIRE(gv(sim, s1.arvalid) == 1);
        REQUIRE(gv(sim, s0.araddr) == 0x00000100);
        REQUIRE(gv(sim, s1.araddr) == 0x80000200);
        REQUIRE(gv(sim, m0.arready) == 0);
        REQUIRE(gv(sim, m1.arready) == 0);
        // stall 期稳定（两拍）
        for (int k = 0; k < 2; ++k) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(gv(sim, s0.arvalid) == 1);
            REQUIRE(gv(sim, s1.arvalid) == 1);
            REQUIRE(gv(sim, s0.araddr) == 0x00000100);
            REQUIRE(gv(sim, s1.araddr) == 0x80000200);
        }
        // 同时释放：两 master 同拍被接受
        sim.set_input_value(s0.arready, 1);
        sim.set_input_value(s1.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, m1.arready) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(m1.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(s1.arready, 0);
        // 并发回包（各自数据不串线）
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(m1.rready, 1);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0xAAAA);
        sim.set_input_value(s1.rvalid, 1);
        sim.set_input_value(s1.rdata, 0xBBBB);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0xAAAA);
        REQUIRE(gv(sim, m1.rvalid) == 1);
        REQUIRE(gv(sim, m1.rdata) == 0xBBBB);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(s1.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.set_input_value(m1.rready, 0);
        sim.eval_combinational();

        // A2) 在途事务期间异 slave 仍可并发（抓全局 any_act 串行化）
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        // m0 在途（尚未给 rvalid）；m1 请求 s1
        sim.set_input_value(m1.araddr, 0x80000200);
        sim.set_input_value(m1.arvalid, 1);
        sim.set_input_value(s1.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, s1.arvalid) == 1);
        REQUIRE(gv(sim, m1.arready) == 1);
        sim.tick();
        sim.set_input_value(m1.arvalid, 0);
        sim.set_input_value(s1.arready, 0);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(m1.rready, 1);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0xCCCC);
        sim.set_input_value(s1.rvalid, 1);
        sim.set_input_value(s1.rdata, 0xDDDD);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0xCCCC);
        REQUIRE(gv(sim, m1.rvalid) == 1);
        REQUIRE(gv(sim, m1.rdata) == 0xDDDD);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(s1.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.set_input_value(m1.rready, 0);
        sim.eval_combinational();

        // B) 同 slave 不并发 + live-until-locked + RR 轮转（ptr 在完成时推进）
        // ptr[s0] 仍 = 0（优先 m0）⇒ 先让**非优先**的 m1 在 stall 下被选中并锁存
        sim.set_input_value(m1.araddr, 0x00000200);
        sim.set_input_value(m1.arvalid, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, s0.arvalid) == 1);
        REQUIRE(gv(sim, s0.araddr) == 0x00000200);
        sim.tick(); // stall ⇒ locked=1, glat=m1
        // m0（ptr 优先者）此时加入请求 ⇒ 锁必须仍指向 m1（live-until-locked）
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arvalid, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, s0.arvalid) == 1);
        REQUIRE(gv(sim, s0.araddr) == 0x00000200);
        REQUIRE(gv(sim, m0.arready) == 0);
        REQUIRE(gv(sim, m1.arready) == 0);
        // 释放 ready ⇒ 只有 m1 被接受
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m1.arready) == 1);
        REQUIRE(gv(sim, m0.arready) == 0);
        sim.tick();
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(m1.rready, 1);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0x2222);
        sim.eval_combinational();
        REQUIRE(gv(sim, m1.rvalid) == 1);
        REQUIRE(gv(sim, m1.rdata) == 0x2222);
        REQUIRE(gv(sim, m0.rvalid) == 0);
        sim.tick(); // m1 完成（i=1 ⇒ ptr[s0] = (1+1)%2 = 0）
        sim.set_input_value(s0.rvalid, 0);
        // 两 master 都仍在请求 ⇒ RR 指针轮转后应授予 m0（0x100）
        sim.eval_combinational();
        REQUIRE(gv(sim, s0.arvalid) == 1);
        REQUIRE(gv(sim, s0.araddr) == 0x00000100);
        REQUIRE(gv(sim, m0.arready) == 0);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, m1.arready) == 0);
        sim.tick();
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0x1111);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0x1111);
        REQUIRE(gv(sim, m1.rvalid) == 0);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.set_input_value(m1.rready, 0);
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(m1.arvalid, 0);
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    LiteFabric, "fabric lite 2x2: reset / mid-transaction reset / backpressure / concurrent read+write",
    "[interconnect][fabric][boundary]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &s0 = io.ports.slave<0>();
        auto &s1 = io.ports.slave<1>();
        fabric_lite_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // 无效拍 payload 归零（fabric 自身）: rvalid=0 时 rdata 不得透传 slave 载荷
        sim.set_input_value(s0.rdata, 0xDEAD);
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(m0.rready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 0);
        REQUIRE(gv(sim, m0.rdata) == 0);
        sim.set_input_value(s0.rdata, 0);
        sim.set_input_value(m0.rready, 0);

        // 读请求中途复位 ⇒ 在途丢弃
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        // 中途复位
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        // 复位后 slave 即使给 rvalid 也不应到达 master（act 已清）
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0xDEAD);
        sim.set_input_value(m0.rready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 0);
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.tick();
        sim.eval_combinational();

        // 反压：读响应 hold 两拍稳定（rready=0）
        sim.set_input_value(m0.araddr, 0x00000040);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0x55AA);
        sim.set_input_value(m0.rready, 0);
        for (int k = 0; k < 2; ++k) {
            sim.eval_combinational();
            REQUIRE(gv(sim, m0.rvalid) == 1);
            REQUIRE(gv(sim, m0.rdata) == 0x55AA);
            sim.tick();
        }
        sim.set_input_value(m0.rready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0x55AA);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.eval_combinational();

        // 同 master 并发读(s0)+写(s1)
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(m0.awaddr, 0x80000100);
        sim.set_input_value(m0.awsize, 2);
        sim.set_input_value(m0.awvalid, 1);
        sim.set_input_value(m0.wdata, 0xCAFE);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wvalid, 1);
        sim.set_input_value(m0.bready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.set_input_value(s1.awready, 1);
        sim.set_input_value(s1.wready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, m0.awready) == 1);
        REQUIRE(gv(sim, s0.arvalid) == 1);
        REQUIRE(gv(sim, s1.awvalid) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(m0.wvalid, 0);
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(s1.awready, 0);
        // 并发回包
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rdata, 0x1234);
        sim.set_input_value(s1.bvalid, 1);
        sim.set_input_value(s1.bresp, 0);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0x1234);
        REQUIRE(gv(sim, m0.bvalid) == 1);
        REQUIRE(gv(sim, m0.bresp) == 0);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(s1.bvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.set_input_value(m0.bready, 0);
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    LiteFabric, "fabric lite 2x2: non-equivalent scoreboards (prot drop, illegal size => SlaveErr)",
    "[interconnect][fabric][non-equivalent]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &s0 = io.ports.slave<0>();
        fabric_lite_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // prot 丢弃：master 给 awprot=5 ⇒ slave 侧 awprot == 0
        sim.set_input_value(m0.awaddr, 0x00000100);
        sim.set_input_value(m0.awsize, 2);
        sim.set_input_value(m0.awprot, 5);
        sim.set_input_value(m0.awvalid, 1);
        sim.set_input_value(m0.wdata, 0x77);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wvalid, 1);
        sim.set_input_value(s0.awready, 1);
        sim.set_input_value(s0.wready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, s0.awvalid) == 1);
        REQUIRE(gv(sim, s0.awprot) == 0);
        sim.tick();
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(m0.wvalid, 0);
        sim.set_input_value(s0.awready, 0);
        sim.set_input_value(s0.wready, 0);
        // 完成写事务：slave B
        sim.set_input_value(s0.bvalid, 1);
        sim.set_input_value(s0.bresp, 0);
        sim.set_input_value(m0.bready, 1);
        bool b_seen = false;
        for (int i = 0; i < 8 && !b_seen; ++i) {
            sim.eval_combinational();
            if (gv(sim, m0.bvalid) == 1) b_seen = true;
            else sim.tick();
        }
        REQUIRE(b_seen);
        sim.set_input_value(s0.bvalid, 0);
        sim.set_input_value(m0.bready, 0);
        sim.tick();
        sim.eval_combinational();

        // 非法读 size ⇒ SlaveErr（且不向 slave 发请求）
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arsize, 1);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, s0.arvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rresp) == 2); // SlaveErr
        REQUIRE(gv(sim, m0.rdata) == 0);
        sim.tick();
        sim.set_input_value(m0.rready, 0);
        sim.eval_combinational();

        // 非法写 size ⇒ B SlaveErr（W 被排空，不向 slave 发 AW）
        sim.set_input_value(m0.awaddr, 0x00000100);
        sim.set_input_value(m0.awsize, 1);
        sim.set_input_value(m0.awvalid, 1);
        sim.set_input_value(s0.awready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.awready) == 1);
        REQUIRE(gv(sim, s0.awvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(m0.wdata, 0x7);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wvalid, 1);
        bool pushed = false;
        for (int i = 0; i < 12 && !pushed; ++i) {
            sim.eval_combinational();
            if (gv(sim, m0.wready) == 1) { sim.tick(); pushed = true; }
            else sim.tick();
        }
        REQUIRE(pushed);
        sim.set_input_value(m0.wvalid, 0);
        bool b2_seen = false;
        for (int i = 0; i < 16 && !b2_seen; ++i) {
            sim.eval_combinational();
            if (gv(sim, m0.bvalid) == 1) b2_seen = true;
            else sim.tick();
        }
        REQUIRE(b2_seen);
        REQUIRE(gv(sim, m0.bresp) == 2);
    });

DUAL_BACKEND_TEST_PAIR(
    PartialLiteFabric, "fabric lite partial map: unmapped address => DecErr self-response",
    "[interconnect][fabric][boundary]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &s0 = io.ports.slave<0>();
        fabric_lite_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // 未映射地址 0x4000_0000 ⇒ DecErr 自应答（rresp=3），不向 slave 发请求
        sim.set_input_value(m0.araddr, 0x4000'0000ull);
        sim.set_input_value(m0.arsize, 2);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, s0.arvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rresp) == 3); // DecErr
        REQUIRE(gv(sim, m0.rdata) == 0);
        sim.tick();
        sim.set_input_value(m0.rready, 0);
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    KErrLiteFabric, "fabric lite kErr window: read/write => DecErr, no slave request (ADR-103)",
    "[interconnect][fabric][boundary]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &s0 = io.ports.slave<0>();
        auto &s1 = io.ports.slave<1>();
        fabric_lite_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // 读 kErr 窗口 0x2000 ⇒ DecErr 自应答，且所有从口 req_valid=0
        sim.set_input_value(m0.araddr, 0x0000'2000ull);
        sim.set_input_value(m0.arsize, 2);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, s0.arvalid) == 0);
        REQUIRE(gv(sim, s1.arvalid) == 0);
        REQUIRE(gv(sim, s0.awvalid) == 0);
        REQUIRE(gv(sim, s1.awvalid) == 0);
        REQUIRE(gv(sim, s0.wvalid) == 0);
        REQUIRE(gv(sim, s1.wvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rresp) == 3); // DecErr
        REQUIRE(gv(sim, m0.rdata) == 0);
        REQUIRE(gv(sim, s0.arvalid) == 0);
        REQUIRE(gv(sim, s1.arvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.rready, 0);
        sim.eval_combinational();

        // 写 kErr 窗口 0x2000 ⇒ 收完 W 后 DecErr，且所有从口 req_valid=0
        sim.set_input_value(m0.awaddr, 0x0000'2000ull);
        sim.set_input_value(m0.awsize, 2);
        sim.set_input_value(m0.awvalid, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.awready) == 1);
        REQUIRE(gv(sim, s0.awvalid) == 0);
        REQUIRE(gv(sim, s1.awvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(m0.wdata, 0xABCD);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wvalid, 1);
        sim.set_input_value(m0.bready, 1);
        bool w_sent = false;
        for (int i = 0; i < 12 && !w_sent; ++i) {
            sim.eval_combinational();
            REQUIRE(gv(sim, s0.wvalid) == 0);
            REQUIRE(gv(sim, s1.wvalid) == 0);
            REQUIRE(gv(sim, s0.awvalid) == 0);
            REQUIRE(gv(sim, s1.awvalid) == 0);
            if (gv(sim, m0.wready) == 1) {
                sim.tick();
                w_sent = true;
            } else {
                sim.tick();
            }
        }
        REQUIRE(w_sent);
        sim.set_input_value(m0.wvalid, 0);
        bool b_seen = false;
        for (int i = 0; i < 16 && !b_seen; ++i) {
            sim.eval_combinational();
            REQUIRE(gv(sim, s0.arvalid) == 0);
            REQUIRE(gv(sim, s1.arvalid) == 0);
            REQUIRE(gv(sim, s0.awvalid) == 0);
            REQUIRE(gv(sim, s1.awvalid) == 0);
            REQUIRE(gv(sim, s0.wvalid) == 0);
            REQUIRE(gv(sim, s1.wvalid) == 0);
            if (gv(sim, m0.bvalid) == 1) {
                REQUIRE(gv(sim, m0.bresp) == 3); // DecErr
                b_seen = true;
            } else {
                sim.tick();
            }
        }
        REQUIRE(b_seen);
        sim.tick();
        sim.set_input_value(m0.bready, 0);
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    FullFabric, "fabric full 4x4: non-equivalent scoreboards (wid absent, len 8-bit W skid 16 beats, W-before-AW, illegal burst)",
    "[interconnect][fabric][non-equivalent]", [&]() {
        STATIC_REQUIRE(!HasWid<Axi4FullMasterPorts<32, 4, 32, 4>>);
        STATIC_REQUIRE(!HasWid<Axi4FullSlavePorts<32, 4, 32, 4>>);
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &s0 = io.ports.slave<0>();
        fabric_full_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // ① len=15 多拍写：16 拍 W（wlast 仅末拍），slave 侧逐拍计数与数据核对
        sim.set_input_value(m0.awaddr, 0x00000100);
        sim.set_input_value(m0.awid, 6);
        sim.set_input_value(m0.awlen, 15);
        sim.set_input_value(m0.awsize, 2);
        sim.set_input_value(m0.awburst, 0);
        sim.set_input_value(m0.awvalid, 1);
        sim.set_input_value(s0.awready, 1);
        sim.set_input_value(s0.wready, 1);
        sim.set_input_value(m0.bready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.awready) == 1);
        REQUIRE(gv(sim, s0.awvalid) == 1);
        REQUIRE(gv(sim, s0.awlen) == 15);
        sim.tick();
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(s0.awready, 0);
        // 逐拍推 16 个 W beat：等 master wready 握手
        int w_sent = 0;
        int s_w_beats = 0;
        uint64_t s_w_data_sum = 0;
        uint64_t s_w_last_seen = 0;
        bool aw_seen_slave = true;
        sim.set_input_value(m0.wdata, 0x100);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wlast, 0);
        sim.set_input_value(m0.wvalid, 1);
        for (int guard = 0; guard < 200 && w_sent < 16; ++guard) {
            sim.eval_combinational();
            if (gv(sim, s0.wvalid) == 1) {
                ++s_w_beats;
                s_w_data_sum += gv(sim, s0.wdata);
                s_w_last_seen += gv(sim, s0.wlast);
            }
            bool master_hs = gv(sim, m0.wready) == 1 && gv(sim, m0.wvalid) == 1;
            sim.tick();
            if (master_hs) {
                ++w_sent;
                if (w_sent < 16) {
                    sim.set_input_value(m0.wdata, 0x100 + w_sent);
                    sim.set_input_value(m0.wlast, w_sent == 15 ? 1 : 0);
                } else {
                    sim.set_input_value(m0.wvalid, 0);
                }
            }
        }
        REQUIRE(w_sent == 16);
        // 继续消费剩余在 skid 里的 beat
        for (int guard = 0; guard < 40; ++guard) {
            sim.eval_combinational();
            if (gv(sim, s0.wvalid) == 1) {
                ++s_w_beats;
                s_w_data_sum += gv(sim, s0.wdata);
                s_w_last_seen += gv(sim, s0.wlast);
            }
            sim.tick();
        }
        REQUIRE(s_w_beats == 16);
        REQUIRE(s_w_data_sum == (16ull * 0x100 + (0 + 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 + 9 + 10 + 11 + 12 + 13 + 14 + 15)));
        REQUIRE(s_w_last_seen == 1);
        (void)aw_seen_slave;
        // B 响应
        sim.set_input_value(s0.bvalid, 1);
        sim.set_input_value(s0.bresp, 0);
        sim.set_input_value(s0.bid, 6);
        bool b_seen = false;
        for (int i = 0; i < 10 && !b_seen; ++i) {
            sim.eval_combinational();
            if (gv(sim, m0.bvalid) == 1) b_seen = true;
            else sim.tick();
        }
        REQUIRE(b_seen);
        REQUIRE(gv(sim, m0.bid) == 6);
        sim.tick();
        sim.set_input_value(s0.bvalid, 0);
        sim.set_input_value(m0.bready, 0);
        sim.eval_combinational();

        // ② W-before-AW：先把 W 推入 skid，再发 AW，数据不丢
        sim.set_input_value(m0.wdata, 0xBEEF);
        sim.set_input_value(m0.wstrb, 0xF);
        sim.set_input_value(m0.wlast, 1);
        sim.set_input_value(m0.wvalid, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.wready) == 1);
        REQUIRE(gv(sim, s0.wvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.wvalid, 0);
        sim.set_input_value(m0.awaddr, 0x00000200);
        sim.set_input_value(m0.awid, 2);
        sim.set_input_value(m0.awlen, 0);
        sim.set_input_value(m0.awsize, 2);
        sim.set_input_value(m0.awburst, 0);
        sim.set_input_value(m0.awvalid, 1);
        sim.set_input_value(s0.awready, 1);
        sim.set_input_value(s0.wready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.awready) == 1);
        sim.tick();
        sim.set_input_value(m0.awvalid, 0);
        sim.set_input_value(s0.awready, 0);
        bool saw_w = false;
        for (int i = 0; i < 8 && !saw_w; ++i) {
            sim.eval_combinational();
            if (gv(sim, s0.wvalid) == 1) {
                saw_w = true;
                REQUIRE(gv(sim, s0.wdata) == 0xBEEF);
                REQUIRE(gv(sim, s0.wlast) == 1);
            }
            sim.tick();
        }
        REQUIRE(saw_w);
        sim.set_input_value(s0.wready, 0);
        sim.set_input_value(s0.bvalid, 1);
        sim.set_input_value(s0.bresp, 0);
        sim.set_input_value(s0.bid, 2);
        sim.set_input_value(m0.bready, 1);
        bool b3 = false;
        for (int i = 0; i < 10 && !b3; ++i) {
            sim.eval_combinational();
            if (gv(sim, m0.bvalid) == 1) b3 = true;
            else sim.tick();
        }
        REQUIRE(b3);
        sim.tick();
        sim.set_input_value(s0.bvalid, 0);
        sim.set_input_value(m0.bready, 0);
        sim.eval_combinational();

        // ③ 非法 burst（WRAP=2）读 ⇒ SlaveErr，且不向 slave 发 AR
        sim.set_input_value(m0.araddr, 0x00000300);
        sim.set_input_value(m0.arid, 1);
        sim.set_input_value(m0.arlen, 0);
        sim.set_input_value(m0.arsize, 2);
        sim.set_input_value(m0.arburst, 2);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, s0.arvalid) == 0);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rresp) == 2); // SlaveErr
        REQUIRE(gv(sim, m0.rid) == 1);
        REQUIRE(gv(sim, m0.rlast) == 1);
        sim.tick();
        sim.set_input_value(m0.rready, 0);
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    FullFabric, "fabric full 4x4: last-drop (missing rlast keeps transaction open) + cross-slave id reuse",
    "[interconnect][fabric][boundary]", [&]() {
        auto &io = dev.instance().io();
        auto &m0 = io.ports.master<0>();
        auto &m1 = io.ports.master<1>();
        auto &s0 = io.ports.slave<0>();
        auto &s1 = io.ports.slave<1>();
        fabric_full_idle(sim, io);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();

        // 读 len=1（2 拍）：slave 一直不给 rlast ⇒ 事务保持 in-flight，不丢 beat
        sim.set_input_value(m0.araddr, 0x00000100);
        sim.set_input_value(m0.arid, 4);
        sim.set_input_value(m0.arlen, 1);
        sim.set_input_value(m0.arsize, 2);
        sim.set_input_value(m0.arburst, 0);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        // 3 拍 rvalid 但 rlast 均 0（丢 last）
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rid, 4);
        sim.set_input_value(s0.rresp, 0);
        sim.set_input_value(s0.rlast, 0);
        for (int k = 0; k < 3; ++k) {
            sim.set_input_value(s0.rdata, 0x200 + k);
            sim.eval_combinational();
            REQUIRE(gv(sim, m0.rvalid) == 1);
            REQUIRE(gv(sim, m0.rdata) == 0x200ull + k);
            REQUIRE(gv(sim, m0.rlast) == 0);
            sim.tick();
        }
        // 末拍 rlast=1
        sim.set_input_value(s0.rdata, 0x300);
        sim.set_input_value(s0.rlast, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rlast) == 1);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(s0.rlast, 0);
        // 事务已完成 ⇒ 空闲拍 m0.rvalid=0
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 0);

        // 跨 slave 乱序响应 / ID 复用：m0→s0(id=1), m1→s1(id=1)
        sim.set_input_value(m0.araddr, 0x00000080);
        sim.set_input_value(m0.arlen, 0);
        sim.set_input_value(m0.arid, 1);
        sim.set_input_value(m0.arvalid, 1);
        sim.set_input_value(m1.araddr, 0x40000080);
        sim.set_input_value(m1.arlen, 0);
        sim.set_input_value(m1.arid, 1);
        sim.set_input_value(m1.arvalid, 1);
        sim.set_input_value(m0.rready, 1);
        sim.set_input_value(m1.rready, 1);
        sim.set_input_value(s0.arready, 1);
        sim.set_input_value(s1.arready, 1);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.arready) == 1);
        REQUIRE(gv(sim, m1.arready) == 1);
        sim.tick();
        sim.set_input_value(m0.arvalid, 0);
        sim.set_input_value(m1.arvalid, 0);
        sim.set_input_value(s0.arready, 0);
        sim.set_input_value(s1.arready, 0);
        // 先回 m1 的响应（乱序）
        sim.set_input_value(s1.rvalid, 1);
        sim.set_input_value(s1.rid, 1);
        sim.set_input_value(s1.rlast, 1);
        sim.set_input_value(s1.rdata, 0xBBBB);
        sim.eval_combinational();
        REQUIRE(gv(sim, m1.rvalid) == 1);
        REQUIRE(gv(sim, m1.rid) == 1);
        REQUIRE(gv(sim, m1.rdata) == 0xBBBB);
        REQUIRE(gv(sim, m0.rvalid) == 0);
        sim.tick();
        sim.set_input_value(s1.rvalid, 0);
        sim.set_input_value(s0.rvalid, 1);
        sim.set_input_value(s0.rid, 1);
        sim.set_input_value(s0.rlast, 1);
        sim.set_input_value(s0.rdata, 0xAAAA);
        sim.eval_combinational();
        REQUIRE(gv(sim, m0.rvalid) == 1);
        REQUIRE(gv(sim, m0.rid) == 1);
        REQUIRE(gv(sim, m0.rdata) == 0xAAAA);
        REQUIRE(gv(sim, m1.rvalid) == 0);
        sim.tick();
        sim.set_input_value(s0.rvalid, 0);
        sim.set_input_value(m0.rready, 0);
        sim.set_input_value(m1.rready, 0);
        sim.eval_combinational();
    });

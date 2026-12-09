// P4 切片 V1a —— 新引擎 2×7 Lite vs AxiLiteCrossbar 单请求者逐拍等价
//
// 相同 CrossMap（7 窗口 + ERR）、相同激励（单请求者 m0 写 window0 → s0 + 读 window0），
// 分块 trace 记录（ref 先跑完析构，dut 再跑），逐拍比对 s0 侧 AW/W/B/AR/R 关键端口。
// ⚠️ AxiLiteCrossbar 有 rst_n 端口（状态寄存器受 !rst_n 复位）⇒ MUST 驱动 rst_n=1 + 释放拍对齐。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_lite.h"
#include "axi4/axi_lite_crossbar.h"
#include <array>
#include <cstdio>
#include <cstdint>
#include <vector>

namespace {
using LMP = axi4::LiteMasterPorts<32, 32, 4>;
using LSP = axi4::LiteSlavePorts<32, 32, 4>;
using FMS = axi4::FullMasterSignals<32, 4, 32, 4>;
using FSS = axi4::FullSlaveSignals<32, 4, 32, 4>;

struct CrossMap {
    static constexpr axi4::AxiLiteMapWindow windows[8] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u}, {0x0000'1000ull, 0x0000'1000ull, 1u},
        {0x0000'2000ull, 0x0000'1000ull, 2u}, {0x0000'3000ull, 0x0000'1000ull, 3u},
        {0x0000'4000ull, 0x0000'1000ull, 4u}, {0x0000'5000ull, 0x0000'1000ull, 5u},
        {0x0000'6000ull, 0x0000'1000ull, 6u}, {0x0000'7000ull, 0x0000'1000ull, axi4::kErr},
    };
};
using Desc = axi4::LiteWindowDesc<CrossMap, 7>;
using Eng = axi4::EngineMS<2, 7, 32, 4, 32, 4, Desc>;

class LiteIc2x7 : public ch::Component {
public:
    __io(LMP m0{"m0_"}; LMP m1{"m1_"};
         LSP s0{"s0_"}; LSP s1{"s1_"}; LSP s2{"s2_"}; LSP s3{"s3_"};
         LSP s4{"s4_"}; LSP s5{"s5_"}; LSP s6{"s6_"};)
    LiteIc2x7(ch::Component *p = nullptr, const std::string &n = "lite_2x7") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FMS a, b; FSS c0,c1,c2,c3,c4,c5,c6;
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m0, a);
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s0, c0); axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s1, c1);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s2, c2); axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s3, c3);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s4, c4); axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s5, c5);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s6, c6);
        Desc desc{};
        std::array<FMS *, 2> ma = {&a, &b};
        std::array<FSS *, 7> sa = {&c0,&c1,&c2,&c3,&c4,&c5,&c6};
        Eng::build(ma, sa, desc);
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m0, a); axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s0, c0); axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s1, c1);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s2, c2); axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s3, c3);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s4, c4); axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s5, c5);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s6, c6);
    }
};

// 每拍快照（m0 写 window0 → s0；读 window0）
struct Snap { uint64_t awv, awa, awr, wv, wd, ws, bv, br, arv, ara, arr, rv, rd, rr; };

struct Stim {
    uint64_t m0_awv, m0_awa, m0_wv, m0_wd, m0_ws, m0_brdy, m0_arv, m0_ara, m0_rrdy;
    uint64_t s0_awrdy, s0_wrdy, s0_bv, s0_br, s0_arrdy, s0_rv, s0_rd, s0_rr;
};
// 写事务（AW/W/B）+ 读事务（AR/R）
const std::array<Stim, 5> kSeq = {{
    {1,0x100, 0,0,0, 1, 0,0, 1,  1,0,0,0, 0,0,0,0},   // tick0 AW
    {0,0x100, 1,0xDEADBEEF,0xF, 1, 0,0, 1,  0,1,0,0, 0,0,0,0}, // tick1 W
    {0,0x100, 0,0,0, 0, 0,0, 1,  0,0,1,0, 0,0,0,0},   // tick2 B（不握手观测）
    {0,0x100, 0,0,0, 1, 1,0x200, 1,  0,0,0,0, 1,0,0,0},// tick3 AR
    {0,0x100, 0,0,0, 1, 0,0x200, 0,  0,0,0,0, 0,1,0xABCD,0}, // tick4 R
}};

std::vector<Snap> run_ref() {
    std::vector<Snap> tr;
    {
        ch::ch_device<axi4::AxiLiteCrossbar<CrossMap>> ref;
        ch::Simulator sim(ref.context());
        auto &A = ref.instance().io();
        auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
        sim.set_input_value(A.rst_n, 1u); sim.tick(1);  // 复位释放
        sim.set_input_value(A.m0_awvalid,0u); sim.set_input_value(A.m0_awaddr,0u); sim.set_input_value(A.m0_awprot,0u);
        sim.set_input_value(A.m0_wvalid,0u); sim.set_input_value(A.m0_wdata,0u); sim.set_input_value(A.m0_wstrb,0u);
        sim.set_input_value(A.m0_bready,1u); sim.set_input_value(A.m0_arvalid,0u); sim.set_input_value(A.m0_araddr,0u);
        sim.set_input_value(A.m0_arprot,0u); sim.set_input_value(A.m0_rready,1u);
        sim.set_input_value(A.m1_awvalid,0u); sim.set_input_value(A.m1_arvalid,0u); sim.set_input_value(A.m1_wvalid,0u);
        sim.set_input_value(A.s0_awready,0u); sim.set_input_value(A.s0_wready,0u);
        sim.set_input_value(A.s0_bvalid,0u); sim.set_input_value(A.s0_bresp,0u);
        sim.set_input_value(A.s0_arready,0u); sim.set_input_value(A.s0_rdata,0u); sim.set_input_value(A.s0_rresp,0u); sim.set_input_value(A.s0_rvalid,0u);
        for (const auto &s : kSeq) {
            sim.set_input_value(A.m0_awvalid,s.m0_awv); sim.set_input_value(A.m0_awaddr,s.m0_awa); sim.set_input_value(A.m0_awprot,0u);
            sim.set_input_value(A.m0_wvalid,s.m0_wv); sim.set_input_value(A.m0_wdata,s.m0_wd); sim.set_input_value(A.m0_wstrb,s.m0_ws);
            sim.set_input_value(A.m0_bready,s.m0_brdy);
            sim.set_input_value(A.m0_arvalid,s.m0_arv); sim.set_input_value(A.m0_araddr,s.m0_ara); sim.set_input_value(A.m0_arprot,0u);
            sim.set_input_value(A.m0_rready,s.m0_rrdy);
            sim.set_input_value(A.s0_awready,s.s0_awrdy); sim.set_input_value(A.s0_wready,s.s0_wrdy);
            sim.set_input_value(A.s0_bvalid,s.s0_bv); sim.set_input_value(A.s0_bresp,s.s0_br);
            sim.set_input_value(A.s0_arready,s.s0_arrdy); sim.set_input_value(A.s0_rvalid,s.s0_rv);
            sim.set_input_value(A.s0_rdata,s.s0_rd); sim.set_input_value(A.s0_rresp,s.s0_rr);
            sim.tick(1);
            tr.push_back({rp(A.s0_awvalid),rp(A.s0_awaddr),rp(A.m0_awready),
                          rp(A.s0_wvalid),rp(A.s0_wdata),rp(A.s0_wstrb),
                          rp(A.m0_bvalid),rp(A.m0_bresp),
                          rp(A.s0_arvalid),rp(A.s0_araddr),rp(A.m0_arready),
                          rp(A.m0_rvalid),rp(A.m0_rdata),rp(A.m0_rresp)});
        }
    }
    return tr;
}

std::vector<Snap> run_dut() {
    std::vector<Snap> tr;
    {
        ch::ch_device<LiteIc2x7> dut;
        ch::Simulator sim(dut.context());
        auto &B = dut.instance().io();
        auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
        sim.tick(1);  // 与 ref 复位释放拍对齐（新引擎无 rst_n）
        sim.set_input_value(B.m0.awvalid,0u); sim.set_input_value(B.m0.awaddr,0u); sim.set_input_value(B.m0.awprot,0u);
        sim.set_input_value(B.m0.wvalid,0u); sim.set_input_value(B.m0.wdata,0u); sim.set_input_value(B.m0.wstrb,0u);
        sim.set_input_value(B.m0.bready,1u); sim.set_input_value(B.m0.arvalid,0u); sim.set_input_value(B.m0.araddr,0u);
        sim.set_input_value(B.m0.arprot,0u); sim.set_input_value(B.m0.rready,1u);
        sim.set_input_value(B.m1.awvalid,0u); sim.set_input_value(B.m1.arvalid,0u); sim.set_input_value(B.m1.wvalid,0u);
        sim.set_input_value(B.s0.awready,0u); sim.set_input_value(B.s0.wready,0u);
        sim.set_input_value(B.s0.bvalid,0u); sim.set_input_value(B.s0.bresp,0u);
        sim.set_input_value(B.s0.arready,0u); sim.set_input_value(B.s0.rdata,0u); sim.set_input_value(B.s0.rresp,0u); sim.set_input_value(B.s0.rvalid,0u);
        for (const auto &s : kSeq) {
            sim.set_input_value(B.m0.awvalid,s.m0_awv); sim.set_input_value(B.m0.awaddr,s.m0_awa); sim.set_input_value(B.m0.awprot,0u);
            sim.set_input_value(B.m0.wvalid,s.m0_wv); sim.set_input_value(B.m0.wdata,s.m0_wd); sim.set_input_value(B.m0.wstrb,s.m0_ws);
            sim.set_input_value(B.m0.bready,s.m0_brdy);
            sim.set_input_value(B.m0.arvalid,s.m0_arv); sim.set_input_value(B.m0.araddr,s.m0_ara); sim.set_input_value(B.m0.arprot,0u);
            sim.set_input_value(B.m0.rready,s.m0_rrdy);
            sim.set_input_value(B.s0.awready,s.s0_awrdy); sim.set_input_value(B.s0.wready,s.s0_wrdy);
            sim.set_input_value(B.s0.bvalid,s.s0_bv); sim.set_input_value(B.s0.bresp,s.s0_br);
            sim.set_input_value(B.s0.arready,s.s0_arrdy); sim.set_input_value(B.s0.rvalid,s.s0_rv);
            sim.set_input_value(B.s0.rdata,s.s0_rd); sim.set_input_value(B.s0.rresp,s.s0_rr);
            sim.tick(1);
            tr.push_back({rp(B.s0.awvalid),rp(B.s0.awaddr),rp(B.m0.awready),
                          rp(B.s0.wvalid),rp(B.s0.wdata),rp(B.s0.wstrb),
                          rp(B.m0.bvalid),rp(B.m0.bresp),
                          rp(B.s0.arvalid),rp(B.s0.araddr),rp(B.m0.arready),
                          rp(B.m0.rvalid),rp(B.m0.rdata),rp(B.m0.rresp)});
        }
    }
    return tr;
}
}  // namespace

int main() {
    auto tr_ref = run_ref();
    auto tr_dut = run_dut();
    const char *names[] = {"s0.awvalid","s0.awaddr","m0.awready","s0.wvalid","s0.wdata","s0.wstrb",
                           "m0.bvalid","m0.bresp","s0.arvalid","s0.araddr","m0.arready",
                           "m0.rvalid","m0.rdata","m0.rresp"};
    int fail = 0, cmp = 0, skip = 0;
    for (size_t t = 0; t < tr_ref.size(); ++t) {
        const uint64_t *a = reinterpret_cast<const uint64_t *>(&tr_ref[t]);
        const uint64_t *b = reinterpret_cast<const uint64_t *>(&tr_dut[t]);
        for (int k = 0; k < 14; ++k) {
            // payload 仅在 valid=1 时有意义：awaddr(k=1) 依赖 awvalid(k=0)；wdata/wstrb(k=4,5) 依赖 wvalid(k=3)；
            // araddr(k=9) 依赖 arvalid(k=8)；rdata/rresp(k=12,13) 依赖 rvalid(k=11)
            bool payload = (k==1) || (k==4||k==5) || (k==9) || (k==12||k==13);
            if (payload) {
                int validk = (k==1)?0 : (k==4||k==5)?3 : (k==9)?8 : 11;
                if (a[validk]==0 && b[validk]==0) { ++skip; continue; }
            }
            ++cmp;
            if (a[k] != b[k]) {
                std::printf("  [FAIL] V1a tick%zu %s: ref=%llu dut=%llu\n", t, names[k],
                            (unsigned long long)a[k], (unsigned long long)b[k]);
                ++fail;
            }
        }
    }
    std::printf("RESULT: %s (fail=%d, 实际比对=%d, 跳过payload=%d, %zu拍)\n",
                fail == 0 ? "PASS" : "FAIL", fail, cmp, skip, tr_ref.size());
    return fail == 0 ? 0 : 1;
}

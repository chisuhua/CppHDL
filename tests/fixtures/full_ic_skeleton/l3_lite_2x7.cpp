// P4 切片 L3 —— 2×7 Lite（完整 crossbar 规模）+ V1a 单请求者全路由
// 用与 tests/test_axi_lite_crossbar.cpp 相同的 CrossTestMap（7 窗口 + ERR）。
// 验：7 个窗口各路由到对的 slave（0..6）+ ERR 窗口不转发 + 2 master。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_lite.h"
#include <array>
#include <cstdio>
#include <cstdint>

namespace {
using LMP = axi4::LiteMasterPorts<32, 32, 4>;
using LSP = axi4::LiteSlavePorts<32, 32, 4>;
using FMS = axi4::FullMasterSignals<32, 4, 32, 4>;
using FSS = axi4::FullSlaveSignals<32, 4, 32, 4>;

// 与 CrossTestMap 同型：7 窗口 + ERR
struct CrossMap {
    static constexpr axi4::AxiLiteMapWindow windows[8] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u},
        {0x0000'1000ull, 0x0000'1000ull, 1u},
        {0x0000'2000ull, 0x0000'1000ull, 2u},
        {0x0000'3000ull, 0x0000'1000ull, 3u},
        {0x0000'4000ull, 0x0000'1000ull, 4u},
        {0x0000'5000ull, 0x0000'1000ull, 5u},
        {0x0000'6000ull, 0x0000'1000ull, 6u},
        {0x0000'7000ull, 0x0000'1000ull, axi4::kErr},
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
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s0, c0);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s1, c1);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s2, c2);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s3, c3);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s4, c4);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s5, c5);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s6, c6);
        Desc desc{};
        std::array<FMS *, 2> ma = {&a, &b};
        std::array<FSS *, 7> sa = {&c0,&c1,&c2,&c3,&c4,&c5,&c6};
        Eng::build(ma, sa, desc);
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m0, a);
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s0, c0);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s1, c1);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s2, c2);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s3, c3);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s4, c4);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s5, c5);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s6, c6);
    }
};

int g_fail = 0;
void ck(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<LiteIc2x7> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
    auto quiet_m = [&](auto &m) {
        sim.set_input_value(m.awvalid, 0u); sim.set_input_value(m.awaddr, 0u); sim.set_input_value(m.awprot, 0u);
        sim.set_input_value(m.wvalid, 0u); sim.set_input_value(m.wdata, 0u); sim.set_input_value(m.wstrb, 0u);
        sim.set_input_value(m.bready, 1u);
        sim.set_input_value(m.arvalid, 0u); sim.set_input_value(m.araddr, 0u); sim.set_input_value(m.arprot, 0u);
        sim.set_input_value(m.rready, 1u);
    };
    auto quiet_s = [&](auto &s) {
        sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
        sim.set_input_value(s.bresp, 0u); sim.set_input_value(s.bvalid, 0u);
        sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, 0u);
        sim.set_input_value(s.rresp, 0u); sim.set_input_value(s.rvalid, 0u);
    };
    quiet_m(io.m0); quiet_m(io.m1);
    quiet_s(io.s0); quiet_s(io.s1); quiet_s(io.s2); quiet_s(io.s3); quiet_s(io.s4); quiet_s(io.s5); quiet_s(io.s6);

    // ── 7 个窗口各路由到对的 slave（AW 不握手观测；每次探测后撤销 awvalid 释放 live-until-locked 锁）──
    const char *names[7] = {"s0","s1","s2","s3","s4","s5","s6"};
    for (int w = 0; w < 7; ++w) {
        uint64_t addr = 0x0000'0000ull + w * 0x1000ull + 0x100ull;  // window w 内偏移
        sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, addr);
        sim.tick(1);
        // 只 slave w 收到
        bool only_w = (rp(io.s0.awvalid) == (w==0?1u:0u)) &&
                      (rp(io.s1.awvalid) == (w==1?1u:0u)) &&
                      (rp(io.s2.awvalid) == (w==2?1u:0u)) &&
                      (rp(io.s3.awvalid) == (w==3?1u:0u)) &&
                      (rp(io.s4.awvalid) == (w==4?1u:0u)) &&
                      (rp(io.s5.awvalid) == (w==5?1u:0u)) &&
                      (rp(io.s6.awvalid) == (w==6?1u:0u));
        char buf[64];
        std::snprintf(buf, sizeof buf, "window%d → 只 %s 收到 AW", w, names[w]);
        ck(only_w, buf);
        sim.set_input_value(io.m0.awvalid, 0u); sim.tick(1);  // 释放锁
    }

    // ── ERR 窗口 (0x7100) ⇒ 无 slave 收到 ──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x7100u);
    sim.tick(1);
    bool none = (rp(io.s0.awvalid)==0u&&rp(io.s1.awvalid)==0u&&rp(io.s2.awvalid)==0u&&rp(io.s3.awvalid)==0u&&
                 rp(io.s4.awvalid)==0u&&rp(io.s5.awvalid)==0u&&rp(io.s6.awvalid)==0u);
    ck(none, "ERR 窗口 0x7100 ⇒ 无 slave 收到");
    sim.set_input_value(io.m0.awvalid, 0u); sim.tick(1);  // 释放

    // ── 未映射 (0x8000) ⇒ 无 slave 收到 ──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x8000u);
    sim.tick(1);
    none = (rp(io.s0.awvalid)==0u&&rp(io.s1.awvalid)==0u&&rp(io.s2.awvalid)==0u&&rp(io.s3.awvalid)==0u&&
            rp(io.s4.awvalid)==0u&&rp(io.s5.awvalid)==0u&&rp(io.s6.awvalid)==0u);
    ck(none, "未映射 0x8000 ⇒ 无 slave 收到");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

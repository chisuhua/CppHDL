// 合规 b2 —— 复位（wrapper 根级 rst_n + build(...,rst_n) · AC9）
//
// m0 发起 mapped 写（AW 握手 ⇒ act=1/route=0，在途）；中途 rst_n=0 一拍复位 ⇒ 清 act/route/ptr/err；
// 释放后 m0 的新 mapped 写（→s1）正常路由到 s1（若 act 未清则会卡、若 route 残留则错路由到 s0）。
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
struct Map2 {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u}, {0x0000'1000ull, 0x0000'1000ull, 1u},
    };
};
using Desc = axi4::LiteWindowDesc<Map2, 2>;
using Eng = axi4::EngineMS<2, 2, 32, 4, 32, 4, Desc>;
class LiteIc2x2Rst : public ch::Component {
public:
    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"}; LMP m0{"m0_"}; LMP m1{"m1_"}; LSP s0{"s0_"}; LSP s1{"s1_"};)
    LiteIc2x2Rst(ch::Component *p = nullptr, const std::string &n = "lite_2x2_rst") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FMS a, b; FSS c, d;
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m0, a);
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s0, c);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s1, d);
        Desc desc{};
        std::array<FMS *, 2> ma = {&a, &b}; std::array<FSS *, 2> sa = {&c, &d};
        Eng::build(ma, sa, desc, ch::core::ch_bool(io().rst_n.impl()));
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m0, a);
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s0, c);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s1, d);
    }
};
int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<LiteIc2x2Rst> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
    sim.set_input_value(io.rst_n, 1u);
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
    quiet_m(io.m0); quiet_m(io.m1); quiet_s(io.s0); quiet_s(io.s1);

    // t1: m0 mapped 写到 s0（s0 ready ⇒ AW 握手 ⇒ act=1/route=0，在途）
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);
    sim.set_input_value(io.s0.awready, 1u); sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
    sim.tick(1);  // 在途（无 W）

    // t3: 中途复位 1 拍 ⇒ 清 act/route/ptr/err/grant_lat/locked
    sim.set_input_value(io.rst_n, 0u); sim.tick(1);
    sim.set_input_value(io.rst_n, 1u); sim.tick(1);

    // t4: 复位后 m0 新 mapped 写到 s1（→s1）；若 act 未清会卡、route 残留会错路由到 s0
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x1100u);
    sim.tick(1);
    ck(rp(io.s1.awvalid) == 1u, "复位后：新 mapped 写正确路由到 s1（act 已清、route 非残留）");
    ck(rp(io.s0.awvalid) == 0u, "复位后：未错路由到 s0（陈旧 route 已清）");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

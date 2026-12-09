// 映射面 b4 —— Lite PROT 透传（AC4 · Option X）
//
// m0 发 AW（awaddr→s0 · awprot=0x5 的第三位非零）⇒ s0 侧 MUST 看到 awprot=0x5（端到端：master 端口 → 内部 signals
// → 引擎按 effective grant 转发 → adapter slave_out）。同理 AR/arprot。
// 变异「adapter 丢弃（<<= 0）」⇒ s0.awprot=0 ⇒ 必红。golden crossbar 是 2 位 ⇒ differential 只比低 2 位（此处为 Lite 单测）。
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
class LiteIc2x2 : public ch::Component {
public:
    __io(LMP m0{"m0_"}; LMP m1{"m1_"}; LSP s0{"s0_"}; LSP s1{"s1_"};)
    LiteIc2x2(ch::Component *p = nullptr, const std::string &n = "lite_2x2") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FMS a, b; FSS c, d;
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m0, a);
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m1, b);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s0, c);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s1, d);
        Desc desc{};
        std::array<FMS *, 2> ma = {&a, &b}; std::array<FSS *, 2> sa = {&c, &d};
        Eng::build(ma, sa, desc);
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
    ch::ch_device<LiteIc2x2> dev;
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
    quiet_m(io.m0); quiet_m(io.m1); quiet_s(io.s0); quiet_s(io.s1);

    // AW: m0 → s0，awprot=0x5（第三位非零）⇒ s0.awprot MUST = 0x5
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u); sim.set_input_value(io.m0.awprot, 0x5u);
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 1u, "AW：s0.awvalid=1");
    ck(rp(io.s0.awprot) == 0x5u, "AW：s0.awprot=0x5（PROT 端到端透传，含第三位）");
    sim.set_input_value(io.m0.awvalid, 0u); sim.tick(1);

    // AR: m0 → s0，arprot=0x3 ⇒ s0.arprot MUST = 0x3
    sim.set_input_value(io.m0.arvalid, 1u); sim.set_input_value(io.m0.araddr, 0x0100u); sim.set_input_value(io.m0.arprot, 0x3u);
    sim.tick(1);
    ck(rp(io.s0.arvalid) == 1u, "AR：s0.arvalid=1");
    ck(rp(io.s0.arprot) == 0x3u, "AR：s0.arprot=0x3（PROT 透传）");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

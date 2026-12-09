// 映射面 b2 —— B2 空闲响应载荷回零（AC2）
//
// act=0（无在途）时，master 侧 bresp/rdata/rresp MUST 为 0 —— 否则镜像某从设备的当前值（响应串线）。
// 判别：引擎空闲（无 AW/AR），从口驱动**非零** bresp/rdata/rresp ⇒ master 侧仍须 0。
// 变异「去响应门控」⇒ master 镜像 s0 的非零载荷 ⇒ 必红。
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
    quiet_m(io.m0); quiet_m(io.m1);
    // 从口全部 ready 且驱动**非零**载荷（若引擎回零正确，master 侧仍须 0）
    for (auto *s : {&io.s0, &io.s1}) {
        sim.set_input_value(s->awready, 0u); sim.set_input_value(s->wready, 0u);
        sim.set_input_value(s->bresp, 0x2u); sim.set_input_value(s->bvalid, 0u);  // bresp 非零（但 bvalid=0）
        sim.set_input_value(s->arready, 0u); sim.set_input_value(s->rdata, 0xDEADBEEFu);
        sim.set_input_value(s->rresp, 0x2u); sim.set_input_value(s->rvalid, 0u);
    }
    sim.tick(2);  // 空闲（无在途）
    ck(rp(io.m0.bresp) == 0u, "空闲 m0.bresp=0（不镜像 s0 的非零 bresp）");
    ck(rp(io.m0.rdata) == 0u, "空闲 m0.rdata=0（不镜像 s0 的 0xDEADBEEF）");
    ck(rp(io.m0.rresp) == 0u, "空闲 m0.rresp=0（不镜像 s0 的非零 rresp）");
    ck(rp(io.m1.bresp) == 0u && rp(io.m1.rdata) == 0u, "空闲 m1.bresp/rdata=0");
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

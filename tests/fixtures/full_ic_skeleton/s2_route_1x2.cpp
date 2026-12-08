// P3 切片 S2 验证 —— 1 master × 2 slave 地址路由（ADR-087 P3）
// 地址落 window0 ⇒ 只 slave0 收到；落 window1 ⇒ 只 slave1 收到；未映射 ⇒ 都不收到。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s2.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;
using Desc = axi4::FullWindowDesc<2>;

class Ic12 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; SPorts s0{"s0_"}; SPorts s1{"s1_"};)
    Ic12(ch::Component *p = nullptr, const std::string &n = "ic_1x2")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        Desc desc{{axi4::AxiAddrWindow{0x0000, 0x1000},   // window0
                   axi4::AxiAddrWindow{0x1000, 0x1000}}};  // window1
        axi4::Route1x2<32, 2, 64, 8, Desc>::build(io().m0, io().s0, io().s1, desc);
    }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic12> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rv = [&](ch::core::lnodeimpl *ln) {
        auto it = sim.data_map().find(ln->id());
        return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second);
    };
    // slave 侧默认
    for (auto *sp : {&io.s0, &io.s1}) {
        sim.set_input_value(sp->awready, 0u); sim.set_input_value(sp->wready, 0u);
        sim.set_input_value(sp->bid, 0u); sim.set_input_value(sp->bresp, 0u); sim.set_input_value(sp->bvalid, 0u);
        sim.set_input_value(sp->arready, 0u); sim.set_input_value(sp->rdata, 0u);
        sim.set_input_value(sp->rid, 0u); sim.set_input_value(sp->rresp, 0u);
        sim.set_input_value(sp->rlast, 0u); sim.set_input_value(sp->rvalid, 0u);
    }
    sim.set_input_value(io.m0.bready, 1u); sim.set_input_value(io.m0.rready, 1u);
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.m0.arvalid, 0u);

    // ── 1. 地址落 window0 (0x0100) ⇒ 只 slave0 ──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, 0x0100u);
    sim.set_input_value(io.m0.awid, 1u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 1u, "AW@0x0100: s0.awvalid==1");
    ck(rv(io.s1.awvalid.impl()) == 0u, "AW@0x0100: s1.awvalid==0（未错路由）");
    ck(rv(io.s0.awaddr.impl()) == 0x0100u, "AW@0x0100: s0.awaddr==0x100");

    // ── 2. 地址落 window1 (0x1A00) ⇒ 只 slave1 ──
    sim.set_input_value(io.m0.awaddr, 0x1A00u);
    sim.set_input_value(io.m0.awid, 2u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 0u, "AW@0x1A00: s0.awvalid==0");
    ck(rv(io.s1.awvalid.impl()) == 1u, "AW@0x1A00: s1.awvalid==1");
    ck(rv(io.s1.awaddr.impl()) == 0x1A00u, "AW@0x1A00: s1.awaddr==0x1A00");
    ck(rv(io.s1.awid.impl()) == 2u, "AW@0x1A00: s1.awid==2");

    // ── 3. 未映射 (0x5000) ⇒ 都不收到 ──
    sim.set_input_value(io.m0.awaddr, 0x5000u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 0u, "AW@0x5000(未映射): s0.awvalid==0");
    ck(rv(io.s1.awvalid.impl()) == 0u, "AW@0x5000(未映射): s1.awvalid==0");

    // ── 4. awready 反查：window1 + s1.awready=1 ⇒ m0.awready=1 ──
    sim.set_input_value(io.m0.awaddr, 0x1800u);  // window1
    sim.set_input_value(io.s1.awready, 1u);      // 只 s1 就绪
    sim.tick(1);
    ck(rv(io.m0.awready.impl()) == 1u, "awready 反查: window1+s1.ready ⇒ m0.awready==1");
    sim.set_input_value(io.s0.awready, 1u);
    sim.set_input_value(io.m0.awaddr, 0x0800u);  // window0
    sim.tick(1);
    ck(rv(io.m0.awready.impl()) == 1u, "awready 反查: window0+s0.ready ⇒ m0.awready==1");

    // ── 5. B 反查：window0 的 B 来自 s0 ──
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.awaddr, 0x0800u);  // window0
    sim.set_input_value(io.s0.bid, 1u); sim.set_input_value(io.s0.bresp, 0u); sim.set_input_value(io.s0.bvalid, 1u);
    sim.set_input_value(io.s1.bid, 3u); sim.set_input_value(io.s1.bvalid, 1u);  // s1 也拉高（应被忽略）
    sim.tick(1);
    ck(rv(io.m0.bvalid.impl()) == 1u, "B@window0: m0.bvalid==1");
    ck(rv(io.m0.bid.impl()) == 1u, "B@window0: m0.bid==1（来自 s0，非 s1 的 3）");
    ck(rv(io.s0.bready.impl()) == 1u, "B@window0: s0.bready==1");
    ck(rv(io.s1.bready.impl()) == 0u, "B@window0: s1.bready==0");

    // ── 6. AR 路由 + R 反查（window1）──
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.s1.bvalid, 0u);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.set_input_value(io.m0.araddr, 0x1F00u);  // window1
    sim.tick(1);
    ck(rv(io.s0.arvalid.impl()) == 0u, "AR@0x1F00: s0.arvalid==0");
    ck(rv(io.s1.arvalid.impl()) == 1u, "AR@0x1F00: s1.arvalid==1");
    sim.set_input_value(io.m0.arvalid, 0u);
    sim.set_input_value(io.s1.rdata, 0xCAFEBABEull); sim.set_input_value(io.s1.rid, 3u);
    sim.set_input_value(io.s1.rresp, 0u); sim.set_input_value(io.s1.rlast, 1u); sim.set_input_value(io.s1.rvalid, 1u);
    sim.tick(1);
    ck(rv(io.m0.rvalid.impl()) == 1u, "R@window1: m0.rvalid==1");
    ck(rv(io.m0.rdata.impl()) == 0xCAFEBABEull, "R@window1: m0.rdata 来自 s1");
    ck(rv(io.m0.rid.impl()) == 3u, "R@window1: m0.rid==3");
    ck(rv(io.m0.rlast.impl()) == 1u, "R@window1: m0.rlast==1");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

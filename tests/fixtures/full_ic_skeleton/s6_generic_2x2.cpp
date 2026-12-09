// P3 切片 S6 验证 —— M×S 通用引擎（2×2）：地址路由 + per-slave 仲裁 + 串行 + 读写独立
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s6.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;
struct FullMap2 {
    static constexpr axi4::AxiAddrWindow windows[2] = {{0x0000, 0x1000}, {0x1000, 0x1000}};
};
using Desc = axi4::FullWindowDesc<FullMap2>;
using Eng = axi4::EngineMS<2, 2, 32, 2, 64, 8, Desc>;

class Ic22 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; SPorts s0{"s0_"}; SPorts s1{"s1_"};)
    Ic22(ch::Component *p = nullptr, const std::string &n = "ic_2x2") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        Desc desc{};
        std::array<Ports *, 2> ms = {&io().m0, &io().m1};
        std::array<SPorts *, 2> ss = {&io().s0, &io().s1};
        Eng::build(ms, ss, desc);
    }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic22> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rv = [&](ch::core::lnodeimpl *ln) {
        auto it = sim.data_map().find(ln->id());
        return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second);
    };
    for (auto *mp : {&io.m0, &io.m1}) {
        sim.set_input_value(mp->awvalid, 0u); sim.set_input_value(mp->awaddr, 0u); sim.set_input_value(mp->awid, 0u);
        sim.set_input_value(mp->awlen, 0u); sim.set_input_value(mp->awsize, 0u); sim.set_input_value(mp->awburst, 0u);
        sim.set_input_value(mp->wvalid, 0u); sim.set_input_value(mp->wdata, 0u); sim.set_input_value(mp->wid, 0u);
        sim.set_input_value(mp->wstrb, 0u); sim.set_input_value(mp->wlast, 0u); sim.set_input_value(mp->bready, 0u);
        sim.set_input_value(mp->arvalid, 0u); sim.set_input_value(mp->araddr, 0u); sim.set_input_value(mp->arid, 0u);
        sim.set_input_value(mp->arlen, 0u); sim.set_input_value(mp->arsize, 0u); sim.set_input_value(mp->arburst, 0u);
        sim.set_input_value(mp->rready, 0u);
    }
    for (auto *sp : {&io.s0, &io.s1}) {
        sim.set_input_value(sp->awready, 0u); sim.set_input_value(sp->wready, 0u);
        sim.set_input_value(sp->bvalid, 0u); sim.set_input_value(sp->bid, 0u); sim.set_input_value(sp->bresp, 0u);
        sim.set_input_value(sp->arready, 0u); sim.set_input_value(sp->rvalid, 0u);
        sim.set_input_value(sp->rdata, 0u); sim.set_input_value(sp->rid, 0u);
        sim.set_input_value(sp->rresp, 0u); sim.set_input_value(sp->rlast, 0u);
    }

    // ── 1. m0 AW 落 window0 ⇒ 只 s0；m1 AW 落 window1 ⇒ 只 s1（异 slave 并发）──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u); sim.set_input_value(io.m0.awid, 1u);
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x1A00u); sim.set_input_value(io.m1.awid, 2u);
    sim.tick(1);  // 不握手（awready=0）观测组合
    ck(rv(io.s0.awvalid.impl()) == 1u && rv(io.s0.awaddr.impl()) == 0x0100u, "路由: m0→s0 (0x100)");
    ck(rv(io.s1.awvalid.impl()) == 1u && rv(io.s1.awaddr.impl()) == 0x1A00u, "路由: m1→s1 (0x1A00)");

    // ── 2. 只 m0 发 AW 到 s0 并握手（act0=1, route0=s0）；m1 不发 ──
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.m1.awvalid, 0u);
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);
    sim.set_input_value(io.s0.awready, 1u); sim.set_input_value(io.s1.awready, 0u);
    sim.tick(1);  // m0 AW 握手 ⇒ act0
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);

    // ── 3. per-slave 串行：s0 忙（act0）⇒ m1 发 s0 地址不被转发；但发 s1 地址可 ──
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x0200u);  // window0 (s0)
    sim.set_input_value(io.s0.awready, 0u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 0u, "per-slave 串行: s0 忙 ⇒ m1 到 s0 的 AW 不被转发");
    // m1 改发 s1 地址（s1 空闲；m1 自己未在途）
    sim.set_input_value(io.m1.awaddr, 0x1C00u);  // window1
    sim.set_input_value(io.s1.awready, 0u);       // 不握手观测转发
    sim.tick(1);
    ck(rv(io.s1.awvalid.impl()) == 1u && rv(io.s1.awaddr.impl()) == 0x1C00u, "per-slave 串行: s0 忙但 m1 发 s1 仍可");

    // ── 4. 读方向独立 + 路由 ──
    sim.set_input_value(io.m1.arvalid, 1u); sim.set_input_value(io.m1.araddr, 0x1D00u); sim.set_input_value(io.m1.arid, 2u);
    sim.set_input_value(io.m1.awvalid, 0u);
    sim.tick(1);
    ck(rv(io.s1.arvalid.impl()) == 1u && rv(io.s1.araddr.impl()) == 0x1D00u, "读路由: m1→s1 (0x1D00)");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

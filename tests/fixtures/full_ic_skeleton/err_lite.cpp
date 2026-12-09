// 合规 b1 —— ERR/DECERR 未映射自应答（Lite 2×2 · 单拍）
//
// 未映射地址（0x8000 不在 Map2 两窗口内）⇒ 互连自应答：
//   写：AW 被接受 + W 收 1 拍（Lite len=0）+ bvalid=1/bresp=DECERR(3)，保持到 bready；
//   读：AR 被接受 + 1 拍 rresp=DECERR(3)/rdata=0。
// 判据：全程真实 slave（s0/s1）MUST 看不到该访问。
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
        sim.set_input_value(m.bready, 0u);
        sim.set_input_value(m.arvalid, 0u); sim.set_input_value(m.araddr, 0u); sim.set_input_value(m.arprot, 0u);
        sim.set_input_value(m.rready, 0u);
    };
    auto quiet_s = [&](auto &s) {
        sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
        sim.set_input_value(s.bresp, 0u); sim.set_input_value(s.bvalid, 0u);
        sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, 0u);
        sim.set_input_value(s.rresp, 0u); sim.set_input_value(s.rvalid, 0u);
    };
    quiet_m(io.m0); quiet_m(io.m1); quiet_s(io.s0); quiet_s(io.s1);

    // ── ERR 写：m0 写未映射 0x8000 ──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x8000u);
    sim.set_input_value(io.m0.wvalid, 1u); sim.set_input_value(io.m0.wdata, 0x1111u); sim.set_input_value(io.m0.wstrb, 0xFu);
    sim.tick(1);  // AW 接受（err_aw ⇒ awready=1，ew_act=1）
    ck(rp(io.s0.awvalid) == 0u && rp(io.s1.awvalid) == 0u, "ERR 写：真实 slave 均未收到 AW");
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.tick(1);  // W 收（ew_wr=1 → W fire，Lite len=0 ⇒ 立即末拍 ⇒ bpend）
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.tick(1);  // bpend ⇒ bvalid
    ck(rp(io.m0.bvalid) == 1u, "ERR 写：m0.bvalid=1（自应答）");
    ck(rp(io.m0.bresp) == 3u, "ERR 写：m0.bresp=DECERR(3)");
    sim.set_input_value(io.m0.bready, 1u); sim.tick(1);  // B 消费
    ck(rp(io.s0.bvalid) == 0u, "ERR 写：未触及真实 slave 的 B");

    // ── ERR 读：m0 读未映射 0x8000 ──
    sim.set_input_value(io.m0.bready, 0u);
    sim.set_input_value(io.m0.rready, 0u);  // 不消费 ⇒ R 拍可观测
    sim.set_input_value(io.m0.arvalid, 1u); sim.set_input_value(io.m0.araddr, 0x8000u);
    sim.tick(1);  // AR 接受（er_ar ⇒ arready=1，er_act=1）
    ck(rp(io.s0.arvalid) == 0u && rp(io.s1.arvalid) == 0u, "ERR 读：真实 slave 均未收到 AR");
    sim.set_input_value(io.m0.arvalid, 0u);
    sim.tick(1);  // R 流（er_act ⇒ rvalid=1, rresp=3, rdata=0；rready=0 保持）
    ck(rp(io.m0.rvalid) == 1u, "ERR 读：m0.rvalid=1（自应答）");
    ck(rp(io.m0.rresp) == 3u, "ERR 读：m0.rresp=DECERR(3)");
    ck(rp(io.m0.rdata) == 0u, "ERR 读：m0.rdata=0");
    sim.set_input_value(io.m0.rready, 1u); sim.tick(1);  // 消费

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

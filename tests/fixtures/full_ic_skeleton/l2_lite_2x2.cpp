// P4 切片 L2 —— 2×2 Lite（多 master + AxiLiteMapWindow.target 路由）
// 验：m0/m1 各自 AR/AW 按 target 路由到 s0/s1；per-slave 串行；读写独立。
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

// 2 个真实窗口 + ERR（target 字段）
struct Map2 {
    static constexpr axi4::AxiLiteMapWindow windows[3] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u},
        {0x0000'1000ull, 0x0000'1000ull, 1u},
        {0x0000'2000ull, 0x0000'1000ull, axi4::kErr},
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

    // ── 1. m0 写 window0 (0x0100) ⇒ 只 s0 ──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 1u && rp(io.s0.awaddr) == 0x0100u, "m0→window0: s0.awvalid=1 awaddr=0x100");
    ck(rp(io.s1.awvalid) == 0u, "m0→window0: s1.awvalid=0（未错路由）");

    // ── 2. m1 写 window1 (0x1100) ⇒ 只 s1（异 slave 并发：m0 在 s0 在途也不挡 m1）──
    sim.set_input_value(io.s0.awready, 1u); sim.tick(1);  // m0 AW 握手 s0
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x1100u);
    sim.tick(1);
    ck(rp(io.s1.awvalid) == 1u && rp(io.s1.awaddr) == 0x1100u, "m1→window1: s1.awvalid=1 awaddr=0x1100（s0 忙不挡）");
    sim.set_input_value(io.m1.awvalid, 0u); sim.tick(1);  // 释放 m1 锁（deassert ⇒ 引擎解锁）

    // ── 3. per-slave 串行：s0 忙（m0 在途）⇒ m1 发 s0 地址不被转发 ──
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x0200u);  // window0 ⇒ s0（但 s0 忙）
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 0u, "per-slave 串行: s0 忙 ⇒ m1→s0 不转发");
    sim.set_input_value(io.m1.awvalid, 0u); sim.tick(1);  // 释放

    // ── 4. 未映射/ERR (0x2500) ⇒ 都不转发 ──
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x2500u);  // ERR 窗口
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 0u && rp(io.s1.awvalid) == 0u, "ERR 窗口: s0/s1 都不转发");
    sim.set_input_value(io.m1.awvalid, 0u); sim.tick(1);  // 释放

    // ── 5. 读路由独立：m0 读 window0 ⇒ s0（写方向状态不影响读）──
    sim.set_input_value(io.m1.awvalid, 0u);
    sim.set_input_value(io.m0.arvalid, 1u); sim.set_input_value(io.m0.araddr, 0x0300u);
    sim.tick(1);
    ck(rp(io.s0.arvalid) == 1u && rp(io.s0.araddr) == 0x0300u, "读路由: m0→window0 s0.arvalid=1");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

// P4/映射面 b1 —— B1 live-until-locked 判别性用例（AC1）
//
// 判别刺激（ADR-087 V18）：初值 last_grant=0 · m0→s0 · s0.awready=0(stall) · m1 随后请求**同一** s0，
// 且 m0/m1 的 awaddr 不同（否则从口看不到 payload 变化 ⇒ 变异恒绿）。
// 期望：s0 继续看到 **m0**（首拍锁存），awaddr = m0 的 0x100（不是 m1 的 0x200）。
// 变异「全程 live_grant」：last_grant=0 ⇒ 从 m1 起扫 ⇒ 两 master 都请求 s0 时 live 选 m1 ⇒ s0.awaddr=0x200 ⇒ 必红。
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
        {0x0000'0000ull, 0x0000'1000ull, 0u},
        {0x0000'1000ull, 0x0000'1000ull, 1u},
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

    // tick0：m0 → s0（0x100），s0 不 ready（stall ⇒ 锁 m0）
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 1u && rp(io.s0.awaddr) == 0x0100u, "首拍：s0 看到 m0 (awaddr=0x100)");
    ck(rp(io.s1.awvalid) == 0u, "首拍：s1 未错路由");

    // tick1：m1 加入请求**同一** s0（0x200），m0 仍保持。锁应保持不变（仍 m0）
    sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x0200u);
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 1u, "m1 加入：s0.awvalid 仍 1");
    ck(rp(io.s0.awaddr) == 0x0100u, "live-until-locked：s0 仍选 m0 (awaddr=0x100)，不随 m1 切换");
    ck(rp(io.s0.awaddr) != 0x0200u, "判别力：s0 未泄漏 m1 的 0x200（全 live 变异会变 0x200 ⇒ 必红）");

    // tick2：s0 就绪 ⇒ 接受锁存的 m0（握手同拍不可 post-tick 观测；此处只验「锁未误释放给 m1」的稳态）
    sim.set_input_value(io.s0.awready, 1u); sim.tick(1);
    ck(rp(io.m1.awready) == 0u, "接受：m1.awready=0（从未抢到 s0；锁存 master = m0）");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

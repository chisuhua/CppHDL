// P4 切片 V1b″ —— Lite 反向判据（improvement §3 · 可判定部分）
//
// ① 一读一写到同一 slave 可并存（对齐 spec.md:161-165）
// ② 两 master 各指不同 slave ⇒ 互不阻塞（对齐 spec.md:368-369；ADR 残留⑭ 的反向判据）
//
// ⚠️ 观测纪律：本引擎含 act 状态机 ⇒ 握手(tick posedge)后 act 置 ⇒ tick 后组合即反映 busy。
//    故用 **slave.awready=0（不握手）** 观测「转发可见性」，指针/act 不变。
//
// ⚠️ V1b / V1b′（争用轮转 + 反固定优先）在 **EngineMS 层** 需完整事务（AW→W→B 推进指针）才能测；
//    命令平面层的轮转已由 **S3**（s3_arb_2x1，m0wins=3/m1wins=3/switches=5）验证。见 tasks.md 登记。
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

using Sim = ch::Simulator;
uint64_t rp(Sim &sim, auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); }
int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }

void init_all(Sim &s, LiteIc2x2::io_type &io) {
    for (auto *m : {&io.m0, &io.m1}) {
        s.set_input_value(m->awvalid,0u); s.set_input_value(m->awaddr,0u); s.set_input_value(m->awprot,0u);
        s.set_input_value(m->wvalid,0u); s.set_input_value(m->wdata,0u); s.set_input_value(m->wstrb,0u);
        s.set_input_value(m->bready,1u);
        s.set_input_value(m->arvalid,0u); s.set_input_value(m->araddr,0u); s.set_input_value(m->arprot,0u);
        s.set_input_value(m->rready,1u);
    }
    for (auto *sp : {&io.s0, &io.s1}) {
        s.set_input_value(sp->awready,0u); s.set_input_value(sp->wready,0u);
        s.set_input_value(sp->bresp,0u); s.set_input_value(sp->bvalid,0u);
        s.set_input_value(sp->arready,0u); s.set_input_value(sp->rdata,0u);
        s.set_input_value(sp->rresp,0u); s.set_input_value(sp->rvalid,0u);
    }
}
}  // namespace

int main() {
    // ═══ V1b″①: 一读一写到同一 slave 可并存 ═══
    {
        ch::ch_device<LiteIc2x2> dev;
        Sim sim(dev.context());
        auto &io = dev.instance().io();
        init_all(sim, io);
        // m0 写 s0 在途（AW 握手，s0.awready=1 ⇒ act0 置，写方向忙）
        sim.set_input_value(io.s0.awready, 1u);
        sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);
        sim.tick(1);  // m0 AW 握手 s0 ⇒ 写方向在途
        sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
        // m1 读 s0（AR）—— 读方向独立，即便 s0 写方向在途也应被转发
        sim.set_input_value(io.m1.arvalid, 1u); sim.set_input_value(io.m1.araddr, 0x0100u);
        sim.tick(1);
        ck(rp(sim, io.s0.arvalid) == 1u, "V1b″①: 一读一写到同一 slave 可并存（m0 写忙，m1 读 s0.arvalid=1）");
    }

    // ═══ V1b″②: 两 master 各指不同 slave ⇒ 互不阻塞（异 slave 并发）═══
    {
        ch::ch_device<LiteIc2x2> dev;
        Sim sim(dev.context());
        auto &io = dev.instance().io();
        init_all(sim, io);
        // m0 写 s0 在途（AW 握手）
        sim.set_input_value(io.s0.awready, 1u);
        sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x0100u);  // →s0
        sim.tick(1);  // m0 AW 握手 s0 ⇒ s0 忙
        sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
        // m1 写 s1（不同 slave，s1 空；不握手观测转发）
        sim.set_input_value(io.m1.awvalid, 1u); sim.set_input_value(io.m1.awaddr, 0x1100u);  // →s1
        sim.set_input_value(io.s1.awready, 0u);
        sim.tick(1);
        ck(rp(sim, io.s1.awvalid) == 1u && rp(sim, io.s1.awaddr) == 0x1100u,
           "V1b″②: s0 忙时 m1 指 s1 互不阻塞（s1.awvalid=1, awaddr=0x1100）");
        ck(rp(sim, io.s0.awvalid) == 0u, "V1b″②: 未错路由（s0.awvalid=0）");
    }

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

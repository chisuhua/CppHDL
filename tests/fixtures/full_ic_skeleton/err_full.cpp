// 合规 b1 —— ERR/DECERR Full 多拍（AW/W len≥1 + AR/R len≥1）
//
// 未映射 0x8000（Map 仅 0..0x1000 映射）：写 2 拍 W（awlen=1）收满后才 bvalid=DECERR + bid=awid；
// 读 2 拍 R（arlen=1）rresp=DECERR、rdata=0、末拍 rlast=1。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_s6.h"
#include <array>
#include <cstdio>
#include <cstdint>

namespace {
using MP = axi4::FullMasterPorts<32, 4, 32, 4>;
using SP = axi4::FullSlavePorts<32, 4, 32, 4>;
struct FullMap1 { static constexpr axi4::AxiAddrWindow windows[1] = {{0x0000'0000ull, 0x0000'1000ull}}; };
using Desc = axi4::FullWindowDesc<FullMap1>;
using Eng = axi4::EngineMS<1, 1, 32, 4, 32, 4, Desc>;
class FullIc1x1 : public ch::Component {
public:
    __io(MP m0{"m0_"}; SP s0{"s0_"};)
    FullIc1x1(ch::Component *p = nullptr, const std::string &n = "full_1x1") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        Desc desc{};
        std::array<MP *, 1> ms = {&io().m0}; std::array<SP *, 1> ss = {&io().s0};
        Eng::build(ms, ss, desc);
    }
};
int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<FullIc1x1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
    // 输入默认：slave 全不 ready、master 全静默
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.m0.wvalid, 0u); sim.set_input_value(io.m0.arvalid, 0u);
    sim.set_input_value(io.m0.bready, 0u); sim.set_input_value(io.m0.rready, 0u);
    sim.set_input_value(io.s0.awready, 0u); sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.s0.rvalid, 0u);

    // ── ERR 写 2 拍（awlen=1, awid=5）──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x8000u);
    sim.set_input_value(io.m0.awlen, 1u); sim.set_input_value(io.m0.awid, 5u);
    sim.set_input_value(io.m0.awsize, 2u); sim.set_input_value(io.m0.awburst, 1u);
    sim.tick(1);  // AW 接受
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wvalid, 1u); sim.set_input_value(io.m0.wdata, 0xA1u);
    sim.set_input_value(io.m0.wstrb, 0xFu); sim.set_input_value(io.m0.wlast, 0u);
    sim.tick(1);  // W beat1
    sim.set_input_value(io.m0.wdata, 0xA2u); sim.set_input_value(io.m0.wlast, 1u);
    sim.tick(1);  // W beat2（末拍）⇒ bpend
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.tick(1);  // bvalid
    ck(rp(io.m0.bvalid) == 1u, "ERR 写：收满 2 拍 W 后 m0.bvalid=1");
    ck(rp(io.m0.bresp) == 3u, "ERR 写：bresp=DECERR(3)");
    ck(rp(io.m0.bid) == 5u, "ERR 写：bid 回显 awid=5");
    sim.set_input_value(io.m0.bready, 1u); sim.tick(1); sim.set_input_value(io.m0.bready, 0u);

    // ── ERR 读 2 拍（arlen=1, arid=7）──
    sim.set_input_value(io.m0.arvalid, 1u); sim.set_input_value(io.m0.araddr, 0x8000u);
    sim.set_input_value(io.m0.arlen, 1u); sim.set_input_value(io.m0.arid, 7u);
    sim.set_input_value(io.m0.arsize, 2u); sim.set_input_value(io.m0.arburst, 1u);
    sim.tick(1);  // AR 接受
    sim.set_input_value(io.m0.arvalid, 0u);
    sim.tick(1);  // R beat1 呈现（rready=0）
    ck(rp(io.m0.rvalid) == 1u && rp(io.m0.rresp) == 3u && rp(io.m0.rdata) == 0u, "ERR 读：beat1 rvalid=1/rresp=3/rdata=0");
    ck(rp(io.m0.rlast) == 0u, "ERR 读：beat1 rlast=0（非末拍）");
    sim.set_input_value(io.m0.rready, 1u); sim.tick(1); sim.set_input_value(io.m0.rready, 0u);  // 消费 beat1（rem→0）
    ck(rp(io.m0.rvalid) == 1u, "ERR 读：beat2 rvalid=1");
    ck(rp(io.m0.rlast) == 1u, "ERR 读：末拍 rlast=1");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

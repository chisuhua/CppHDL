// P4 切片 L1 —— 1×1 Lite 回填（adapter + EngineMS 对 Lite 单拍）
// 验：Lite 写（AW→W→B）+ 读（AR→R）事务经 adapter→Full 引擎→slave 正确。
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
struct FullMap1 {
    static constexpr axi4::AxiAddrWindow windows[1] = {{0x0000'0000ull, 0x8000'0000ull}};
};
using Desc = axi4::FullWindowDesc<FullMap1>;
using Eng = axi4::EngineMS<1, 1, 32, 4, 32, 4, Desc>;

class LiteIc1x1 : public ch::Component {
public:
    __io(LMP m0{"m0_"}; LSP s0{"s0_"};)
    LiteIc1x1(ch::Component *p = nullptr, const std::string &n = "lite_1x1") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FMS ms; FSS ss;
        // 输入侧（build 前）
        axi4::LiteAdapter<32, 4, 32, 4>::master_in(io().m0, ms);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_in(io().s0, ss);
        Desc desc{};
        std::array<FMS *, 1> ma = {&ms}; std::array<FSS *, 1> sa = {&ss};
        Eng::build(ma, sa, desc);
        // 输出侧（build 后）
        axi4::LiteAdapter<32, 4, 32, 4>::master_out(io().m0, ms);
        axi4::LiteAdapter<32, 4, 32, 4>::slave_out(io().s0, ss);
    }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<LiteIc1x1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
    // 默认
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.m0.awaddr, 0u); sim.set_input_value(io.m0.awprot, 0u);
    sim.set_input_value(io.m0.wvalid, 0u); sim.set_input_value(io.m0.wdata, 0u); sim.set_input_value(io.m0.wstrb, 0u);
    sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.m0.arvalid, 0u); sim.set_input_value(io.m0.araddr, 0u); sim.set_input_value(io.m0.arprot, 0u);
    sim.set_input_value(io.m0.rready, 1u);
    sim.set_input_value(io.s0.awready, 0u); sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bresp, 0u); sim.set_input_value(io.s0.bvalid, 0u);
    sim.set_input_value(io.s0.arready, 0u); sim.set_input_value(io.s0.rdata, 0u); sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rvalid, 0u);

    // ── 写：AW 转发（不握手观测）──
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x100u);
    sim.tick(1);
    ck(rp(io.s0.awvalid) == 1u && rp(io.s0.awaddr) == 0x100u, "Lite AW: s0.awvalid=1, awaddr=0x100");
    // AW 握手
    sim.set_input_value(io.s0.awready, 1u); sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
    // W（Lite 单拍）
    sim.set_input_value(io.m0.wvalid, 1u); sim.set_input_value(io.m0.wdata, 0xDEADBEEFu); sim.set_input_value(io.m0.wstrb, 0xFu);
    sim.set_input_value(io.s0.wready, 0u); sim.tick(1);
    ck(rp(io.s0.wvalid) == 1u && rp(io.s0.wdata) == 0xDEADBEEFu && rp(io.s0.wstrb) == 0xFu, "Lite W: s0.wvalid=1, wdata/wstrb 正确");
    sim.set_input_value(io.s0.wready, 1u); sim.tick(1);
    sim.set_input_value(io.m0.wvalid, 0u); sim.set_input_value(io.s0.wready, 0u);
    // B（不握手观测）
    sim.set_input_value(io.s0.bresp, 0u); sim.set_input_value(io.s0.bvalid, 1u); sim.set_input_value(io.m0.bready, 0u);
    sim.tick(1);
    ck(rp(io.m0.bvalid) == 1u, "Lite B: m0.bvalid=1");

    // ── 读：AR 转发 + R ──
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.m0.arvalid, 1u); sim.set_input_value(io.m0.araddr, 0x200u);
    sim.tick(1);
    ck(rp(io.s0.arvalid) == 1u && rp(io.s0.araddr) == 0x200u, "Lite AR: s0.arvalid=1, araddr=0x200");
    sim.set_input_value(io.s0.arready, 1u); sim.tick(1);
    sim.set_input_value(io.m0.arvalid, 0u); sim.set_input_value(io.s0.arready, 0u);
    sim.set_input_value(io.s0.rdata, 0xCAFEBABEu); sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rvalid, 1u);
    sim.set_input_value(io.m0.rready, 0u); sim.tick(1);
    ck(rp(io.m0.rvalid) == 1u && rp(io.m0.rdata) == 0xCAFEBABEu, "Lite R: m0.rvalid=1, rdata 正确");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

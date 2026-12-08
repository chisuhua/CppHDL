// Spike B —— 端口结构体（struct of ch_in/ch_out）能否成为真实顶层端口 + 多实例不串扰
// （复现 ADR-087 D3 / Spike B）
//
// 假设：把真端口装进可复用结构体、构造时给名字前缀、放进 __io，即可"每协议只写一次端口面"，
// 端口照常进 Verilog 顶层，且多实例互不串扰。
//
// 复用 tests/fixtures/struct_ports/ 的 LiteMasterPorts 形态（-I 见 README）。
// 不进构建；解释器后端。

#include "struct_port_dut.h"  // tests/fixtures/struct_ports/struct_port_dut.h
#include "device.h"
#include "core/context.h"
#include "simulator.h"
#include <cstdio>
#include <iostream>
#include <sstream>

namespace {
int g_fail = 0;
void check(bool ok, const char *what) {
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}
uint64_t rd(ch::Simulator &sim, ch::core::lnodeimpl *ln) {
    auto it = sim.data_map().find(ln->id());
    return it == sim.data_map().end() ? UINT64_MAX : static_cast<uint64_t>(it->second);
}
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::printf("Spike B: struct-of-ports as top-level IO + no cross-instance crosstalk\n");
    std::printf("==================================================================\n");
    {
        ch::ch_device<StructPortDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();

        // 两实例喂不同数据
        sim.set_input_value(io.m0.wdata, 0x11u);
        sim.set_input_value(io.m1.wdata, 0x22u);
        sim.set_input_value(io.m0.awvalid, 1u);
        sim.set_input_value(io.m1.awvalid, 0u);
        sim.set_input_value(io.m0.wvalid, 1u);
        sim.set_input_value(io.m1.wvalid, 0u);
        sim.tick(1);

        // 数据面透传（struct_port_dut: rdata = wdata）且不串扰
        check(rd(sim, io.m0.rdata.impl()) == 0x11u, "B1 m0.rdata == 0x11（透传）");
        check(rd(sim, io.m1.rdata.impl()) == 0x22u, "B2 m1.rdata == 0x22（不串扰）");
        // 握手回环（awready = awvalid）：m0=1, m1=0
        check(rd(sim, io.m0.awready.impl()) == 1u, "B3 m0.awready == 1（= m0.awvalid）");
        check(rd(sim, io.m1.awready.impl()) == 0u, "B4 m1.awready == 0（= m1.awvalid）");
    }
    std::cout.rdbuf(old);
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

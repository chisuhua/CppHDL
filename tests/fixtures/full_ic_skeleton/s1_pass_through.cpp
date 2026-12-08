// P3 切片 S1 验证 —— 1 master × 1 slave 五平面直通（ADR-087 P3）
// 不进构建；手工编译。跑真实事务：AW 握手 → W beat → B 响应 → AR → R beat。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s1.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;

class Ic11 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; SPorts s0{"s0_"};)
    Ic11(ch::Component *p = nullptr, const std::string &n = "ic_1x1")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        axi4::PassThrough11<32, 2, 64, 8>::build(io().m0, io().s0);
    }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic11> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rv = [&](ch::core::lnodeimpl *ln) {
        auto it = sim.data_map().find(ln->id());
        return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second);
    };

    // 初始：slave 侧全部就绪/无响应；master 侧无请求
    sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bid, 0u); sim.set_input_value(io.s0.bresp, 0u); sim.set_input_value(io.s0.bvalid, 0u);
    sim.set_input_value(io.s0.arready, 0u);
    sim.set_input_value(io.s0.rdata, 0u); sim.set_input_value(io.s0.rid, 0u);
    sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rlast, 0u); sim.set_input_value(io.s0.rvalid, 0u);
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.m0.bready, 1u);  // master 总是收 B
    sim.set_input_value(io.m0.arvalid, 0u); sim.set_input_value(io.m0.rready, 1u);

    // ── 1. AW 直通：master 发 AW ⇒ slave 收到同样的字段 ──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, 0x1234u);
    sim.set_input_value(io.m0.awid, 2u);
    sim.set_input_value(io.m0.awlen, 3u);
    sim.set_input_value(io.m0.awsize, 2u);
    sim.set_input_value(io.m0.awburst, 1u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 1u, "AW: s0.awvalid == m0.awvalid(1)");
    ck(rv(io.s0.awaddr.impl()) == 0x1234u, "AW: s0.awaddr == 0x1234");
    ck(rv(io.s0.awid.impl()) == 2u, "AW: s0.awid == 2");
    ck(rv(io.s0.awlen.impl()) == 3u, "AW: s0.awlen == 3");
    ck(rv(io.s0.awsize.impl()) == 2u, "AW: s0.awsize == 2");
    ck(rv(io.s0.awburst.impl()) == 1u, "AW: s0.awburst == 1");
    // awready 反向
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);
    ck(rv(io.m0.awready.impl()) == 1u, "AW: m0.awready == s0.awready(1)");

    // ── 2. W 直通（多 beat）──
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wvalid, 1u);
    sim.set_input_value(io.m0.wdata, 0xDEADBEEFCAFEF00Dull);
    sim.set_input_value(io.m0.wid, 2u);
    sim.set_input_value(io.m0.wstrb, 0xFFu);
    sim.set_input_value(io.m0.wlast, 0u);
    sim.tick(1);
    ck(rv(io.s0.wvalid.impl()) == 1u, "W: s0.wvalid == 1");
    ck(rv(io.s0.wdata.impl()) == 0xDEADBEEFCAFEF00Dull, "W: s0.wdata == 0xDEADBEEFCAFEF00D");
    ck(rv(io.s0.wstrb.impl()) == 0xFFu, "W: s0.wstrb == 0xFF");
    ck(rv(io.s0.wlast.impl()) == 0u, "W: s0.wlast == 0（非末拍）");
    // 末拍
    sim.set_input_value(io.m0.wlast, 1u);
    sim.tick(1);
    ck(rv(io.s0.wlast.impl()) == 1u, "W: s0.wlast == 1（末拍）");

    // ── 3. B 反向直通 ──
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.s0.bid, 2u);
    sim.set_input_value(io.s0.bresp, 0u);
    sim.set_input_value(io.s0.bvalid, 1u);
    sim.tick(1);
    ck(rv(io.m0.bvalid.impl()) == 1u, "B: m0.bvalid == 1");
    ck(rv(io.m0.bid.impl()) == 2u, "B: m0.bid == 2（ID 回显）");
    ck(rv(io.m0.bresp.impl()) == 0u, "B: m0.bresp == OKAY");

    // ── 4. AR 直通 ──
    sim.set_input_value(io.s0.bvalid, 0u);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.set_input_value(io.m0.araddr, 0x5678u);
    sim.set_input_value(io.m0.arid, 1u);
    sim.set_input_value(io.m0.arlen, 1u);  // 2 beat
    sim.set_input_value(io.m0.arsize, 3u);
    sim.set_input_value(io.m0.arburst, 1u);
    sim.tick(1);
    ck(rv(io.s0.arvalid.impl()) == 1u, "AR: s0.arvalid == 1");
    ck(rv(io.s0.araddr.impl()) == 0x5678u, "AR: s0.araddr == 0x5678");
    ck(rv(io.s0.arlen.impl()) == 1u, "AR: s0.arlen == 1");

    // ── 5. R 反向多拍直通 ──
    sim.set_input_value(io.m0.arvalid, 0u);
    sim.set_input_value(io.s0.rdata, 0xAAAABBBBCCCCDDDDull);
    sim.set_input_value(io.s0.rid, 1u);
    sim.set_input_value(io.s0.rresp, 0u);
    sim.set_input_value(io.s0.rlast, 0u);
    sim.set_input_value(io.s0.rvalid, 1u);
    sim.tick(1);
    ck(rv(io.m0.rvalid.impl()) == 1u, "R: m0.rvalid == 1");
    ck(rv(io.m0.rdata.impl()) == 0xAAAABBBBCCCCDDDDull, "R: m0.rdata 直通");
    ck(rv(io.m0.rlast.impl()) == 0u, "R: m0.rlast == 0（非末拍）");
    sim.set_input_value(io.s0.rlast, 1u);
    sim.tick(1);
    ck(rv(io.m0.rlast.impl()) == 1u, "R: m0.rlast == 1（末拍）");
    ck(rv(io.s0.rready.impl()) == 1u, "R: s0.rready == m0.rready(1)");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

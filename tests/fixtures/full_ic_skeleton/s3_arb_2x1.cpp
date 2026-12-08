// P3 切片 S3 验证 —— 2 master × 1 slave 命令平面仲裁（ADR-087 P3）
// 验：单请求者获授权 / 争用下轮转交替 / awready 反查只给获授权者。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s3.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;

class Ic21 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; SPorts s0{"s0_"};)
    Ic21(ch::Component *p = nullptr, const std::string &n = "ic_2x1")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        axi4::Arb2x1<32, 2, 64, 8>::build(io().m0, io().m1, io().s0);
    }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic21> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto rv = [&](ch::core::lnodeimpl *ln) {
        auto it = sim.data_map().find(ln->id());
        return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second);
    };
    // 两 master 全 0 请求；slave 全就绪
    for (auto *mp : {&io.m0, &io.m1}) {
        sim.set_input_value(mp->awvalid, 0u); sim.set_input_value(mp->awaddr, 0u); sim.set_input_value(mp->awid, 0u);
        sim.set_input_value(mp->awlen, 0u); sim.set_input_value(mp->awsize, 0u); sim.set_input_value(mp->awburst, 0u);
        sim.set_input_value(mp->arvalid, 0u); sim.set_input_value(mp->araddr, 0u); sim.set_input_value(mp->arid, 0u);
        sim.set_input_value(mp->arlen, 0u); sim.set_input_value(mp->arsize, 0u); sim.set_input_value(mp->arburst, 0u);
    }
    sim.set_input_value(io.s0.awready, 1u); sim.set_input_value(io.s0.arready, 1u);

    // ── 1. m0 单独请求 ⇒ 只 m0 获授权 ──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, 0x100u);
    sim.set_input_value(io.m0.awid, 1u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 1u, "m0 单独: s0.awvalid==1");
    ck(rv(io.s0.awaddr.impl()) == 0x100u, "m0 单独: s0.awaddr==m0(0x100)");
    ck(rv(io.m0.awready.impl()) == 1u, "m0 单独: m0.awready==1");
    ck(rv(io.m1.awready.impl()) == 0u, "m0 单独: m1.awready==0");

    // ── 2. 撤 m0，m1 单独 ⇒ 只 m1 获授权 ──
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m1.awvalid, 1u);
    sim.set_input_value(io.m1.awaddr, 0x200u);
    sim.set_input_value(io.m1.awid, 2u);
    sim.tick(1);
    ck(rv(io.s0.awaddr.impl()) == 0x200u, "m1 单独: s0.awaddr==m1(0x200)");
    ck(rv(io.m1.awready.impl()) == 1u, "m1 单独: m1.awready==1");
    ck(rv(io.m0.awready.impl()) == 0u, "m1 单独: m0.awready==0");

    // ── 3. 争用轮转：两 master 同时请求、slave 恒 ready ⇒ 每拍只一个获授权且交替 ──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m1.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, 0x100u);
    sim.set_input_value(io.m1.awaddr, 0x200u);
    int m0_wins = 0, m1_wins = 0, both = 0, none = 0;
    int prev = -1, switches = 0;
    for (int t = 0; t < 6; ++t) {
        sim.tick(1);
        uint64_t a0 = rv(io.m0.awready.impl());
        uint64_t a1 = rv(io.m1.awready.impl());
        int win = (a0 && !a1) ? 0 : (a1 && !a0) ? 1 : (a0 && a1) ? 9 : -1;
        if (win == 0) ++m0_wins;
        else if (win == 1) ++m1_wins;
        else if (win == 9) ++both;
        else ++none;
        if (win != 9 && win != -1) { if (prev != -1 && win != prev) ++switches; prev = win; }
        sim.tick(0);  // 无操作，保持接口一致
    }
    ck(both == 0, "争用: 任一拍至多一个获授权（both==0）");
    ck(none == 0, "争用: 每拍都有授权（none==0 ⇒ 无饿死）");
    ck(m0_wins > 0 && m1_wins > 0, "争用: 两个 master 都曾被授权（非固定优先）");
    ck(switches >= 3, "争用: 授权在两个 master 间交替（switches>=3）");

    // ── 4. AR 独立仲裁（不因 AW 的指针状态受影响）──
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m1.awvalid, 0u);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.set_input_value(io.m0.araddr, 0x300u);
    sim.tick(1);
    ck(rv(io.s0.araddr.impl()) == 0x300u, "AR 独立: s0.araddr==m0(0x300)");
    ck(rv(io.m0.arready.impl()) == 1u, "AR 独立: m0.arready==1");

    std::printf("RESULT: %s (fail=%d) [m0wins=%d m1wins=%d switches=%d]\n",
                g_fail == 0 ? "PASS" : "FAIL", g_fail, m0_wins, m1_wins, switches);
    return g_fail == 0 ? 0 : 1;
}

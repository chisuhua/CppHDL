// P3 切片 S5 验证 —— 2×1 完整（写+读+完成转指针）
// 验：完整写事务 / 完整多拍读事务 / 读写在途独立（一读一写并存）/ 指针事务完成转。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s5.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;

class Ic21Full : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; SPorts s0{"s0_"};)
    Ic21Full(ch::Component *p = nullptr, const std::string &n = "ic_2x1full")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { axi4::Arb2x1Full<32, 2, 64, 8>::build(io().m0, io().m1, io().s0); }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic21Full> dev;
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
    sim.set_input_value(io.s0.awready, 0u); sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.s0.bid, 0u); sim.set_input_value(io.s0.bresp, 0u);
    sim.set_input_value(io.s0.arready, 0u); sim.set_input_value(io.s0.rvalid, 0u);
    sim.set_input_value(io.s0.rdata, 0u); sim.set_input_value(io.s0.rid, 0u);
    sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rlast, 0u);

    // ═══ 1. 完整写事务 m0：AW 握手 → W → B 握手 ═══
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x100u); sim.set_input_value(io.m0.awid, 1u);
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);  // AW 握手 ⇒ wr_act0
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wvalid, 1u); sim.set_input_value(io.m0.wdata, 0x1111222233334444ull);
    sim.set_input_value(io.m0.wid, 1u); sim.set_input_value(io.m0.wlast, 1u); sim.set_input_value(io.s0.wready, 1u);
    sim.tick(1);  // W
    ck(rv(io.s0.wvalid.impl()) == 1u && rv(io.s0.wdata.impl()) == 0x1111222233334444ull, "写: W 转发正确");
    sim.set_input_value(io.m0.wvalid, 0u);
    // B（不握手观测）
    sim.set_input_value(io.s0.bid, 1u); sim.set_input_value(io.s0.bvalid, 1u); sim.set_input_value(io.m0.bready, 0u);
    sim.tick(1);
    ck(rv(io.m0.bvalid.impl()) == 1u && rv(io.m1.bvalid.impl()) == 0u, "写: B 反查 m0（非 m1）");
    ck(rv(io.m0.bid.impl()) == 1u, "写: B ID 回显==1");
    // B 握手完成
    sim.set_input_value(io.m0.bready, 1u); sim.tick(1);
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.m0.bready, 0u);

    // ═══ 2. 完整多拍读事务 m1：AR 握手 → R 2 拍（每拍：ready=0 观测 + ready=1 推进）═══
    // AR 转发（**不握手** arready=0 观测组合可见性）
    sim.set_input_value(io.m1.arvalid, 1u); sim.set_input_value(io.m1.araddr, 0x200u);
    sim.set_input_value(io.m1.arid, 2u); sim.set_input_value(io.m1.arlen, 1u);  // 2 beat
    sim.set_input_value(io.s0.arready, 0u);
    sim.tick(1);
    ck(rv(io.s0.arvalid.impl()) == 1u, "读: AR 转发 s0.arvalid==1（不握手观测）");
    ck(rv(io.s0.araddr.impl()) == 0x200u, "读: AR 转发 s0.araddr==0x200");
    // AR 握手
    sim.set_input_value(io.s0.arready, 1u); sim.tick(1);
    sim.set_input_value(io.m1.arvalid, 0u); sim.set_input_value(io.s0.arready, 0u);
    // R 第 1 拍（非末拍，ready=0 观测）
    sim.set_input_value(io.s0.rdata, 0xAAAA0000BBBB1111ull); sim.set_input_value(io.s0.rid, 2u);
    sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rlast, 0u);
    sim.set_input_value(io.s0.rvalid, 1u); sim.set_input_value(io.m1.rready, 0u);
    sim.tick(1);
    ck(rv(io.m1.rvalid.impl()) == 1u, "读: R 第1拍 m1.rvalid==1");
    ck(rv(io.m1.rdata.impl()) == 0xAAAA0000BBBB1111ull, "读: R 第1拍 rdata 正确");
    ck(rv(io.m1.rlast.impl()) == 0u, "读: R 第1拍 rlast==0");
    // 第 1 拍握手推进
    sim.set_input_value(io.m1.rready, 1u); sim.tick(1); sim.set_input_value(io.m1.rready, 0u);
    // R 末拍（ready=0 观测，rd_act 保持）
    sim.set_input_value(io.s0.rdata, 0xCCCC2222DDDD3333ull); sim.set_input_value(io.s0.rlast, 1u);
    sim.tick(1);
    ck(rv(io.m1.rvalid.impl()) == 1u && rv(io.m1.rlast.impl()) == 1u, "读: R 末拍 rlast==1");
    ck(rv(io.m1.rdata.impl()) == 0xCCCC2222DDDD3333ull, "读: R 末拍 rdata 正确");
    // 末拍握手完成
    sim.set_input_value(io.m1.rready, 1u); sim.tick(1);
    sim.set_input_value(io.s0.rvalid, 0u); sim.set_input_value(io.s0.rlast, 0u); sim.set_input_value(io.m1.rready, 0u);

    // ═══ 3. 读写独立：m0 写事务在途 + m1 读事务在途（同 slave 可并存）═══
    // m0 发 AW（不握手，占住写方向）
    sim.set_input_value(io.m0.awvalid, 1u); sim.set_input_value(io.m0.awaddr, 0x300u); sim.set_input_value(io.m0.awid, 1u);
    sim.set_input_value(io.s0.awready, 1u); sim.tick(1);  // m0 写握手 ⇒ wr_act0
    sim.set_input_value(io.m0.awvalid, 0u);
    // m1 发 AR（写忙不应挡读）
    sim.set_input_value(io.m1.arvalid, 1u); sim.set_input_value(io.m1.araddr, 0x400u); sim.set_input_value(io.m1.arid, 2u);
    sim.set_input_value(io.m1.arlen, 0u); sim.set_input_value(io.s0.arready, 0u);  // 不握手观测
    sim.tick(1);
    ck(rv(io.s0.araddr.impl()) == 0x400u, "读写独立: m0 写忙时 m1 的 AR 仍转发（addr==0x400）");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

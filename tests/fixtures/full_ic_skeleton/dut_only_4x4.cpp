// 最小：只新引擎 4×4 一个 device，验 AW 转发（排除两 device 共存干扰）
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

using Ports = axi4::FullMasterPorts<32, 4, 32, 4>;
using SPorts = axi4::FullSlavePorts<32, 4, 32, 4>;
using Desc = axi4::FullWindowDesc<4>;
using Eng = axi4::EngineMS<4, 4, 32, 4, 32, 4, Desc>;

class FullIc4x4 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; Ports m2{"m2_"}; Ports m3{"m3_"};
         SPorts s0{"s0_"}; SPorts s1{"s1_"}; SPorts s2{"s2_"}; SPorts s3{"s3_"};)
    FullIc4x4(ch::Component *p = nullptr, const std::string &n = "d") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        Desc desc{{axi4::AxiAddrWindow{0x0000'0000ull, 0x4000'0000ull},
                   axi4::AxiAddrWindow{0x4000'0000ull, 0x4000'0000ull},
                   axi4::AxiAddrWindow{0x8000'0000ull, 0x4000'0000ull},
                   axi4::AxiAddrWindow{0xC000'0000ull, 0x4000'0000ull}}};
        std::array<Ports *, 4> ms = {&io().m0, &io().m1, &io().m2, &io().m3};
        std::array<SPorts *, 4> ss = {&io().s0, &io().s1, &io().s2, &io().s3};
        Eng::build(ms, ss, desc);
    }
};

int main() {
    ch::ch_device<FullIc4x4> dut;
    ch::Simulator sb(dut.context());
    auto &B = dut.instance().io();
    auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sb.data_map().find(ln->id()); return it == sb.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
    for (auto *p : {&B.m0, &B.m1, &B.m2, &B.m3}) {
        sb.set_input_value(p->awvalid, 0u); sb.set_input_value(p->awaddr, 0u); sb.set_input_value(p->awid, 0u);
        sb.set_input_value(p->awlen, 0u); sb.set_input_value(p->awsize, 0u); sb.set_input_value(p->awburst, 0u);
        sb.set_input_value(p->wvalid, 0u); sb.set_input_value(p->bready, 1u);
        sb.set_input_value(p->arvalid, 0u); sb.set_input_value(p->rready, 1u);
    }
    for (auto *p : {&B.s0, &B.s1, &B.s2, &B.s3}) {
        sb.set_input_value(p->awready, 0u); sb.set_input_value(p->wready, 0u);
        sb.set_input_value(p->bvalid, 0u); sb.set_input_value(p->bid, 0u); sb.set_input_value(p->bresp, 0u);
        sb.set_input_value(p->arready, 0u); sb.set_input_value(p->rvalid, 0u);
        sb.set_input_value(p->rdata, 0u); sb.set_input_value(p->rid, 0u); sb.set_input_value(p->rresp, 0u); sb.set_input_value(p->rlast, 0u);
    }
    sb.set_input_value(B.m0.awvalid, 1u); sb.set_input_value(B.m0.awaddr, 0x100u); sb.set_input_value(B.m0.awid, 1u);
    sb.set_input_value(B.m0.awlen, 0u); sb.set_input_value(B.m0.awsize, 2u); sb.set_input_value(B.m0.awburst, 1u);
    sb.set_input_value(B.s0.awready, 0u);  // 不握手观测
    sb.tick(1);
    std::printf("dut-only: s0.awvalid=%llu s0.awaddr=0x%llx\n",
                (unsigned long long)rp(B.s0.awvalid), (unsigned long long)rp(B.s0.awaddr));
    int f = (rp(B.s0.awvalid) == 1u && rp(B.s0.awaddr) == 0x100u) ? 0 : 1;
    std::printf("RESULT: %s\n", f == 0 ? "PASS" : "FAIL");
    return f;
}

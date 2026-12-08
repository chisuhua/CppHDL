// P3 切片 V16 —— 新引擎 4×4 vs AxiInterconnect4x4 单请求者逐拍等价
//
// ⚠️ **两 DUT 不同进程内共存**（同进程两 ch_device 会干扰 register/context —— 实测 dut 的 act
//    读错）。故用 **分块 trace 对比**：ref 先跑完记录每拍端口 trace（块结束 device 析构），
//    再 dut 跑同样激励记录 trace，最后离线逐拍对比。
//
// 4×4：ADDR=32 DATA=32 ID=4 NBYTES=4 ⇒ 新引擎 FullMasterPorts<32,4,32,4>。相同 4×1GiB 窗口。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_s6.h"
#include "axi4/axi_interconnect_4x4.h"
#include <array>
#include <cstdio>
#include <cstdint>
#include <vector>

namespace {
using Ports = axi4::FullMasterPorts<32, 4, 32, 4>;
using SPorts = axi4::FullSlavePorts<32, 4, 32, 4>;
using Desc = axi4::FullWindowDesc<4>;
using Eng = axi4::EngineMS<4, 4, 32, 4, 32, 4, Desc>;

class FullIc4x4 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; Ports m2{"m2_"}; Ports m3{"m3_"};
         SPorts s0{"s0_"}; SPorts s1{"s1_"}; SPorts s2{"s2_"}; SPorts s3{"s3_"};)
    FullIc4x4(ch::Component *p = nullptr, const std::string &n = "full_ic_4x4") : ch::Component(p, n) {}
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

// 每拍记录的端口快照（写 s0 关键面）
struct Snap { uint64_t awv, awa, awi, awr, wv, wd, wb, bv, bid, brs; };

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }

// 激励序列：3 拍（AW / W / B）
struct Stim { uint64_t m0_awv, m0_awa, m0_awi, m0_wv, m0_wd, m0_wb, m0_wl, m0_brdy, s0_awrdy, s0_wrdy, s0_bv, s0_bid, s0_brs; };
const std::array<Stim, 3> kSeq = {{
    // tick0: m0 发 AW
    {1, 0x100, 1, 0,0,0,0, 1, 1, 0, 0,0,0},
    // tick1: m0 发 W（末拍）
    {0, 0x100, 1, 1,0xDEADBEEF,0xF,1, 1, 0, 1, 0,0,0},
    // tick2: slave 发 B（不握手观测）
    {0, 0x100, 1, 0,0,0,0, 0, 0, 0, 1,1,0},
}};

std::vector<Snap> run_ref() {
    std::vector<Snap> tr;
    {
        ch::ch_device<axi4::AxiInterconnect4x4<32, 32, 4>> ref;
        ch::Simulator sim(ref.context());
        auto &A = ref.instance().io();
        auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
        sim.set_input_value(A.rst_n, 1u);  // 4×4 的必需复位端口（否则 wr_active 恒复位 ⇒ 行为不同）
        sim.tick(1);                        // 释放复位
        // 静态无关端口置 0
        for (auto *p : {&A.m1_awvalid, &A.m2_awvalid, &A.m3_awvalid}) sim.set_input_value(*p, 0u);
        sim.set_input_value(A.m0_arvalid, 0u); sim.set_input_value(A.m0_rready, 1u);
        sim.set_input_value(A.s0_arready, 0u); sim.set_input_value(A.s0_rvalid, 0u);
        for (const auto &s : kSeq) {
            sim.set_input_value(A.m0_awvalid, s.m0_awv); sim.set_input_value(A.m0_awaddr, s.m0_awa);
            sim.set_input_value(A.m0_awid, s.m0_awi); sim.set_input_value(A.m0_awlen, 0u);
            sim.set_input_value(A.m0_awsize, 2u); sim.set_input_value(A.m0_awburst, 1u);
            sim.set_input_value(A.m0_wvalid, s.m0_wv); sim.set_input_value(A.m0_wdata, s.m0_wd);
            sim.set_input_value(A.m0_wstrb, s.m0_wb); sim.set_input_value(A.m0_wlast, s.m0_wl);
            sim.set_input_value(A.m0_bready, s.m0_brdy);
            sim.set_input_value(A.s0_awready, s.s0_awrdy); sim.set_input_value(A.s0_wready, s.s0_wrdy);
            sim.set_input_value(A.s0_bvalid, s.s0_bv); sim.set_input_value(A.s0_bid, s.s0_bid); sim.set_input_value(A.s0_bresp, s.s0_brs);
            sim.tick(1);
            tr.push_back({rp(A.s0_awvalid), rp(A.s0_awaddr), rp(A.s0_awid), rp(A.m0_awready),
                          rp(A.s0_wvalid), rp(A.s0_wdata), rp(A.s0_wstrb), rp(A.m0_bvalid), rp(A.m0_bid), rp(A.m0_bresp)});
        }
    }  // ref 析构
    return tr;
}

std::vector<Snap> run_dut() {
    std::vector<Snap> tr;
    {
        ch::ch_device<FullIc4x4> dut;
        ch::Simulator sim(dut.context());
        auto &B = dut.instance().io();
        auto rp = [&](auto &p) { auto *ln = p.impl(); auto it = sim.data_map().find(ln->id()); return it == sim.data_map().end() ? uint64_t(~0) : uint64_t(it->second); };
        sim.tick(1);  // 与新引擎无 rst_n，仅对齐拍数（与 ref 的复位释放拍一致）
        for (auto *p : {&B.m1.awvalid, &B.m2.awvalid, &B.m3.awvalid}) sim.set_input_value(*p, 0u);
        sim.set_input_value(B.m0.arvalid, 0u); sim.set_input_value(B.m0.rready, 1u);
        sim.set_input_value(B.s0.arready, 0u); sim.set_input_value(B.s0.rvalid, 0u);
        for (const auto &s : kSeq) {
            sim.set_input_value(B.m0.awvalid, s.m0_awv); sim.set_input_value(B.m0.awaddr, s.m0_awa);
            sim.set_input_value(B.m0.awid, s.m0_awi); sim.set_input_value(B.m0.awlen, 0u);
            sim.set_input_value(B.m0.awsize, 2u); sim.set_input_value(B.m0.awburst, 1u);
            sim.set_input_value(B.m0.wvalid, s.m0_wv); sim.set_input_value(B.m0.wdata, s.m0_wd);
            sim.set_input_value(B.m0.wstrb, s.m0_wb); sim.set_input_value(B.m0.wlast, s.m0_wl);
            sim.set_input_value(B.m0.bready, s.m0_brdy);
            sim.set_input_value(B.s0.awready, s.s0_awrdy); sim.set_input_value(B.s0.wready, s.s0_wrdy);
            sim.set_input_value(B.s0.bvalid, s.s0_bv); sim.set_input_value(B.s0.bid, s.s0_bid); sim.set_input_value(B.s0.bresp, s.s0_brs);
            sim.tick(1);
            tr.push_back({rp(B.s0.awvalid), rp(B.s0.awaddr), rp(B.s0.awid), rp(B.m0.awready),
                          rp(B.s0.wvalid), rp(B.s0.wdata), rp(B.s0.wstrb), rp(B.m0.bvalid), rp(B.m0.bid), rp(B.m0.bresp)});
        }
    }
    return tr;
}
}  // namespace

int main() {
    auto tr_dut = run_dut();  // 先建 dut
    auto tr_ref = run_ref();
    const char *names[] = {"s0.awvalid","s0.awaddr","s0.awid","m0.awready",
                           "s0.wvalid","s0.wdata","s0.wstrb","m0.bvalid","m0.bid","m0.bresp"};
    for (size_t t = 0; t < tr_ref.size(); ++t) {
        const uint64_t *a = reinterpret_cast<const uint64_t *>(&tr_ref[t]);
        const uint64_t *b = reinterpret_cast<const uint64_t *>(&tr_dut[t]);
        for (int k = 0; k < 10; ++k) {
            // 协议语义：payload（awaddr/awid）仅在 awvalid=1 时有意义 ⇒ 无请求拍跳过比对
            if ((k == 1 || k == 2) && tr_ref[t].awv == 0 && tr_dut[t].awv == 0) continue;
            char buf[80];
            std::snprintf(buf, sizeof buf, "V16 tick%zu %s: ref=%llu dut=%llu", t, names[k],
                          (unsigned long long)a[k], (unsigned long long)b[k]);
            ck(a[k] == b[k], buf);
        }
    }
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

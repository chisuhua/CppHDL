// P3 切片 S4 验证 —— 2×1 写侧完整（AW/W/B + act + 同 slave 串行）
//
// ⚠️ **CppHDL tick 语义**：`tick(1)` = 组合求值 → posedge 更新寄存器 → 再求值。
//    AW 握手（fire）发生在 posedge，**同一 tick 内** act 置位 ⇒ tick 后组合输出立刻反映
//    「busy」。故「握手当拍的 awvalid」在 tick 后观测不到（会看到 busy 后的 0）。
//    ⇒ 本测试把「转发/反查（组合可见）」与「握手推进（tick）」**分开**：
//       组合可见的判据用 **ready=0（不握手）** 观测（状态稳定）；
//       握手推进用 ready=1 + tick，再验证**下一拍**的门控结果。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "axi4/stream_interconnect_s4.h"
#include <cstdio>
#include <cstdint>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;

class Ic21W : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; SPorts s0{"s0_"};)
    Ic21W(ch::Component *p = nullptr, const std::string &n = "ic_2x1w")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { axi4::Arb2x1Write<32, 2, 64, 8>::build(io().m0, io().m1, io().s0); }
};

int g_fail = 0;
void ck(bool ok, const char *w) { std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", w); if (!ok) ++g_fail; }
}  // namespace

int main() {
    ch::ch_device<Ic21W> dev;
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
        sim.set_input_value(mp->wstrb, 0u); sim.set_input_value(mp->wlast, 0u);
        sim.set_input_value(mp->bready, 0u);
        sim.set_input_value(mp->arvalid, 0u);
    }
    sim.set_input_value(io.s0.awready, 0u); sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.s0.bid, 0u); sim.set_input_value(io.s0.bresp, 0u);
    sim.set_input_value(io.s0.arready, 0u); sim.set_input_value(io.s0.rvalid, 0u);

    // ── 1. AW 转发（**不握手** s.awready=0）：组合可见 s0 收到 m0 的 AW ──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, 0x100u);
    sim.set_input_value(io.m0.awid, 1u);
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 1u, "AW 转发: s0.awvalid==1");
    ck(rv(io.s0.awaddr.impl()) == 0x100u, "AW 转发: s0.awaddr==0x100");
    ck(rv(io.s0.awid.impl()) == 1u, "AW 转发: s0.awid==1");
    ck(rv(io.m0.awready.impl()) == 0u, "AW 转发: m0.awready==0（未握手，s0 未 ready）");

    // ── 2. AW 握手（s.awready=1）⇒ act 置 ──
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);  // posedge: m0 AW 握手 ⇒ wr_act0 <= true
    // ── 3. act 门控（同 slave 串行）：m0 在途 ⇒ m1 的 AW 不被接受 ──
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m1.awvalid, 1u);
    sim.set_input_value(io.m1.awaddr, 0x200u);
    sim.set_input_value(io.s0.awready, 1u);  // 即便 slave ready，busy 也挡
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 0u, "act 门控: m0 在途 ⇒ s0.awvalid==0（不接 m1）");
    ck(rv(io.m1.awready.impl()) == 0u, "act 门控: m0 在途 ⇒ m1.awready==0");

    // ── 4. W 转发：只 m0 的 W（在途）──
    sim.set_input_value(io.m1.awvalid, 0u);
    sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.m0.wvalid, 1u);
    sim.set_input_value(io.m0.wdata, 0xAABBCCDDEEFF0011ull);
    sim.set_input_value(io.m0.wlast, 1u);
    sim.set_input_value(io.s0.wready, 1u);
    sim.tick(1);
    ck(rv(io.s0.wvalid.impl()) == 1u, "W: s0.wvalid==1（m0 在途）");
    ck(rv(io.s0.wdata.impl()) == 0xAABBCCDDEEFF0011ull, "W: s0.wdata==m0 数据");
    ck(rv(io.s0.wlast.impl()) == 1u, "W: s0.wlast==1（末拍）");

    // ── 5. B 反查（不握手 m0.bready=0）：在途 master 收 B ──
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.s0.bid, 1u);
    sim.set_input_value(io.s0.bvalid, 1u);
    sim.set_input_value(io.m0.bready, 0u);  // 不握手 ⇒ act 保持
    sim.set_input_value(io.m1.bready, 1u);
    sim.tick(1);
    ck(rv(io.m0.bvalid.impl()) == 1u, "B: m0.bvalid==1（在途 master）");
    ck(rv(io.m1.bvalid.impl()) == 0u, "B: m1.bvalid==0（不在途）");
    ck(rv(io.m0.bid.impl()) == 1u, "B: m0.bid==1（ID 回显）");

    // ── 6. B 握手（m0.bready=1）⇒ act 清 ──
    sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.s0.bvalid, 1u);
    sim.tick(1);

    // ── 7. act 清验证（不握手 s.awready=0）：m1 的 AW 现在可被转发 ──
    sim.set_input_value(io.s0.bvalid, 0u);
    sim.set_input_value(io.m0.bready, 0u);
    sim.set_input_value(io.m1.awvalid, 1u);
    sim.set_input_value(io.m1.awaddr, 0x200u);
    sim.set_input_value(io.s0.awready, 0u);  // 不握手 ⇒ 观测组合
    sim.tick(1);
    ck(rv(io.s0.awvalid.impl()) == 1u, "act 清: B 后 m1 AW 可转发（s0.awvalid==1）");
    ck(rv(io.s0.awaddr.impl()) == 0x200u, "act 清: s0.awaddr==m1(0x200)");

    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

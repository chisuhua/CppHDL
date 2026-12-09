// test_stream_ic_reset.cpp —— A5=V5 · I3 复位代际判据（wrapper 级 · 手推期望）
//
// 判据：
//   R1 在途写遇复位 ⇒ act/route 清零 ⇒ **复位释放后首拍不得出现「旧事务 B」泄漏**
//      （route 若不清 ⇒ m0.bvalid 镜像 s1.bvalid ⇒ 红；对应事故形态 = interconnect
//       路由锁存与 slave 不同窗 ⇒ 新事务被旧 B 误清 act）。
//   R2 复位后新事务正常放行（AW 握手 → 新 B 消费 → act 清 ⇒ 不死锁）。
// 期望全部手推（引擎语义 `stream_interconnect_s6.h` act/route 寄存器 + setn 复位包装）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include "stream-full-soc/src/stream_full_ic.h"
#include "cpu/riscv/rv32i_mem_map.h"

using namespace ch;
using namespace ch::core;

namespace {

uint64_t val(Simulator &s, auto &p) { return static_cast<uint64_t>(s.get_port_value(p)); }

// 全输入缺省态（tie 纪律：未驱动输入 = 未定义值 ⇒ 判据不可复算）
void quiet(stream_full_soc::StreamFullIc &ic, Simulator &sim) {
    auto &io = ic.io();
    sim.set_input_value(io.rst_n, 1u);
    auto quiet_m = [&](auto &m) {
        sim.set_input_value(m.awaddr, riscv::kDtcm.base);
        sim.set_input_value(m.awid, 0u); sim.set_input_value(m.awlen, 0u);
        sim.set_input_value(m.awsize, 3u); sim.set_input_value(m.awburst, 1u);
        sim.set_input_value(m.awvalid, 0u);
        sim.set_input_value(m.wdata, 0u); sim.set_input_value(m.wid, 0u);
        sim.set_input_value(m.wstrb, 0xFu); sim.set_input_value(m.wlast, 1u);
        sim.set_input_value(m.wvalid, 0u);
        sim.set_input_value(m.bready, 1u);
        sim.set_input_value(m.araddr, riscv::kDtcm.base);
        sim.set_input_value(m.arid, 0u); sim.set_input_value(m.arlen, 0u);
        sim.set_input_value(m.arsize, 3u); sim.set_input_value(m.arburst, 1u);
        sim.set_input_value(m.arvalid, 0u); sim.set_input_value(m.rready, 1u);
    };
    quiet_m(io.m0); quiet_m(io.m1);
    // Lite 腿（19 根面：无 len/id/rlast）
    sim.set_input_value(io.m2.awaddr, riscv::kDma.base);
    sim.set_input_value(io.m2.awprot, 0u); sim.set_input_value(io.m2.awvalid, 0u);
    sim.set_input_value(io.m2.wdata, 0u); sim.set_input_value(io.m2.wstrb, 0xFu);
    sim.set_input_value(io.m2.wvalid, 0u); sim.set_input_value(io.m2.bready, 1u);
    sim.set_input_value(io.m2.araddr, riscv::kDma.base);
    sim.set_input_value(io.m2.arprot, 0u); sim.set_input_value(io.m2.arvalid, 0u);
    sim.set_input_value(io.m2.rready, 1u);
    auto quiet_s = [&](auto &s) {
        sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
        sim.set_input_value(s.bid, 0u); sim.set_input_value(s.bresp, 0u);
        sim.set_input_value(s.bvalid, 0u);
        sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, 0u);
        sim.set_input_value(s.rid, 0u); sim.set_input_value(s.rresp, 0u);
        sim.set_input_value(s.rlast, 1u); sim.set_input_value(s.rvalid, 0u);
    };
    quiet_s(io.s0); quiet_s(io.s1); quiet_s(io.s2);
    sim.set_input_value(io.s3.awready, 0u); sim.set_input_value(io.s3.wready, 0u);
    sim.set_input_value(io.s3.bresp, 0u); sim.set_input_value(io.s3.bvalid, 0u);
    sim.set_input_value(io.s3.arready, 0u); sim.set_input_value(io.s3.rdata, 0u);
    sim.set_input_value(io.s3.rresp, 0u); sim.set_input_value(io.s3.rvalid, 0u);
}

}  // namespace

TEST_CASE("StreamFullIc R1/R2: in-flight reset clears route; no stale-B leak; new txn works",
          "[stream][ic][rst_n]") {
    ch::ch_device<stream_full_soc::StreamFullIc> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    quiet(dev.instance(), sim);
    sim.set_input_value(io.m0.bready, 0u);  // 压住 B 消费 ⇒ 旧 B 悬置跨复位窗口
    sim.tick(1);

    // ── R1 前置：m0 写路由 s1（kDtcm）：grant 观测（s1.awready=0 未握手）──
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(val(sim, io.s1.awvalid) == 1);   // 手推：idle+notbusy ⇒ grant 保持可见
    sim.set_input_value(io.s1.awready, 1u);
    sim.tick(1);                            // AW 握手 ⇒ act=1, route=1
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.s1.awready, 0u);
    sim.set_input_value(io.s1.bvalid, 1u);  // 旧事务 B 挂起（bready=0 ⇒ 不消费）
    sim.tick(1);
    CHECK(val(sim, io.m0.bvalid) == 1);    // 手推：bvalid = act&bv(route→s1) 组合可见
    // ── 复位一拍：act/route/ptr 清零；s1.bvalid 悬置不动 ──
    sim.set_input_value(io.rst_n, 0u);
    sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);
    sim.tick(1);
    // **代际主判据**：route 若残留 1 / act 若未清 ⇒ m0.bvalid 会镜像 s1 旧 B ⇒ 红
    CHECK(val(sim, io.m0.bvalid) == 0);

    // ── R2：复位后新事务（m0 → s0，kItcm 段）完整走通 ──
    sim.set_input_value(io.m0.awaddr, riscv::kItcm.base);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(val(sim, io.s0.awvalid) == 1);   // 手推：route 已清 ⇒ 新译码走 s0（route 残留 ⇒ 此断红）
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);                            // 新 AW 握手
    sim.set_input_value(io.m0.awvalid, 0u); sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.s0.bvalid, 1u);
    sim.tick(1);
    CHECK(val(sim, io.m0.bvalid) == 1);    // 新事务 B 正常回（bready 仍 0 ⇒ 可见未消费）
    sim.set_input_value(io.m0.bready, 1u);
    sim.tick(1);                            // b_fire ⇒ act 清
    sim.set_input_value(io.s0.bvalid, 0u);
    sim.tick(1);
    CHECK(val(sim, io.m0.bvalid) == 0);    // 无死锁
    // 在途门控已释放：新 AW 可再次路由
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(val(sim, io.s0.awvalid) == 1);
    sim.set_input_value(io.m0.awvalid, 0u);
}

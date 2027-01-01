// examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChTimer（ADR-106 dated addendum 2027-01-01 · V10）
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点（CTRL enable → irq==1 → 停用 → STATUS W1C → irq==0）+
// 错误路径（未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_timer.h"

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect::canonical;
using namespace ch::ch_verif;
using namespace ch_verif_test;

namespace {

inline constexpr unsigned kAW = 32;
inline constexpr unsigned kIDW = 4;
inline constexpr unsigned kDW = 32;
inline constexpr unsigned kSW = 4;
inline constexpr uint64_t kBase = 0x2000'0000ull;
inline constexpr unsigned kSize = 0x1000;

static_assert(kIDW >= 4, "id 1..15 needs IDW>=4");

using Dut = ch::ch_dev::ChTimer<kAW, kIDW, kDW, kSW, kBase, kSize, 32>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）
inline constexpr uint64_t kLoadVal = 0x20;
inline constexpr uint64_t kCtrlEnable = 0x1;
inline constexpr uint64_t kTimerUnmappedOff = 0x10;  // 窗口内未映射字（非 RO `COUNT`）

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif timer scenario: LOAD/CTRL roundtrip, enable->irq==1, stop then STATUS W1C "
    "-> irq==0, unmapped offset SlaveErr",
    "[ch-verif][dev][timer][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);

        Drv drv(sim, io.up);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: irq
        // 复位后基线：irq == 0
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);

        // LOAD(0x00) 写 0x20 → 读回 0x20
        auto w = drv.write(kBase + 0x00, kLoadVal, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 1);
        auto r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.id == 2);
        REQUIRE(r.beats[0] == kLoadVal);

        // CTRL(0x08) 写 0x1（enable）→ 读回 0x1
        w = drv.write(kBase + 0x08, kCtrlEnable, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kCtrlEnable);

        // enable 后：有界轮询 irq == 1（timeout 置位）
        bool irq_seen = false;
        for (int i = 0; i < 64 && !irq_seen; ++i) {
            sim.eval_combinational();
            irq_seen = (pv(sim, io.irq) != 0);
            if (!irq_seen) sched.step_once();
        }
        REQUIRE(irq_seen);

        // CTRL 写 0（停用）→ irq 保持 1（timeout 粘滞）
        w = drv.write(kBase + 0x08, 0x0, 0xF, kOpPutFull, 2, kBurstIncr, 5);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 1);

        // STATUS(0x0C) 读 → bit0 TIMEOUT == 1
        r = drv.read(kBase + 0x0C, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE((r.beats[0] & 0x1) == 0x1);

        // STATUS W1C：写 1 → 清 bit0 ⇒ irq == 0 且读 STATUS bit0 == 0
        w = drv.write(kBase + 0x0C, 0x1, 0xF, kOpPutFull, 2, kBurstIncr, 7);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);
        r = drv.read(kBase + 0x0C, kOpGet, 2, kBurstIncr, 8);
        REQUIRE((r.beats[0] & 0x1) == 0x0);

        // 错误路径：窗口内未映射偏移 0x10 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kTimerUnmappedOff, kOpGet, 2, kBurstIncr, 9);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 9);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 10);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kLoadVal);
    });

// examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChPwm（ADR-106 dated addendum 2027-01-01 · V10）
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点（INTERRUPT 写 1 → irq==1、写 0 → irq==0）+ 错误路径
// （未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_pwm.h"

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

using Dut = ch::ch_dev::ChPwm<kAW, kIDW, kDW, kSW, kBase, kSize, 16, 4>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）：PERIOD 写 32 位全宽值（低位 0x5678 作比较基准）
inline constexpr uint64_t kPeriodVal = 0x1234'5678ull;
inline constexpr uint64_t kPwmUnmappedOff = 0x04;  // 窗口内未映射字（非 RO/非寄存器偏移集）

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif pwm scenario: PERIOD 32-bit roundtrip, INTERRUPT 1->irq / 0->irq, "
    "unmapped offset SlaveErr",
    "[ch-verif][dev][pwm][dual]", [&]() {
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
        // 复位后基线：irq == 0（INTERRUPT 复位 0）
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);

        // PERIOD(0x00) 写 0x12345678（32 位全宽）→ 读回 0x12345678
        auto w = drv.write(kBase + 0x00, kPeriodVal, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 1);
        auto r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.id == 2);
        REQUIRE(r.beats[0] == kPeriodVal);

        // INTERRUPT(0x24) 写 1 → irq == 1；写 0 → irq == 0
        w = drv.write(kBase + 0x24, 0x1, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 1);
        w = drv.write(kBase + 0x24, 0x0, 0xF, kOpPutFull, 2, kBurstIncr, 4);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);

        // 错误路径：窗口内未映射偏移 0x04 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kPwmUnmappedOff, kOpGet, 2, kBurstIncr, 5);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 5);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kPeriodVal);
    });

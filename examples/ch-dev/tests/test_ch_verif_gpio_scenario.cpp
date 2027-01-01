// examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChGpio（ADR-106 dated addendum 2027-01-01 · V10）
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点（INTERRUPT → irq）+ 错误路径（未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_gpio.h"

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

using Dut = ch::ch_dev::ChGpio<kAW, kIDW, kDW, kSW, kBase, kSize, 8>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）
inline constexpr uint64_t kGpioIn = 0xA5;
inline constexpr uint64_t kDataOutVal = 0x5A;
inline constexpr uint64_t kDirVal = 0x0F;
inline constexpr uint64_t kGpioUnmappedOff = 0x10;

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif gpio scenario: DATA_OUT/DIRECTION roundtrip, DATA_IN read, INTERRUPT->irq, "
    "unmapped offset SlaveErr",
    "[ch-verif][dev][gpio][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        sim.set_input_value(io.gpio_in, kGpioIn);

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
        // @observe: gpio_out / gpio_dir / irq
        // 复位后基线：irq == 0
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);

        // DATA_OUT(0x00) 写 0x5A → 读回 0x5A 且 gpio_out == 0x5A
        auto w = drv.write(kBase + 0x00, kDataOutVal, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.gpio_out) == kDataOutVal);
        auto r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.resp.id == 2);
        REQUIRE(r.beats[0] == kDataOutVal);

        // DIRECTION(0x08) 写 0x0F → 读回 0x0F 且 gpio_dir == 0x0F
        w = drv.write(kBase + 0x08, kDirVal, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.gpio_dir) == kDirVal);
        r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kDirVal);

        // DATA_IN(0x04) 为组合只读视图（= gpio_in）；RO 写回 Okay 且不改值
        r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 5);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kGpioIn);
        w = drv.write(kBase + 0x04, 0xFF, 0xF, kOpPutFull, 2, kBurstIncr, 6);
        REQUIRE(w.resp == kRespOkay);
        r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 7);
        REQUIRE(r.beats[0] == kGpioIn);

        // INTERRUPT(0x0C) 写 1 → irq 0→1；写 0 → irq→0
        REQUIRE(pv(sim, io.irq) == 0);
        w = drv.write(kBase + 0x0C, 0x1, 0xF, kOpPutFull, 2, kBurstIncr, 8);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 1);
        w = drv.write(kBase + 0x0C, 0x0, 0xF, kOpPutFull, 2, kBurstIncr, 9);
        REQUIRE(w.resp == kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);

        // 错误路径：窗口内未映射偏移 0x10 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kGpioUnmappedOff, kOpGet, 2, kBurstIncr, 10);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 10);
        w = drv.write(kBase + kGpioUnmappedOff, 0x1234, 0xF, kOpPutFull, 2, kBurstIncr, 11);
        REQUIRE(w.resp == kRespSlaveErr);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 12);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kDataOutVal);
    });

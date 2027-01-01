// examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChUart（ADR-106 dated addendum 2027-01-01 · V10）
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点（TX_DATA 写触发 uart_tx 起始位→空闲高 + STATUS.TX_EMPTY
// 1→0→1）+ 错误路径（未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_uart.h"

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

using Dut = ch::ch_dev::ChUart<kAW, kIDW, kDW, kSW, kBase, kSize, 16>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）
inline constexpr uint64_t kTxDataVal = 0xA5;
inline constexpr uint64_t kUartUnmappedOff = 0x10;

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif uart scenario: TX_DATA roundtrip, TX start bit then idle, STATUS.TX_EMPTY "
    "1->0->1, unmapped offset SlaveErr",
    "[ch-verif][dev][uart][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        sim.set_input_value(io.uart_rx, 1);  // 面外输入：空闲高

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
        // @observe: uart_tx / irq
        // 复位后 STATUS.TX_EMPTY(bit0) == 1
        auto r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 1);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE((r.beats[0] & 0x1) == 0x1);

        // TX_DATA(0x00) 写 0xA5 → 读回 0xA5 · 触发一帧：起始位 0 → 空闲高
        auto w = drv.write(kBase + 0x00, kTxDataVal, 0xF, kOpPutFull, 2, kBurstIncr, 2);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 2);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.uart_tx) == 0);  // 起始位（BIT_PERIOD=16 拍内保持 0）

        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 3);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.id == 3);
        REQUIRE(r.beats[0] == kTxDataVal);

        // 忙时 STATUS.TX_EMPTY bit0 == 0
        auto r2 = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(r2.beat_resps[0] == kRespOkay);
        REQUIRE((r2.beats[0] & 0x1) == 0x0);

        // 有界步进直到帧结束（8N1 · BIT_PERIOD=16 ⇒ 10 bit ≈ 160 拍；上界 400）
        for (int i = 0; i < 400; ++i) sched.step_once();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.uart_tx) == 1);  // 空闲高
        r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 5);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE((r.beats[0] & 0x1) == 0x1);  // TX_EMPTY 回 1

        // 错误路径：窗口内未映射偏移 0x10 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kUartUnmappedOff, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 6);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 7);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kTxDataVal);
    });

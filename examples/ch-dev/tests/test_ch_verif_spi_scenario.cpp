// examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChSpi（ADR-106 dated addendum 2027-01-01 · V10）
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点（CTRL=0x3 → 传输 spi_cs 低 → 有界回 idle 高 / busy 清 0）+
// 错误路径（未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_spi.h"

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

using Dut = ch::ch_dev::ChSpi<kAW, kIDW, kDW, kSW, kBase, kSize, 8, 16>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）
inline constexpr uint64_t kBaudVal = 0x2;          // 先写小值加速（非零）
inline constexpr uint64_t kTxDataVal = 0xA5;
inline constexpr uint64_t kCtrlEnableStart = 0x3;  // ENABLE(bit0) + START(bit1)
inline constexpr uint64_t kCtrlStored = 0x1;       // START 为事件位读回 0 ⇒ 只存 ENABLE
inline constexpr uint64_t kSpiUnmappedOff = 0x14;

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif spi scenario: BAUD/TX_DATA roundtrip, CTRL=0x3 starts transfer (cs low then "
    "idle, START reads 0), unmapped offset SlaveErr",
    "[ch-verif][dev][spi][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        sim.set_input_value(io.spi_miso, 0);  // 面外输入显式驱动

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
        // @observe: spi_cs / spi_sclk / spi_mosi / irq
        // 复位后 spi_cs == 1（idle）
        sim.eval_combinational();
        REQUIRE(pv(sim, io.spi_cs) == 1);

        // BAUD(0x10) 先写小值 2 → 读回 2
        auto w = drv.write(kBase + 0x10, kBaudVal, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 1);
        auto r = drv.read(kBase + 0x10, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.id == 2);
        REQUIRE(r.beats[0] == kBaudVal);

        // TX_DATA(0x00) 写 0xA5 → 读回 0xA5
        w = drv.write(kBase + 0x00, kTxDataVal, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kTxDataVal);

        // CTRL(0x0C) = 0x3（ENABLE + START）→ 启动传输；START 位读回 0 ⇒ CTRL 读回 0x1
        w = drv.write(kBase + 0x0C, kCtrlEnableStart, 0xF, kOpPutFull, 2, kBurstIncr, 5);
        REQUIRE(w.resp == kRespOkay);
        bool saw_cs_low = false;
        int guard = 0;
        while (guard < 200) {
            sim.eval_combinational();
            if (pv(sim, io.spi_cs) == 0) saw_cs_low = true;
            if (saw_cs_low && pv(sim, io.spi_cs) == 1) break;
            sched.step_once();
            ++guard;
        }
        REQUIRE(saw_cs_low);
        REQUIRE(pv(sim, io.spi_cs) == 1);  // 传输完成回 idle

        r = drv.read(kBase + 0x0C, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kCtrlStored);  // START 位读回 0 · ENABLE 存储为 1

        // 完成后 busy 清 0（STATUS bit0）· TX_EMPTY（bit1）== 1
        r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 7);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE((r.beats[0] & 0x1) == 0x0);
        REQUIRE((r.beats[0] & 0x2) == 0x2);

        // 错误路径：窗口内未映射偏移 0x14 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kSpiUnmappedOff, kOpGet, 2, kBurstIncr, 8);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 8);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 9);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kTxDataVal);
    });

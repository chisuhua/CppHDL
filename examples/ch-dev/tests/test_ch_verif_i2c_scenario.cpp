// examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChI2c（ADR-106 dated addendum 2027-01-01 · V10 ·
// 路线 A：MMIO 对齐旧实际行为 · 串行引擎缺口已登记）。
// 契约：MemMappedDriver 绑 up（attach + total_single_outstanding）· 手推期望 ·
// 双后端；写副作用/事件锚点按路线 A 特化 = 「写掩码落地 + 串行事件抑制」
// （CTRL 写 0x07 → 读回 0x01 · i2c_sda/i2c_scl==1 · irq==0 · RX_DATA==0）+
// 错误路径（未映射偏移 SlaveErr(2)）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_i2c.h"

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

using Dut = ch::ch_dev::ChI2c<kAW, kIDW, kDW, kSW, kBase, kSize, 16>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

// 手推真值（激励与期望同源）
inline constexpr uint64_t kTxDataVal = 0xA5;
inline constexpr uint64_t kCtrlWriteVal = 0x07;   // START/STOP 位被 `~6` 掩掉 ⇒ 读回 0x01
inline constexpr uint64_t kCtrlReadBack = 0x01;
inline constexpr uint64_t kI2cUnmappedOff = 0x14;

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif i2c scenario: TX_DATA roundtrip, CTRL 0x07->0x01 route-A mask, serial event "
    "suppression, unmapped offset SlaveErr",
    "[ch-verif][dev][i2c][dual]", [&]() {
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
        // @observe: i2c_sda / i2c_scl / irq
        // 复位后：i2c_sda == 1 · i2c_scl == 1 · irq == 0
        sim.eval_combinational();
        REQUIRE(pv(sim, io.i2c_sda) == 1);
        REQUIRE(pv(sim, io.i2c_scl) == 1);
        REQUIRE(pv(sim, io.irq) == 0);

        // TX_DATA(0x08) 写 0xA5 → 读回 0xA5（仅低 8 位存储 · 读回零扩展）
        auto w = drv.write(kBase + 0x08, kTxDataVal, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 1);
        auto r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.resp.id == 2);
        REQUIRE(r.beats[0] == kTxDataVal);

        // 路线 A：写 CTRL 0x07 → 读回 0x01（START/STOP 被 ~6 掩掉）
        w = drv.write(kBase + 0x00, kCtrlWriteVal, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        r = drv.read(kBase + 0x00, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kCtrlReadBack);

        // 有界步进后：串行事件抑制（i2c_sda/scl 保持 1 · irq==0 · RX_DATA==0）
        for (int i = 0; i < 8; ++i) sched.step_once();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.i2c_sda) == 1);
        REQUIRE(pv(sim, io.i2c_scl) == 1);
        REQUIRE(pv(sim, io.irq) == 0);
        r = drv.read(kBase + 0x0C, kOpGet, 2, kBurstIncr, 5);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == 0);
        // STATUS(0x04) 稳态读 0x08（TX_EMPTY = 1 · 组合视图寄存一拍）
        r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == 0x08);

        // 错误路径：窗口内未映射偏移 0x14 → SlaveErr(2)（data=0 / corrupt=0 / id 回显）
        r = drv.read(kBase + kI2cUnmappedOff, kOpGet, 2, kBurstIncr, 7);
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == kRespSlaveErr);
        REQUIRE(r.beat_resps[0] == 2);
        REQUIRE(r.beats[0] == 0);
        REQUIRE(r.beat_corrupts[0] == false);
        REQUIRE(r.resp.resp == kRespSlaveErr);
        REQUIRE(r.resp.id == 7);
        // 错误后再合法读回 kRespOkay
        r = drv.read(kBase + 0x08, kOpGet, 2, kBurstIncr, 8);
        REQUIRE(r.resp.resp == kRespOkay);
        REQUIRE(r.beats[0] == kTxDataVal);
    });

// tests/test_ch_dev_periph_timer.cpp —— ChTimer 判据（V3 · 双后端 · 手推期望）
// enable 门控计数/超时 · STATUS.TIMEOUT W1C · irq = TIMEOUT

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_timer.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

using Timer = ch::ch_dev::ChTimer<kAW, kIDW, kDW, kSW, kBase, kSize, 32>;

DUAL_BACKEND_TEST_PAIR(
    Timer, "ch-dev timer: enable gates timeout, TIMEOUT W1C, irq = TIMEOUT",
    "[ch_dev][timer][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        reset(sim, io);

        // 复位值 + irq=0（旧 bug 的「复位后 STATUS=1 / irq=1」已修）
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 1) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // enable=0：LOAD=2 但 COUNT 不变、不超时
        bus_write_ok(sim, io, kBase + 0x00, 2, 0xF, 2);  // LOAD=2
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 2) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 3) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // enable=1（CTRL bit0）⇒ 有界步进后 TIMEOUT 置位、irq=1
        bus_write_ok(sim, io, kBase + 0x08, 1, 0xF, 4);
        {
            int guard = 0;
            while (pv(sim, io.irq) == 0 && guard < 32) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
            REQUIRE(pv(sim, io.irq) == 1);
        }
        const uint64_t status_set = bus_read_ok(sim, io, kBase + 0x0C, 5);
        REQUIRE((status_set & 0x1) == 0x1);

        // 停 enable 后再 W1C 清（写 1 清 bit0）
        bus_write_ok(sim, io, kBase + 0x08, 0, 0xF, 6);
        bus_write_ok(sim, io, kBase + 0x0C, 1, 0x1, 7);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 8) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // RO 写 COUNT ⇒ Okay 不改值
        const uint64_t cnt_before = bus_read_ok(sim, io, kBase + 0x04, 9);
        bus_write_ok(sim, io, kBase + 0x04, 0x77ull, 0xF, 10);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 11) == cnt_before);

        // 未映射偏移 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x20, 12, 0);
    });

// tests/test_ch_dev_periph_gpio.cpp —— ChGpio 判据（V3 · 双后端 · 手推期望）

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_gpio.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

using Gpio = ch::ch_dev::ChGpio<kAW, kIDW, kDW, kSW, kBase, kSize, 8>;

DUAL_BACKEND_TEST_PAIR(
    Gpio, "ch-dev gpio: register roundtrip, pins, irq, RO write Okay, unmapped SlaveErr",
    "[ch_dev][gpio][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.gpio_in, 0);
        reset(sim, io);

        // 复位值
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 1) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // DATA_OUT 写读 + 引脚
        bus_write_ok(sim, io, kBase + 0x00, 0x5Aull, 0xF, 2);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 2) == 0x5Aull);
        REQUIRE(pv(sim, io.gpio_out) == 0x5Aull);

        // DIRECTION 写读 + 引脚
        bus_write_ok(sim, io, kBase + 0x08, 0x0Full, 0xF, 3);
        REQUIRE(pv(sim, io.gpio_dir) == 0x0Full);

        // INTERRUPT → irq
        bus_write_ok(sim, io, kBase + 0x0C, 1, 0xF, 4);
        REQUIRE(pv(sim, io.irq) == 1);
        bus_write_ok(sim, io, kBase + 0x0C, 0, 0xF, 4);
        REQUIRE(pv(sim, io.irq) == 0);

        // DATA_IN 组合读 gpio_in（RO 写 ⇒ Okay 不改值）
        sim.set_input_value(io.gpio_in, 0xA5);
        sim.eval_combinational();
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 5) == 0xA5ull);
        bus_write_ok(sim, io, kBase + 0x04, 0xFFull, 0xF, 5);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 6) == 0xA5ull);

        // 未映射偏移 ⇒ SlaveErr（不别名）
        bus_read_err(sim, io, kBase + 0x10, 7, 0);
        // 窗口外 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + kSize, 8, 0);
    });

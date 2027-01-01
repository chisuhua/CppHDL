// tests/test_ch_dev_periph_i2c.cpp —— ChI2c 判据（V3 · 路线 A · 双后端 · 手推期望）
// MMIO 对齐旧实际行为：CTRL 写掩码 ~6（0x07 → 0x01）· STATUS 稳态 0x08 ·
// RX_DATA 恒 0 · i2c_sda/i2c_scl 恒 1 · irq 恒 0 · 已删两个 `_in` 引脚。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_i2c.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

using I2c = ch::ch_dev::ChI2c<kAW, kIDW, kDW, kSW, kBase, kSize, 16>;

DUAL_BACKEND_TEST_PAIR(
    I2c, "ch-dev i2c: route-A MMIO semantics (CTRL ~6 mask, STATUS 0x08, RX 0, irq 0)",
    "[ch_dev][i2c][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        reset(sim, io);

        // 复位后：CTRL=0 · TX_DATA=0 · PRESCALE=100 · RX_DATA=0 · STATUS 稳态 0x08
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 1) == 100);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == 0x08);

        // CTRL 写 0x07 ⇒ 读回 0x01（START/STOP 被 ~6 掩掉）
        bus_write_ok(sim, io, kBase + 0x00, 0x07, 0xF, 2);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 2) == 0x01);

        // TX_DATA 写读（8 bit）
        bus_write_ok(sim, io, kBase + 0x08, 0xA5, 0xF, 3);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 3) == 0xA5);

        // PRESCALE 写读（16 bit）
        bus_write_ok(sim, io, kBase + 0x10, 0x1234, 0xF, 4);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 4) == 0x1234);

        // RX_DATA 恒 0（RO 写 ⇒ Okay 不改值）
        bus_write_ok(sim, io, kBase + 0x0C, 0xFF, 0xF, 5);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 5) == 0);

        // 功能引脚：sda/scl 恒 1 · irq 恒 0
        for (int i = 0; i < 8; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.i2c_sda) == 1);
            REQUIRE(pv(sim, io.i2c_scl) == 1);
            REQUIRE(pv(sim, io.irq) == 0);
            sim.tick();
        }

        // 未映射偏移（> 0x10）⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x14, 6, 0);
    });

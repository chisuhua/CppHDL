// tests/test_ch_dev_periph_pwm.cpp —— ChPwm 判据（V3 · 双后端 · 手推期望）

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_pwm.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

using Pwm = ch::ch_dev::ChPwm<kAW, kIDW, kDW, kSW, kBase, kSize, 16, 4>;

DUAL_BACKEND_TEST_PAIR(
    Pwm, "ch-dev pwm: reset values, register roundtrip, outputs, irq, unmapped err",
    "[ch_dev][pwm][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        reset(sim, io);

        // 复位值（PERIOD=255 · DUTY=128 ×4 · ENABLE=0 · INTERRUPT=0）
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 255);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 1) == 128);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x14, 1) == 128);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x18, 1) == 128);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x1C, 1) == 128);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x20, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x24, 1) == 0);
        REQUIRE(pv(sim, io.pwm_out_0) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // ENABLE=0：计数器自由运行但 overflow 受 ENABLE 门控 ⇒ 不得自发置 INTERRUPT/irq
        // （默认 PERIOD=255 ⇒ 300 拍内至少一轮溢出）
        for (int i = 0; i < 300; ++i) {
            sim.tick();
            sim.eval_combinational();
        }
        REQUIRE(pv(sim, io.irq) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x24, 14) == 0);

        // 写读往返（4 通道）
        bus_write_ok(sim, io, kBase + 0x00, 4, 0xF, 2);   // PERIOD = 4
        bus_write_ok(sim, io, kBase + 0x10, 2, 0xF, 2);   // DUTY0 = 2
        bus_write_ok(sim, io, kBase + 0x14, 0, 0xF, 2);   // DUTY1 = 0
        bus_write_ok(sim, io, kBase + 0x18, 100, 0xF, 2); // DUTY2 = 100 (> period)
        bus_write_ok(sim, io, kBase + 0x1C, 1, 0xF, 2);   // DUTY3 = 1
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 3) == 4);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 3) == 2);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x14, 3) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x18, 3) == 100);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x1C, 3) == 1);

        // 使能通道 0/1/2/3
        bus_write_ok(sim, io, kBase + 0x20, 0xF, 0xF, 4);
        // 通道 1：duty=0 ⇒ 恒 0；通道 2：duty=100 > period ⇒ 恒 1
        for (int i = 0; i < 12; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.pwm_out_1) == 0);
            REQUIRE(pv(sim, io.pwm_out_2) == 1);
            sim.tick();
        }
        // 通道 0/3（有界窗口内应能看到 0 与 1 两种电平）
        bool saw_hi = false;
        bool saw_lo = false;
        for (int i = 0; i < 24; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.pwm_out_0) == 1) saw_hi = true; else saw_lo = true;
            sim.tick();
        }
        REQUIRE(saw_hi);
        REQUIRE(saw_lo);

        // INTERRUPT：溢出置 bit0 ⇒ irq=1；写 0 覆盖清除
        {
            int guard = 0;
            while (pv(sim, io.irq) == 0 && guard < 32) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
            REQUIRE(pv(sim, io.irq) == 1);
        }
        // 先把 PERIOD 设很大停掉溢出，再写 0 覆盖清 INTERRUPT ⇒ 保持 0
        bus_write_ok(sim, io, kBase + 0x00, 0xFFFF, 0xF, 7);
        bus_write_ok(sim, io, kBase + 0x24, 0, 0xF, 8);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x24, 9) == 0);

        // 未映射偏移 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x30, 10, 0);
    });

// tests/test_ch_dev_periph_spi.cpp —— ChSpi 判据（V3 · 双后端 · 手推期望）
// TX_DATA 为移位源 · CTRL.START/CLR_RX 写触发事件位读回 0 · cs/sclk 波形 · STATUS/irq

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_spi.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

using Spi = ch::ch_dev::ChSpi<kAW, kIDW, kDW, kSW, kBase, kSize, 8, 16>;

DUAL_BACKEND_TEST_PAIR(
    Spi, "ch-dev spi: CTRL START/CLR_RX event bits, transfer cs/sclk, STATUS",
    "[ch_dev][spi][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.spi_miso, 0);
        reset(sim, io);

        // 复位值
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 1) == 100);

        // CTRL=0x3（ENABLE+START）→ START 不存储（读回 0x1）
        bus_write_ok(sim, io, kBase + 0x0C, 0x3, 0xF, 2);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 2) == 0x1);
    });

DUAL_BACKEND_TEST_PAIR(
    Spi, "ch-dev spi: TX_DATA source, cs low during transfer, returns idle",
    "[ch_dev][spi][xfer][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.spi_miso, 0);
        reset(sim, io);

        // BAUD = 2（缩短传输窗口）
        bus_write_ok(sim, io, kBase + 0x10, 2, 0xF, 3);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 3) == 2);

        // TX_DATA = 0xA5
        bus_write_ok(sim, io, kBase + 0x00, 0xA5, 0xF, 4);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 4) == 0xA5);

        // 启动传输：CTRL = ENABLE|START (0x3)
        {
            auto &u = io.up;
            drive_wr_addr(sim, io, kBase + 0x0C, 5);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_addr_ready) == 1);
            sim.tick();
            sim.set_input_value(u.wr_addr_valid, 0);
            drive_wr_beat(sim, io, 0x3, 0xF, 1);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_beat_ready) == 1);
            sim.tick();  // commit 拍：start_pulse
            sim.set_input_value(u.wr_beat_valid, 0);
            sim.eval_combinational();
        }
        // 传输中：spi_cs 低（有界窗口内先看到低）
        bool saw_cs_low = false;
        int guard = 0;
        while (guard < 200) {
            sim.eval_combinational();
            if (pv(sim, io.spi_cs) == 0) saw_cs_low = true;
            if (saw_cs_low && pv(sim, io.spi_cs) == 1) break;
            sim.tick();
            ++guard;
        }
        REQUIRE(saw_cs_low);
        // 传输完成后回 idle（cs 高）
        sim.eval_combinational();
        REQUIRE(pv(sim, io.spi_cs) == 1);

        // CTRL 读回 = ENABLE（START 已读回 0）
        REQUIRE((bus_read_ok(sim, io, kBase + 0x0C, 6) & 0x3) == 0x1);
        // 未映射偏移 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x14, 7, 0);

        // irq 电平语义：INT_EN + RX_FULL ⇒ irq 保持 1 直到 CLR_RX（不是单拍脉冲）
        bus_write_ok(sim, io, kBase + 0x0C, 0x9, 0xF, 8);  // ENABLE|CLR_RX：清第一次传输的 RX_FULL
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);
        // 启动带 INT_EN 的传输：CTRL = ENABLE|START|INT_EN (0x7)
        {
            auto &u = io.up;
            drive_wr_addr(sim, io, kBase + 0x0C, 9);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_addr_ready) == 1);
            sim.tick();
            sim.set_input_value(u.wr_addr_valid, 0);
            drive_wr_beat(sim, io, 0x7, 0xF, 1);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_beat_ready) == 1);
            sim.tick();
            sim.set_input_value(u.wr_beat_valid, 0);
            sim.eval_combinational();
        }
        {
            // MISO 逐位手推：SCLK 每转高进入下一 bit，MSB 先收 ⇒ 0xB1
            const uint8_t rx_pattern = 0xB1;
            int bit_idx = 0;
            bool prev_low = true;
            bool saw_cs_low2 = false;
            int guard2 = 0;
            while (guard2 < 400) {
                sim.eval_combinational();
                const uint64_t sclk = pv(sim, io.spi_sclk);
                if (pv(sim, io.spi_cs) == 0) {
                    saw_cs_low2 = true;
                    if (sclk == 1 && prev_low && bit_idx < 8) {
                        sim.set_input_value(io.spi_miso,
                                            (rx_pattern >> (7 - bit_idx)) & 1);
                        sim.eval_combinational();
                        ++bit_idx;
                    }
                    prev_low = (sclk == 0);
                }
                if (saw_cs_low2 && pv(sim, io.spi_cs) == 1) break;
                sim.tick();
                ++guard2;
            }
            REQUIRE(saw_cs_low2);
            REQUIRE(bit_idx == 8);
        }
        // RX_FULL=1 且 INT_EN=1 ⇒ irq 电平保持（多拍仍 1）
        for (int i = 0; i < 4; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.irq) == 1);
            sim.tick();
        }
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 11) == 0xB1);
        REQUIRE((bus_read_ok(sim, io, kBase + 0x08, 12) & 0x4) == 0x4);
        // CLR_RX 清 RX_FULL（保留 INT_EN=1）⇒ irq 落 0
        bus_write_ok(sim, io, kBase + 0x0C, 0xD, 0xF, 10);  // ENABLE|INT_EN|CLR_RX
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);
    });

// tests/test_ch_dev_periph_uart.cpp —— ChUart 判据（V3 · 双后端 · 手推期望）
// 8N1 波形逐拍 · wstrb[0] 触发门控 · RX_DATA 读清在 rd_accept 拍 · STATUS/irq

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_uart.h"
#include "test_ch_dev_periph_common.h"

#include <vector>

using namespace ch_test_periph;

// BIT_PERIOD=2（每 bit 2 拍 · 手推逐拍）
using Uart = ch::ch_dev::ChUart<kAW, kIDW, kDW, kSW, kBase, kSize, 2>;

DUAL_BACKEND_TEST_PAIR(
    Uart, "ch-dev uart: TX 8N1 waveform (0xA5), wstrb gating, STATUS/irq",
    "[ch_dev][uart][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.uart_rx, 1);  // 空闲高
        reset(sim, io);

        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 1) == 0);
        REQUIRE(pv(sim, io.irq) == 0);
        // 复位后 STATUS bit0 TX_EMPTY = 1
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 1) == 1);

        // wstrb==0 写 TX_DATA：不触发 TX（uart_tx 保持空闲高）
        bus_write_ok(sim, io, kBase + 0x00, 0x5A, 0x0, 2);
        for (int i = 0; i < 6; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.uart_tx) == 1);
            sim.tick();
        }

        // 写 TX_DATA=0xA5（wstrb=0xF）→ 启动一帧：手推逐拍
        {
            auto &u = io.up;
            drive_wr_addr(sim, io, kBase + 0x00, 3);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_addr_ready) == 1);
            sim.tick();
            sim.set_input_value(u.wr_addr_valid, 0);
            drive_wr_beat(sim, io, 0xA5, 0xF, 1);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_beat_ready) == 1);
            sim.tick();  // commit 拍：tx_busy=1, phase=0（起始位）
            sim.set_input_value(u.wr_beat_valid, 0);
            sim.eval_combinational();

            std::vector<uint64_t> bits;
            bits.push_back(pv(sim, io.uart_tx));  // 起始位 = 0
            for (int k = 1; k <= 9; ++k) {  // 8 数据位 + 停止位：每 2 拍
                sim.tick();
                sim.tick();
                sim.eval_combinational();
                bits.push_back(pv(sim, io.uart_tx));
            }
            // 0xA5 = 1010_0101 → LSB 先出：1,0,1,0,0,1,0,1
            REQUIRE(bits.size() == 10);
            REQUIRE(bits[0] == 0);  // start
            REQUIRE(bits[1] == 1);
            REQUIRE(bits[2] == 0);
            REQUIRE(bits[3] == 1);
            REQUIRE(bits[4] == 0);
            REQUIRE(bits[5] == 0);
            REQUIRE(bits[6] == 1);
            REQUIRE(bits[7] == 0);
            REQUIRE(bits[8] == 1);
            REQUIRE(bits[9] == 1);  // stop
            // 帧结束后回空闲高
            sim.tick();
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.uart_tx) == 1);
        }

        // 同一次复位内背靠背第二帧：tx_start 重置相位 ⇒ 起始位立即出现（不再等 4-bit 绕回）
        {
            auto &u = io.up;
            drive_wr_addr(sim, io, kBase + 0x00, 5);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_addr_ready) == 1);
            sim.tick();
            sim.set_input_value(u.wr_addr_valid, 0);
            drive_wr_beat(sim, io, 0x5A, 0xF, 1);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_beat_ready) == 1);
            sim.tick();  // commit 拍：tx_busy=1、tx_phase 归 0（起始位）
            sim.set_input_value(u.wr_beat_valid, 0);
            sim.eval_combinational();
            REQUIRE(pv(sim, io.uart_tx) == 0);
        }

        // 部分 wstrb（仅 byte0）也触发 TX（复位后干净起点）
        reset(sim, io);
        bus_write_ok(sim, io, kBase + 0x00, 0x0F, 0x1, 4);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.uart_tx) == 0);  // 起始位
        // 等帧结束（有界）
        {
            int guard = 0;
            while (pv(sim, io.uart_tx) == 0 && guard < 40) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
        }
    });

DUAL_BACKEND_TEST_PAIR(
    Uart, "ch-dev uart: RX 8N1 receive (0xA5), RX_DATA read-clear at rd_accept",
    "[ch_dev][uart][rx][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.uart_rx, 1);
        reset(sim, io);

        // 起始位低 → detect
        sim.set_input_value(io.uart_rx, 0);
        sim.eval_combinational();
        sim.tick();  // T0：rx_state idle→start (div=0)
        sim.tick();  // T1
        sim.tick();  // T2 (div=2)
        // 8 数据位（LSB 先出）· 每 2 拍（手推采样点：T4/T6/.../T18）
        const uint64_t busyte = 0xA5;
        for (int k = 0; k < 8; ++k) {
            sim.set_input_value(io.uart_rx, (busyte >> k) & 1);
            sim.tick();
            sim.tick();
        }
        // 停止位高（T20 采样）
        sim.set_input_value(io.uart_rx, 1);
        sim.tick();
        sim.tick();
        sim.tick();  // status 寄存视图跟随一拍
        sim.eval_combinational();

        // STATUS: RX_VALID(bit1) = 1, TX_EMPTY(bit0) = 1
        const uint64_t st = bus_read_ok(sim, io, kBase + 0x08, 5);
        REQUIRE((st & 0x2) == 0x2);
        REQUIRE((st & 0x1) == 0x1);
        REQUIRE(pv(sim, io.irq) == 1);

        // 读 RX_DATA：返回收到的字节；读清在 rd_accept 拍
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 6) == busyte);

        // 读后 RX_VALID 清零（等一拍让 status 视图跟随）
        sim.tick();
        sim.eval_combinational();
        const uint64_t st2 = bus_read_ok(sim, io, kBase + 0x08, 7);
        REQUIRE((st2 & 0x2) == 0);
        REQUIRE(pv(sim, io.irq) == 0);
    });

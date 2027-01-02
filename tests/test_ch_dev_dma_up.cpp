// tests/test_ch_dev_dma_up.cpp —— ChDma `up` 面寄存器语义 / 协议判据（V3 · 双后端 · 手推期望）
// ⚠ 测试注释不写带 `rst_n` 的组件类名（用「DMA 本体」角色名）。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "test_ch_dev_dma_common.h"

using namespace ch_test_dma;
using ch_test_periph::bus_read_err;
using ch_test_periph::bus_read_ok;
using ch_test_periph::bus_write_err;
using ch_test_periph::bus_write_ok;
using ch_test_periph::drive_rd_req;
using ch_test_periph::drive_wr_addr;
using ch_test_periph::drive_wr_beat;
using ch_test_periph::idle;
using ch_test_periph::reset;

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma up: registers, CTRL triggers, STATUS snapshot/RO, id echo, latch, errors",
    "[ch_dev][dma][up][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        // ── 复位值 / CTRL 读 0 / irq 0 ──────────────────────────────────
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 2) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 3) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 4) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 5) == 0);
        REQUIRE(pv(sim, io.irq) == 0);

        // ── 配置寄存器 RW + 字节道 + wstrb==0 不改值 ───────────────────
        bus_write_ok(sim, io, kBase + 0x08, 0x12345678ull, 0xF, 1);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 2) == 0x12345678ull);
        bus_write_ok(sim, io, kBase + 0x08, 0x0000AA00ull, 0x2, 3);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 4) == 0x1234AA78ull);
        bus_write_ok(sim, io, kBase + 0x08, 0xFFFFFFFFull, 0x0, 5);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 6) == 0x1234AA78ull);

        // ── CTRL 写触发：wstrb==0 / 非 byte0 道不触发 ──────────────────
        bus_write_ok(sim, io, kBase + 0x10, 4, 0xF, 7);  // LENGTH=4（1 字）
        bus_write_ok(sim, io, kBase + 0x00, 1, 0x0, 8);  // wstrb==0
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 9) == 0);
        bus_write_ok(sim, io, kBase + 0x00, 1, 0x2, 10);  // 仅 byte1 道
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 11) == 0);

        // ── STATUS 写 = RO 写 Okay 不改值 ──────────────────────────────
        bus_write_ok(sim, io, kBase + 0x04, 0xFFFFFFFFull, 0xF, 12);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 13) == 0);

        // ── 未映射 / 窗口外 / 未对齐 ⇒ SlaveErr（禁别名）────────────────
        bus_read_err(sim, io, kBase + 0x14, 14, 0);
        bus_write_err(sim, io, kBase + 0x14, 15, 0);
        bus_read_err(sim, io, kBase + kSize, 0x1, 0);  // WindowBase+0x1000 不别名 CTRL
        bus_read_err(sim, io, kBase + 0x02, 0x2, 0);   // 未对齐

        // ── 错误响应反压保持（ready==0 ≥2 拍）+ id 回显 + data=0 ─────
        sim.set_input_value(io.up.rd_beat_ready, 0);
        drive_rd_req(sim, io, kBase + 0x14, 0x9, kOpGet, 2, 1);  // len=1 ⇒ 2 拍
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.rd_req_valid, 0);
        for (int k = 0; k < 3; ++k) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
            REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
            REQUIRE(pv(sim, io.up.rd_beat_id) == 0x9);
            REQUIRE(pv(sim, io.up.rd_beat_data) == 0);
            REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
            REQUIRE(pv(sim, io.up.rd_beat_last) == 0);
            sim.tick();
        }
        sim.set_input_value(io.up.rd_beat_ready, 1);
        for (int k = 0; k < 2; ++k) {
            sim.eval_combinational();
            REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
            REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
            REQUIRE(pv(sim, io.up.rd_beat_last) == (k == 1 ? 1 : 0));
            sim.tick();
        }
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

        // ── 非零 id 回显（IDW=4, id=0xB）───────────────────────────────
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 0xB) == 0x1234AA78ull);

        // ── 地址锁存判别：wr_addr 握手后改活地址为 B ⇒ 仍只落锁存 A ──
        drive_wr_addr(sim, io, kBase + 0x08, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_valid, 0);
        sim.set_input_value(io.up.wr_addr_addr, kBase + 0x0C);
        drive_wr_beat(sim, io, 0x11223344ull, 0xF, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_addr, kBase + 0x08);
        sim.eval_combinational();
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 1) == 0x11223344ull);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 2) == 0);

        // ── up 读写合计互斥 ────────────────────────────────────────────
        sim.set_input_value(io.up.rd_beat_ready, 0);
        drive_rd_req(sim, io, kBase + 0x04, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);  // 读优先：rd_valid=1 时 wr 不得同时被接受
        sim.tick();
        sim.set_input_value(io.up.rd_req_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
        sim.set_input_value(io.up.rd_beat_ready, 1);
        sim.tick();
        sim.eval_combinational();

        sim.set_input_value(io.up.wr_resp_ready, 0);
        drive_wr_addr(sim, io, kBase + 0x10, 2);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_valid, 0);
        drive_wr_beat(sim, io, 7, 0xF, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        drive_rd_req(sim, io, kBase + 0x04, 3);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        sim.set_input_value(io.up.rd_req_valid, 0);
        sim.set_input_value(io.up.wr_resp_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);

        // ── 直连 up 非法 opcode / size / len / burst 的精确响应 ────────
        drive_rd_req(sim, io, kBase + 0x04, 0x5, kOpGet, 2, 0, kBurstWrap);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.rd_req_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 0x5);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

        // ── valid 不组合依赖 ready（fanin 判据）───────────────────────
        REQUIRE(!valid_fanin_hits_any(io.down.rd_req_valid.impl(),
                                      {io.down.rd_req_ready.impl()}));
        REQUIRE(!valid_fanin_hits_any(io.down.wr_addr_valid.impl(),
                                      {io.down.wr_addr_ready.impl()}));
        REQUIRE(!valid_fanin_hits_any(io.down.wr_beat_valid.impl(),
                                      {io.down.wr_beat_ready.impl()}));
        (void)ds;
    });

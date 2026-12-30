// tests/test_ch_verif_driver.cpp
//
// `MemMappedDriver` / `MemMappedResponder` / `MemMappedScheduler` 行为判据
// （ADR-104 · 契约详文 · design.md §2.2–§2.6 · improvement V1/V2/V3/V4/B-1..B-10）。
//
// ⚠️ 期望值全部手推（禁抄仿真输出）；核心路径走 `DUAL_BACKEND_TEST_PAIR`。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "codegen_verilog.h"
#include "external_tool_helpers.h"

#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::ch_verif;
using namespace ch_verif_test;

namespace {

using Loop = MemMappedLoopDut<32, 4, 32, 4>;
using Drv = MemMappedDriver<32, 4, 32, 4>;
using Rsp = MemMappedResponder<32, 4, 32, 4>;

// 具名 DUT ①：片上 RAM 从端（0x8000_0000 · 64B 窗口 = 16 字）
constexpr uint64_t kRamBase = 0x8000'0000ull;
using RamDut = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 16, kRamBase, 64>;

// 具名 DUT ②：片上寄存器块（RW @0x00 · RO @0x04 =5 · W1C @0x08 =0xF）
constexpr uint64_t kRegBase = 0x1000'0000ull;
using RegAccess = ch::ch_dev::RegAccess;
template <unsigned OFFSET, unsigned WIDTH, uint64_t RESET, RegAccess ACCESS>
using RegEnt = ch::ch_dev::RegEntry<OFFSET, WIDTH, RESET, ACCESS>;
using RegSpec = ch::ch_dev::ChRegSpec<
    kRegBase, 0x1000, RegEnt<0x00, 32, 0x00000000ull, RegAccess::RW>,
    RegEnt<0x04, 32, 0x00000005ull, RegAccess::RO>,
    RegEnt<0x08, 32, 0x0000000Full, RegAccess::W1C>>;
using RegDut = ch::ch_dev::ChMemMappedRegBlock<32, 4, 32, 4, RegSpec>;

} // namespace

// ── V1 位宽边界已由 compile-fail TU 覆盖；V2 绑定 / 空闲值 ─────────────────

TEST_CASE("ch-verif driver rejects an internally driven port", "[ch-verif][driver]") {
    // @expect-source: protocol-invariant
    // @observe: up.rd_req_addr (binding guard)
    using DrivenDut = DrivenInputDut<32, 4, 32, 4>;
    ch::ch_device<DrivenDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    REQUIRE_THROWS_AS(Drv(sim, io.up), binding_error);
    REQUIRE_THROWS_AS(Drv(sim, io.up), std::logic_error);
}

TEST_CASE("ch-verif driver rejects duplicate binding on the same leaf", "[ch-verif][driver]") {
    // @expect-source: protocol-invariant
    // @observe: up.rd_req_valid (binding guard)
    ch::ch_device<Loop> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    Drv first(sim, io.up);
    REQUIRE_THROWS_AS(Drv(sim, io.up), binding_error);
    // 同一 sim 中不同 face（up vs down）可各自绑定一个角色
    REQUIRE_NOTHROW(Rsp(sim, io.down));
}

TEST_CASE("ch-verif idle values match the contract table", "[ch-verif][driver][responder]") {
    // @expect-source: protocol-invariant
    // @observe: up.rd_req_valid / down.rd_beat_valid (idle table)
    ch::ch_device<Loop> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    (void)drv;
    (void)rsp;

    // Driver 20 叶：3 个本角色 ready=1 · valid=0 · wr_beat_last=1 · 合法 payload 默认
    REQUIRE(pv(sim, io.up.rd_req_addr) == 0);
    REQUIRE(pv(sim, io.up.rd_req_opcode) == canonical::kOpGet);
    REQUIRE(pv(sim, io.up.rd_req_size) == 2);
    REQUIRE(pv(sim, io.up.rd_req_len) == 0);
    REQUIRE(pv(sim, io.up.rd_req_burst) == canonical::kBurstIncr);
    REQUIRE(pv(sim, io.up.rd_req_id) == 0);
    REQUIRE(pv(sim, io.up.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_addr_addr) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_opcode) == canonical::kOpPutFull);
    REQUIRE(pv(sim, io.up.wr_addr_size) == 2);
    REQUIRE(pv(sim, io.up.wr_addr_len) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_burst) == canonical::kBurstIncr);
    REQUIRE(pv(sim, io.up.wr_addr_id) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_data) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_wstrb) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_last) == 1);
    REQUIRE(pv(sim, io.up.wr_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_ready) == 1);

    // Responder 13 叶：3 个 ready=1 · valid=0 · 默认 Okay
    REQUIRE(pv(sim, io.down.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.down.rd_beat_data) == 0);
    REQUIRE(pv(sim, io.down.rd_beat_resp) == canonical::kRespOkay);
    REQUIRE(pv(sim, io.down.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.down.rd_beat_id) == 0);
    REQUIRE(pv(sim, io.down.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.down.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.down.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_resp_resp) == canonical::kRespOkay);
    REQUIRE(pv(sim, io.down.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.down.wr_resp_id) == 0);
    REQUIRE(pv(sim, io.down.wr_resp_valid) == 0);
}

// ── V3 单拍读 ──────────────────────────────────────────────────────────────

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver single read returns data and resp",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x80000000ull, {0xBEu, 0xBAu, 0xFEu, 0xCAu});

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_data
    auto r = drv.read(0x80000000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 7);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0xCAFEBABEull);
    REQUIRE(r.beat_resps.size() == 1);
    REQUIRE(r.beat_resps[0] == canonical::kRespOkay);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(r.resp.id == 7);
    REQUIRE(r.last_seen);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver write then read back via responder",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data
    auto w = drv.write(0x80000008ull, 0xA1B2C3D4ull, 0xFu, canonical::kOpPutFull, 2,
                       canonical::kBurstIncr, 3);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(w.id == 3);
    auto r = drv.read(0x80000008ull, canonical::kOpGet, 2, canonical::kBurstIncr, 5);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0xA1B2C3D4ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0x80000008ull, 4) ==
            std::vector<std::uint8_t>{0xD4u, 0xC3u, 0xB2u, 0xA1u});
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver tolerates backpressure and collects multi-beat",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x80000000ull, {0x44u, 0x33u, 0x22u, 0x11u});
    rsp.preload(0x80000004ull, {0x88u, 0x77u, 0x66u, 0x55u});
    unsigned ready_calls = 0;
    rsp.set_ready_script([&ready_calls](unsigned c) {
        ++ready_calls;
        return (c % 2) == 1;
    });

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_data
    auto r = drv.read(0x80000000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 9, 1);
    REQUIRE(r.beats.size() == 2);
    REQUIRE(r.beats[0] == 0x11223344ull);
    REQUIRE(r.beats[1] == 0x55667788ull);
    REQUIRE(r.beat_ids.size() == 2);
    REQUIRE(r.beat_ids[0] == 9);
    REQUIRE(r.beat_ids[1] == 9);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(r.resp.id == 9);
    REQUIRE(ready_calls >= 2);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver keeps intermediate beat errors visible",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x1000ull, {0x44u, 0x33u, 0x22u, 0x11u});
    rsp.preload(0x1004ull, {0x88u, 0x77u, 0x66u, 0x55u});
    rsp.inject_error(0x1000ull, canonical::kRespSlaveErr, false);

    // @expect-source: hand-derived
    // @observe: up.rd_beat_resp
    auto r = drv.read(0x1000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 1, 1);
    REQUIRE(r.beat_resps.size() == 2);
    REQUIRE(r.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(r.beat_resps[1] == canonical::kRespOkay);
    REQUIRE(r.beats[0] == 0u);
    REQUIRE(r.beats[1] == 0x55667788ull);
    // 中间拍错误不得被末拍 Okay 掩盖
    REQUIRE(r.resp.resp == canonical::kRespSlaveErr);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver surfaces corrupt flag", "[ch-verif][driver][dual]",
                       [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x2000ull, {0x78u, 0x56u, 0x34u, 0x12u});
    rsp.inject_error(0x2000ull, canonical::kRespOkay, true);

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_corrupt
    auto r = drv.read(0x2000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 2);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0x12345678ull);
    REQUIRE(r.beat_corrupts.size() == 1);
    REQUIRE(r.beat_corrupts[0]);
    REQUIRE(r.resp.corrupt);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
});

// ── V3 last 位置 / 拍数 / 超时协议断言（手动对端）──────────────────────────

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver throws protocol_error on early last",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    loop_idle_down_inputs(sim, io);
    Drv drv(sim, io.up);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);

    // @expect-source: protocol-invariant
    // @observe: up.rd_beat_last
    auto t = drv.submit_read(0x80000000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 4, 1);
    sched.step_once();  // 请求被接受

    sim.set_input_value(io.down.rd_beat_data, 0xAAull);
    sim.set_input_value(io.down.rd_beat_resp, canonical::kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_id, 4);
    sim.set_input_value(io.down.rd_beat_last, 1);  // len=1 却第 1 拍就 last
    sim.set_input_value(io.down.rd_beat_valid, 1);

    bool threw = false;
    try {
        sched.step_once();
    } catch (const protocol_error &e) {
        threw = true;
        const std::string text(e.what());
        REQUIRE(text.find("MemMappedDriver.rd_beat") != std::string::npos);
        REQUIRE(text.find("expected=") != std::string::npos);
        REQUIRE(text.find("actual=") != std::string::npos);
    }
    REQUIRE(threw);
    REQUIRE(drv.read_done(t) == false);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver throws protocol_error when last is missing",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    loop_idle_down_inputs(sim, io);
    Drv drv(sim, io.up);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);

    // @expect-source: protocol-invariant
    // @observe: up.rd_beat_last
    auto t = drv.submit_read(0x80000000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 4, 0);
    sched.step_once();  // 请求被接受

    sim.set_input_value(io.down.rd_beat_data, 0xAAull);
    sim.set_input_value(io.down.rd_beat_resp, canonical::kRespOkay);
    sim.set_input_value(io.down.rd_beat_id, 4);
    sim.set_input_value(io.down.rd_beat_last, 0);  // len=0 却未拉 last
    sim.set_input_value(io.down.rd_beat_valid, 1);

    REQUIRE_THROWS_AS(sched.step_once(), protocol_error);
    REQUIRE(drv.read_done(t) == false);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver throws protocol_error on id echo mismatch",
                       "[ch-verif][driver][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    loop_idle_down_inputs(sim, io);
    Drv drv(sim, io.up);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);

    // @expect-source: protocol-invariant
    // @observe: up.rd_beat_id
    auto t = drv.submit_read(0x80000000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 4, 0);
    sched.step_once();
    sim.set_input_value(io.down.rd_beat_data, 0xAAull);
    sim.set_input_value(io.down.rd_beat_resp, canonical::kRespOkay);
    sim.set_input_value(io.down.rd_beat_id, 5);  // 回显错（期望 4）
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    REQUIRE_THROWS_AS(sched.step_once(), protocol_error);
    REQUIRE(drv.read_done(t) == false);
});

TEST_CASE("ch-verif scheduler timeout and max_cycles==0 boundary", "[ch-verif][driver]") {
    // @expect-source: protocol-invariant
    // @observe: MemMappedScheduler state (timeout)
    ch::ch_device<Loop> dev;
    ch::Simulator sim(dev.context());
    MemMappedScheduler sched(sim);
    REQUIRE_NOTHROW(sched.run_until([] { return true; }, 0));
    REQUIRE_THROWS_AS(sched.run_until([] { return false; }, 0), timeout_error);
    bool threw = false;
    try {
        sched.run_until([] { return false; }, 2, "MemMappedDriver.rd_beat | test");
    } catch (const timeout_error &e) {
        threw = true;
        const std::string text(e.what());
        REQUIRE(text.find("MemMappedDriver.rd_beat") != std::string::npos);
        REQUIRE(text.find("expected=") != std::string::npos);
        REQUIRE(text.find("actual=") != std::string::npos);
    }
    REQUIRE(threw);
}

// ── V3 写通道：W 先于 AW / 双 valid 独立握手 / 逐拍 data·wstrb / 原始入口 ───

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver write allows W beat before AW handshake",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.set_wr_addr_ready(false);

    // @expect-source: hand-derived
    // @observe: down.wr_beat_valid / down.wr_addr_valid
    auto t = drv.submit_write(0x3000ull, {MemMappedWrBeatSpec{0x11223344ull, 0xFu, true}},
                              canonical::kOpPutFull, 2, canonical::kBurstIncr, 6, 0);
    sched.step_once();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sched.step_once();
    // W 已被接受 ⇒ beat valid 撤销；AW 仍保持 valid 等待 ready
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    REQUIRE(drv.write_done(t) == false);

    rsp.set_wr_addr_ready(true);
    for (int i = 0; i < 10 && !drv.write_done(t); ++i) sched.step_once();
    REQUIRE(drv.write_done(t));
    REQUIRE(drv.write_result(t).resp == canonical::kRespOkay);
    REQUIRE(drv.write_result(t).id == 6);
    REQUIRE(rsp.peek(0x3000ull, 4) ==
            std::vector<std::uint8_t>{0x44u, 0x33u, 0x22u, 0x11u});
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver sends per-beat data/wstrb including wstrb=0",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x2004ull, {0x0Cu, 0x0Du, 0x0Eu, 0x0Fu});
    rsp.preload(0x2008ull, {0x00u, 0x00u, 0x00u, 0x00u});

    // @expect-source: hand-derived
    // @observe: up.wr_beat_data / up.wr_beat_wstrb
    std::vector<MemMappedWrBeatSpec> beats;
    beats.push_back(MemMappedWrBeatSpec{0xAABBCCDDull, 0xFu, false});
    beats.push_back(MemMappedWrBeatSpec{0x11223344ull, 0x0u, false});
    beats.push_back(MemMappedWrBeatSpec{0x55667788ull, 0x3u, true});
    auto w = drv.write_beats(0x2000ull, beats, canonical::kOpPutFull, 2,
                             canonical::kBurstIncr, 8, 2);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(w.id == 8);
    REQUIRE(rsp.peek(0x2000ull, 4) ==
            std::vector<std::uint8_t>{0xDDu, 0xCCu, 0xBBu, 0xAAu});
    // 中间拍 wstrb=0 ⇒ 邻字保持原值（无 RMW）
    REQUIRE(rsp.peek(0x2004ull, 4) ==
            std::vector<std::uint8_t>{0x0Cu, 0x0Du, 0x0Eu, 0x0Fu});
    REQUIRE(rsp.peek(0x2008ull, 4) ==
            std::vector<std::uint8_t>{0x88u, 0x77u, 0x00u, 0x00u});
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver low-level raw write returns SlaveErr",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);

    // @expect-source: protocol-invariant
    // @observe: up.wr_resp_resp
    MemMappedWrBeatRaw beat(0x12345678ull, 0x0u, true);
    // ① 保留 opcode
    MemMappedWrAddrRaw raw_rsv(0x4000ull, 6, 2, 0, canonical::kBurstIncr, 11);
    auto r1 = drv.write_raw(raw_rsv, beat);
    REQUIRE(r1.resp == canonical::kRespSlaveErr);
    REQUIRE(r1.id == 11);
    // ② kBurstWrap
    MemMappedWrAddrRaw raw_wrap(0x4000ull, canonical::kOpPutFull, 2, 0,
                                canonical::kBurstWrap, 12);
    auto r2 = drv.write_raw(raw_wrap, beat);
    REQUIRE(r2.resp == canonical::kRespSlaveErr);
    REQUIRE(r2.id == 12);
    // ③ 超 size
    MemMappedWrAddrRaw raw_big(0x4000ull, canonical::kOpPutFull, 3, 0,
                               canonical::kBurstIncr, 13);
    auto r3 = drv.write_raw(raw_big, beat);
    REQUIRE(r3.resp == canonical::kRespSlaveErr);
    REQUIRE(r3.id == 13);

    // 读侧同样原样透传 opcode / burst（返回 SlaveErr 而非断言）
    auto rd = drv.read(0x4000ull, 6, 2, canonical::kBurstIncr, 14);
    REQUIRE(rd.beats.size() == 1);
    REQUIRE(rd.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rd.resp.resp == canonical::kRespSlaveErr);
    auto rd2 = drv.read(0x4000ull, canonical::kOpGet, 2, canonical::kBurstWrap, 15);
    REQUIRE(rd2.beat_resps[0] == canonical::kRespSlaveErr);
});

// ── V3 顺序契约：同方向排队 / 读并行 / total_single_outstanding ────────────

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver queues second same-direction submit",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x5000ull, {0x01u, 0x02u, 0x03u, 0x04u});
    rsp.preload(0x5004ull, {0x05u, 0x06u, 0x07u, 0x08u});

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_data
    auto t1 = drv.submit_read(0x5000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 1);
    auto t2 = drv.submit_read(0x5004ull, canonical::kOpGet, 2, canonical::kBurstIncr, 2);
    sched.run(64);
    REQUIRE(drv.read_done(t1));
    REQUIRE(drv.read_done(t2));
    REQUIRE(drv.read_result(t1).beats[0] == 0x04030201ull);
    REQUIRE(drv.read_result(t2).beats[0] == 0x08070605ull);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver allows read and write in parallel with same id",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x6000ull, {0xAAu, 0xBBu, 0xCCu, 0xDDu});

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data / up.wr_resp_resp
    auto tr = drv.submit_read(0x6000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 3);
    auto tw = drv.submit_write(0x6004ull, {MemMappedWrBeatSpec{0x01020304ull, 0xFu, true}},
                               canonical::kOpPutFull, 2, canonical::kBurstIncr, 3, 0);
    sched.run(64);
    REQUIRE(drv.read_done(tr));
    REQUIRE(drv.write_done(tw));
    REQUIRE(drv.read_result(tr).beats[0] == 0xDDCCBBAAull);
    REQUIRE(drv.write_result(tw).resp == canonical::kRespOkay);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif driver total_single_outstanding serialises read and write",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    drv.set_total_single_outstanding(true);
    rsp.set_rd_req_ready(false);  // 扣住读请求，迫使其占住 total owner

    // @expect-source: protocol-invariant
    // @observe: down.wr_addr_valid / up.rd_req_ready
    auto tr = drv.submit_read(0x7000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 1);
    auto tw = drv.submit_write(0x7004ull, {MemMappedWrBeatSpec{0x1234ull, 0xFu, true}},
                               canonical::kOpPutFull, 2, canonical::kBurstIncr, 2, 0);
    sched.step_once();
    // 读先提交 ⇒ 占住唯一在途槽位；写不得发出（wr_addr_valid 恒低）
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);

    rsp.set_rd_req_ready(true);
    sched.run(64);
    REQUIRE(drv.read_done(tr));
    REQUIRE(drv.write_done(tw));
});

// ── B-1 复位中止 + Responder 保留存储 ──────────────────────────────────────

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif reset aborts in-flight read and preserves responder storage",
                       "[ch-verif][driver][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv drv(sim, io.up);
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    rsp.preload(0x8000ull, {0x10u, 0x20u, 0x30u, 0x40u});
    drv.set_rd_beat_ready(false);  // 扣住响应 ⇒ 事务保持在途

    // @expect-source: protocol-invariant
    // @observe: up.rd_beat_valid / down.rd_beat_valid
    auto t = drv.submit_read(0x8000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 5);
    for (int i = 0; i < 3; ++i) sched.step_once();
    REQUIRE(drv.read_done(t) == false);
    REQUIRE(pv(sim, io.down.rd_beat_valid) == 1);

    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    REQUIRE(sched.reset_active());
    REQUIRE(drv.read_done(t));
    REQUIRE_THROWS_AS(drv.read_result(t), reset_abort_error);
    REQUIRE(rsp.peek(0x8000ull, 4) ==
            std::vector<std::uint8_t>{0x10u, 0x20u, 0x30u, 0x40u});
    REQUIRE(pv(sim, io.down.rd_beat_valid) == 0);

    // 释放复位后新事务正常
    sim.set_input_value(io.rst_n, 1);
    drv.set_rd_beat_ready(true);
    sched.step_once();  // 让复位释放被采样
    auto r = drv.read(0x8000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 6);
    REQUIRE(r.beats[0] == 0x40302010ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
});

// ══════════════════════════════════════════════════════════════════
// Task 12 ①：具名 DUT —— 片上 RAM 从端（Driver 对真实 DUT）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(RamDut, "ch-verif ram dut: write/read back, illegal frames return SlaveErr",
                       "[ch-verif][driver][ram][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.direct_we, 0);
    sim.set_input_value(io.direct_addr, 0);
    sim.set_input_value(io.direct_data, 0);
    Drv drv(sim, io.up);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    drv.set_total_single_outstanding(true);

    // 复位脉冲（从端状态机与寄存器初始化）
    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    sim.set_input_value(io.rst_n, 1);
    sched.step_once();

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data / up.wr_resp_resp
    auto w = drv.write(kRamBase + 0x8, 0xA1B2C3D4ull, 0xFu, canonical::kOpPutFull, 2,
                       canonical::kBurstIncr, 3);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(w.id == 3);
    auto r = drv.read(kRamBase + 0x8, canonical::kOpGet, 2, canonical::kBurstIncr, 5);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0xA1B2C3D4ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(r.resp.id == 5);

    // 非法 size（size_log2=1 ≠ 2）⇒ SlaveErr + id 回显
    auto rsize = drv.read(kRamBase + 0x8, canonical::kOpGet, 1, canonical::kBurstIncr, 6);
    REQUIRE(rsize.beats.size() == 1);
    REQUIRE(rsize.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rsize.resp.resp == canonical::kRespSlaveErr);
    REQUIRE(rsize.resp.id == 6);

    // 非法 len（len=1 ⇒ 2 拍 SlaveErr，末拍 last）
    auto rlen = drv.read(kRamBase + 0x8, canonical::kOpGet, 2, canonical::kBurstIncr, 7, 1);
    REQUIRE(rlen.beats.size() == 2);
    REQUIRE(rlen.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rlen.beat_resps[1] == canonical::kRespSlaveErr);
    REQUIRE(rlen.resp.resp == canonical::kRespSlaveErr);
    REQUIRE(rlen.resp.id == 7);

    // 非法 burst（kBurstWrap）⇒ SlaveErr
    auto rburst = drv.read(kRamBase + 0x8, canonical::kOpGet, 2, canonical::kBurstWrap, 8);
    REQUIRE(rburst.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rburst.resp.id == 8);

    // 非法 opcode（保留 6）⇒ SlaveErr
    auto rop = drv.read(kRamBase + 0x8, 6, 2, canonical::kBurstIncr, 9);
    REQUIRE(rop.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rop.resp.id == 9);

    // 非法写：size / burst / opcode / len（排空至 last 后 SlaveErr）
    auto wsize = drv.write(kRamBase + 0x8, 0xFFFFFFFFull, 0xFu, canonical::kOpPutFull, 1,
                           canonical::kBurstIncr, 10);
    REQUIRE(wsize.resp == canonical::kRespSlaveErr);
    REQUIRE(wsize.id == 10);
    auto wburst = drv.write(kRamBase + 0x8, 0xFFFFFFFFull, 0xFu, canonical::kOpPutFull, 2,
                            canonical::kBurstWrap, 11);
    REQUIRE(wburst.resp == canonical::kRespSlaveErr);
    REQUIRE(wburst.id == 11);
    auto wop = drv.write(kRamBase + 0x8, 0xFFFFFFFFull, 0xFu, 6, 2, canonical::kBurstIncr, 12);
    REQUIRE(wop.resp == canonical::kRespSlaveErr);
    REQUIRE(wop.id == 12);
    std::vector<MemMappedWrBeatSpec> two_beats;
    two_beats.push_back(MemMappedWrBeatSpec{0x11111111ull, 0xFu, false});
    two_beats.push_back(MemMappedWrBeatSpec{0x22222222ull, 0xFu, true});
    auto wlen = drv.write_beats(kRamBase + 0x8, two_beats, canonical::kOpPutFull, 2,
                                canonical::kBurstIncr, 13, 1);
    REQUIRE(wlen.resp == canonical::kRespSlaveErr);
    REQUIRE(wlen.id == 13);

    // 非法写不得污染原值
    auto rafter = drv.read(kRamBase + 0x8, canonical::kOpGet, 2, canonical::kBurstIncr, 14);
    REQUIRE(rafter.beats[0] == 0xA1B2C3D4ull);
    REQUIRE(rafter.resp.resp == canonical::kRespOkay);
});

// ══════════════════════════════════════════════════════════════════
// Task 12 ②：具名 DUT —— 片上寄存器块（RO / W1C / RW）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(RegDut, "ch-verif regblock dut: RO write is Okay and unchanged; W1C clears bits",
                       "[ch-verif][driver][regblock][dual]", [&]() {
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
    // @observe: up.rd_beat_data / up.wr_resp_resp
    auto r_rw = drv.read(kRegBase + 0x00, canonical::kOpGet, 2, canonical::kBurstIncr, 1);
    REQUIRE(r_rw.beats[0] == 0x00000000ull);
    auto w_rw = drv.write(kRegBase + 0x00, 0x12345678ull, 0xFu, canonical::kOpPutFull, 2,
                          canonical::kBurstIncr, 2);
    REQUIRE(w_rw.resp == canonical::kRespOkay);
    REQUIRE(w_rw.id == 2);
    auto r_rw2 = drv.read(kRegBase + 0x00, canonical::kOpGet, 2, canonical::kBurstIncr, 3);
    REQUIRE(r_rw2.beats[0] == 0x12345678ull);
    REQUIRE(r_rw2.resp.id == 3);

    // RO：写返回 Okay 但值不变（reset = 5）
    auto r_ro = drv.read(kRegBase + 0x04, canonical::kOpGet, 2, canonical::kBurstIncr, 4);
    REQUIRE(r_ro.beats[0] == 0x00000005ull);
    auto w_ro = drv.write(kRegBase + 0x04, 0xDEADBEEFull, 0xFu, canonical::kOpPutFull, 2,
                          canonical::kBurstIncr, 5);
    REQUIRE(w_ro.resp == canonical::kRespOkay);
    REQUIRE(w_ro.id == 5);
    auto r_ro2 = drv.read(kRegBase + 0x04, canonical::kOpGet, 2, canonical::kBurstIncr, 6);
    REQUIRE(r_ro2.beats[0] == 0x00000005ull);

    // W1C：写 1 清位（0xF 写 0x5 ⇒ 0xA）；写 0 保持
    auto r_w1c = drv.read(kRegBase + 0x08, canonical::kOpGet, 2, canonical::kBurstIncr, 7);
    REQUIRE(r_w1c.beats[0] == 0x0000000Full);
    auto w_w1c = drv.write(kRegBase + 0x08, 0x00000005ull, 0xFu, canonical::kOpPutFull, 2,
                           canonical::kBurstIncr, 8);
    REQUIRE(w_w1c.resp == canonical::kRespOkay);
    REQUIRE(w_w1c.id == 8);
    auto r_w1c2 = drv.read(kRegBase + 0x08, canonical::kOpGet, 2, canonical::kBurstIncr, 9);
    REQUIRE(r_w1c2.beats[0] == 0x0000000Aull);
    auto w_w1c0 = drv.write(kRegBase + 0x08, 0x00000000ull, 0xFu, canonical::kOpPutFull, 2,
                            canonical::kBurstIncr, 10);
    REQUIRE(w_w1c0.resp == canonical::kRespOkay);
    auto r_w1c3 = drv.read(kRegBase + 0x08, canonical::kOpGet, 2, canonical::kBurstIncr, 11);
    REQUIRE(r_w1c3.beats[0] == 0x0000000Aull);

    // 非法 len（len=1）⇒ 错误多拍 framing：恰 2 拍 SlaveErr · 末拍 last=1 · id 回显
    auto rlen = drv.read(kRegBase + 0x00, canonical::kOpGet, 2, canonical::kBurstIncr, 12, 1);
    REQUIRE(rlen.beats.size() == 2);
    REQUIRE(rlen.beat_resps.size() == 2);
    REQUIRE(rlen.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rlen.beat_resps[1] == canonical::kRespSlaveErr);
    REQUIRE(rlen.resp.resp == canonical::kRespSlaveErr);
    REQUIRE(rlen.resp.id == 12);
    REQUIRE(rlen.last_seen);

    // 非法 size（size=1，窄读）⇒ SlaveErr（RegBlock 错误路径族）
    auto rsize = drv.read(kRegBase + 0x00, canonical::kOpGet, 1, canonical::kBurstIncr, 13);
    REQUIRE(rsize.beats.size() == 1);
    REQUIRE(rsize.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(rsize.resp.id == 13);

    // 随后下一笔正常读仍成功（值不变）
    auto r_after = drv.read(kRegBase + 0x00, canonical::kOpGet, 2, canonical::kBurstIncr, 14);
    REQUIRE(r_after.beats.size() == 1);
    REQUIRE(r_after.beats[0] == 0x12345678ull);
    REQUIRE(r_after.resp.resp == canonical::kRespOkay);
    REQUIRE(r_after.resp.id == 14);
});

// ══════════════════════════════════════════════════════════════════
// V8：非 RTL 产物面 —— 绑定 BFM 前后扁平 Verilog 产物逐字节相同
// ══════════════════════════════════════════════════════════════════

namespace {

// 极简 SHA-256（FIPS 180-4）—— 只给 V8 产物字节比对用，免外部进程依赖。
std::string sha256_hex(const std::string &data) {
    static constexpr std::uint32_t kK[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu,
        0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
        0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u,
        0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u,
        0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
        0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
        0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u,
        0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
        0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu,
        0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
    std::uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                          0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::string msg = data;
    const std::uint64_t bitlen = static_cast<std::uint64_t>(data.size()) * 8u;
    msg.push_back(static_cast<char>(0x80));
    while (msg.size() % 64 != 56) msg.push_back('\0');
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<char>((bitlen >> (i * 8)) & 0xFFu));
    }
    auto rotr = [](std::uint32_t x, unsigned n) {
        return (x >> n) | (x << (32u - n));
    };
    for (std::size_t off = 0; off < msg.size(); off += 64) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(
                        static_cast<std::uint8_t>(msg[off + i * 4 + 0]))
                    << 24) |
                   (static_cast<std::uint32_t>(
                        static_cast<std::uint8_t>(msg[off + i * 4 + 1]))
                    << 16) |
                   (static_cast<std::uint32_t>(
                        static_cast<std::uint8_t>(msg[off + i * 4 + 2]))
                    << 8) |
                   static_cast<std::uint32_t>(
                       static_cast<std::uint8_t>(msg[off + i * 4 + 3]));
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 =
                rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 =
                rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ (~e & g);
            const std::uint32_t t1 = hh + S1 + ch + kK[i] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = S0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }
    char out[65];
    for (int i = 0; i < 8; ++i) {
        std::snprintf(out + i * 8, 9, "%08x", h[i]);
    }
    out[64] = '\0';
    return std::string(out);
}

std::string read_file_bytes(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

/// V8：统计真实握手次数（验证「绑定 BFM 后确有事务握手」）
struct HandshakeSpy : MemMappedBfm {
    ch::Simulator &sim;
    const canonical::MemMappedMasterPorts<32, 4, 32, 4> &face;
    unsigned rd_req = 0;
    unsigned rd_beat = 0;
    unsigned wr_addr = 0;
    unsigned wr_beat = 0;
    unsigned wr_resp = 0;

    HandshakeSpy(ch::Simulator &s,
                 const canonical::MemMappedMasterPorts<32, 4, 32, 4> &f)
        : sim(s), face(f) {}
    static bool hs(ch::Simulator &s, auto &&valid, auto &&ready) {
        return pv(s, valid) != 0 && pv(s, ready) != 0;
    }
    void set_reset_state(bool) override {}
    void drive_phase() override {}
    void sample_phase() override {
        if (hs(sim, face.rd_req_valid, face.rd_req_ready)) ++rd_req;
        if (hs(sim, face.rd_beat_valid, face.rd_beat_ready)) ++rd_beat;
        if (hs(sim, face.wr_addr_valid, face.wr_addr_ready)) ++wr_addr;
        if (hs(sim, face.wr_beat_valid, face.wr_beat_ready)) ++wr_beat;
        if (hs(sim, face.wr_resp_valid, face.wr_resp_ready)) ++wr_resp;
    }
    void update_phase() override {}
    void notify_reset() override {}
    bool idle() const override { return true; }
};

} // namespace

TEST_CASE("ch-verif binding BFM leaves flat Verilog bytes unchanged (sha256)",
          "[ch-verif][driver][not-hardware]") {
    // @expect-source: hand-derived
    // @observe: up.rd_beat_data / up.wr_resp_resp
    const std::string work = ch_test::make_temp_dir("_v8");
    REQUIRE_FALSE(work.empty());
    const std::string path_a = work + "/before.v";
    const std::string path_b = work + "/after.v";

    ch::ch_device<RamDut> dev;
    auto &io = dev.instance().io();
    ch::toVerilog(path_a, dev.instance(), ch::EmitOptions{});
    const std::string bytes_a = read_file_bytes(path_a);
    REQUIRE_FALSE(bytes_a.empty());
    const std::string hash_a = sha256_hex(bytes_a);

    ch::Simulator sim(dev.context());
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.direct_we, 0);
    sim.set_input_value(io.direct_addr, 0);
    sim.set_input_value(io.direct_data, 0);
    Drv drv(sim, io.up);
    HandshakeSpy spy(sim, io.up);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv);
    sched.register_bfm(&spy);
    sched.set_reset_source(&io.rst_n);
    drv.attach(sched);
    drv.set_total_single_outstanding(true);
    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    sim.set_input_value(io.rst_n, 1);
    sched.step_once();

    // 绑定 BFM 后确有事务握手（DUT 输出口非零变化 + 手推回读值）
    auto w = drv.write(kRamBase + 0x4, 0x11223344ull, 0xFu, canonical::kOpPutFull, 2,
                       canonical::kBurstIncr, 1);
    REQUIRE(w.resp == canonical::kRespOkay);
    auto r = drv.read(kRamBase + 0x4, canonical::kOpGet, 2, canonical::kBurstIncr, 0);
    REQUIRE(r.beats.size() == 1);
    // 读到的手推值即 DUT 输出口 `up.rd_beat_data` 在握手拍的观测（非零变化）
    REQUIRE(r.beats[0] == 0x11223344ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    // 握手计数：读/写五通道各有真实 valid∧ready 握手
    REQUIRE(spy.rd_req >= 1);
    REQUIRE(spy.rd_beat >= 1);
    REQUIRE(spy.wr_addr >= 1);
    REQUIRE(spy.wr_beat >= 1);
    REQUIRE(spy.wr_resp >= 1);

    ch::toVerilog(path_b, dev.instance(), ch::EmitOptions{});
    const std::string bytes_b = read_file_bytes(path_b);
    const std::string hash_b = sha256_hex(bytes_b);
    REQUIRE(hash_a == hash_b);
    REQUIRE(bytes_a == bytes_b);

    // 投毒（判别力自证）：同一 context 注入一个 ch_reg ⇒ 产物 sha256 必变
    const std::string path_p1 = work + "/poison_before.v";
    const std::string path_p2 = work + "/poison_after.v";
    ch::ch_device<Loop> pdev;
    ch::toVerilog(path_p1, pdev.context());
    const std::string phash_a = sha256_hex(read_file_bytes(path_p1));
    {
        ch::core::ctx_swap swap(pdev.context());
        ch_reg<ch_uint<8>> poison_reg{ch_uint<8>(0_d), "poison_reg"};
        (void)poison_reg;
    }
    ch::toVerilog(path_p2, pdev.context());
    const std::string phash_b = sha256_hex(read_file_bytes(path_p2));
    REQUIRE(phash_a != phash_b);
}

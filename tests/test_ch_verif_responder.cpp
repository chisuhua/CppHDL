// tests/test_ch_verif_responder.cpp
//
// `MemMappedResponder` 字节存储 + 协议机制 + 错误注入 + 反压保持 + 复位保留
// （ADR-104 · 契约详文 §4 · design.md §2.6 · improvement V4/V6/B-2..B-6/B-10）。
//
// ⚠️ 期望值全部手推（禁抄仿真输出）；核心路径走 `DUAL_BACKEND_TEST_PAIR`。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"

#include "ch-cache/ch_stream_d_cache.h"
#include "ch-cpu/core/mem_bridge.h"
#include "ch-cpu/core/payload_codec.h"
#include "interconnect/window_desc.h"

#include <cstdint>
#include <string>
#include <vector>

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
using Loop64 = MemMappedLoopDut<64, 4, 32, 4>;
using Drv64 = MemMappedDriver<64, 4, 32, 4>;
using Rsp64 = MemMappedResponder<64, 4, 32, 4>;

// 具名 DUT ③：stream-native D-cache（同实例 up=Driver · down=Responder）
struct CacheWin {
    static constexpr ch::interconnect::WindowDesc window{0x8000'0000ull, 0x1000};
};
using CacheDut = ch::ch_cache::ChStreamDCache<CacheWin, 32, 4, 32, 4>;

// 具名 DUT ④：CPU-profile ↔ canonical 桥（fabric 面挂 Responder）
using BridgeDut = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, true>;

/// 下游读请求 spy：sample_phase 在沿前读取 DUT 输出口（观测点 = down.rd_req_*）
struct DownReadSpy : MemMappedBfm {
    ch::Simulator &sim;
    const Rsp::Face &face;
    unsigned req_count = 0;
    std::vector<std::uint64_t> addrs;

    DownReadSpy(ch::Simulator &s, const Rsp::Face &f) : sim(s), face(f) {}
    void set_reset_state(bool) override {}
    void drive_phase() override {}
    void sample_phase() override {
        if (pv(sim, face.rd_req_valid) != 0 && pv(sim, face.rd_req_ready) != 0) {
            ++req_count;
            addrs.push_back(pv(sim, face.rd_req_addr));
        }
    }
    void update_phase() override {}
    void notify_reset() override {}
    bool idle() const override { return true; }
};

/// CPU-profile A 通道 payload 打包（字段布局：addr@0(32) size@32(3) len@35(8)
/// mask@43(4) tag@47(4) dst@51(4) opcode@55(4) last@59(1)）。
constexpr std::uint64_t cpu_a_read_payload(std::uint64_t addr, std::uint64_t tag) {
    return (addr & 0xFFFFFFFFull) | (2ull << 32) | (0ull << 35) | (0xFull << 43) |
           ((tag & 0xFull) << 47) | (0ull << 51) | (0ull << 55) | (1ull << 59);
}

} // namespace

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder wstrb selects byte lanes without RMW",
                       "[ch-verif][responder][dual]", [&]() {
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
    rsp.preload(0x1000ull, {0x11u, 0x22u, 0x33u, 0x44u});

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data
    // wstrb=0b0101 ⇒ lane0=0xDD / lane2=0xBB 落盘，lane1/3 保持 0x22/0x44
    auto w = drv.write(0x1000ull, 0xAABBCCDDull, 0b0101u, canonical::kOpPutPartial, 2,
                       canonical::kBurstIncr, 1);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0x1000ull, 4) ==
            std::vector<std::uint8_t>{0xDDu, 0x22u, 0xBBu, 0x44u});
    auto r = drv.read(0x1000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 2);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0x44BB22DDull);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder preload and peek are byte exact",
                       "[ch-verif][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Rsp rsp(sim, io.down);

    // @expect-source: preloaded-pattern
    // @observe: down.rd_beat_data (peek API)
    rsp.preload(0x1100ull, {0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u});
    REQUIRE(rsp.peek(0x1100ull, 8) ==
            std::vector<std::uint8_t>{0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
                                      0x08u});
    REQUIRE(rsp.peek(0x1103ull) == 0x04u);
    REQUIRE(rsp.peek(0x1200ull) == 0x00u);  // 稀疏存储默认读 0
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder INCR steps by size and FIXED repeats address",
                       "[ch-verif][responder][dual]", [&]() {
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
    // @observe: up.wr_resp_resp
    std::vector<MemMappedWrBeatSpec> incr;
    incr.push_back(MemMappedWrBeatSpec{0x11111111ull, 0xFu, false});
    incr.push_back(MemMappedWrBeatSpec{0x22222222ull, 0xFu, false});
    incr.push_back(MemMappedWrBeatSpec{0x33333333ull, 0xFu, true});
    auto w1 = drv.write_beats(0x2000ull, incr, canonical::kOpPutFull, 2,
                              canonical::kBurstIncr, 1, 2);
    REQUIRE(w1.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0x2000ull, 4) ==
            std::vector<std::uint8_t>{0x11u, 0x11u, 0x11u, 0x11u});
    REQUIRE(rsp.peek(0x2004ull, 4) ==
            std::vector<std::uint8_t>{0x22u, 0x22u, 0x22u, 0x22u});
    REQUIRE(rsp.peek(0x2008ull, 4) ==
            std::vector<std::uint8_t>{0x33u, 0x33u, 0x33u, 0x33u});

    std::vector<MemMappedWrBeatSpec> fixed;
    fixed.push_back(MemMappedWrBeatSpec{0xAAAA0001ull, 0xFu, false});
    fixed.push_back(MemMappedWrBeatSpec{0xBBBB0002ull, 0xFu, true});
    auto w2 = drv.write_beats(0x3000ull, fixed, canonical::kOpPutFull, 2,
                              canonical::kBurstFixed, 2, 1);
    REQUIRE(w2.resp == canonical::kRespOkay);
    // FIXED ⇒ 同址重复写 ⇒ 末拍覆盖前拍
    REQUIRE(rsp.peek(0x3000ull, 4) ==
            std::vector<std::uint8_t>{0x02u, 0x00u, 0xBBu, 0xBBu});
    REQUIRE(rsp.peek(0x3004ull, 4) ==
            std::vector<std::uint8_t>{0x00u, 0x00u, 0x00u, 0x00u});
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder multi-beat read frames last/id and holds valid",
                       "[ch-verif][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    loop_idle_up_inputs(sim, io);
    sim.set_input_value(io.up.rd_beat_ready, 0);  // 扣住读响应
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);
    rsp.preload(0x4000ull, {0x44u, 0x33u, 0x22u, 0x11u});
    rsp.preload(0x4004ull, {0x88u, 0x77u, 0x66u, 0x55u});

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_valid / up.rd_beat_last / up.rd_beat_id
    sim.set_input_value(io.up.rd_req_addr, 0x4000ull);
    sim.set_input_value(io.up.rd_req_opcode, canonical::kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 1);
    sim.set_input_value(io.up.rd_req_burst, canonical::kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 7);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sched.step_once();  // 接受读请求
    sim.set_input_value(io.up.rd_req_valid, 0);

    sched.step_once();  // 驱动 beat0（ready=0 ⇒ 不消费）
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 7);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x11223344ull);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == canonical::kRespOkay);

    // 反压保持：再走一拍，valid + payload 不得变化
    sched.step_once();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x11223344ull);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 0);

    // 放行 beat0 ⇒ 下一拍驱动 beat1（末拍 last=1）
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sched.step_once();  // beat0 握手
    sched.step_once();  // 驱动 beat1 并握手
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 7);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x55667788ull);
    sched.step_once();  // 撤 valid
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder emits single held write response after last beat",
                       "[ch-verif][responder][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    loop_idle_up_inputs(sim, io);
    sim.set_input_value(io.up.wr_resp_ready, 0);  // 扣住写响应
    Rsp rsp(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&rsp);
    sched.set_reset_source(&io.rst_n);

    // @expect-source: hand-derived
    // @observe: up.wr_resp_valid / up.wr_resp_id
    sim.set_input_value(io.up.wr_addr_addr, 0x5000ull);
    sim.set_input_value(io.up.wr_addr_opcode, canonical::kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 1);
    sim.set_input_value(io.up.wr_addr_burst, canonical::kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 9);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.set_input_value(io.up.wr_beat_data, 0x11112222ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0xFu);
    sim.set_input_value(io.up.wr_beat_last, 0);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sched.step_once();  // 接受 AW + beat0
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0x33334444ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0x3u);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sched.step_once();  // 接受 beat1 ⇒ 提交 + 生成 wr_resp
    sim.set_input_value(io.up.wr_beat_valid, 0);

    sched.step_once();  // 驱动 wr_resp（ready=0 ⇒ 保持）
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == canonical::kRespOkay);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 9);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    // 响应在途 ⇒ 请求 ready 全低
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 0);
    REQUIRE(rsp.peek(0x5000ull, 8) ==
            std::vector<std::uint8_t>{0x22u, 0x22u, 0x11u, 0x11u, 0x44u, 0x44u, 0x00u,
                                      0x00u});

    // 反压保持：再走一拍，响应 payload 不变
    sched.step_once();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 9);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == canonical::kRespOkay);

    // 放行响应 ⇒ 单笔响应被消费且不重发
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sched.step_once();  // 握手消费
    sched.step_once();  // 撤 valid
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sched.step_once();
    sched.step_once();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder error injection may override default SlaveErr",
                       "[ch-verif][responder][dual]", [&]() {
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
    rsp.preload(0x9200ull, {0x78u, 0x56u, 0x34u, 0x12u});

    // @expect-source: protocol-invariant
    // @observe: up.rd_beat_resp
    // 未知 opcode（保留 6）⇒ 默认 SlaveErr
    auto r0 = drv.read(0x9100ull, 6, 2, canonical::kBurstIncr, 4);
    REQUIRE(r0.beats.size() == 1);
    REQUIRE(r0.beat_resps[0] == canonical::kRespSlaveErr);
    REQUIRE(r0.beats[0] == 0u);

    // 注入规则优先于默认：同未知 opcode ⇒ 命中规则回 Okay 并读回预装载数据
    rsp.inject_error(0x9200ull, canonical::kRespOkay, false);
    auto r1 = drv.read(0x9200ull, 6, 2, canonical::kBurstIncr, 5);
    REQUIRE(r1.resp.resp == canonical::kRespOkay);
    REQUIRE(r1.beats[0] == 0x12345678ull);

    // 注入 (Okay, corrupt=1) ⇒ 上层观测 corrupt=1，写仍落盘
    rsp.inject_error(0x9300ull, canonical::kRespOkay, true);
    auto w = drv.write(0x9300ull, 0xCAFEBABEull, 0xFu, canonical::kOpPutFull, 2,
                       canonical::kBurstIncr, 6);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(w.corrupt);
    REQUIRE(w.id == 6);
    REQUIRE(rsp.peek(0x9300ull, 4) ==
            std::vector<std::uint8_t>{0xBEu, 0xBAu, 0xFEu, 0xCAu});
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder clears in-flight on reset but keeps storage",
                       "[ch-verif][responder][dual]", [&]() {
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
    rsp.preload(0xA000ull, {0x10u, 0x20u, 0x30u, 0x40u});
    drv.set_rd_beat_ready(false);

    // @expect-source: preloaded-pattern
    // @observe: up.rd_beat_valid
    auto t = drv.submit_read(0xA000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 5);
    for (int i = 0; i < 3; ++i) sched.step_once();
    REQUIRE(drv.read_done(t) == false);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);

    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    REQUIRE(rsp.peek(0xA000ull, 4) ==
            std::vector<std::uint8_t>{0x10u, 0x20u, 0x30u, 0x40u});
    REQUIRE_THROWS_AS(drv.read_result(t), reset_abort_error);

    sim.set_input_value(io.rst_n, 1);
    drv.set_rd_beat_ready(true);
    sched.step_once();
    auto r = drv.read(0xA000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 6);
    REQUIRE(r.beats[0] == 0x40302010ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
});

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif responder boundary cases len transition / narrow / unaligned / wrap",
                       "[ch-verif][responder][dual]", [&]() {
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
    // B-2: len=0 然后 len=3（4 拍）
    auto w0 = drv.write(0xD000ull, 0xAAAA5555ull, 0xFu, canonical::kOpPutFull, 2,
                        canonical::kBurstIncr, 1, 0);
    REQUIRE(w0.resp == canonical::kRespOkay);
    std::vector<MemMappedWrBeatSpec> four;
    four.push_back(MemMappedWrBeatSpec{0x00000001ull, 0xFu, false});
    four.push_back(MemMappedWrBeatSpec{0x00000002ull, 0xFu, false});
    four.push_back(MemMappedWrBeatSpec{0x00000003ull, 0xFu, false});
    four.push_back(MemMappedWrBeatSpec{0x00000004ull, 0xFu, true});
    auto w4 = drv.write_beats(0xD004ull, four, canonical::kOpPutFull, 2,
                              canonical::kBurstIncr, 2, 3);
    REQUIRE(w4.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0xD000ull, 4) ==
            std::vector<std::uint8_t>{0x55u, 0x55u, 0xAAu, 0xAAu});
    auto r4 = drv.read(0xD004ull, canonical::kOpGet, 2, canonical::kBurstIncr, 3, 3);
    REQUIRE(r4.beats == std::vector<std::uint64_t>{1u, 2u, 3u, 4u});

    // B-3: 窄传（调用方已移位）+ wstrb=0 + 超 size
    rsp.preload(0xD100ull, {0x11u, 0x22u, 0x33u, 0x44u});
    auto wn = drv.write(0xD102ull, 0xBEEF0000ull, 0b1100u, canonical::kOpPutPartial, 1,
                        canonical::kBurstIncr, 4);
    REQUIRE(wn.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0xD100ull, 4) ==
            std::vector<std::uint8_t>{0x11u, 0x22u, 0xEFu, 0xBEu});
    rsp.preload(0xD110ull, {0x11u, 0x22u, 0x33u, 0x44u});
    auto wz = drv.write(0xD110ull, 0xFFFFFFFFull, 0x0u, canonical::kOpPutFull, 2,
                        canonical::kBurstIncr, 5);
    REQUIRE(wz.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0xD110ull, 4) ==
            std::vector<std::uint8_t>{0x11u, 0x22u, 0x33u, 0x44u});
    auto wbig = drv.write(0xD120ull, 0x1ull, 0xFu, canonical::kOpPutFull, 3,
                          canonical::kBurstIncr, 6);
    REQUIRE(wbig.resp == canonical::kRespSlaveErr);

    // B-4: 非对齐地址全字写读（Driver 不校验 · Responder 按对齐字落字节）
    auto wu = drv.write(0xD202ull, 0xDEADBEEFull, 0xFu, canonical::kOpPutFull, 2,
                        canonical::kBurstIncr, 7);
    REQUIRE(wu.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0xD200ull, 4) ==
            std::vector<std::uint8_t>{0xEFu, 0xBEu, 0xADu, 0xDEu});
    auto ru = drv.read(0xD202ull, canonical::kOpGet, 2, canonical::kBurstIncr, 8);
    REQUIRE(ru.beats[0] == 0xDEADBEEFull);

    // B-6: 地址按 AW 自然回绕（0xFFFFFFF8 起 3 拍 INCR）
    std::vector<MemMappedWrBeatSpec> wrap;
    wrap.push_back(MemMappedWrBeatSpec{0x11111111ull, 0xFu, false});
    wrap.push_back(MemMappedWrBeatSpec{0x22222222ull, 0xFu, false});
    wrap.push_back(MemMappedWrBeatSpec{0x33333333ull, 0xFu, true});
    auto ww = drv.write_beats(0xFFFFFFF8ull, wrap, canonical::kOpPutFull, 2,
                              canonical::kBurstIncr, 9, 2);
    REQUIRE(ww.resp == canonical::kRespOkay);
    REQUIRE(rsp.peek(0xFFFFFFF8ull, 4) ==
            std::vector<std::uint8_t>{0x11u, 0x11u, 0x11u, 0x11u});
    REQUIRE(rsp.peek(0xFFFFFFFCull, 4) ==
            std::vector<std::uint8_t>{0x22u, 0x22u, 0x22u, 0x22u});
    REQUIRE(rsp.peek(0x00000000ull, 4) ==
            std::vector<std::uint8_t>{0x33u, 0x33u, 0x33u, 0x33u});
    auto rw = drv.read(0xFFFFFFF8ull, canonical::kOpGet, 2, canonical::kBurstIncr, 10, 2);
    REQUIRE(rw.beats == std::vector<std::uint64_t>{0x11111111ull, 0x22222222ull,
                                                   0x33333333ull});
});

// B-6（AW=64 变体）：极值地址 0xFFFF_FFFF_FFFF_FFF8 + 多拍 INCR ⇒ 按 AW 自然回绕
DUAL_BACKEND_TEST_PAIR(Loop64,
                       "ch-verif boundary B-6: AW=64 address arithmetic wraps at 2^64",
                       "[ch-verif][responder][boundary][dual]", [&]() {
    mark_verilator_ran();
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    Drv64 drv64(sim, io.up);
    Rsp64 rsp64(sim, io.down);
    MemMappedScheduler sched(sim);
    sched.register_bfm(&drv64);
    sched.register_bfm(&rsp64);
    sched.set_reset_source(&io.rst_n);
    drv64.attach(sched);

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data / up.wr_resp_resp
    const std::uint64_t start = 0xFFFF'FFFF'FFFF'FFF8ull;
    std::vector<MemMappedWrBeatSpec> beats;
    beats.push_back(MemMappedWrBeatSpec{0xAAA11111ull, 0xFu, false});
    beats.push_back(MemMappedWrBeatSpec{0xBBB22222ull, 0xFu, false});
    beats.push_back(MemMappedWrBeatSpec{0xCCC33333ull, 0xFu, true});
    auto w = drv64.write_beats(start, beats, canonical::kOpPutFull, 2,
                               canonical::kBurstIncr, 7, 2);
    REQUIRE(w.resp == canonical::kRespOkay);
    REQUIRE(w.id == 7);
    REQUIRE(rsp64.peek(start, 4) ==
            std::vector<std::uint8_t>{0x11u, 0x11u, 0xA1u, 0xAAu});
    REQUIRE(rsp64.peek(0xFFFF'FFFF'FFFF'FFFCull, 4) ==
            std::vector<std::uint8_t>{0x22u, 0x22u, 0xB2u, 0xBBu});
    REQUIRE(rsp64.peek(0x0000'0000'0000'0000ull, 4) ==
            std::vector<std::uint8_t>{0x33u, 0x33u, 0xC3u, 0xCCu});
    auto r = drv64.read(start, canonical::kOpGet, 2, canonical::kBurstIncr, 8, 2);
    REQUIRE(r.beats.size() == 3);
    REQUIRE(r.beats[0] == 0xAAA11111ull);
    REQUIRE(r.beats[1] == 0xBBB22222ull);
    REQUIRE(r.beats[2] == 0xCCC33333ull);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(r.resp.id == 8);
});

// ══════════════════════════════════════════════════════════════════
// Task 12 ③：具名 DUT —— cache（同实例 up=Driver · down=Responder）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    CacheDut,
    "ch-verif cache dut: cold miss 4 downstream reads, warm hit 0, corrupt reissues",
    "[ch-verif][responder][cache][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv(sim, io.up);
        Rsp rsp(sim, io.down);
        DownReadSpy spy(sim, io.down);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.register_bfm(&spy);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: preloaded-pattern
        // @observe: down.rd_req_valid / up.rd_beat_data
        const std::uint64_t line1 = 0x8000'0040ull;
        rsp.preload(line1, {0x44u, 0x33u, 0x22u, 0x11u, 0x88u, 0x77u, 0x66u, 0x55u,
                            0xCCu, 0xBBu, 0xAAu, 0x99u, 0x00u, 0xFFu, 0xEEu, 0xDDu});

        // 冷 miss：下游恰好 4 笔单拍读（line_base + 0/4/8/12）
        auto cold = drv.read(line1 + 8, canonical::kOpGet, 2, canonical::kBurstIncr, 5);
        REQUIRE(cold.beats.size() == 1);
        REQUIRE(cold.beats[0] == 0x99AABBCCull);
        REQUIRE(cold.resp.resp == canonical::kRespOkay);
        REQUIRE(cold.resp.id == 5);
        REQUIRE(spy.req_count == 4);
        REQUIRE(spy.addrs == std::vector<std::uint64_t>{line1, line1 + 4, line1 + 8,
                                                        line1 + 12});

        // 温命中：0 笔下游读
        auto warm = drv.read(line1 + 8, canonical::kOpGet, 2, canonical::kBurstIncr, 6);
        REQUIRE(warm.beats[0] == 0x99AABBCCull);
        REQUIRE(warm.resp.id == 6);
        REQUIRE(spy.req_count == 4);

        // corrupt=1 ⇒ 行不提交（fill error）且同址读重发
        const std::uint64_t line2 = 0x8000'0200ull;
        rsp.preload(line2, {0x01u, 0x00u, 0x00u, 0xAAu, 0x02u, 0x00u, 0x00u, 0xBBu,
                            0x03u, 0x00u, 0x00u, 0xCCu, 0x04u, 0x00u, 0x00u, 0xDDu});
        rsp.inject_error(line2, canonical::kRespOkay, true);
        auto bad = drv.read(line2 + 4, canonical::kOpGet, 2, canonical::kBurstIncr, 7);
        REQUIRE(bad.beats.size() == 1);
        REQUIRE(bad.resp.resp == canonical::kRespOkay);
        REQUIRE(bad.resp.corrupt);
        REQUIRE(bad.resp.id == 7);
        REQUIRE(spy.req_count == 5);
        REQUIRE(spy.addrs.back() == line2);

        auto retry = drv.read(line2 + 4, canonical::kOpGet, 2, canonical::kBurstIncr, 8);
        REQUIRE(retry.resp.corrupt);
        REQUIRE(retry.resp.id == 8);
        REQUIRE(spy.req_count == 6);
        REQUIRE(spy.addrs.back() == line2);

        // 窗口内非法 len（len=1）⇒ 错误多拍 framing：恰 2 拍 SlaveErr · 末拍 last=1 ·
        // id 回显 · 不发下游读；随后下一笔正常读仍成功
        const std::uint64_t spy_before = spy.req_count;
        auto rlen = drv.read(line1 + 8, canonical::kOpGet, 2, canonical::kBurstIncr, 9, 1);
        REQUIRE(rlen.beats.size() == 2);
        REQUIRE(rlen.beat_resps.size() == 2);
        REQUIRE(rlen.beat_resps[0] == canonical::kRespSlaveErr);
        REQUIRE(rlen.beat_resps[1] == canonical::kRespSlaveErr);
        REQUIRE(rlen.resp.resp == canonical::kRespSlaveErr);
        REQUIRE(rlen.resp.id == 9);
        REQUIRE(rlen.last_seen);
        REQUIRE(spy.req_count == spy_before);

        auto after = drv.read(line1 + 8, canonical::kOpGet, 2, canonical::kBurstIncr, 10);
        REQUIRE(after.beats.size() == 1);
        REQUIRE(after.beats[0] == 0x99AABBCCull);
        REQUIRE(after.resp.resp == canonical::kRespOkay);
        REQUIRE(after.resp.id == 10);
    });

// ══════════════════════════════════════════════════════════════════
// Task 12 ④：具名 DUT —— bridge（fabric 注入 corrupt ⇒ CPU 侧 SlaveErr）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    BridgeDut,
    "ch-verif bridge dut: fabric (Okay, corrupt=1) maps to CPU SlaveErr; corrupt=0 maps to Okay",
    "[ch-verif][responder][bridge][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        sim.set_input_value(io.a_in.payload, 0);
        sim.set_input_value(io.a_in.valid, 0);
        sim.set_input_value(io.dw.dw_in.payload, 0);
        sim.set_input_value(io.dw.dw_in.valid, 0);
        sim.set_input_value(io.r_out.ready, 1);
        Rsp rsp(sim, io.fabric);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&rsp);
        sched.set_reset_source(&io.rst_n);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: protocol-invariant
        // @observe: r_out.payload (status / tag / bad)
        const std::uint64_t addr_bad = 0x2000'0000ull;
        rsp.inject_error(addr_bad, canonical::kRespOkay, true);
        sim.set_input_value(io.a_in.payload, cpu_a_read_payload(addr_bad, 3));
        sim.set_input_value(io.a_in.valid, 1);
        sched.step_once();
        sim.set_input_value(io.a_in.valid, 0);
        for (int i = 0; i < 64 && pv(sim, io.r_out.valid) == 0; ++i) sched.step_once();
        REQUIRE(pv(sim, io.r_out.valid) == 1);
        const std::uint64_t r_bad_payload = pv(sim, io.r_out.payload);
        REQUIRE(((r_bad_payload >> 36) & 0x7ull) == canonical::kRespSlaveErr);
        REQUIRE(((r_bad_payload >> 39) & 0xFull) == 3ull);
        REQUIRE(((r_bad_payload >> 43) & 0x1ull) == 1ull);

        for (int i = 0; i < 8 && pv(sim, io.r_out.valid) != 0; ++i) sched.step_once();
        REQUIRE(pv(sim, io.r_out.valid) == 0);

        const std::uint64_t addr_ok = 0x2000'0004ull;
        sim.set_input_value(io.a_in.payload, cpu_a_read_payload(addr_ok, 4));
        sim.set_input_value(io.a_in.valid, 1);
        sched.step_once();
        sim.set_input_value(io.a_in.valid, 0);
        for (int i = 0; i < 64 && pv(sim, io.r_out.valid) == 0; ++i) sched.step_once();
        REQUIRE(pv(sim, io.r_out.valid) == 1);
        const std::uint64_t r_ok_payload = pv(sim, io.r_out.payload);
        REQUIRE(((r_ok_payload >> 36) & 0x7ull) == canonical::kRespOkay);
        REQUIRE(((r_ok_payload >> 39) & 0xFull) == 4ull);
        REQUIRE(((r_ok_payload >> 43) & 0x1ull) == 0ull);
    });

// ══════════════════════════════════════════════════════════════════
// Task 12 ⑥：边界 B-5 —— len=255（256 拍）构造 / 收尾 / max_cycles 可调大
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    Loop,
    "ch-verif boundary B-5: len=255 round trip with raised max_cycles",
    "[ch-verif][responder][boundary][dual]", [&]() {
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
        // @observe: up.rd_beat_data / up.wr_resp_resp
        std::vector<MemMappedWrBeatSpec> beats;
        beats.reserve(256);
        for (unsigned i = 0; i < 256; ++i) {
            beats.push_back(MemMappedWrBeatSpec{0x10000000ull + i, 0xFu, i == 255});
        }
        auto w = drv.write_beats(0xE000ull, beats, canonical::kOpPutFull, 2,
                                 canonical::kBurstIncr, 13, 255, 4096);
        REQUIRE(w.resp == canonical::kRespOkay);
        REQUIRE(w.id == 13);
        REQUIRE(rsp.peek(0xE000ull, 4) ==
                std::vector<std::uint8_t>{0x00u, 0x00u, 0x00u, 0x10u});
        REQUIRE(rsp.peek(0xE000ull + 255 * 4, 4) ==
                std::vector<std::uint8_t>{0xFFu, 0x00u, 0x00u, 0x10u});

        auto r = drv.read(0xE000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 14, 255,
                          4096);
        REQUIRE(r.beats.size() == 256);
        REQUIRE(r.beat_resps.size() == 256);
        REQUIRE(r.beats[0] == 0x10000000ull);
        REQUIRE(r.beats[255] == 0x100000FFull);
        REQUIRE(r.beat_resps[255] == canonical::kRespOkay);
        REQUIRE(r.resp.resp == canonical::kRespOkay);
        REQUIRE(r.resp.id == 14);
        REQUIRE(r.last_seen);
        REQUIRE(rsp.peek(0xE000ull + 255 * 4, 4) ==
                std::vector<std::uint8_t>{0xFFu, 0x00u, 0x00u, 0x10u});
    });

// examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp
//
// V10 ch-verif 流量发生器驱动场景 —— ChDma（ADR-107 V10）
// 契约：MemMappedDriver 绑 `up` + MemMappedResponder 绑 `down` 同实例在线 + 测试侧
// 有序 trace spy + 单 Scheduler；三场景闭集：① 搬运闭环（MBL=4 LENGTH=20）② down
// 源读错 ③ stop 排干。手推期望；双后端 `DUAL_BACKEND_TEST_PAIR`。

#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch-dev/peripherals/ch_dma.h"

#include <array>
#include <cstdint>
#include <vector>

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
inline constexpr unsigned kMBL = 4;
inline constexpr uint64_t kBase = 0x4000'0000ull;
inline constexpr unsigned kWinSize = 0x1000;
inline constexpr uint64_t kSrc = 0x1000'0000ull;
inline constexpr uint64_t kDst = 0x2000'0000ull;

using Dut = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, kMBL, kBase, kWinSize>;
using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;
using Rsp = MemMappedResponder<kAW, kIDW, kDW, kSW>;

// 手推真值：STATUS = {27'b0, irq, error, done, busy}
inline constexpr uint64_t kStBusy = 0x01;
inline constexpr uint64_t kStDone = 0x02;
inline constexpr uint64_t kStError = 0x04;
inline constexpr uint64_t kStIrq = 0x08;
static_assert((kStDone | kStIrq) == 0xA, "ch-verif-dma: done|irq MUST be 0xA");
static_assert((kStError | kStIrq) == 0xC, "ch-verif-dma: error|irq MUST be 0xC");
static_assert(kStBusy == 0x01, "ch-verif-dma: busy MUST be 0x01");

// 源图案（5 字）与目标非零哨兵（5 字）
inline constexpr std::array<uint32_t, 5> kSrcPattern = {
    0x1111'0001u, 0x2222'0002u, 0x3333'0003u, 0x4444'0004u, 0x5555'0005u};
inline constexpr std::array<uint32_t, 5> kDstSentinel = {
    0xA0A0'00A0u, 0xB0B0'00B0u, 0xC0C0'00C0u, 0xD0D0'00D0u, 0xE0E0'00E0u};

inline std::vector<std::uint8_t> words_to_bytes(const std::array<uint32_t, 5> &w, int n) {
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(n) * 4);
    for (int i = 0; i < n; ++i) {
        for (int b = 0; b < 4; ++b) {
            out.push_back(static_cast<std::uint8_t>((w[i] >> (8 * b)) & 0xFFu));
        }
    }
    return out;
}

struct Event {
    char kind;
    uint64_t addr;
    bool operator==(const Event &o) const { return kind == o.kind && addr == o.addr; }
};
using EventVec = std::vector<Event>;

/// 测试侧有序 trace spy：观测 `down` 请求握手 + 写拍配对 + 读响应消费计数
struct DmaSpy : MemMappedBfm {
    ch::Simulator &sim;
    const Rsp::Face &face;
    EventVec events;
    std::vector<uint64_t> rd_addrs;
    std::vector<uint64_t> wr_beat_datas;
    std::vector<uint64_t> wr_beat_wstrbs;
    std::vector<uint64_t> wr_beat_lasts;
    unsigned rd_req_handshakes = 0;
    unsigned wr_addr_handshakes = 0;
    unsigned rd_beat_handshakes = 0;
    unsigned rd_req_valid_samples = 0;

    DmaSpy(ch::Simulator &s, const Rsp::Face &f) : sim(s), face(f) {}

    void set_reset_state(bool) override {}
    void drive_phase() override {}
    void sample_phase() override {
        if (pv(sim, face.rd_req_valid) != 0) ++rd_req_valid_samples;
        if (pv(sim, face.rd_req_valid) != 0 && pv(sim, face.rd_req_ready) != 0) {
            ++rd_req_handshakes;
            const auto a = pv(sim, face.rd_req_addr);
            rd_addrs.push_back(a);
            events.push_back(Event{'R', a});
        }
        if (pv(sim, face.wr_addr_valid) != 0 && pv(sim, face.wr_addr_ready) != 0) {
            ++wr_addr_handshakes;
            events.push_back(Event{'W', pv(sim, face.wr_addr_addr)});
        }
        if (pv(sim, face.wr_beat_valid) != 0 && pv(sim, face.wr_beat_ready) != 0) {
            wr_beat_datas.push_back(pv(sim, face.wr_beat_data));
            wr_beat_wstrbs.push_back(pv(sim, face.wr_beat_wstrb));
            wr_beat_lasts.push_back(pv(sim, face.wr_beat_last));
        }
        if (pv(sim, face.rd_beat_valid) != 0 && pv(sim, face.rd_beat_ready) != 0) {
            ++rd_beat_handshakes;
        }
    }
    void update_phase() override {}
    void notify_reset() override {}
    bool idle() const override { return true; }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif dma scenario: copy loop MBL=4 LENGTH=20 (R4 W4 R1 W1) STATUS==0xA",
    "[ch-verif][dev][dma][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv(sim, io.up);
        Rsp rsp(sim, io.down);
        DmaSpy spy(sim, io.down);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.register_bfm(&spy);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        rsp.preload(kSrc, words_to_bytes(kSrcPattern, 5));
        rsp.preload(kDst, words_to_bytes(kDstSentinel, 5));

        // @expect-source: hand-derived
        // @observe: down.rd_req_valid/addr · down.wr_addr_valid/addr · down.wr_beat_*
        //           · up.rd_beat_data · up.rd_beat_resp · irq
        auto w = drv.write(kBase + 0x08, kSrc, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x0C, kDst, 0xF, kOpPutFull, 2, kBurstIncr, 2);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x10, 20, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x00, 1, 0xF, kOpPutFull, 2, kBurstIncr, 4);  // CTRL.start
        REQUIRE(w.resp == kRespOkay);

        uint64_t st = 0;
        for (int i = 0; i < 80; ++i) {
            auto r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 15);
            REQUIRE(r.beat_resps[0] == kRespOkay);
            st = r.beats[0];
            if ((st & kStDone) != 0) break;
        }
        REQUIRE(st == (kStDone | kStIrq));  // 0xA
        REQUIRE(pv(sim, io.irq) == 1);

        const EventVec expect = EventVec(
            {{'R', kSrc + 0}, {'R', kSrc + 4}, {'R', kSrc + 8}, {'R', kSrc + 12},
             {'W', kDst + 0}, {'W', kDst + 4}, {'W', kDst + 8}, {'W', kDst + 12},
             {'R', kSrc + 16}, {'W', kDst + 16}});
        REQUIRE(spy.events.size() == 10);
        REQUIRE(spy.events == expect);

        const std::vector<uint64_t> expect_wstrb(5, 0xFu);
        const std::vector<uint64_t> expect_last(5, 1u);
        const std::vector<uint64_t> expect_data = std::vector<uint64_t>(
            {0x1111'0001ull, 0x2222'0002ull, 0x3333'0003ull, 0x4444'0004ull,
             0x5555'0005ull});
        REQUIRE(spy.wr_beat_wstrbs == expect_wstrb);
        REQUIRE(spy.wr_beat_lasts == expect_last);
        REQUIRE(spy.wr_beat_datas == expect_data);
        REQUIRE(rsp.peek(kDst, 20) == words_to_bytes(kSrcPattern, 5));
    });

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif dma scenario: down read error on src+4 - reads stop - zero writes - STATUS==0xC",
    "[ch-verif][dev][dma][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv(sim, io.up);
        Rsp rsp(sim, io.down);
        DmaSpy spy(sim, io.down);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.register_bfm(&spy);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        rsp.preload(kSrc, words_to_bytes(kSrcPattern, 5));
        rsp.preload(kDst, words_to_bytes(kDstSentinel, 5));

        Rsp::ErrorRule rule;
        rule.lo = kSrc + 4;
        rule.hi = kSrc + 4;
        rule.resp = kRespSlaveErr;
        rule.corrupt = false;
        rule.has_opcode = true;
        rule.opcode = kOpGet;
        rsp.inject_error_rule(rule);

        // @expect-source: hand-derived
        // @observe: down.rd_req_valid/addr · down.wr_addr_valid/addr · irq
        auto w = drv.write(kBase + 0x08, kSrc, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x0C, kDst, 0xF, kOpPutFull, 2, kBurstIncr, 2);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x10, 16, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x00, 1, 0xF, kOpPutFull, 2, kBurstIncr, 4);  // CTRL.start
        REQUIRE(w.resp == kRespOkay);

        uint64_t st = 0;
        for (int i = 0; i < 80; ++i) {
            auto r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 15);
            REQUIRE(r.beat_resps[0] == kRespOkay);
            st = r.beats[0];
            if ((st & (kStDone | kStError)) != 0) break;
        }
        REQUIRE(st == (kStError | kStIrq));  // 0xC
        REQUIRE(pv(sim, io.irq) == 1);
        REQUIRE(spy.rd_addrs == std::vector<uint64_t>{kSrc, kSrc + 4});
        REQUIRE(spy.wr_addr_handshakes == 0);
        REQUIRE(rsp.peek(kDst, 20) == words_to_bytes(kDstSentinel, 5));
    });

DUAL_BACKEND_TEST_PAIR(
    Dut,
    "ch-verif dma scenario: stop drain holds rd_req_valid - release then STATUS==0xC",
    "[ch-verif][dev][dma][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv(sim, io.up);
        Rsp rsp(sim, io.down);
        DmaSpy spy(sim, io.down);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.register_bfm(&spy);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        rsp.preload(kSrc, words_to_bytes(kSrcPattern, 5));
        rsp.preload(kDst, words_to_bytes(kDstSentinel, 5));
        rsp.set_rd_req_ready(false);  // 造确定非 IDLE 窗口：down.rd_req 呈递未握手

        // @expect-source: hand-derived
        // @observe: down.rd_req_valid · down.rd_beat_ready · down.wr_addr_valid · irq
        auto w = drv.write(kBase + 0x08, kSrc, 0xF, kOpPutFull, 2, kBurstIncr, 1);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x0C, kDst, 0xF, kOpPutFull, 2, kBurstIncr, 2);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x10, 20, 0xF, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        w = drv.write(kBase + 0x00, 1, 0xF, kOpPutFull, 2, kBurstIncr, 4);  // CTRL.start
        REQUIRE(w.resp == kRespOkay);

        // 有界确认 down.rd_req_valid==1 与 STATUS.busy==1
        auto r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 15);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE((r.beats[0] & kStBusy) == kStBusy);
        REQUIRE(spy.rd_req_valid_samples >= 1);
        REQUIRE(spy.rd_req_handshakes == 0);
        REQUIRE(spy.wr_addr_handshakes == 0);

        const auto valid_samples_before_stop = spy.rd_req_valid_samples;
        w = drv.write(kBase + 0x00, 2, 0xF, kOpPutFull, 2, kBurstIncr, 5);  // CTRL.stop
        REQUIRE(w.resp == kRespOkay);

        // 排干中：STATUS==0x01 · irq==0 · rd_req 握手 0 · wr_addr 0 · valid 保持 1
        r = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 15);
        REQUIRE(r.beat_resps[0] == kRespOkay);
        REQUIRE(r.beats[0] == kStBusy);  // 0x01
        REQUIRE(pv(sim, io.irq) == 0);
        REQUIRE(spy.rd_req_handshakes == 0);
        REQUIRE(spy.wr_addr_handshakes == 0);
        REQUIRE(spy.rd_req_valid_samples > valid_samples_before_stop);

        rsp.set_rd_req_ready(true);  // 释放
        uint64_t st = 0;
        for (int i = 0; i < 80; ++i) {
            auto rr = drv.read(kBase + 0x04, kOpGet, 2, kBurstIncr, 15);
            REQUIRE(rr.beat_resps[0] == kRespOkay);
            st = rr.beats[0];
            if ((st & kStError) != 0) break;
        }
        REQUIRE(st == (kStError | kStIrq));  // 0xC
        REQUIRE(pv(sim, io.irq) == 1);
        REQUIRE(spy.rd_req_handshakes == 1);
        REQUIRE(spy.rd_beat_handshakes == 1);
        REQUIRE(spy.wr_addr_handshakes == 0);
        REQUIRE(rsp.peek(kDst, 20) == words_to_bytes(kDstSentinel, 5));
    });

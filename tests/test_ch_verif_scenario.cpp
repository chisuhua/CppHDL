// tests/test_ch_verif_scenario.cpp
//
// 记分板 + 场景机制判据（ADR-104 · design.md §2.7/§2.8 · improvement V5/V13/B-8）。
//
// ⚠️ 期望值全部手推（禁抄仿真输出）；核心路径走 `DUAL_BACKEND_TEST_PAIR`。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch_verif_core_dut.h"

#include <array>
#include <cstdint>
#include <memory>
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

struct ContentionMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'0000ull, 0x8000'0000ull, 0u},
        {0x8000'0000ull, 0x8000'0000ull, 1u},
    };
};
using CoreDut = ContentionCoreDut<ContentionMap>;

/// 竞争观测：在 sample_phase 读取 master-facing 请求/应答握手（沿前可见）
struct CoreProbe : MemMappedBfm {
    ch::Simulator &sim;
    const CoreDut::MP &m0;
    const CoreDut::MP &m1;
    std::array<unsigned, 2> outstanding{0, 0};
    std::array<unsigned, 2> max_outstanding{0, 0};
    std::array<int, 2> owner_slave{-1, -1};
    unsigned grants = 0;
    bool both_slaves_in_flight = false;

    CoreProbe(ch::Simulator &s, const CoreDut::MP &a, const CoreDut::MP &b)
        : sim(s), m0(a), m1(b) {}

    void reset_counts() {
        outstanding = {0, 0};
        max_outstanding = {0, 0};
        owner_slave = {-1, -1};
        grants = 0;
        both_slaves_in_flight = false;
    }
    void set_reset_state(bool) override {}
    void drive_phase() override {}
    void sample_phase() override {
        for (int i = 0; i < 2; ++i) {
            const auto &m = (i == 0) ? m0 : m1;
            if (pv(sim, m.rd_req_valid) != 0 && pv(sim, m.rd_req_ready) != 0) {
                const unsigned s = (pv(sim, m.rd_req_addr) < 0x80000000ull) ? 0u : 1u;
                owner_slave[i] = static_cast<int>(s);
                ++outstanding[s];
                if (outstanding[s] > max_outstanding[s])
                    max_outstanding[s] = outstanding[s];
                ++grants;
            }
        }
        for (int i = 0; i < 2; ++i) {
            const auto &m = (i == 0) ? m0 : m1;
            if (pv(sim, m.rd_beat_valid) != 0 && pv(sim, m.rd_beat_ready) != 0) {
                const int s = owner_slave[i];
                if (s >= 0 && outstanding[s] > 0) {
                    --outstanding[s];
                    owner_slave[i] = -1;
                }
            }
        }
        if (outstanding[0] > 0 && outstanding[1] > 0) both_slaves_in_flight = true;
    }
    void update_phase() override {}
    void notify_reset() override {}
    bool idle() const override { return true; }
};

MemMappedReadResult make_read_result(std::uint64_t id, std::vector<std::uint64_t> beats,
                                     std::uint64_t resp) {
    MemMappedReadResult r;
    r.beats = std::move(beats);
    for (std::size_t i = 0; i < r.beats.size(); ++i) r.beat_resps.push_back(resp);
    r.resp.resp = resp;
    r.resp.id = id;
    r.last_seen = true;
    return r;
}

} // namespace

TEST_CASE("ch-verif scoreboard keys FIFOs by BFM instance and direction",
          "[ch-verif][scoreboard]") {
    // @expect-source: hand-derived
    // @observe: Scoreboard state (per-BFM FIFOs)
    Scoreboard sb;
    int bfm_a = 0;
    int bfm_b = 0;
    const void *a = &bfm_a;
    const void *b = &bfm_b;

    Scoreboard::ReadExpectation ea;
    ea.id = 5;
    ea.beats = {0xAAull};
    ea.resp = canonical::kRespOkay;
    Scoreboard::ReadExpectation eb;
    eb.id = 5;
    eb.beats = {0xBBull};
    eb.resp = canonical::kRespOkay;
    sb.expect_read(a, ea);
    sb.expect_read(b, eb);

    // 先把 b 的结果交给 b 的 FIFO：同 id 也不串配
    sb.observe_read(b, make_read_result(5, {0xBBull}, canonical::kRespOkay));
    sb.observe_read(a, make_read_result(5, {0xAAull}, canonical::kRespOkay));
    REQUIRE(sb.observed_reads(a) == 1);
    REQUIRE(sb.observed_reads(b) == 1);
    REQUIRE(sb.pending_read(a) == 0);
    REQUIRE(sb.pending_read(b) == 0);

    // 同 BFM 读写同 id 并行不串配（方向分 FIFO）
    Scoreboard::ReadExpectation er;
    er.id = 3;
    er.beats = {0x11ull};
    er.resp = canonical::kRespOkay;
    Scoreboard::WriteExpectation ew;
    ew.id = 3;
    ew.beats.push_back(MemMappedWrBeatSpec{0x22ull, 0xFu, true});
    ew.resp = canonical::kRespOkay;
    sb.expect_read(a, er);
    sb.expect_write(a, ew);
    sb.observe_read(a, make_read_result(3, {0x11ull}, canonical::kRespOkay));
    sb.observe_write_beat(a, 0x22ull, 0xFu, true);
    MemMappedResp wr;
    wr.resp = canonical::kRespOkay;
    wr.id = 3;
    sb.observe_write_resp(a, wr);
    REQUIRE(sb.observed_reads(a) == 2);
    REQUIRE(sb.observed_writes(a) == 1);
}

TEST_CASE("ch-verif scoreboard rejects out-of-order / id mismatch / wrong beat",
          "[ch-verif][scoreboard]") {
    // @expect-source: hand-derived
    // @observe: Scoreboard state (order + id assertions)
    Scoreboard sb;
    int bfm = 0;
    const void *key = &bfm;
    Scoreboard::ReadExpectation e1;
    e1.id = 1;
    e1.beats = {0x11ull};
    e1.resp = canonical::kRespOkay;
    Scoreboard::ReadExpectation e2;
    e2.id = 2;
    e2.beats = {0x22ull};
    e2.resp = canonical::kRespOkay;
    sb.expect_read(key, e1);
    sb.expect_read(key, e2);

    // 乱序（先交 id=2）⇒ id 断言失败
    REQUIRE_THROWS_AS(
        sb.observe_read(key, make_read_result(2, {0x22ull}, canonical::kRespOkay)),
        protocol_error);
    // 失败后 FIFO 未被弹出（front 仍期望 id=1）
    REQUIRE(sb.pending_read(key) == 2);

    // id 回显不符（同数据但 id 错）⇒ 失败
    REQUIRE_THROWS_AS(
        sb.observe_read(key, make_read_result(9, {0x11ull}, canonical::kRespOkay)),
        protocol_error);
    // 按序正确交付
    sb.observe_read(key, make_read_result(1, {0x11ull}, canonical::kRespOkay));
    sb.observe_read(key, make_read_result(2, {0x22ull}, canonical::kRespOkay));
    REQUIRE(sb.pending_read(key) == 0);

    // 写数据拍：按所属写上下文 + 已握手拍计数配对（不用 id）
    Scoreboard::WriteExpectation w;
    w.id = 7;
    w.beats.push_back(MemMappedWrBeatSpec{0x100ull, 0xFu, false});
    w.beats.push_back(MemMappedWrBeatSpec{0x200ull, 0x3u, true});
    w.resp = canonical::kRespOkay;
    sb.expect_write(key, w);
    REQUIRE_THROWS_AS(sb.observe_write_beat(key, 0x101ull, 0xFu, false), protocol_error);
    sb.observe_write_beat(key, 0x100ull, 0xFu, false);
    REQUIRE_THROWS_AS(sb.observe_write_beat(key, 0x200ull, 0x3u, false), protocol_error);
    sb.observe_write_beat(key, 0x200ull, 0x3u, true);
    MemMappedResp wr;
    wr.resp = canonical::kRespOkay;
    wr.id = 7;
    sb.observe_write_resp(key, wr);
    REQUIRE(sb.pending_write(key) == 0);
    REQUIRE(sb.observed_writes(key) == 1);

    // 无期望却观测 ⇒ 失败
    REQUIRE_THROWS_AS(
        sb.observe_read(key, make_read_result(1, {0x1ull}, canonical::kRespOkay)),
        protocol_error);
}

TEST_CASE("ch-verif scenario runs steps in order and diagnoses step number + port",
          "[ch-verif][scenario]") {
    // @expect-source: protocol-invariant
    // @observe: Scenario state
    ch::ch_device<Loop> dev;
    ch::Simulator sim(dev.context());
    MemMappedScheduler sched(sim);

    // 步骤类型齐全：read / write / expect / inject-error-rule / ready-script
    std::vector<int> order;
    Scenario sc;
    sc.add(ScenarioStep::read("up", "read step", [&] { order.push_back(1); }));
    sc.add(ScenarioStep::write("up", "write step", [&] { order.push_back(2); }));
    sc.add(ScenarioStep::inject_error_rule("up", "inject", [&] { order.push_back(3); }));
    sc.add(ScenarioStep::ready_script("up", "ready", [&] { order.push_back(4); }));
    sc.add(ScenarioStep::expect("up", "expect", [&] { order.push_back(5); }));
    REQUIRE_NOTHROW(sc.run(sched));
    REQUIRE(order == std::vector<int>{1, 2, 3, 4, 5});

    // 失败即停，异常消息含步骤号 + 端口名 + 描述
    std::vector<int> partial;
    Scenario bad;
    bad.add(ScenarioStep::expect("up", "ok", [&] { partial.push_back(1); }));
    bad.add(ScenarioStep::expect("up", "boom", [&] {
        partial.push_back(2);
        throw std::runtime_error("kaboom");
    }));
    bad.add(ScenarioStep::expect("up", "never", [&] { partial.push_back(3); }));
    bool threw = false;
    try {
        bad.run(sched);
    } catch (const protocol_error &e) {
        threw = true;
        const std::string text(e.what());
        REQUIRE(text.find("scenario step 2") != std::string::npos);
        REQUIRE(text.find("port=up") != std::string::npos);
        REQUIRE(text.find("kaboom") != std::string::npos);
    }
    REQUIRE(threw);
    REQUIRE(partial == std::vector<int>{1, 2});

    // 超时异常保持类型且带步骤号 / 端口名
    Scenario slow;
    slow.add(ScenarioStep::read("rd_beat", "timeout step", [&] {
        throw timeout_error("ch-verif-timeout: inner timeout");
    }));
    bool timeout_threw = false;
    try {
        slow.run(sched);
    } catch (const timeout_error &e) {
        timeout_threw = true;
        const std::string text(e.what());
        REQUIRE(text.find("scenario step 1") != std::string::npos);
        REQUIRE(text.find("port=rd_beat") != std::string::npos);
    }
    REQUIRE(timeout_threw);
}

DUAL_BACKEND_TEST_PAIR(Loop, "ch-verif scenario drives driver and responder with scoreboard",
                       "[ch-verif][scenario][dual]", [&]() {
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
    Scoreboard sb;
    MemMappedReadResult observed;
    std::uint64_t observed_word = 0;

    // @expect-source: hand-derived
    // @observe: up.rd_beat_data / up.wr_resp_resp
    Scenario sc;
    sc.add(ScenarioStep::ready_script("up", "enable ready", [&] {
        rsp.set_ready_script([](unsigned) { return true; });
    }));
    sc.add(ScenarioStep::write("wr_resp", "write word", [&] {
        auto w = drv.write(0xB000ull, 0xCAFE1234ull, 0xFu, canonical::kOpPutFull, 2,
                           canonical::kBurstIncr, 4);
        REQUIRE(w.resp == canonical::kRespOkay);
        REQUIRE(w.id == 4);
    }));
    sc.add(ScenarioStep::read("rd_beat", "read word", [&] {
        observed = drv.read(0xB000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 4);
        observed_word = observed.beats[0];
    }));
    sc.add(ScenarioStep::expect("rd_beat", "check word", [&] {
        Scoreboard::ReadExpectation exp;
        exp.id = 4;
        exp.beats = {0xCAFE1234ull};
        exp.resp = canonical::kRespOkay;
        sb.expect_read(&drv, exp);
        sb.observe_read(&drv, observed);
        REQUIRE(observed_word == 0xCAFE1234ull);
        REQUIRE(sb.observed_reads(&drv) == 1);
    }));
    REQUIRE_NOTHROW(sc.run(sched));

    // 并发句柄 API 不受顺序 DSL 限制：同 Driver 读写同 id 并行
    auto tr = drv.submit_read(0xB000ull, canonical::kOpGet, 2, canonical::kBurstIncr, 4);
    auto tw = drv.submit_write(0xB004ull, {MemMappedWrBeatSpec{0x0BADF00Dull, 0xFu, true}},
                               canonical::kOpPutFull, 2, canonical::kBurstIncr, 4, 0);
    sched.run(64);
    REQUIRE(drv.read_done(tr));
    REQUIRE(drv.write_done(tw));
    REQUIRE(drv.read_result(tr).beats[0] == 0xCAFE1234ull);
    REQUIRE(drv.write_result(tw).resp == canonical::kRespOkay);
});

// ══════════════════════════════════════════════════════════════════
// Task 12 ⑤：≥2 Driver 争用同一 Core（同从口不并发 · 异从口可并发）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    CoreDut,
    "ch-verif core contention: same slave serialises, different slaves overlap, all served",
    "[ch-verif][scenario][contention][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv d0(sim, io.m0);
        Drv d1(sim, io.m1);
        Rsp r0(sim, io.s0);
        Rsp r1(sim, io.s1);
        CoreProbe probe(sim, io.m0, io.m1);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&d0);
        sched.register_bfm(&d1);
        sched.register_bfm(&r0);
        sched.register_bfm(&r1);
        sched.register_bfm(&probe);
        sched.set_reset_source(&io.rst_n);
        d0.attach(sched);
        d1.attach(sched);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: m0/m1 rd_req/rd_beat + CoreProbe outstanding counts
        r0.preload(0x0000'0000ull, {0x11u, 0x11u, 0x11u, 0x11u});
        r0.preload(0x0000'0004ull, {0x22u, 0x22u, 0x22u, 0x22u});
        r1.preload(0x8000'0000ull, {0x33u, 0x33u, 0x33u, 0x33u});
        r1.preload(0x8000'0004ull, {0x44u, 0x44u, 0x44u, 0x44u});

        probe.reset_counts();
        auto t0 = d0.submit_read(0x0000'0000ull, canonical::kOpGet, 2,
                                 canonical::kBurstIncr, 7);
        auto t1 = d1.submit_read(0x0000'0004ull, canonical::kOpGet, 2,
                                 canonical::kBurstIncr, 7);
        sched.run(200);
        REQUIRE(d0.read_done(t0));
        REQUIRE(d1.read_done(t1));
        REQUIRE(d0.read_result(t0).beats[0] == 0x11111111ull);
        REQUIRE(d1.read_result(t1).beats[0] == 0x22222222ull);
        REQUIRE(d0.read_result(t0).resp.id == 7);
        REQUIRE(d1.read_result(t1).resp.id == 7);
        REQUIRE(probe.grants == 2);
        REQUIRE(probe.max_outstanding[0] == 1);
        REQUIRE(probe.max_outstanding[1] == 0);

        probe.reset_counts();
        auto a0 = d0.submit_read(0x0000'0000ull, canonical::kOpGet, 2,
                                 canonical::kBurstIncr, 3);
        auto a1 = d1.submit_read(0x8000'0000ull, canonical::kOpGet, 2,
                                 canonical::kBurstIncr, 4);
        sched.run(200);
        REQUIRE(d0.read_done(a0));
        REQUIRE(d1.read_done(a1));
        REQUIRE(d0.read_result(a0).beats[0] == 0x11111111ull);
        REQUIRE(d1.read_result(a1).beats[0] == 0x33333333ull);
        REQUIRE(probe.max_outstanding[0] == 1);
        REQUIRE(probe.max_outstanding[1] == 1);
        REQUIRE(probe.both_slaves_in_flight);

        // 分层错误期望：Core 对不支持的 opcode（kOpHint）⇒ DecErr 单拍 · id 回显
        auto rdec = d0.read(0x0000'0000ull, canonical::kOpHint, 2, canonical::kBurstIncr, 11);
        REQUIRE(rdec.beats.size() == 1);
        REQUIRE(rdec.beat_resps.size() == 1);
        REQUIRE(rdec.beat_resps[0] == canonical::kRespDecErr);
        REQUIRE(rdec.resp.resp == canonical::kRespDecErr);
        REQUIRE(rdec.resp.id == 11);
        REQUIRE(rdec.last_seen);
    });

// ══════════════════════════════════════════════════════════════════
// Task 12 ⑥：边界 B-7 —— W 先于 AW 多拍 + 经 Core（wr_beat_ready 延迟不 deadlock）
// ══════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    CoreDut,
    "ch-verif boundary B-7: multi-beat write through core tolerates delayed AW",
    "[ch-verif][scenario][boundary][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv(sim, io.m0);
        Rsp rsp(sim, io.s0);
        idle_master_face(sim, io.m1);
        idle_slave_face(sim, io.s1);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: m0.wr_addr_valid / m0.wr_beat_ready / s0 write storage
        std::vector<MemMappedWrBeatSpec> beats;
        beats.push_back(MemMappedWrBeatSpec{0xAAAA0001ull, 0xFu, false});
        beats.push_back(MemMappedWrBeatSpec{0xBBBB0002ull, 0xFu, true});
        rsp.set_wr_addr_ready(false);
        auto tw = drv.submit_write(0x0100ull, beats, canonical::kOpPutFull, 2,
                                   canonical::kBurstIncr, 9, 1);
        for (int i = 0; i < 4; ++i) sched.step_once();
        REQUIRE(!drv.write_done(tw));
        REQUIRE(pv(sim, io.m0.wr_addr_valid) == 1);
        REQUIRE(pv(sim, io.m0.wr_beat_valid) == 1);
        REQUIRE(pv(sim, io.m0.wr_beat_ready) == 0);

        rsp.set_wr_addr_ready(true);
        sched.run(200);
        REQUIRE(drv.write_done(tw));
        REQUIRE(drv.write_result(tw).resp == canonical::kRespOkay);
        REQUIRE(drv.write_result(tw).id == 9);
        REQUIRE(rsp.peek(0x0100ull, 4) ==
                std::vector<std::uint8_t>{0x01u, 0x00u, 0xAAu, 0xAAu});
        REQUIRE(rsp.peek(0x0104ull, 4) ==
                std::vector<std::uint8_t>{0x02u, 0x00u, 0xBBu, 0xBBu});
    });

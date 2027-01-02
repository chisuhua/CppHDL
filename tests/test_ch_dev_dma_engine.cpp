// tests/test_ch_dev_dma_engine.cpp —— ChDma `down` 数据面 / 分组 / 错误 / 控制状态机判据
// （V4 / V5 / V6 · 双后端 · 手推期望 · 直连 `down` harness）
// ⚠ 测试注释不写带 `rst_n` 的组件类名（用「DMA 本体」角色名）。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "test_ch_dev_dma_common.h"

#include <type_traits>
#include <utility>
#include <vector>

using namespace ch_test_dma;
using ch_test_periph::bus_read_ok;
using ch_test_periph::bus_write_ok;
using ch_test_periph::drive_wr_addr;
using ch_test_periph::drive_wr_beat;
using ch_test_periph::idle;
using ch_test_periph::reset;

namespace {

// 显式别名（= ch_test_dma::Dma 同一类型）：让必需端口登记表 R3 在本文件看到「实例化 ChDma」
using DmaUnderTest = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, kMBL, kBase, kSize>;
static_assert(std::is_same_v<DmaUnderTest, Dma>, "alias MUST be ChDma");

constexpr uint64_t kSrc = 0x1000'0000ull;
constexpr uint64_t kDst = 0x2000'0000ull;

template <typename IoT>
void configure_and_start(ch::Simulator &sim, IoT &io, uint64_t src, uint64_t dst,
                         uint64_t len) {
    bus_write_ok(sim, io, kBase + 0x08, src, 0xF, 1);
    bus_write_ok(sim, io, kBase + 0x0C, dst, 0xF, 2);
    bus_write_ok(sim, io, kBase + 0x10, len, 0xF, 3);
    bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 4);  // CTRL.start
}

template <typename DS>
void run_steps(DS &ds, int n) {
    for (int i = 0; i < n; ++i) ds.step();
}

// 每子场景起点：先把 up/down 输入面置空闲确定值再复位（避免上一场景残留的
// `down` 输入（如 rd_req_ready=1）在非 step 拍被 DUT 误握手）
template <typename IoT>
void fresh_case(ch::Simulator &sim, IoT &io) {
    dma_idle(sim, io);
    reset(sim, io);
}

using Event = std::pair<char, uint64_t>;
using EventVec = std::vector<Event>;

struct LenCase {
    uint64_t len;
    int words;
};
constexpr LenCase kLenCases[] = {{1, 1},   {2, 1},   {3, 1},   {4, 1},   {5, 2},
                                 {63, 16}, {64, 16}, {65, 17}, {68, 17}};

template <typename DS>
EventVec collect_order(DS &ds, int max_steps = 400) {
    // 事件流取 rd_req / wr_addr 握手（单 outstanding ⇒ 逐项有序）
    EventVec evs;
    for (int i = 0; i < max_steps; ++i) {
        const auto ev = ds.step();
        if (ev.rd_req_fire) evs.emplace_back('R', ev.rd_addr);
        if (ev.wr_addr_fire) evs.emplace_back('W', ev.wr_addr);
    }
    return evs;
}

} // namespace

// ── Task 3：正常路径（请求形态 / 计数与地址 / 内部分组）────────────────────
DUAL_BACKEND_TEST_PAIR(
    DmaUnderTest,
    "ch-dev dma engine: single-group copy - request shape - addresses +4 - STATUS done",
    "[ch_dev][dma][engine][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        sim.set_input_value(io.rst_n, 1);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0xAAAA0001u;
        ds.mem[kSrc + 4] = 0xBBBB0002u;
        configure_and_start(sim, io, kSrc, kDst, 8);  // 2 字
        run_steps(ds, 200);

        REQUIRE(ds.rd_req_addrs == std::vector<uint64_t>{kSrc, kSrc + 4});
        REQUIRE(ds.wr_addr_addrs == std::vector<uint64_t>{kDst, kDst + 4});
        for (auto op : ds.rd_req_opcodes) REQUIRE(op == kOpGet);
        for (auto op : ds.wr_addr_opcodes) REQUIRE(op == kOpPutFull);
        for (auto sz : ds.rd_req_sizes) REQUIRE(sz == 2);
        for (auto id : ds.rd_req_ids) REQUIRE(id == 0);
        for (auto id : ds.wr_addr_ids) REQUIRE(id == 0);
        for (auto s : ds.wr_beat_wstrbs) REQUIRE(s == 0xF);
        for (auto l : ds.wr_beat_lasts) REQUIRE(l == true);
        REQUIRE(ds.wr_beat_datas == std::vector<uint64_t>{0xAAAA0001u, 0xBBBB0002u});
        REQUIRE(ds.mem[kDst + 0] == 0xAAAA0001u);
        REQUIRE(ds.mem[kDst + 4] == 0xBBBB0002u);
        // STATUS: done=1, irq=1（0xA）
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStDone | kStIrq));
        REQUIRE(pv(sim, io.irq) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: MBL grouping order (4+1 words) read-all-then-write per group",
    "[ch_dev][dma][engine][group][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        for (int i = 0; i < 5; ++i) ds.mem[kSrc + 4 * i] = 0x1000u + i;
        configure_and_start(sim, io, kSrc, kDst, 20);  // 5 字 = 4 + 1
        const auto ev = collect_order(ds, 400);
        const EventVec expect = EventVec({{'R', kSrc + 0},  {'R', kSrc + 4},
                                          {'R', kSrc + 8},  {'R', kSrc + 12},
                                          {'W', kDst + 0},  {'W', kDst + 4},
                                          {'W', kDst + 8},  {'W', kDst + 12},
                                          {'R', kSrc + 16}, {'W', kDst + 16}});
        REQUIRE(ev == expect);
        for (int i = 0; i < 5; ++i) REQUIRE(ds.mem[kDst + 4 * i] == 0x1000u + i);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStDone | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    DmaMbl3,
    "ch-dev dma engine: MBL=3 non-power-of-two grouping (3/3/1 words)",
    "[ch_dev][dma][engine][group][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        for (int i = 0; i < 7; ++i) ds.mem[kSrc + 4 * i] = 0x2000u + i;
        configure_and_start(sim, io, kSrc, kDst, 28);  // 7 字 ⇒ 组 3/3/1
        const auto ev = collect_order(ds, 600);
        const EventVec expect = EventVec({{'R', kSrc + 0},  {'R', kSrc + 4},
                                          {'R', kSrc + 8},  {'W', kDst + 0},
                                          {'W', kDst + 4},  {'W', kDst + 8},
                                          {'R', kSrc + 12}, {'R', kSrc + 16},
                                          {'R', kSrc + 20}, {'W', kDst + 12},
                                          {'W', kDst + 16}, {'W', kDst + 20},
                                          {'R', kSrc + 24}, {'W', kDst + 24}});
        REQUIRE(ev == expect);
        for (int i = 0; i < 7; ++i) REQUIRE(ds.mem[kDst + 4 * i] == 0x2000u + i);
    });

DUAL_BACKEND_TEST_PAIR(
    DmaMbl1,
    "ch-dev dma engine: MBL=1 grouping (1 word per group - R/W alternate)",
    "[ch_dev][dma][engine][group][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0x77u;
        ds.mem[kSrc + 4] = 0x88u;
        configure_and_start(sim, io, kSrc, kDst, 8);
        const auto ev = collect_order(ds, 200);
        const EventVec expect = EventVec({{'R', kSrc + 0},
                                          {'W', kDst + 0},
                                          {'R', kSrc + 4},
                                          {'W', kDst + 4}});
        REQUIRE(ev == expect);
    });

DUAL_BACKEND_TEST_PAIR(
    DmaMbl16,
    "ch-dev dma engine: MBL=16 group (17 words ⇒ 16+1)",
    "[ch_dev][dma][engine][group][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        for (int i = 0; i < 17; ++i) ds.mem[kSrc + 4 * i] = 0x3000u + i;
        configure_and_start(sim, io, kSrc, kDst, 68);
        const auto ev = collect_order(ds, 1200);
        REQUIRE(ev.size() == 34);
        // 前 16 读 → 16 写 → 1 读 → 1 写
        for (int i = 0; i < 16; ++i) REQUIRE(ev[i].first == 'R');
        for (int i = 16; i < 32; ++i) REQUIRE(ev[i].first == 'W');
        REQUIRE(ev[32].first == 'R');
        REQUIRE(ev[33].first == 'W');
        for (int i = 0; i < 17; ++i) REQUIRE(ds.mem[kDst + 4 * i] == 0x3000u + i);
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: LENGTH boundaries + truncation (1..68) and LENGTH==0 ignored",
    "[ch_dev][dma][engine][len][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        // LENGTH == 0 ⇒ 不启动、状态不变
        bus_write_ok(sim, io, kBase + 0x08, kSrc, 0xF, 1);
        bus_write_ok(sim, io, kBase + 0x0C, kDst, 0xF, 2);
        bus_write_ok(sim, io, kBase + 0x10, 0, 0xF, 3);
        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 4);
        run_steps(ds, 20);
        REQUIRE(ds.rd_req_count == 0);
        REQUIRE(ds.wr_addr_count == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 5) == 0);

        for (const auto &c : kLenCases) {
            ds.clear_state();
            ds.mem.clear();
            for (int i = 0; i < c.words; ++i) ds.mem[kSrc + 4 * i] = 0x500u + i;
            dma_idle(sim, io);
            reset(sim, io);
            configure_and_start(sim, io, kSrc, kDst, c.len);
            run_steps(ds, 600);
            REQUIRE(ds.rd_req_count == static_cast<uint64_t>(c.words));
            REQUIRE(ds.wr_addr_count == static_cast<uint64_t>(c.words));
            for (int i = 0; i < c.words; ++i) {
                REQUIRE(ds.mem[kDst + 4 * i] == 0x500u + i);
            }
            for (auto s : ds.wr_beat_wstrbs) REQUIRE(s == 0xF);
            REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 6) == (kStDone | kStIrq));
        }
    });

// ── Task 4：错误 / 协议异常 / stray / 排干 ─────────────────────────────────
DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: read error stops group (no further reads - zero writes - error status)",
    "[ch_dev][dma][engine][err][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0x11u;
        ds.mem[kSrc + 4] = 0x22u;
        ds.mem[kSrc + 8] = 0x33u;
        ds.mem[kSrc + 12] = 0x44u;
        ds.mem[kDst + 0] = 0x99999999u;
        ds.mem[kDst + 4] = 0x99999999u;
        ds.mem[kDst + 8] = 0x99999999u;
        ds.mem[kDst + 12] = 0x99999999u;
        ds.add_rd_rule(kSrc + 4, kRespSlaveErr);

        configure_and_start(sim, io, kSrc, kDst, 16);  // 4 字（一组）
        run_steps(ds, 300);

        REQUIRE(ds.rd_req_addrs == std::vector<uint64_t>{kSrc, kSrc + 4});
        REQUIRE(ds.wr_addr_count == 0);
        for (int i = 0; i < 4; ++i) REQUIRE(ds.mem[kDst + 4 * i] == 0x99999999u);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStError | kStIrq));
        REQUIRE(pv(sim, io.irq) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: read error in group 2 keeps group 1 results",
    "[ch_dev][dma][engine][err][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        for (int i = 0; i < 9; ++i) ds.mem[kSrc + 4 * i] = 0x600u + i;
        ds.add_rd_rule(kSrc + 16, kRespSlaveErr);  // 组 2 第 1 字
        configure_and_start(sim, io, kSrc, kDst, 36);  // 9 字 ⇒ 组 4/4/1
        run_steps(ds, 600);
        // 组 1 的 4 字已落目标；组 2 起出错 ⇒ 不再写
        for (int i = 0; i < 4; ++i) REQUIRE(ds.mem[kDst + 4 * i] == 0x600u + i);
        REQUIRE(ds.mem.find(kDst + 16) == ds.mem.end());
        REQUIRE(ds.rd_req_addrs ==
                std::vector<uint64_t>{kSrc + 0, kSrc + 4, kSrc + 8, kSrc + 12, kSrc + 16});
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: write error terminates subsequent writes (no k+1 wr_addr)",
    "[ch_dev][dma][engine][err][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0x1a1u;
        ds.mem[kSrc + 4] = 0x2b2u;
        ds.mem[kSrc + 8] = 0x3c3u;
        ds.mem[kSrc + 12] = 0x4d4u;
        ds.add_wr_rule(kDst + 4, kRespSlaveErr);  // 第 2 笔写响应出错
        configure_and_start(sim, io, kSrc, kDst, 16);
        run_steps(ds, 300);

        REQUIRE(ds.wr_addr_addrs == std::vector<uint64_t>{kDst, kDst + 4});
        REQUIRE(ds.wr_beat_count == 2);
        REQUIRE(ds.mem[kDst + 0] == 0x1a1u);  // 前 1 笔保留
        REQUIRE(ds.mem.find(kDst + 8) == ds.mem.end());
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: last=0 drain (both beats consumed - zero writes - error)",
    "[ch_dev][dma][engine][err][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0x55u;
        ds.mem[kSrc + 4] = 0x66u;
        ds.add_rd_rule(kSrc, kRespSlaveErr, 0, false, false, true);
        configure_and_start(sim, io, kSrc, kDst, 8);
        run_steps(ds, 200);

        REQUIRE(ds.rd_beat_consumed == 2);          // 两拍均被握手消费
        REQUIRE(ds.rd_req_addrs == std::vector<uint64_t>{kSrc});
        REQUIRE(ds.wr_addr_count == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: IDLE stray rd_beat/wr_resp discarded (done/error/irq unchanged)",
    "[ch_dev][dma][engine][stray][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.stray_rd_beats = 1;
        ds.stray_wr_resps = 1;
        run_steps(ds, 5);
        REQUIRE(ds.rd_beat_consumed == 1);
        REQUIRE(ds.wr_resp_consumed == 1);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == 0);

        // 随后的正常搬运仍正确
        ds.clear_state();
        ds.mem[kSrc + 0] = 0xABCDu;
        fresh_case(sim, io);
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 200);
        REQUIRE(ds.mem[kDst + 0] == 0xABCDu);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 2) == (kStDone | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: non-zero response id and non-Okay resp codes ⇒ error",
    "[ch_dev][dma][engine][err][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);

        // 读响应 id 非零 ⇒ 协议异常按 error
        {
            ds.clear_state();
            ds.mem[kSrc] = 0x5u;
            fresh_case(sim, io);
            ds.add_rd_rule(kSrc, kRespOkay, 1);
            configure_and_start(sim, io, kSrc, kDst, 4);
            run_steps(ds, 200);
            REQUIRE(ds.wr_addr_count == 0);
            REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStError | kStIrq));
        }
        // 写响应 id 非零 ⇒ error
        {
            ds.clear_state();
            ds.mem[kSrc] = 0x6u;
            fresh_case(sim, io);
            ds.add_wr_rule(kDst, kRespOkay, 2);
            configure_and_start(sim, io, kSrc, kDst, 4);
            run_steps(ds, 300);
            REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 2) == (kStError | kStIrq));
        }
        // resp != Okay（非枚举白名单：ExOkay/Retry/Denied/保留码 6）⇒ error
        for (uint64_t code : std::vector<uint64_t>(
                 {uint64_t(kRespExOkay), uint64_t(kRespRetry),
                  uint64_t(kRespDenied), uint64_t(6)})) {
            ds.clear_state();
            ds.mem[kSrc] = 0x7u;
            fresh_case(sim, io);
            ds.add_rd_rule(kSrc, code);
            configure_and_start(sim, io, kSrc, kDst, 4);
            run_steps(ds, 200);
            REQUIRE(ds.wr_addr_count == 0);
            REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 3) == (kStError | kStIrq));
        }
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: LENGTH top values probe (0xFFFFFFFD/0xFFFFFFFF) no false complete",
    "[ch_dev][dma][engine][len][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);

        for (uint64_t len : std::vector<uint64_t>(
                 {uint64_t(0xFFFFFFFDu), uint64_t(0xFFFFFFFFu)})) {
            ds.clear_state();
            fresh_case(sim, io);
            configure_and_start(sim, io, kSrc, kDst, len);
            // 只跑前几笔
            run_steps(ds, 40);
            REQUIRE(ds.rd_req_count >= 1);
            REQUIRE(ds.rd_req_addrs[0] == kSrc);
            REQUIRE((ds.wr_addr_count == 0 || ds.wr_addr_addrs[0] == kDst));
            // 不立即假完成（busy=1, done=0）
            const auto st = bus_read_ok(sim, io, kBase + 0x04, 1);
            REQUIRE((st & kStBusy) == kStBusy);
            REQUIRE((st & kStDone) == 0);
        }
    });

// ── Task 5：控制状态机（stop 排干 / 逐相位 / 重启 / 粘滞 / 复位）───────────
DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: stop drain while rd_req_valid held (not withdrawn) - then error",
    "[ch_dev][dma][engine][stop][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.rd_req_ready = false;  // 造非 IDLE 窗口：rd_req 呈递未握手
        ds.mem[kSrc + 0] = 0x11u;
        ds.mem[kDst + 0] = 0x88888888u;
        configure_and_start(sim, io, kSrc, kDst, 16);

        run_steps(ds, 3);
        REQUIRE(ds.rd_req_count == 0);
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == kStBusy);

        bus_write_ok(sim, io, kBase + 0x00, 2, 0xF, 2);  // CTRL.stop
        run_steps(ds, 3);
        // 排干中：busy=1, irq=0, rd_req 握手 0, wr_addr 0, rd_req_valid 保持 1
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 0);  // 仍在 kRdReq（尚未握手）
        REQUIRE(ds.rd_req_count == 0);
        REQUIRE(ds.wr_addr_count == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 3) == kStBusy);
        REQUIRE(pv(sim, io.irq) == 0);

        ds.rd_req_ready = true;  // 释放
        run_steps(ds, 200);
        REQUIRE(ds.rd_req_count == 1);
        REQUIRE(ds.rd_beat_consumed == 1);
        REQUIRE(ds.wr_addr_count == 0);
        REQUIRE(ds.mem[kDst + 0] == 0x88888888u);  // 目标哨兵不变
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 4) == (kStError | kStIrq));
        REQUIRE(pv(sim, io.irq) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: stop during write phase finishes wr_beat + wr_resp then error",
    "[ch_dev][dma][engine][stop][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc] = 0x22u;
        ds.wr_beat_ready = false;  // 卡在 kWrData（wr_beat_valid=1, ready=0）
        configure_and_start(sim, io, kSrc, kDst, 4);
        for (int i = 0; i < 20; ++i) {
            ds.step();
            if (ds.wr_addr_count == 1) break;
        }
        REQUIRE(ds.wr_addr_count == 1);
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
        REQUIRE(ds.wr_beat_count == 0);

        bus_write_ok(sim, io, kBase + 0x00, 2, 0xF, 2);  // stop
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 3) == kStBusy);
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);  // 已拉高不撤

        ds.wr_beat_ready = true;
        run_steps(ds, 200);
        REQUIRE(ds.wr_beat_count == 1);
        REQUIRE(ds.wr_resp_consumed == 1);
        REQUIRE(ds.wr_addr_count == 1);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 4) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: stop same beat as last wr_resp ⇒ stop priority (error=1 done=0)",
    "[ch_dev][dma][engine][stop][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc] = 0x33u;
        configure_and_start(sim, io, kSrc, kDst, 4);
        // 跑到 wr_beat 已发（wr_resp 挂在 ds 里，等待被消费）
        for (int i = 0; i < 40; ++i) {
            ds.step();
            if (ds.wr_beat_count == 1) break;
        }
        REQUIRE(ds.wr_beat_count == 1);
        // 现在 DUT 处于 kWrResp 等响应；ds 尚未驱动 wr_resp_valid（下一 step 才驱动）
        // 手动在同一拍：DUT up 写 CTRL=2 commit 且 down wr_resp 握手 ⇒ stop 与完成同拍
        drive_wr_addr(sim, io, kBase + 0x00, 2);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_valid, 0);
        drive_wr_beat(sim, io, 2, 0xF, 1);
        // 同拍让从端给出 wr_resp（Okay）
        sim.set_input_value(io.down.wr_resp_valid, 1);
        sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
        sim.set_input_value(io.down.wr_resp_corrupt, 0);
        sim.set_input_value(io.down.wr_resp_id, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.set_input_value(io.down.wr_resp_valid, 0);
        ds.wr_resp_pending = false;
        ds.wr_addr_pending = false;
        sim.eval_combinational();
        sim.tick();  // 让 up 侧该笔写的 wr_resp 握手结清
        sim.eval_combinational();
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 5) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: restart after stop/read-error/write-error/done + sticky rules",
    "[ch_dev][dma][engine][restart][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        // done 后重启 ⇒ done 清、正常完成、数据正确
        ds.mem[kSrc] = 0x111u;
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 200);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStDone | kStIrq));
        // 粘滞：写配置寄存器不清 done
        bus_write_ok(sim, io, kBase + 0x08, kSrc, 0xF, 2);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 3) == (kStDone | kStIrq));

        // stop 后重启
        ds.clear_state();
        ds.mem[kSrc] = 0x222u;
        fresh_case(sim, io);
        ds.rd_req_ready = false;
        configure_and_start(sim, io, kSrc, kDst, 4);
        bus_write_ok(sim, io, kBase + 0x00, 2, 0xF, 4);  // stop
        ds.rd_req_ready = true;
        run_steps(ds, 100);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 5) == (kStError | kStIrq));

        ds.clear_state();
        ds.mem[kSrc] = 0x333u;
        fresh_case(sim, io);
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 200);
        REQUIRE(ds.mem[kDst] == 0x333u);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 6) == (kStDone | kStIrq));

        // 读错后重启
        ds.clear_state();
        ds.mem[kSrc] = 0x444u;
        fresh_case(sim, io);
        ds.add_rd_rule(kSrc, kRespSlaveErr);
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 100);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 7) == (kStError | kStIrq));

        ds.clear_state();
        ds.mem[kSrc] = 0x555u;
        fresh_case(sim, io);
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 200);
        REQUIRE(ds.mem[kDst] == 0x555u);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 8) == (kStDone | kStIrq));

        // busy 时 start 忽略；LENGTH==0 时 start 忽略（done 粘滞保留）
        ds.clear_state();
        fresh_case(sim, io);
        ds.rd_req_ready = false;
        configure_and_start(sim, io, kSrc, kDst, 4);
        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 9);  // busy 写 start（忽略）
        REQUIRE(ds.rd_req_count == 0);
        // 收尾 stop
        bus_write_ok(sim, io, kBase + 0x00, 2, 0xF, 10);
        ds.rd_req_ready = true;
        run_steps(ds, 100);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 11) == (kStError | kStIrq));

        ds.clear_state();
        bus_write_ok(sim, io, kBase + 0x10, 0, 0xF, 12);  // LENGTH=0
        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 13);  // start 忽略
        run_steps(ds, 20);
        REQUIRE(ds.rd_req_count == 0);
        // 粘滞未被清：error 仍 1（start 被忽略 ⇒ 不清粘滞）
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 14) == (kStError | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: config write during busy does not affect current transfer; next start uses new",
    "[ch_dev][dma][engine][config][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc + 0] = 0xAAAau;
        ds.mem[kSrc + 4] = 0xBBBBu;
        ds.rd_req_ready = false;  // 赶上 kRdReq 停住
        configure_and_start(sim, io, kSrc, kDst, 8);
        run_steps(ds, 2);
        REQUIRE(ds.rd_req_count == 0);

        // busy 期间改写 SRC/DST/LENGTH（up 独立 ⇒ 写照常完成）
        bus_write_ok(sim, io, kBase + 0x08, kSrc + 0x100, 0xF, 5);
        bus_write_ok(sim, io, kBase + 0x0C, kDst + 0x100, 0xF, 6);
        bus_write_ok(sim, io, kBase + 0x10, 4, 0xF, 7);
        ds.rd_req_ready = true;
        run_steps(ds, 300);

        // 当前事务按**已锁存**的旧配置完成（src/dst 原地址 · 2 字）
        REQUIRE(ds.rd_req_addrs == std::vector<uint64_t>{kSrc, kSrc + 4});
        REQUIRE(ds.wr_addr_addrs == std::vector<uint64_t>{kDst, kDst + 4});
        REQUIRE(ds.mem[kDst] == 0xAAAau);
        REQUIRE(ds.mem[kDst + 4] == 0xBBBBu);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 1) == (kStDone | kStIrq));

        // 下一次 start 用新配置
        ds.clear_state();
        ds.mem[kSrc + 0x100] = 0xCCCCu;
        dma_idle(sim, io);  // 把 down 输入面拉回确定值（不碰 DUT 寄存器）
        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 8);  // CTRL.start（配置已在寄存器里）
        run_steps(ds, 300);
        REQUIRE(ds.rd_req_addrs == std::vector<uint64_t>{kSrc + 0x100});
        REQUIRE(ds.wr_addr_addrs == std::vector<uint64_t>{kDst + 0x100});
        REQUIRE(ds.mem[kDst + 0x100] == 0xCCCCu);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 2) == (kStDone | kStIrq));
    });

DUAL_BACKEND_TEST_PAIR(
    Dma,
    "ch-dev dma engine: rst_n silences outputs - clears control+config; mid-transfer reset",
    "[ch_dev][dma][engine][reset][dual]", [&]() {
        auto &io = dev.instance().io();
        auto ds = make_down_slave(sim, io);
        dma_idle(sim, io);
        reset(sim, io);

        ds.mem[kSrc] = 0x77u;
        ds.rd_req_ready = false;  // 停在 kRdReq（down rd_req_valid=1）
        configure_and_start(sim, io, kSrc, kDst, 16);
        run_steps(ds, 2);
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);

        // 中途复位（rst_n=0）⇒ 输出全静默
        sim.set_input_value(io.rst_n, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.irq) == 0);
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
        REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
        REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 0);
        REQUIRE(pv(sim, io.down.wr_resp_ready) == 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        sim.eval_combinational();

        // 控制态 + 配置寄存器清零
        REQUIRE(bus_read_ok(sim, io, kBase + 0x08, 1) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x0C, 2) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x10, 3) == 0);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 4) == 0);

        // 复位后可重启无陈旧响应
        ds.clear_state();
        ds.mem[kSrc] = 0x888u;
        configure_and_start(sim, io, kSrc, kDst, 4);
        run_steps(ds, 200);
        REQUIRE(ds.mem[kDst] == 0x888u);
        REQUIRE(bus_read_ok(sim, io, kBase + 0x04, 5) == (kStDone | kStIrq));
    });

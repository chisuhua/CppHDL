// examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp
//
// ch-cache 器件级完整业务场景（ADR-105 D1 行 3 · X1 示例 · 测试侧）：
//   冷 miss（整行 4 笔下游读）→ 温命中（0 笔下游读）→ 写穿 + 写命中合并
//   → 窗口外 1:1 旁路（1 笔下游读）。
//
// 期望来源 = **预装载图案**（Responder 字节存储的字面量图案 ⇒ `preloaded-pattern`）
// ⇒ 期望字面量**手推**（禁抄仿真输出 ⇒ 两后端一致 ≠ 正确）。
//
// harness = 器件本体（`ch_device<ChStreamDCache>`）：**同实例** `up` = Driver
// （cache 作从端）· `down` = Responder（cache 作主端）⇒ 覆盖 ADR-104 D2 的
// 「同实例 Driver + Responder 并发」形态。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"

#include "ch-cache/ch_stream_d_cache.h"

#include <array>
#include <cstdint>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::ch_verif;
using namespace ch_verif_test;

namespace {

constexpr unsigned kAW = 32;
constexpr unsigned kIDW = 4;
constexpr unsigned kDW = 32;
constexpr unsigned kSW = 4;

using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;
using Rsp = MemMappedResponder<kAW, kIDW, kDW, kSW>;

/// cache 窗口（单窗口 · `WindowDesc`）
struct CacheWin {
    static constexpr ch::interconnect::WindowDesc window{0x8000'0000ull, 0x1000};
};
using CacheDut = ch::ch_cache::ChStreamDCache<CacheWin, kAW, kIDW, kDW, kSW>;

// ── 业务常量（**手推**）──────────────────────────────────────────────────
// 行 A（16 B = 4 拍/行）图案：byte i = i+1
inline constexpr std::array<std::uint8_t, 16> kLinePattern = {0x01, 0x02, 0x03, 0x04, 0x05,
                                                              0x06, 0x07, 0x08, 0x09, 0x0A,
                                                              0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};
inline constexpr std::uint64_t kLineBase = 0x8000'0000ull;
// 字面量期望（小端：byte0 = LSB）
inline constexpr std::uint64_t kWordAt0 = 0x0403'0201ull;  // bytes[0..3]
inline constexpr std::uint64_t kWordAt8 = 0x0C0B'0A09ull;  // bytes[8..11]

// 写穿目标：行 A 的字 0（命中行 ⇒ 合并 wstrb 选道）
inline constexpr std::uint64_t kWriteAddr = kLineBase + 0;
inline constexpr std::uint64_t kWriteData = 0x1234'5678ull;

// 窗口外旁路目标 + 其预装载字面量（旁路 1:1 透传 ⇒ 下游原样返回）
inline constexpr std::uint64_t kBypassAddr = 0x9000'0000ull;
inline constexpr std::uint64_t kBypassWord = 0x2423'2221ull;

/// 下游读请求 spy（观测点 = `down.rd_req_*` = DUT 输出侧）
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

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    CacheDut,
    "ch-verif cache scenario: cold miss 4 downstream reads, warm hit 0, write-through merge, "
    "out-of-window 1:1 bypass",
    "[ch-verif][cache][scenario][dual]", [&]() {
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
        // @observe: up.rd_beat_data / up.rd_beat_resp / down.rd_req_valid
        rsp.preload(kLineBase, std::vector<std::uint8_t>(kLinePattern.begin(),
                                                          kLinePattern.end()));
        rsp.preload(kBypassAddr, std::vector<std::uint8_t>{0x21, 0x22, 0x23, 0x24});

        // ① 冷 miss：整行 4 笔下游单拍读（行基址 + 0/4/8/12）
        // ⚠️ `id` MUST < 2^kIDW（kIDW = 4 ⇒ ≤ 15）⇒ 本场景用 1..5
        auto cold = drv.read(kLineBase + 8, kOpGet, 2, kBurstIncr, 1);
        REQUIRE(cold.beats.size() == 1);
        REQUIRE(cold.beats[0] == kWordAt8);
        REQUIRE(cold.resp.resp == kRespOkay);
        REQUIRE(cold.resp.id == 1);
        REQUIRE(spy.req_count == 4);
        REQUIRE(spy.addrs == std::vector<std::uint64_t>{kLineBase, kLineBase + 4, kLineBase + 8,
                                                        kLineBase + 12});

        // ② 温命中：0 笔下游读（数据仍来自缓存行）
        auto warm = drv.read(kLineBase + 8, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(warm.beats.size() == 1);
        REQUIRE(warm.beats[0] == kWordAt8);
        REQUIRE(warm.resp.resp == kRespOkay);
        REQUIRE(warm.resp.id == 2);
        REQUIRE(spy.req_count == 4);

        // ③ 写穿（命中行 ⇒ 按 `wstrb` 合并进缓存行；下游 1 笔写）
        auto w = drv.write(kWriteAddr, kWriteData, 0xFu, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 3);

        // ④ 读回命中行：值 = 写合并后的手推值
        auto merged = drv.read(kWriteAddr, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(merged.beats.size() == 1);
        REQUIRE(merged.beats[0] == kWriteData);
        REQUIRE(merged.resp.resp == kRespOkay);
        REQUIRE(merged.resp.id == 4);
        REQUIRE(spy.req_count == 4);

        // ⑤ 窗口外 ⇒ 1:1 旁路（下游 1 笔读 · 原样返回预装载字面量）
        auto bypass = drv.read(kBypassAddr, kOpGet, 2, kBurstIncr, 5);
        REQUIRE(bypass.beats.size() == 1);
        REQUIRE(bypass.beats[0] == kBypassWord);
        REQUIRE(bypass.resp.resp == kRespOkay);
        REQUIRE(bypass.resp.id == 5);
        REQUIRE(spy.req_count == 5);
        REQUIRE(spy.addrs.back() == kBypassAddr);
    });

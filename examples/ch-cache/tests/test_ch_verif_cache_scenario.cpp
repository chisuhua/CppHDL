// examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp
//
// ch-cache 器件级完整业务场景（**X1 独立 change** `ch-verif-dev-cache-scenarios-2026-12`
// · 契约依据 = ADR-104 V7 + 缺口清单 `.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md` §4
// · **与 ADR-105 解耦** —— 不依赖流族新能力 ⇒ 不计入 ADR-105 表 B 求和）：
//   冷 miss（整行 4 笔下游读）→ 温命中（0 笔下游读）→ 写穿（下游 1 笔写 + 命中合并）
//   → 字节道部分写（合并选道）→ 窗口外 1:1 旁路（1 笔下游读）。
//
// 期望来源 = **预装载图案**（Responder 字节存储的字面量图案 ⇒ `preloaded-pattern`）：
//   图案是**唯一**激励源；期望字面量**手推**并与图案**机械派生值**互为
//   `static_assert` 交叉校验（改图案忘改期望 ⇒ **编译期**红）⇒ 禁两处各写一份。
//
// harness = 器件本体（`ch_device<ChStreamDCache>`）：**同实例在线** `up` = Driver
// （cache 作从端）· `down` = Responder（cache 作主端）⇒ 事务**顺序**（单 outstanding）。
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

/// 图案的机械派生字（**小端**：byte0 = LSB）⇒ 与手写字面量互为 `static_assert`
constexpr std::uint64_t word_at(const std::array<std::uint8_t, 16> &pat, std::size_t off) {
    return static_cast<std::uint64_t>(pat[off]) |
           (static_cast<std::uint64_t>(pat[off + 1]) << 8) |
           (static_cast<std::uint64_t>(pat[off + 2]) << 16) |
           (static_cast<std::uint64_t>(pat[off + 3]) << 24);
}

/// 手推字面量期望（**独立于**图案 ⇒ 两者必须一致，否则编译期红）
inline constexpr std::uint64_t kWordAt0Hand = 0x0403'0201ull;  // bytes[0..3]
inline constexpr std::uint64_t kWordAt8Hand = 0x0C0B'0A09ull;  // bytes[8..11]
static_assert(word_at(kLinePattern, 0) == kWordAt0Hand,
              "ch-verif-cache-scenario: pattern byte0..3 MUST pack to 0x04030201 (little-endian)");
static_assert(word_at(kLinePattern, 8) == kWordAt8Hand,
              "ch-verif-cache-scenario: pattern byte8..11 MUST pack to 0x0C0B0A09 (little-endian)");

// 行 A 的基址
inline constexpr std::uint64_t kLineBase = 0x8000'0000ull;

// 旁路目标（窗口外 ⇒ 1:1 透传）+ 其预装载图案
inline constexpr std::uint64_t kBypassAddr = 0x9000'0000ull;
inline constexpr std::array<std::uint8_t, 16> kBypassPattern = {0x21, 0x22, 0x23, 0x24, 0, 0, 0, 0,
                                                              0,    0,    0,    0,    0, 0, 0, 0};
inline constexpr std::uint64_t kBypassWordHand = 0x2423'2221ull;
static_assert(word_at(kBypassPattern, 0) == kBypassWordHand,
              "ch-verif-cache-scenario: bypass pattern MUST pack to 0x24232221 (little-endian)");

// 写穿目标：行 A 的字 0（命中行 ⇒ 合并 `wstrb` 选道）
inline constexpr std::uint64_t kWriteAddr = kLineBase;
inline constexpr std::uint64_t kWriteData = 0x1234'5678ull;
inline constexpr std::uint64_t kPartialData = 0x0000'AA00ull;  // byte1 = 0xAA
inline constexpr std::uint64_t kWordAfterPartial = 0x1234'AA78ull;  // 手推：byte1 被 0xAA 覆盖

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

/// 下游写请求 spy（观测点 = `down.wr_addr_*` / `down.wr_beat_*` = DUT 输出侧）
/// ⚠️ cache 的**下游 id 恒 0**（`include/ch-cache/AGENTS.md` P3）⇒ 断言 id == 0
struct DownWriteSpy : MemMappedBfm {
    ch::Simulator &sim;
    const Rsp::Face &face;
    unsigned addr_count = 0;
    unsigned beat_count = 0;
    std::vector<std::uint64_t> addrs;
    std::vector<std::uint64_t> datas;
    std::vector<std::uint64_t> wstrbs;
    std::vector<std::uint64_t> ids;

    DownWriteSpy(ch::Simulator &s, const Rsp::Face &f) : sim(s), face(f) {}
    void set_reset_state(bool) override {}
    void drive_phase() override {}
    void sample_phase() override {
        if (pv(sim, face.wr_addr_valid) != 0 && pv(sim, face.wr_addr_ready) != 0) {
            ++addr_count;
            addrs.push_back(pv(sim, face.wr_addr_addr));
            ids.push_back(pv(sim, face.wr_addr_id));
        }
        if (pv(sim, face.wr_beat_valid) != 0 && pv(sim, face.wr_beat_ready) != 0) {
            ++beat_count;
            datas.push_back(pv(sim, face.wr_beat_data));
            wstrbs.push_back(pv(sim, face.wr_beat_wstrb));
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
    "byte-lane partial write, out-of-window 1:1 bypass",
    "[ch-verif][cache][scenario][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);

        Drv drv(sim, io.up);
        Rsp rsp(sim, io.down);
        DownReadSpy rspy(sim, io.down);
        DownWriteSpy wspy(sim, io.down);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.register_bfm(&rsp);
        sched.register_bfm(&rspy);
        sched.register_bfm(&wspy);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: preloaded-pattern
        // @observe: up.rd_beat_data / up.rd_beat_resp / down.rd_req_valid / down.wr_addr_addr
        rsp.preload(kLineBase, std::vector<std::uint8_t>(kLinePattern.begin(),
                                                          kLinePattern.end()));
        rsp.preload(kBypassAddr,
                    std::vector<std::uint8_t>(kBypassPattern.begin(), kBypassPattern.begin() + 4));

        // ① 冷 miss：整行 4 笔下游单拍读（行基址 + 0/4/8/12）
        // ⚠️ `id` MUST < 2^kIDW（kIDW = 4 ⇒ ≤ 15）⇒ 本场景用 1..7
        auto cold = drv.read(kLineBase + 8, kOpGet, 2, kBurstIncr, 1);
        REQUIRE(cold.beats.size() == 1);
        REQUIRE(cold.beats[0] == kWordAt8Hand);
        REQUIRE(cold.resp.resp == kRespOkay);
        REQUIRE(cold.resp.id == 1);
        REQUIRE(rspy.req_count == 4);
        REQUIRE(rspy.addrs == std::vector<std::uint64_t>{kLineBase, kLineBase + 4, kLineBase + 8,
                                                        kLineBase + 12});

        // ② 温命中：0 笔下游读（数据仍来自缓存行）
        auto warm = drv.read(kLineBase + 8, kOpGet, 2, kBurstIncr, 2);
        REQUIRE(warm.beats.size() == 1);
        REQUIRE(warm.beats[0] == kWordAt8Hand);
        REQUIRE(warm.resp.resp == kRespOkay);
        REQUIRE(warm.resp.id == 2);
        REQUIRE(rspy.req_count == 4);

        // ③ 写穿：下游**恰好 1 笔**写（addr / data / wstrb / id 恒 0）
        auto w = drv.write(kWriteAddr, kWriteData, 0xFu, kOpPutFull, 2, kBurstIncr, 3);
        REQUIRE(w.resp == kRespOkay);
        REQUIRE(w.id == 3);
        REQUIRE(wspy.addr_count == 1);
        REQUIRE(wspy.beat_count == 1);
        REQUIRE(wspy.addrs == std::vector<std::uint64_t>{kWriteAddr});
        REQUIRE(wspy.datas == std::vector<std::uint64_t>{kWriteData});
        REQUIRE(wspy.wstrbs == std::vector<std::uint64_t>{0xFu});
        REQUIRE(wspy.ids == std::vector<std::uint64_t>{0u});

        // ④ 读回命中行：整字写 ⇒ 命中行被整字覆盖（手推值）
        auto merged = drv.read(kWriteAddr, kOpGet, 2, kBurstIncr, 4);
        REQUIRE(merged.beats.size() == 1);
        REQUIRE(merged.beats[0] == kWriteData);
        REQUIRE(merged.resp.resp == kRespOkay);
        REQUIRE(merged.resp.id == 4);
        REQUIRE(rspy.req_count == 4);

        // ⑤ 字节道部分写：只写 byte1（`wstrb = 0b0010`）⇒ 命中行按 `wstrb` 选道合并
        //    （opcode = `kOpPutPartial` —— 部分字节写 ⇒ 语义正确）
        auto pw = drv.write(kWriteAddr, kPartialData, 0x2u, kOpPutPartial, 2, kBurstIncr, 5);
        REQUIRE(pw.resp == kRespOkay);
        REQUIRE(pw.id == 5);
        REQUIRE(wspy.beat_count == 2);
        REQUIRE(wspy.datas.back() == kPartialData);
        REQUIRE(wspy.wstrbs.back() == 0x2u);

        auto partial = drv.read(kWriteAddr, kOpGet, 2, kBurstIncr, 6);
        REQUIRE(partial.beats.size() == 1);
        REQUIRE(partial.beats[0] == kWordAfterPartial);
        REQUIRE(partial.resp.resp == kRespOkay);
        REQUIRE(partial.resp.id == 6);
        REQUIRE(rspy.req_count == 4);

        // ⑥ 窗口外 ⇒ 1:1 旁路（下游 1 笔读 · 原样返回预装载字面量）
        auto bypass = drv.read(kBypassAddr, kOpGet, 2, kBurstIncr, 7);
        REQUIRE(bypass.beats.size() == 1);
        REQUIRE(bypass.beats[0] == kBypassWordHand);
        REQUIRE(bypass.resp.resp == kRespOkay);
        REQUIRE(bypass.resp.id == 7);
        REQUIRE(rspy.req_count == 5);
        REQUIRE(rspy.addrs.back() == kBypassAddr);
    });

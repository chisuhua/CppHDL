// tests/test_ch_cache.cpp
//
// ADR-098 D1/D5 · change `ch-cache-stream-native-2026-12` · Task 2 判据：
//   `ChStreamDCache` 读路径 —— 冷 miss **恰好 4 笔**下游单拍读 · 温命中 **0 笔** · 数据一致
//   + 窗口外 1:1 旁路（不缓存）。
//
// 手推期望（权威 = design.md §3 位段 / §4 存储模型 / §6 策略表 P1·P2·P7 / §7 原子性手推表）：
//   · 几何：4KB · 2-way · 16B line · 128 sets ⇒ 每行 4 个 32-bit 字 ⇒ BEATS_PER_LINE = 4
//   · 冷 miss ⇒ 下游 `rd_req` **恰好 4 笔**：`len=0` · `burst=INCR` · `size=2` · `opcode=Get`
//     · `id` = 0〔cache **自发**事务 · design.md §8〕· 地址 = 行基址 + k*4（k = 0..3）
//   · 温命中 ⇒ 下游 `rd_req` **0 笔** · 上游 1 拍给出数据 · `id` 回填上游请求 id
//   · 窗口外 ⇒ 1:1 透传（请求字段逐字保留 · `id` 保留上游值 · 响应回上游 · 不缓存）
//
// ⚠️ 零 `include/cpu` 纪律（ADR-096 D1）：本文件不 include 任何 cpu 子目录头。
// ⚠️ **期望值全部手推**（禁抄仿真输出）—— 两后端一致不能当正确性证据。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"

#include "ch-cache/ch_stream_d_cache.h"
#include "ch-cache/ch_stream_i_cache.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;

namespace {

constexpr unsigned kAW = 32;
constexpr unsigned kIDW = 4;
constexpr unsigned kDW = 32;
constexpr unsigned kSW = 4;
constexpr unsigned kLineSize = 16;
constexpr unsigned kBeatsPerLine = kLineSize / (kDW / 8);   // = 4（单拍填充）

constexpr uint64_t kWinBase = 0x8000'0000ull;
constexpr uint64_t kWinSize = 0x1000;

/// cache 的单窗口（编译期常量 · design.md §10）
struct TestWindow {
    static constexpr ch::interconnect::WindowDesc window{kWinBase, kWinSize};
};

using DCache = ch::ch_cache::ChStreamDCache<TestWindow, kAW, kIDW, kDW, kSW>;

template <typename PortT> uint64_t pv(ch::Simulator &sim, PortT &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

/// 空闲态驱动（把**所有**输入口拉到确定值 · 未驱动输入会读回未定义值）
template <typename IoT> void cache_idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 1);
    // 上游读请求面
    sim.set_input_value(io.up.rd_req_addr, 0);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    // 下游读应答面
    sim.set_input_value(io.down.rd_req_ready, 1);
    sim.set_input_value(io.down.rd_beat_data, 0);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_id, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 0);
    // 上游写请求面（默认不发起）
    sim.set_input_value(io.up.wr_addr_addr, 0);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0);
    sim.set_input_value(io.up.wr_beat_wstrb, 0);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    // 下游写面
    sim.set_input_value(io.down.wr_addr_ready, 1);
    sim.set_input_value(io.down.wr_beat_ready, 1);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 0);
    sim.set_input_value(io.down.wr_resp_valid, 0);
}

} // namespace

// 复位助手（file-scope helper ⇒ rst_n 护栏的 per-TEST-CASE 判据认可）
template <typename IoT> void cache_reset(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
}

namespace {
// 转双后端时从 lambda 内提上来的常量数组（宏参数里的 `{...}` 逗号会被预处理器切分）
constexpr uint64_t kWordData[kBeatsPerLine] = {0x11111111ull, 0x22222222ull,
                                               0x33333333ull, 0x44444444ull};
constexpr uint64_t kWordsWriteHit[kBeatsPerLine] = {0x11111111ull, 0x22222222ull,
                                                    0x33333333ull, 0x44444444ull};
constexpr uint64_t kWordsErr0[kBeatsPerLine] = {0x11111111ull, 0x22222222ull,
                                                0x33333333ull, 0x44444444ull};
constexpr uint64_t kWordsErr1[kBeatsPerLine] = {0xAAAA0001ull, 0xBBBB0002ull,
                                                0xCCCC0003ull, 0xDDDD0004ull};
constexpr uint64_t kWordsErr2[kBeatsPerLine] = {0x55550001ull, 0x66660002ull,
                                                0x77770003ull, 0x88880004ull};
constexpr uint64_t kWordsBypass[kBeatsPerLine] = {0x11000001ull, 0x11000002ull,
                                                  0x11000003ull, 0x11000004ull};
} // namespace

// 冷 fill 助手：先发一次窗口内 Get（冷 miss）并完成 4 笔单拍读 ⇒ 整行提交；
// `word_data[k]` = 该行第 k 个字的手推期望值；最后消费掉上游 rd_beat。
template <typename IoT>
void cold_fill_line(ch::Simulator &sim, IoT &io, uint64_t addr,
                    const uint64_t (&word_data)[kBeatsPerLine],
                    uint64_t req_id = 0) {
    const uint64_t line_base = addr & ~0xFULL;
    sim.set_input_value(io.up.rd_req_addr, addr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, req_id);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    for (unsigned k = 0; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == line_base + k * (kDW / 8));
        sim.tick();
        sim.set_input_value(io.down.rd_beat_data, word_data[k]);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_last, 1);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    sim.tick();   // 上游消费应答
}

// 温命中助手：发 Get 后断言 0 笔下游读 + 给定数据 + id 回填
template <typename IoT>
void expect_warm_hit(ch::Simulator &sim, IoT &io, uint64_t addr,
                     uint64_t expected_data, uint64_t req_id) {
    sim.set_input_value(io.up.rd_req_addr, addr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, req_id);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == expected_data);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_id) == req_id);
    sim.tick();
}

// 写穿助手：完成一笔上游写（wr_addr → wr_beat → wr_resp）并断言
// 上游写应答 = 下游的 resp / corrupt 原样 + id 回填
template <typename IoT>
void write_through(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t opcode,
                   uint64_t data, uint64_t strb, uint64_t id, uint64_t resp,
                   uint64_t corrupt) {
    sim.set_input_value(io.up.wr_addr_addr, addr);
    sim.set_input_value(io.up.wr_addr_opcode, opcode);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, id);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    sim.set_input_value(io.up.wr_beat_data, data);
    sim.set_input_value(io.up.wr_beat_wstrb, strb);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sim.tick();

    sim.set_input_value(io.down.wr_resp_resp, resp);
    sim.set_input_value(io.down.wr_resp_corrupt, corrupt);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == resp);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == corrupt);
    REQUIRE(pv(sim, io.up.wr_resp_id) == id);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
}

// 双后端判据（Task 8）· 读 miss 计数 + 读命中
DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: cold miss issues exactly BEATS_PER_LINE downstream reads, "
    "warm hit issues none",
    "[ch-cache][dcache][read][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // ── 被读的地址：窗口内 · 行内字选 = addr[3:2] = 2（第三个 32-bit 字）──
    constexpr uint64_t kAddr = kWinBase + 0x08;
    constexpr uint64_t kLineBase = kAddr & ~0xFULL;   // 行基址（清掉行内偏移）
    constexpr unsigned kWord = 2;                     // addr[3:2]

    // ── 上游发读请求（in-window · Get · size=2 · len=0 · INCR · id=7）──
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 7);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();                       // ← 接受拍（握手在沿上发生）
    sim.set_input_value(io.up.rd_req_valid, 0);

    // ── 冷 miss：下游**恰好** `BEATS_PER_LINE` 笔单拍读 ────────────────
    unsigned issued = 0;
    for (unsigned k = 0; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == (kLineBase + k * (kDW / 8)));
        REQUIRE(pv(sim, io.down.rd_req_opcode) == kOpGet);
        REQUIRE(pv(sim, io.down.rd_req_size) == 2);            // log2(DW/8) = 2
        REQUIRE(pv(sim, io.down.rd_req_len) == 0);             // 单拍
        REQUIRE(pv(sim, io.down.rd_req_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.down.rd_req_id) == 0);              // 自发事务 id 恒 0
        ++issued;
        sim.tick();                 // ← 请求被下游接受 ⇒ 进入等待应答

        // 下游给出该 beat 的**单拍**应答
        sim.set_input_value(io.down.rd_beat_data, kWordData[k]);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_id, 0);
        sim.set_input_value(io.down.rd_beat_last, 1);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();                 // ← 捕获该 beat（末拍 ⇒ 整行原子提交）
        sim.set_input_value(io.down.rd_beat_valid, 0);
    }
    REQUIRE(issued == kBeatsPerLine);

    // 4 笔之后**不得**再发第 5 笔
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);

    // ── 上游应答（命中字 · id 回填 · last=1）─────────────────────────
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordData[kWord]);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 7);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    sim.tick();                     // ← 上游消费应答
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── 温命中：同址重读 ⇒ **0 笔**下游读 + 数据一致 ──────────────────
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_id, 9);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();                     // ← 接受拍（命中 ⇒ 1 拍后给出数据）
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);     // 温命中 ⇒ 0 笔下游读
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordData[kWord]);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
});


TEST_CASE("ch-cache d-cache: out-of-window read bypasses 1:1 without allocation",
          "[ch-cache][dcache][bypass]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // ── 窗口外地址 ⇒ 旁路（design.md §6 P7：1:1 原样透传 · 不缓存）──
    constexpr uint64_t kOutAddr = kWinBase + kWinSize;   // 恰在窗口之外
    constexpr uint64_t kData = 0xABCD1234ull;

    sim.set_input_value(io.up.rd_req_addr, kOutAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 5);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();

    // 请求**同拍**透传到下游（字段逐字保留 · `id` 保留上游值）
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kOutAddr);
    REQUIRE(pv(sim, io.down.rd_req_opcode) == kOpGet);
    REQUIRE(pv(sim, io.down.rd_req_size) == 2);
    REQUIRE(pv(sim, io.down.rd_req_len) == 0);
    REQUIRE(pv(sim, io.down.rd_req_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.down.rd_req_id) == 5);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    // 下游应答 ⇒ 原样回上游
    sim.set_input_value(io.down.rd_beat_data, kData);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kData);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 5);   // id 回填上游请求 id
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
}

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: write-through issues one wr_addr + one wr_beat "
    "and waits for wr_resp",
    "[ch-cache][dcache][write][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    constexpr uint64_t kAddr = kWinBase + 0x40;   // 窗口内 · 冷地址（写 miss）
    constexpr uint64_t kData = 0xAABBCCDDull;
    constexpr uint64_t kStrb = 0b0111;
    constexpr uint64_t kId = 6;

    // 上游写地址（PutFull · len=0 · INCR · id=6）
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, kId);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);   // 尚未进入写穿态
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // 下游 wr_addr：opcode 保持上游 · len=0 · burst=INCR · size=log2(DW/8) · id 恒 0
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_addr) == kAddr);
    REQUIRE(pv(sim, io.down.wr_addr_opcode) == kOpPutFull);
    REQUIRE(pv(sim, io.down.wr_addr_size) == 2);
    REQUIRE(pv(sim, io.down.wr_addr_len) == 0);
    REQUIRE(pv(sim, io.down.wr_addr_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.down.wr_addr_id) == 0);

    // 上游单拍写数据同拍送入（canonical：写地址先于写数据）
    sim.set_input_value(io.up.wr_beat_data, kData);
    sim.set_input_value(io.up.wr_beat_wstrb, kStrb);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();   // 下游接受 wr_addr + cache 收下上游 wr_beat
    sim.set_input_value(io.up.wr_beat_valid, 0);

    // 下游 wr_beat：恰好一笔（data / wstrb / last=1）· 不重发 wr_addr
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_data) == kData);
    REQUIRE(pv(sim, io.down.wr_beat_wstrb) == kStrb);
    REQUIRE(pv(sim, io.down.wr_beat_last) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);     // 等 wr_resp
    sim.tick();

    // 下游 wr_resp ⇒ resp / corrupt 原样回上游 · id 回填上游请求 id
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == kId);
    sim.tick();   // 上游消费（wr_resp_ready=1 默认）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
});


DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: write hit merges wstrb lanes and read-after-write hits",
    "[ch-cache][dcache][write][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先填充一行（行基址 0x8000_0020 · 4 个字）
    constexpr uint64_t kLineBase = kWinBase + 0x20;
    constexpr uint64_t kAddrWord1 = kLineBase + 0x4;   // 行内第 1 个字（offset = 4）
    cold_fill_line(sim, io, kAddrWord1, kWordsWriteHit);

    // 命中那一行：对第 1 个字做部分字节道写（wstrb = 0b0101 ⇒ 仅 b0 / b2）
    constexpr uint64_t kWrData = 0xAABBCCDDull;
    constexpr uint64_t kWrStrb = 0b0101;
    // 手推：b0=0xDD（data）· b1=0x22（旧）· b2=0xBB（data）· b3=0x22（旧）
    // ⇒ 0x22BB22DD
    constexpr uint64_t kMerged = 0x22BB22DDull;

    sim.set_input_value(io.up.wr_addr_addr, kAddrWord1);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutPartial);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 3);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // 下游 wr_addr：opcode 保持 PutPartial
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_addr) == kAddrWord1);
    REQUIRE(pv(sim, io.down.wr_addr_opcode) == kOpPutPartial);

    // 上游 wstrb = 0b0101 · data = 0xAABBCCDD
    sim.set_input_value(io.up.wr_beat_data, kWrData);
    sim.set_input_value(io.up.wr_beat_wstrb, kWrStrb);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);

    // 下游 wr_beat 逐字保留上游 data / wstrb
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_data) == kWrData);
    REQUIRE(pv(sim, io.down.wr_beat_wstrb) == kWrStrb);
    sim.tick();

    // 下游 wr_resp = Okay ⇒ 合并命中行
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.tick();   // 上游消费 wr_resp（wr_resp_ready=1 默认）

    // 读回刚写的字：温命中（0 笔下游读）· 合并后的数据（仅选道被覆盖）
    sim.set_input_value(io.up.rd_req_addr, kAddrWord1);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_id, 4);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);    // 温命中 ⇒ 0 笔下游读
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kMerged);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 4);
    sim.tick();   // 上游消费应答

    // 同行的**未写**字保持原值（未选字未被改动 ⇒ 仍是温命中）
    constexpr uint64_t kAddrWord2 = kLineBase + 0x8;
    sim.set_input_value(io.up.rd_req_addr, kAddrWord2);
    sim.set_input_value(io.up.rd_req_id, 5);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordsWriteHit[2]);
    sim.tick();
});


TEST_CASE("ch-cache d-cache: write miss does not allocate",
          "[ch-cache][dcache][write]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先在组 8 放一行（way0）：地址 0x8000_0080（index = bits[10:4] = 8）
    constexpr uint64_t kAddrA = kWinBase + 0x80;
    constexpr uint64_t kWordsA[kBeatsPerLine] = {0x01020304ull, 0x05060708ull,
                                                 0x090A0B0Cull, 0x0D0E0F10ull};
    cold_fill_line(sim, io, kAddrA, kWordsA, /*req_id=*/1);

    // 对**另一 tag 同组**地址做写 miss：0x8000_0880（index 同为 8 · 不同 tag）
    constexpr uint64_t kAddrB = kAddrA + 0x800;
    constexpr uint64_t kWrData = 0xDEADBEEFull;
    constexpr uint64_t kWrStrb = 0b1111;

    sim.set_input_value(io.up.wr_addr_addr, kAddrB);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 2);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    sim.set_input_value(io.up.wr_beat_data, kWrData);
    sim.set_input_value(io.up.wr_beat_wstrb, kWrStrb);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sim.tick();

    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.tick();   // 上游消费 wr_resp

    // (1) 写 miss 不挤占同组驻留行：重读 A 的**第 0 个字**（写 miss 的 wr_word 同为 0）
    //     仍是温命中（0 笔下游读）且数据未被写篡改
    sim.set_input_value(io.up.rd_req_addr, kAddrA);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_id, 3);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordsA[0]);
    sim.tick();   // 上游消费应答

    // (2) 写 miss 不分配：读 B ⇒ 仍是冷 miss（恰好 4 笔下游读）
    constexpr uint64_t kWordsB[kBeatsPerLine] = {0x11112222ull, 0x33334444ull,
                                                 0x55556666ull, 0x77778888ull};
    cold_fill_line(sim, io, kAddrB, kWordsB, /*req_id=*/4);
}

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: write error invalidates the hit line "
    "(no stale warm hit afterwards)",
    "[ch-cache][dcache][write][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    constexpr uint64_t kAddr = kWinBase + 0x100;
    cold_fill_line(sim, io, kAddr, kWordsErr0, 1);
    expect_warm_hit(sim, io, kAddr, kWordsErr0[0], 2);   // 初始：温命中（0 笔下游读）

    // (a) 写命中遇 resp != Okay（SlaveErr）⇒ 错误原样回上游 + 失效命中行
    write_through(sim, io, kAddr, kOpPutFull, 0xDEADBEEFull, 0b1111, 3,
                  kRespSlaveErr, 0);

    // 错误后重读同址 ⇒ 不得温命中旧值 ⇒ 产生新 fill
    cold_fill_line(sim, io, kAddr, kWordsErr1, 4);
    expect_warm_hit(sim, io, kAddr, kWordsErr1[0], 5);

    // (b) 写命中遇 corrupt=1（resp 仍 Okay）⇒ 同样失效命中行
    write_through(sim, io, kAddr, kOpPutFull, 0x12345678ull, 0b1111, 6,
                  kRespOkay, 1);
    cold_fill_line(sim, io, kAddr, kWordsErr2, 7);
    expect_warm_hit(sim, io, kAddr, kWordsErr2[0], 8);

    // (c) 其余非 Okay 码（ExOkay / Retry / Denied）同样按错误处理并失效命中行
    write_through(sim, io, kAddr, kOpPutFull, 0x11111111ull, 0b1111, 9,
                  kRespExOkay, 0);
    cold_fill_line(sim, io, kAddr, kWordsErr0, 10);
    expect_warm_hit(sim, io, kAddr, kWordsErr0[0], 11);

    write_through(sim, io, kAddr, kOpPutFull, 0x22222222ull, 0b1111, 12,
                  kRespRetry, 0);
    cold_fill_line(sim, io, kAddr, kWordsErr1, 13);
    expect_warm_hit(sim, io, kAddr, kWordsErr1[0], 14);

    write_through(sim, io, kAddr, kOpPutFull, 0x33333333ull, 0b1111, 15,
                  kRespDenied, 0);
    cold_fill_line(sim, io, kAddr, kWordsErr2, 8);
    expect_warm_hit(sim, io, kAddr, kWordsErr2[0], 9);
});


TEST_CASE("ch-cache d-cache: fill commits atomically "
          "(partial failure leaves the victim invalid)",
          "[ch-cache][dcache][fill]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    constexpr uint64_t kAddr = kWinBase + 0x200;

    // 冷 miss：第 0 拍正常、第 1 拍失败（SlaveErr）
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 11);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    // beat 0（正常）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_data, 0xAAAA0000ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);

    // beat 1（失败：resp = SlaveErr）⇒ 不提交 + 中止后续 beat + 错误回上游
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr + 4);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_data, 0xBBBB1111ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespSlaveErr);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);    // 不再发第 2/3 笔
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 11);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // victim 保持 invalid：同址重读 ⇒ 全新完整 fill（chunk 4 笔）+ 数据正确
    constexpr uint64_t kWords[kBeatsPerLine] = {0x10101010ull, 0x20202020ull,
                                                0x30303030ull, 0x40404040ull};
    cold_fill_line(sim, io, kAddr, kWords, 12);
    expect_warm_hit(sim, io, kAddr, kWords[0], 13);

    // (b) 末拍（last beat）失败：即便前 3 拍都正常，**整行也不得提交**
    constexpr uint64_t kAddr2 = kWinBase + 0x240;
    constexpr uint64_t kNoise[kBeatsPerLine] = {0x90000001ull, 0x90000002ull,
                                                0x90000003ull, 0x90000004ull};
    sim.set_input_value(io.up.rd_req_addr, kAddr2);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 14);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    for (unsigned k = 0; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr2 + k * 4);
        sim.tick();
        const bool is_last = (k == kBeatsPerLine - 1);
        sim.set_input_value(io.down.rd_beat_data, kNoise[k]);
        sim.set_input_value(io.down.rd_beat_resp,
                            is_last ? kRespSlaveErr : kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
    }
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 14);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // 末拍失败 ⇒ 未提交 ⇒ 同址重读必须重新走完整 4 笔 fill
    constexpr uint64_t kWords2[kBeatsPerLine] = {0x0A0A0A01ull, 0x0B0B0B02ull,
                                                 0x0C0C0C03ull, 0x0D0D0D04ull};
    cold_fill_line(sim, io, kAddr2, kWords2, 15);
    expect_warm_hit(sim, io, kAddr2, kWords2[0], 12);
}

namespace {
struct BigWindow {
    static constexpr ch::interconnect::WindowDesc window{kWinBase, 0x4000};
};
using DCacheBig = ch::ch_cache::ChStreamDCache<BigWindow, kAW, kIDW, kDW, kSW>;
} // namespace

TEST_CASE("ch-cache d-cache: replacement prefers an invalid way then rotates",
          "[ch-cache][dcache][replacement]") {
    ch::ch_device<DCacheBig> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 同组（index = 48）· 4 个不同 tag 的行（set stride = 128 sets × 16B = 0x800）
    constexpr uint64_t kA = kWinBase + 0x300;
    constexpr uint64_t kB = kA + 0x800;
    constexpr uint64_t kC = kA + 0x1000;
    constexpr uint64_t kD = kA + 0x1800;
    constexpr uint64_t kWordsA[kBeatsPerLine] = {0xA0000001ull, 0xA0000002ull,
                                                 0xA0000003ull, 0xA0000004ull};
    constexpr uint64_t kWordsB[kBeatsPerLine] = {0xB0000001ull, 0xB0000002ull,
                                                 0xB0000003ull, 0xB0000004ull};
    constexpr uint64_t kWordsC[kBeatsPerLine] = {0xC0000001ull, 0xC0000002ull,
                                                 0xC0000003ull, 0xC0000004ull};
    constexpr uint64_t kWordsD[kBeatsPerLine] = {0xD0000001ull, 0xD0000002ull,
                                                 0xD0000003ull, 0xD0000004ull};

    // (1) 空组：invalid way0 优先 ⇒ A 进 way0；way1 仍 invalid ⇒ B 进 way1
    cold_fill_line(sim, io, kA, kWordsA, 1);
    cold_fill_line(sim, io, kB, kWordsB, 2);
    expect_warm_hit(sim, io, kA, kWordsA[0], 3);
    expect_warm_hit(sim, io, kB, kWordsB[0], 4);

    // (2) 两路都 valid：A 提交后指针翻转为 1、B 提交后翻转为 0 ⇒ C 的 victim = way0
    //     ⇒ 驱逐 A；B（way1）仍温命中
    cold_fill_line(sim, io, kC, kWordsC, 5);
    expect_warm_hit(sim, io, kC, kWordsC[0], 6);
    expect_warm_hit(sim, io, kB, kWordsB[0], 7);

    // (3) 此刻 way0=C · way1=B · 指针 = 1。填 D ⇒ 驱逐 way1（指针=1 · B）
    //     ⇒ way0=C · way1=D · 指针翻转回 0。再写错误失效 way1 的 D ⇒ way1 invalid
    //     而指针仍为 0（写错误不翻转指针）⇒ 下一个 miss 必须选 **invalid 的 way1**，
    //     而不是指针指向的 way0（C 必须保留）。
    cold_fill_line(sim, io, kD, kWordsD, 8);
    expect_warm_hit(sim, io, kC, kWordsC[0], 9);     // way0 的 C 保持
    expect_warm_hit(sim, io, kD, kWordsD[0], 10);    // way1 = 新的 D

    // 写错误失效 way1 的 D（PutFull · SlaveErr）⇒ 指针不变（仍 0）· way1 invalid
    write_through(sim, io, kD, kOpPutFull, 0xDEAD0000ull, 0b1111, 11,
                  kRespSlaveErr, 0);

    // 下一个 miss（E）必须优先选 invalid 的 way1，而不是指针指的 way0（C）
    constexpr uint64_t kE = kA + 0x2000;
    constexpr uint64_t kWordsE[kBeatsPerLine] = {0xE0000001ull, 0xE0000002ull,
                                                 0xE0000003ull, 0xE0000004ull};
    cold_fill_line(sim, io, kE, kWordsE, 12);
    expect_warm_hit(sim, io, kC, kWordsC[0], 13);    // way0 的 C 仍在（未被驱逐）
    expect_warm_hit(sim, io, kE, kWordsE[0], 14);    // way1 = E
}

// ── Task 5：窗口外 1:1 旁路（含写方向 · 非规范字段不改写不校验）──────────

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: out-of-window request bypasses 1:1 without allocation",
    "[ch-cache][dcache][bypass][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先在窗口内放**最后一字**所在行（边界：行 fill 的 4 拍不越出窗口）并证明旁路不改动 cache 状态
    constexpr uint64_t kCachedAddr = kWinBase + kWinSize - 4;
    cold_fill_line(sim, io, kCachedAddr, kWordsBypass, 1);

    // ── (a) 窗口外**写**旁路：字段逐字保留（addr 低两位 / size=1 / opcode /
    //        burst / len / id / wstrb）不改写不校验 ──────────────────────
    constexpr uint64_t kOutAddr = kWinBase + kWinSize + 0x2;   // 低两位 = 2
    constexpr uint64_t kWrData = 0xCAFEBABEull;
    constexpr uint64_t kWrStrb = 0b1010;
    constexpr uint64_t kWrId = 9;

    sim.set_input_value(io.up.wr_addr_addr, kOutAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutPartial);
    sim.set_input_value(io.up.wr_addr_size, 1);      // 非支持集 size ⇒ 旁路不校验
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, kWrId);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_addr) == kOutAddr);      // 含低两位不改写
    REQUIRE(pv(sim, io.down.wr_addr_opcode) == kOpPutPartial);
    REQUIRE(pv(sim, io.down.wr_addr_size) == 1);             // 不改写
    REQUIRE(pv(sim, io.down.wr_addr_len) == 0);
    REQUIRE(pv(sim, io.down.wr_addr_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.down.wr_addr_id) == kWrId);           // 旁路保留上游 id
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // 上游 wr_beat ⇒ 下游 wr_beat 1:1 透传
    sim.set_input_value(io.up.wr_beat_data, kWrData);
    sim.set_input_value(io.up.wr_beat_wstrb, kWrStrb);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_data) == kWrData);
    REQUIRE(pv(sim, io.down.wr_beat_wstrb) == kWrStrb);
    REQUIRE(pv(sim, io.down.wr_beat_last) == 1);
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);

    // 下游 wr_resp（DecErr）⇒ 原样回上游（resp / corrupt / id 不改写）
    sim.set_input_value(io.down.wr_resp_resp, kRespDecErr);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, kWrId);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespDecErr);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == kWrId);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);

    // 旁路不动 cache 状态：窗口内那行仍温命中（0 笔下游读）
    expect_warm_hit(sim, io, kCachedAddr, kWordsBypass[3], 2);

    // ── (b) 窗口外**读**旁路：非规范字段逐字保留 + 下游错误原样返回 ────
    constexpr uint64_t kOutRdAddr = kWinBase + kWinSize + 0x3;   // 低两位 = 3
    sim.set_input_value(io.up.rd_req_addr, kOutRdAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 1);       // 非支持集 size ⇒ 不校验
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 7);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kOutRdAddr);
    REQUIRE(pv(sim, io.down.rd_req_opcode) == kOpGet);
    REQUIRE(pv(sim, io.down.rd_req_size) == 1);
    REQUIRE(pv(sim, io.down.rd_req_len) == 0);
    REQUIRE(pv(sim, io.down.rd_req_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.down.rd_req_id) == 7);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.set_input_value(io.down.rd_beat_data, 0x5A5A5A5Aull);
    sim.set_input_value(io.down.rd_beat_resp, kRespDecErr);
    sim.set_input_value(io.down.rd_beat_corrupt, 1);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x5A5A5A5Aull);   // 数据原样（含在 DecErr 上）
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespDecErr);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 7);
    sim.tick();

    // 读旁路同样不分配 / 不改动 cache 状态
    expect_warm_hit(sim, io, kCachedAddr, kWordsBypass[3], 3);
});


// ── Task 5：窗口内非法请求按 ADR-094 §6.4 显式失败 ─────────────────────

TEST_CASE("ch-cache: illegal in-window request fails explicitly "
          "(len!=0 / size mismatch / unsupported opcode)",
          "[ch-cache][dcache][illegal]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    constexpr uint64_t kAddr = kWinBase + 0x40;

    // ── (a) 非法读：`len=2` ⇒ `len+1 = 3` 拍 SlaveErr · 末拍 last=1 · id 回显 ·
    //        不发下游读 · 反压时 payload 保持 ─────────────────────────
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 2);       // 非法（≠ 0）
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 9);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    // 反压一拍：payload / valid 保持
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);    // 不得向下游发读
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 0);
    sim.tick();     // 未握手 ⇒ 状态不变
    sim.set_input_value(io.up.rd_beat_ready, 1);

    for (unsigned k = 0; k < 3; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
        REQUIRE(pv(sim, io.up.rd_beat_last) == (k == 2 ? 1 : 0));
        sim.tick();
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── (b) 非法读：`size` 不匹配（size=1）⇒ 1 拍 SlaveErr · last=1 ────
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_size, 1);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_id, 10);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 10);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── (c) 非法读：不支持的 opcode（kOpHint）⇒ 1 拍 SlaveErr ─────────
    sim.set_input_value(io.up.rd_req_opcode, kOpHint);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_id, 11);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 11);
    sim.tick();
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── (d) 非法读：burst != INCR（FIXED）⇒ 1 拍 SlaveErr ─────────────
    sim.set_input_value(io.up.rd_req_burst, kBurstFixed);
    sim.set_input_value(io.up.rd_req_id, 12);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 12);
    sim.tick();
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── (e) 非法写：`len=1` ⇒ 排空 wr_beat 至 last（2 拍）· 零下游写 ·
    //        保持型 wr_resp SlaveErr · id 回显 · 反压保持 ───────────────
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 1);      // 非法（≠ 0）
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 13);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);   // 不得向下游发写
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // 排空 2 拍 wr_beat（last 在第 2 拍）
    for (unsigned k = 0; k < 2; ++k) {
        sim.set_input_value(io.up.wr_beat_data, 0x01020304ull + k);
        sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
        sim.set_input_value(io.up.wr_beat_last, (k == 1) ? 1 : 0);
        sim.set_input_value(io.up.wr_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);   // 零下游写
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
    }

    // 保持型 wr_resp SlaveErr（反压保持）
    sim.set_input_value(io.up.wr_resp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 13);
    sim.tick();     // 未握手 ⇒ 仍保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
}

// ── Task 5：I-cache 只读特化（写请求 ⇒ SlaveErr · 零下游写）─────────────

namespace {
using ICache = ch::ch_cache::ChStreamICache<TestWindow, kAW, kIDW, kDW, kSW>;
} // namespace

TEST_CASE("ch-cache i-cache: write request is rejected with SlaveErr "
          "and no downstream write",
          "[ch-cache][icache][write]") {
    ch::ch_device<ICache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 读路径可用：冷 miss fill（4 笔）⇒ 温命中
    constexpr uint64_t kAddr = kWinBase + 0x60;
    constexpr uint64_t kWords[kBeatsPerLine] = {0x12340001ull, 0x12340002ull,
                                                0x12340003ull, 0x12340004ull};
    cold_fill_line(sim, io, kAddr, kWords, 1);
    expect_warm_hit(sim, io, kAddr, kWords[0], 2);

    // 写请求（正常不会）：收 wr_addr + 排空 wr_beat 至 last ⇒ 保持型 wr_resp
    // SlaveErr · id 回显 · 零下游写
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 6);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);     // 零下游写
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // 单拍 wr_beat：被排空 · 不向 downstream 转发
    sim.set_input_value(io.up.wr_beat_data, 0xDEADBEEFull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);

    sim.set_input_value(io.up.wr_resp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 6);
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 0);
    sim.tick();     // 反压保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // 写被拒不改写 cache：原来的行仍温命中且数据不变
    expect_warm_hit(sim, io, kAddr, kWords[0], 3);
}

// ── Task 6：复位 / 流纪律 / stray 排空 / `valid` fanin 判据 ─────────────

TEST_CASE("ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low",
          "[ch-cache][dcache][reset]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先放一行（A）进 cache（温命中可证 valid 位）
    constexpr uint64_t kA = kWinBase + 0x20;
    constexpr uint64_t kAWords[kBeatsPerLine] = {0xAA000001ull, 0xAA000002ull,
                                                 0xAA000003ull, 0xAA000004ull};
    cold_fill_line(sim, io, kA, kAWords, 1);
    expect_warm_hit(sim, io, kA, kAWords[0], 2);

    // ── (a) 在途 fill 中途复位 ────────────────────────────────────────
    constexpr uint64_t kB = kWinBase + 0x60;
    sim.set_input_value(io.up.rd_req_addr, kB);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 3);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    // 发出首个 beat 请求、下游已接受（fill 在途）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    sim.tick();

    // rst_n = 0（同步清空）
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);     // 无陈旧响应
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);    // 不再发下一拍
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    // 复位期间下游 stray 响应不得把上游 valid 拉高
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // valid 位向量清零：A 不再温命中 ⇒ 重读走全新冷 miss（4 笔）
    constexpr uint64_t kA2[kBeatsPerLine] = {0xAB000001ull, 0xAB000002ull,
                                             0xAB000003ull, 0xAB000004ull};
    cold_fill_line(sim, io, kA, kA2, 4);
    expect_warm_hit(sim, io, kA, kA2[0], 5);

    // ── (b) 写途 midway 复位（已接受 wr_addr · 尚未发 wr_beat）──────────
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 6);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);

    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 0);
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // ── (c) 旁路在途（下游尚未应答）中途复位 ⇒ 清空 · 后续 stray 不当旁路响应 ──
    sim.set_input_value(io.up.rd_req_addr, kWinBase + kWinSize + 8);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 7);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);      // 复位期间 stray 不得上送
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
}

TEST_CASE("ch-cache: stray downstream response is drained and never forwarded",
          "[ch-cache][dcache][stray]") {
    ch::ch_device<DCache> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // ── 空闲态下游自发 rd_beat（stray）⇒ 被 ready 排空 · 不上送 ──────
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.set_input_value(io.down.rd_beat_data, 0xBAD0BAD0ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespSlaveErr);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);   // 排空（不卡死下游）
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);     // 不上送
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── 空闲态下游自发 wr_resp（stray）⇒ 同样排空 · 不上送 ──────────
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.set_input_value(io.down.wr_resp_resp, kRespSlaveErr);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 3);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_id, 0);

    // stray 之后状态不受影响：正常读路径仍工作（冷 miss 4 笔 + 温命中）
    constexpr uint64_t kAddr = kWinBase + 0x40;
    constexpr uint64_t kWords[kBeatsPerLine] = {0x77000001ull, 0x77000002ull,
                                                0x77000003ull, 0x77000004ull};
    cold_fill_line(sim, io, kAddr, kWords, 7);
    expect_warm_hit(sim, io, kAddr, kWords[0], 8);

    // ── 反压 payload 稳定（温命中应答 · up.rd_beat_ready=0）───────────
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_id, 9);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWords[0]);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    sim.tick();   // ready=0 ⇒ 应答必须保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWords[0]);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    // 应答在途期间不得接受新请求（单 outstanding）
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
}

namespace {
// 从 valid 节点走组合 fanin（`src()`）——沿用 ADR-096 gap-closure R-A4 规则：
//   · 遇 type_reg / type_mem / type_clock / type_reset / type_lit ⇒ 停（时序边界/常量）
//   · type_input ⇒ 穿透 driver（无 driver = 顶层输入 ⇒ terminal input）
//   · 其它组合节点 ⇒ 继续遍历其 src
void collect_comb_inputs(ch::core::lnodeimpl *root,
                         std::vector<ch::core::lnodeimpl *> &inputs) {
    std::vector<ch::core::lnodeimpl *> visited;
    std::vector<ch::core::lnodeimpl *> stack;
    if (root) stack.push_back(root);
    while (!stack.empty()) {
        ch::core::lnodeimpl *n = stack.back();
        stack.pop_back();
        if (!n) continue;
        bool seen = false;
        for (auto *v : visited) {
            if (v == n) {
                seen = true;
                break;
            }
        }
        if (seen) continue;
        visited.push_back(n);
        const auto t = n->type();
        if (t == ch::core::lnodetype::type_reg ||
            t == ch::core::lnodetype::type_mem ||
            t == ch::core::lnodetype::type_clock ||
            t == ch::core::lnodetype::type_reset ||
            t == ch::core::lnodetype::type_lit) {
            continue;
        }
        if (t == ch::core::lnodetype::type_input) {
            auto *inp = dynamic_cast<ch::core::inputimpl *>(n);
            ch::core::lnodeimpl *drv = inp ? inp->driver() : nullptr;
            if (drv) {
                stack.push_back(drv);
            } else {
                inputs.push_back(n);  // 顶层输入（terminal）
            }
            continue;
        }
        if (t == ch::core::lnodetype::type_mem_read_port ||
            t == ch::core::lnodetype::type_mem_write_port) {
            continue;
        }
        for (std::uint32_t i = 0; i < n->num_srcs(); ++i) {
            if (auto *s = n->src(i)) stack.push_back(s);
        }
    }
}

bool valid_fanin_hits_any(
    ch::core::lnodeimpl *valid,
    const std::vector<ch::core::lnodeimpl *> &ready_nodes) {
    std::vector<ch::core::lnodeimpl *> inputs;
    collect_comb_inputs(valid, inputs);
    for (auto *t : ready_nodes) {
        for (auto *n : inputs) {
            if (n == t) return true;
        }
    }
    return false;
}

// 负例投毒 DUT：`valid = a & b_ready`（应被遍历器判红）
class BadValidDut : public ch::Component {
public:
    __io(
        ch_in<ch_bool> a{"a"};
        ch_in<ch_bool> b_ready{"b_ready"};
        ch_out<ch_bool> o_valid{"o_valid"};
    )
    BadValidDut(ch::Component *parent = nullptr, const std::string &name = "cache_bvd")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().o_valid <<= ch_bool(io().a.impl()) & ch_bool(io().b_ready.impl());
    }
};
} // namespace

TEST_CASE("ch-cache: valid does not combinationally depend on ready",
          "[ch-cache][dcache][valid-ready]") {
    // 正例：D-cache —— 5 个 valid 输出的 fanin 不含任何 ready 输入
    {
        ch::core::context ctx("chcache_vr_d");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<DCache> dev;
        auto &io = dev.instance().io();
        const std::vector<ch::core::lnodeimpl *> rdy = {
            io.up.rd_beat_ready.impl(), io.up.wr_resp_ready.impl(),
            io.down.rd_req_ready.impl(), io.down.wr_addr_ready.impl(),
            io.down.wr_beat_ready.impl()};
        // 非空证明：遍历器确实走到输入叶（判据不是空转）
        std::vector<ch::core::lnodeimpl *> ins;
        collect_comb_inputs(io.down.rd_req_valid.impl(), ins);
        REQUIRE(!ins.empty());
        REQUIRE_FALSE(valid_fanin_hits_any(io.up.rd_beat_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.up.wr_resp_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.rd_req_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.wr_addr_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.wr_beat_valid.impl(), rdy));
    }
    // 正例：I-cache（只读特化）
    {
        ch::core::context ctx("chcache_vr_i");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ICache> dev;
        auto &io = dev.instance().io();
        const std::vector<ch::core::lnodeimpl *> rdy = {
            io.up.rd_beat_ready.impl(), io.up.wr_resp_ready.impl(),
            io.down.rd_req_ready.impl(), io.down.wr_addr_ready.impl(),
            io.down.wr_beat_ready.impl()};
        REQUIRE_FALSE(valid_fanin_hits_any(io.up.rd_beat_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.up.wr_resp_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.rd_req_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.wr_addr_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.down.wr_beat_valid.impl(), rdy));
    }
    // 负例投毒：`valid = a & b_ready` ⇒ 同一遍历器必红
    {
        ch::core::context ctx("chcache_vr_bad");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<BadValidDut> dev;
        auto &io = dev.instance().io();
        REQUIRE(valid_fanin_hits_any(io.o_valid.impl(), {io.b_ready.impl()}));
    }
}

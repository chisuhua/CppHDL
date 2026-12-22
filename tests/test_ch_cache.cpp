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
// 通用测试字模式（4 beat / line）
static constexpr uint64_t kWordsBase[kBeatsPerLine] = {0x00112233ull, 0x44556677ull,
                                                       0x8899AABBull, 0xCCDDEEFFull};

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
// 转换/扩展现有用例时从 lambda 内提上来的常量数组
constexpr uint64_t kWmWordsA[kBeatsPerLine] = {0x01020304ull, 0x05060708ull,
                                               0x090A0B0Cull, 0x0D0E0F10ull};
constexpr uint64_t kWmWordsB[kBeatsPerLine] = {0x11112222ull, 0x33334444ull,
                                               0x55556666ull, 0x77778888ull};
constexpr uint64_t kFillWordsA[kBeatsPerLine] = {0x10101010ull, 0x20202020ull,
                                                 0x30303030ull, 0x40404040ull};
constexpr uint64_t kFillNoiseB[kBeatsPerLine] = {0x90000001ull, 0x90000002ull,
                                                 0x90000003ull, 0x90000004ull};
constexpr uint64_t kFillWordsB[kBeatsPerLine] = {0x0A0A0A01ull, 0x0B0B0B02ull,
                                                 0x0C0C0C03ull, 0x0D0D0D04ull};
constexpr uint64_t kFillNoiseC[kBeatsPerLine] = {0x91000001ull, 0x91000002ull,
                                                 0x91000003ull, 0x91000004ull};
constexpr uint64_t kFillWordsC[kBeatsPerLine] = {0xA1000001ull, 0xA1000002ull,
                                                 0xA1000003ull, 0xA1000004ull};
constexpr uint64_t kFillWordsD[kBeatsPerLine] = {0xC1000001ull, 0xC1000002ull,
                                                 0xC1000003ull, 0xC1000004ull};
constexpr uint64_t kFillErrCodes[3] = {kRespExOkay, kRespRetry, kRespDenied};
constexpr uint64_t kFillWordsETmpl[kBeatsPerLine] = {0xE0000001ull, 0xE0000011ull,
                                                     0xE0000021ull, 0xE0000031ull};
constexpr uint64_t kReplWordsA[kBeatsPerLine] = {0xA0000001ull, 0xA0000002ull,
                                                 0xA0000003ull, 0xA0000004ull};
constexpr uint64_t kReplWordsB[kBeatsPerLine] = {0xB0000001ull, 0xB0000002ull,
                                                 0xB0000003ull, 0xB0000004ull};
constexpr uint64_t kReplWordsC[kBeatsPerLine] = {0xC0000001ull, 0xC0000002ull,
                                                 0xC0000003ull, 0xC0000004ull};
constexpr uint64_t kReplWordsD[kBeatsPerLine] = {0xD0000001ull, 0xD0000002ull,
                                                 0xD0000003ull, 0xD0000004ull};
constexpr uint64_t kReplWordsE[kBeatsPerLine] = {0xE0000001ull, 0xE0000002ull,
                                                 0xE0000003ull, 0xE0000004ull};
constexpr uint64_t kBadOpCodes[3] = {kOpGet, kOpHint, kOpReservedFirst};
constexpr uint64_t kBadRdOps[4] = {kOpPutFull, kOpPutPartial, kOpHint,
                                   kOpReservedFirst};
constexpr uint64_t kICacheWords[kBeatsPerLine] = {0x12340001ull, 0x12340002ull,
                                                  0x12340003ull, 0x12340004ull};
constexpr uint64_t kResetWordsA[kBeatsPerLine] = {0xAA000001ull, 0xAA000002ull,
                                                  0xAA000003ull, 0xAA000004ull};
constexpr uint64_t kResetNewWordsA[kBeatsPerLine] = {0xAB000001ull, 0xAB000002ull,
                                                     0xAB000003ull, 0xAB000004ull};
constexpr uint64_t kResetWordsC[kBeatsPerLine] = {0xC0000001ull, 0xC0000002ull,
                                                  0xC0000003ull, 0xC0000004ull};
constexpr uint64_t kStrayWords[kBeatsPerLine] = {0x77000001ull, 0x77000002ull,
                                                 0x77000003ull, 0x77000004ull};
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


DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: write miss does not allocate",
    "[ch-cache][dcache][write][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先在组 8 放一行（way0）：地址 0x8000_0080（index = bits[10:4] = 8）
    constexpr uint64_t kAddrA = kWinBase + 0x80;
    cold_fill_line(sim, io, kAddrA, kWmWordsA, /*req_id=*/1);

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
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWmWordsA[0]);
    sim.tick();   // 上游消费应答

    // (2) 写 miss 不分配：读 B ⇒ 仍是冷 miss（恰好 4 笔下游读）
    cold_fill_line(sim, io, kAddrB, kWmWordsB, /*req_id=*/4);
});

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


DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: fill commits atomically "
    "(partial failure leaves the victim invalid)",
    "[ch-cache][dcache][fill][dual]", [&]() {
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
    cold_fill_line(sim, io, kAddr, kFillWordsA, 12);
    expect_warm_hit(sim, io, kAddr, kFillWordsA[0], 13);

    // (b) 末拍（last beat）失败：即便前 3 拍都正常，**整行也不得提交**
    constexpr uint64_t kAddr2 = kWinBase + 0x240;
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
        sim.set_input_value(io.down.rd_beat_data, kFillNoiseB[k]);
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
    cold_fill_line(sim, io, kAddr2, kFillWordsB, 15);
    expect_warm_hit(sim, io, kAddr2, kFillWordsB[0], 12);

    // (c) 首拍（pos 0）失败：corrupt=1 && resp=Okay ⇒ 中止、不提交、同址重读完整 4 拍
    constexpr uint64_t kAddr3 = kWinBase + 0x280;
    sim.set_input_value(io.up.rd_req_addr, kAddr3);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 6);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    // beat 0：corrupt=1, resp=Okay（错误形态）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr3);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_data, kFillNoiseC[0]);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 1);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0); // 中止后续 beat
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 6);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    cold_fill_line(sim, io, kAddr3, kFillWordsC, 7);
    expect_warm_hit(sim, io, kAddr3, kFillWordsC[0], 8);

    // (d) 中间拍（pos 2）双错：resp=SlaveErr && corrupt=1 ⇒ 中止、不提交
    constexpr uint64_t kAddr4 = kWinBase + 0x2C0;
    sim.set_input_value(io.up.rd_req_addr, kAddr4);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 9);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    for (unsigned k = 0; k < 2; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr4 + k * 4);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_data, 0xB0000000ull + k);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_last, 1);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
    }
    // beat 2：双错
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr4 + 8);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_data, 0xB0000002ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespSlaveErr);
    sim.set_input_value(io.down.rd_beat_corrupt, 1);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0); // 中止后续 beat
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    cold_fill_line(sim, io, kAddr4, kFillWordsD, 10);
    expect_warm_hit(sim, io, kAddr4, kFillWordsD[0], 11);

    // (e) 非 Okay 状态码：ExOkay / Retry / Denied（末拍失败）⇒ 各自不提交
    for (unsigned ei = 0; ei < 3; ++ei) {
        const uint64_t kAddrE = kWinBase + 0x300 + ei * 0x10;
        const uint64_t req_id = 4 + ei * 3;
        sim.set_input_value(io.up.rd_req_addr, kAddrE);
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
            REQUIRE(pv(sim, io.down.rd_req_addr) == kAddrE + k * 4);
            sim.tick();
            const bool is_last = (k == kBeatsPerLine - 1);
            sim.set_input_value(io.down.rd_beat_data, 0xD0000000ull + ei * 0x10 + k);
            sim.set_input_value(io.down.rd_beat_resp, is_last ? kFillErrCodes[ei] : kRespOkay);
            sim.set_input_value(io.down.rd_beat_corrupt, 0);
            sim.set_input_value(io.down.rd_beat_last, 1);
            sim.set_input_value(io.down.rd_beat_valid, 1);
            sim.eval_combinational();
            REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
            sim.tick();
            sim.set_input_value(io.down.rd_beat_valid, 0);
        }
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kFillErrCodes[ei]);
        REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_id) == req_id);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
        // 未提交：同址重读完整 4 拍
        uint64_t wordsE[kBeatsPerLine];
        for (unsigned k = 0; k < kBeatsPerLine; ++k)
            wordsE[k] = kFillWordsETmpl[k] + ei;
        cold_fill_line(sim, io, kAddrE, wordsE, req_id + 1);
        expect_warm_hit(sim, io, kAddrE, wordsE[0], req_id + 2);
    }
});

namespace {
struct BigWindow {
    static constexpr ch::interconnect::WindowDesc window{kWinBase, 0x4000};
};
using DCacheBig = ch::ch_cache::ChStreamDCache<BigWindow, kAW, kIDW, kDW, kSW>;
} // namespace

DUAL_BACKEND_TEST_PAIR(
    DCacheBig,
    "ch-cache d-cache: replacement prefers an invalid way then rotates",
    "[ch-cache][dcache][replacement][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 同组（index = 48）· 4 个不同 tag 的行（set stride = 128 sets × 16B = 0x800）
    constexpr uint64_t kA = kWinBase + 0x300;
    constexpr uint64_t kB = kA + 0x800;
    constexpr uint64_t kC = kA + 0x1000;
    constexpr uint64_t kD = kA + 0x1800;

    // (1) 空组：invalid way0 优先 ⇒ A 进 way0；way1 仍 invalid ⇒ B 进 way1
    cold_fill_line(sim, io, kA, kReplWordsA, 1);
    cold_fill_line(sim, io, kB, kReplWordsB, 2);
    expect_warm_hit(sim, io, kA, kReplWordsA[0], 3);
    expect_warm_hit(sim, io, kB, kReplWordsB[0], 4);

    // (2) 两路都 valid：A 提交后指针翻转为 1、B 提交后翻转为 0 ⇒ C 的 victim = way0
    //     ⇒ 驱逐 A；B（way1）仍温命中
    cold_fill_line(sim, io, kC, kReplWordsC, 5);
    expect_warm_hit(sim, io, kC, kReplWordsC[0], 6);
    expect_warm_hit(sim, io, kB, kReplWordsB[0], 7);

    // (3) 此刻 way0=C · way1=B · 指针 = 1。填 D ⇒ 驱逐 way1（指针=1 · B）
    //     ⇒ way0=C · way1=D · 指针翻转回 0。再写错误失效 way1 的 D ⇒ way1 invalid
    //     而指针仍为 0（写错误不翻转指针）⇒ 下一个 miss 必须选 **invalid 的 way1**，
    //     而不是指针指向的 way0（C 必须保留）。
    cold_fill_line(sim, io, kD, kReplWordsD, 8);
    expect_warm_hit(sim, io, kC, kReplWordsC[0], 9);     // way0 的 C 保持
    expect_warm_hit(sim, io, kD, kReplWordsD[0], 10);    // way1 = 新的 D

    // 写错误失效 way1 的 D（PutFull · SlaveErr）⇒ 指针不变（仍 0）· way1 invalid
    write_through(sim, io, kD, kOpPutFull, 0xDEAD0000ull, 0b1111, 11,
                  kRespSlaveErr, 0);

    // 下一个 miss（E）必须优先选 invalid 的 way1，而不是指针指的 way0（C）
    constexpr uint64_t kE = kA + 0x2000;
    cold_fill_line(sim, io, kE, kReplWordsE, 12);
    expect_warm_hit(sim, io, kC, kReplWordsC[0], 13);    // way0 的 C 仍在（未被驱逐）
    expect_warm_hit(sim, io, kE, kReplWordsE[0], 14);    // way1 = E
});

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

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: illegal in-window request fails explicitly "
    "(len!=0 / size mismatch / unsupported opcode)",
    "[ch-cache][dcache][illegal][dual]", [&]() {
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

    // ── (f) 非法写：size!=2 ⇒ 排空 1 拍后 SlaveErr ─────────────────────
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 1); // illegal
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 4);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0xBAD0ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 4);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // ── (g) 非法写 opcode（kOpGet）+ burst（kBurstReserved）+ len=0 多拍排空 ──
    for (unsigned i = 0; i < 3; ++i) {
        sim.set_input_value(io.up.wr_addr_addr, kAddr);
        sim.set_input_value(io.up.wr_addr_opcode, kBadOpCodes[i]);
        sim.set_input_value(io.up.wr_addr_size, 2);
        sim.set_input_value(io.up.wr_addr_len, 0);
        sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
        sim.set_input_value(io.up.wr_addr_id, 5 + i);
        sim.set_input_value(io.up.wr_addr_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_valid, 0);
        // delayed beat (wr_beat_valid=0 should not produce resp)
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_data, 0x11ull);
        sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
        sim.set_input_value(io.up.wr_beat_last, 1);
        sim.set_input_value(io.up.wr_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.wr_resp_id) == 5 + i);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    }
    // burst illegal
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstReserved);
    sim.set_input_value(io.up.wr_addr_id, 8);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0x22ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 8);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // ── (h) 非法读 opcode：PutFull/PutPartial/Hint/ReservedFirst ────────
    for (unsigned i = 0; i < 4; ++i) {
        sim.set_input_value(io.up.rd_req_addr, kAddr);
        sim.set_input_value(io.up.rd_req_opcode, kBadRdOps[i]);
        sim.set_input_value(io.up.rd_req_size, 2);
        sim.set_input_value(io.up.rd_req_len, 0);
        sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
        sim.set_input_value(io.up.rd_req_id, 10 + i);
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
        REQUIRE(pv(sim, io.up.rd_beat_id) == 10 + i);
        sim.tick();
    }
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
});

// ── Task 5：I-cache 只读特化（写请求 ⇒ SlaveErr · 零下游写）─────────────

namespace {
using ICache = ch::ch_cache::ChStreamICache<TestWindow, kAW, kIDW, kDW, kSW>;
} // namespace

DUAL_BACKEND_TEST_PAIR(
    ICache,
    "ch-cache i-cache: write request is rejected with SlaveErr "
    "and no downstream write",
    "[ch-cache][icache][write][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 读路径可用：冷 miss fill（4 笔）⇒ 温命中
    constexpr uint64_t kAddr = kWinBase + 0x60;
    cold_fill_line(sim, io, kAddr, kICacheWords, 1);
    expect_warm_hit(sim, io, kAddr, kICacheWords[0], 2);

    // 写请求（正常不会）：收 wr_addr + 排空 wr_beat 至 last ⇒ 保持型 wr_resp
    // SlaveErr · id 回显 · 零下游写。2 拍 wr_beat（last=0→1）排空。
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 1); // 2 beats to drain
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 6);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);     // 零下游写
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    // last=0 beat：排空、不向 downstream 转发、不提前响应
    sim.set_input_value(io.up.wr_beat_data, 0xDEAD0001ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 0);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    // 上游延迟 beat：不提前响应
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.tick();

    // last=1 beat
    sim.set_input_value(io.up.wr_beat_data, 0xDEAD0002ull);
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
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 6);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // 窗口外写地址同样保持型 SlaveErr + id 回显 + 零下游写
    constexpr uint64_t kOut = kWinBase + kWinSize;
    sim.set_input_value(io.up.wr_addr_addr, kOut);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 7);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0xBEEFull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 7);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    sim.tick();

    // 写被拒不改写 cache：原来的行仍温命中且数据不变
    expect_warm_hit(sim, io, kAddr, kICacheWords[0], 3);
});

// ── Task 6：复位 / 流纪律 / stray 排空 / `valid` fanin 判据 ─────────────

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low",
    "[ch-cache][dcache][reset][dual]", [&]() {
    auto &io = dev.instance().io();

    cache_idle(sim, io);
    cache_reset(sim, io);

    // 先放一行（A）进 cache（温命中可证 valid 位）
    constexpr uint64_t kA = kWinBase + 0x20;
    cold_fill_line(sim, io, kA, kResetWordsA, 1);
    expect_warm_hit(sim, io, kA, kResetWordsA[0], 2);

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
    cold_fill_line(sim, io, kA, kResetNewWordsA, 4);
    expect_warm_hit(sim, io, kA, kResetNewWordsA[0], 5);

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

    // ── (d) 温命中响应已捕获但上游未 ready ⇒ rst_n 清 rsp_valid ───────
    cache_reset(sim, io);
    constexpr uint64_t kC = kWinBase + 0xA0;
    cold_fill_line(sim, io, kC, kResetWordsC, 8);
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.set_input_value(io.up.rd_req_addr, kC);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 9);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kResetWordsC[0]);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // ── (e) 写穿 Okay wr_resp 已捕获但上游未 ready ⇒ rst_n 清 wrsp_valid ──
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kWinBase + 0xC0);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 10);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0xD0D0D0D0ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_resp_ready, 0);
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
    REQUIRE(pv(sim, io.up.wr_resp_id) == 10);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
});

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: stray downstream response is drained and never forwarded",
    "[ch-cache][dcache][stray][dual]", [&]() {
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
    cold_fill_line(sim, io, kAddr, kStrayWords, 7);
    expect_warm_hit(sim, io, kAddr, kStrayWords[0], 8);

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
    REQUIRE(pv(sim, io.up.rd_beat_data) == kStrayWords[0]);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    sim.tick();   // ready=0 ⇒ 应答必须保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kStrayWords[0]);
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
});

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


// ── P1-1：下游反压保持请求 / 字段稳定 ──────────────────────────────────
DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: downstream backpressure holds requests and follows ready",
    "[ch-cache][dcache][backpressure][dual]", [&]() {
    auto &io = dev.instance().io();

    // (a) fill 请求反压（干净场景）：down.rd_req_ready=0 保持 >=2 拍
    cache_idle(sim, io);
    cache_reset(sim, io);
    constexpr uint64_t kAddr = kWinBase + 0x100;
    sim.set_input_value(io.up.rd_req_addr, kAddr);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 7);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    sim.set_input_value(io.down.rd_req_ready, 0);
    for (int hold = 0; hold < 2; ++hold) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr);
        REQUIRE(pv(sim, io.down.rd_req_opcode) == kOpGet);
        REQUIRE(pv(sim, io.down.rd_req_size) == 2);
        REQUIRE(pv(sim, io.down.rd_req_len) == 0);
        REQUIRE(pv(sim, io.down.rd_req_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.down.rd_req_id) == 0);
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        sim.tick();
    }
    sim.set_input_value(io.down.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr);
    sim.tick(); // 握手 beat0 地址（fill_beat 前进到 1）
    // 提供 beat0 应答，然后完成剩余 3 拍
    sim.set_input_value(io.down.rd_beat_data, kWordsBase[0]);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 0);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    for (unsigned k = 1; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == kAddr + k * 4);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_data, kWordsBase[k]);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_last, (k == kBeatsPerLine - 1) ? 1 : 0);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
        sim.set_input_value(io.down.rd_beat_last, 0);
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    sim.tick(); // 消费上游响应
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // (b) 写穿 wr_addr 反压：up.wr_addr_ready==1（先锁存），down 保持
    cache_reset(sim, io);
    constexpr uint64_t kWAddr = kWinBase + 0x40;
    sim.set_input_value(io.down.wr_addr_ready, 0);
    sim.set_input_value(io.up.wr_addr_addr, kWAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 9);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1); // 不被 down.wr_addr_ready 门控
    sim.tick(); // 接受并锁存
    sim.set_input_value(io.up.wr_addr_valid, 0);
    for (int hold = 0; hold < 2; ++hold) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
        REQUIRE(pv(sim, io.down.wr_addr_addr) == kWAddr);
        REQUIRE(pv(sim, io.down.wr_addr_opcode) == kOpPutFull);
        REQUIRE(pv(sim, io.down.wr_addr_size) == 2);
        REQUIRE(pv(sim, io.down.wr_addr_len) == 0);
        REQUIRE(pv(sim, io.down.wr_addr_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.down.wr_addr_id) == 0);
        sim.tick();
    }
    sim.set_input_value(io.down.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    sim.tick(); // wr_addr 握手
    // 提供 wr_beat + resp 收尾
    sim.set_input_value(io.up.wr_beat_data, 0x11223344ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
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
    sim.tick(); // consume
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // (c) 写穿 wr_beat 反压
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kWAddr);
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
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    sim.tick(); // addr handshake
    sim.set_input_value(io.down.wr_beat_ready, 0);
    sim.set_input_value(io.up.wr_beat_data, 0x55667788ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1010);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);   // 上游 beat 先被锁存
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    for (int hold = 0; hold < 2; ++hold) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
        REQUIRE(pv(sim, io.down.wr_beat_data) == 0x55667788ull);
        REQUIRE(pv(sim, io.down.wr_beat_wstrb) == 0b1010ull);
        REQUIRE(pv(sim, io.down.wr_beat_last) == 1);
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 0);
        sim.tick();
    }
    sim.set_input_value(io.down.wr_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sim.tick();   // 恰一次握手
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.tick();

    // (d) 旁路读反压
    cache_reset(sim, io);
    constexpr uint64_t kOut = kWinBase + kWinSize;
    sim.set_input_value(io.down.rd_req_ready, 0);
    sim.set_input_value(io.up.rd_req_addr, kOut);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 5);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.down.rd_req_addr) == kOut);
    REQUIRE(pv(sim, io.down.rd_req_id) == 5);
    sim.tick();
    sim.set_input_value(io.down.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    // drain bypass response
    sim.set_input_value(io.down.rd_beat_data, 0x99ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.tick();

    // (e) 旁路写反压（addr/beat）
    cache_reset(sim, io);
    sim.set_input_value(io.down.wr_addr_ready, 0);
    sim.set_input_value(io.up.wr_addr_addr, kOut);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 4);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0); // bypass write addr follows downstream
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_addr_addr) == kOut);
    REQUIRE(pv(sim, io.down.wr_addr_id) == 4);
    sim.tick();
    sim.set_input_value(io.down.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);

    sim.set_input_value(io.down.wr_beat_ready, 0);
    sim.set_input_value(io.up.wr_beat_data, 0xA5A5A5A5ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 0);
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_beat_data) == 0xA5A5A5A5ull);
    sim.tick();
    sim.set_input_value(io.down.wr_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 4);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.tick();
});

// ── P1-2：单 outstanding + 读优先 ───────────────────────────────────────
DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: single outstanding rejects new requests and read has priority",
    "[ch-cache][dcache][outstanding][dual]", [&]() {
    auto &io = dev.instance().io();
    constexpr uint64_t kA = kWinBase + 0x100;
    constexpr uint64_t kB = kWinBase + 0x140;

    // (a) fill 在途（st=kFillRd）
    cache_idle(sim, io);
    cache_reset(sim, io);
    sim.set_input_value(io.up.rd_req_addr, kA);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 1);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 1); // fill in flight
    // 新请求被拒
    sim.set_input_value(io.up.rd_req_addr, kB);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_addr, kB);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 2);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    // drain fill
    for (unsigned k = 0; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_data, kWordsBase[k]);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_last, (k == kBeatsPerLine - 1) ? 1 : 0);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
        sim.set_input_value(io.down.rd_beat_last, 0);
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    // (b) 响应待消费（rsp_valid=1）
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.set_input_value(io.up.rd_req_addr, kB);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // (c) write-through 在途（addr/beat/等 resp）
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 3);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 1); // wr_addr phase
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.rd_req_addr, kB);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 4);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.tick(); // wr_addr handshake
    sim.set_input_value(io.up.wr_beat_data, 0x11111111ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_beat_valid) == 1);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.tick();
    // 等 wr_resp phase
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    // (d) wrsp_valid 待上游
    sim.set_input_value(io.up.wr_resp_ready, 0);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();

    // (e) 旁路读在途
    cache_reset(sim, io);
    constexpr uint64_t kOut = kWinBase + kWinSize;
    sim.set_input_value(io.up.rd_req_addr, kOut);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 8);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    // bypass in flight (waiting downstream response)
    sim.set_input_value(io.up.rd_req_addr, kA);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 9);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    // drain bypass
    sim.set_input_value(io.down.rd_beat_data, 0x55ull);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.tick();

    // (f) 旁路写在途
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kOut);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 10);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.rd_req_addr, kA);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 11);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    // drain bypass write
    sim.set_input_value(io.up.wr_beat_data, 0x77ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 10);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.tick();

    // (g) 非法读在途（kErrRd）与非法写排空（kErrWr）
    cache_reset(sim, io);
    sim.set_input_value(io.up.rd_req_addr, kA);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 2); // illegal
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 12);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1); // err rd in flight
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 13);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    // drain err rd (3 beats)
    sim.set_input_value(io.up.rd_beat_ready, 1);
    for (int k = 0; k < 3; ++k) sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // err write drain
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kA);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 1); // illegal
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 14);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    // err wr draining (len=1 => 2 beats)
    sim.set_input_value(io.up.wr_beat_data, 0);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 0);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    // while draining, no new requests
    sim.set_input_value(io.up.rd_req_addr, kB);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 15);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    // (h) 同拍窗口内 legal 读 + 写：读优先
    cache_reset(sim, io);
    sim.set_input_value(io.up.rd_req_addr, kA);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 5);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.set_input_value(io.up.wr_addr_addr, kB);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 6);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    REQUIRE(pv(sim, io.down.wr_addr_valid) == 0);
});

// ── P1-6a：repl_ptr 复位（DCacheBig）──────────────────────────────────
namespace {
static constexpr uint64_t g_repl_wP[kBeatsPerLine] = {0x50000001ull, 0x50000002ull, 0x50000003ull, 0x50000004ull};
static constexpr uint64_t g_repl_wA[kBeatsPerLine] = {0xA0000001ull, 0xA0000002ull, 0xA0000003ull, 0xA0000004ull};
static constexpr uint64_t g_repl_wB[kBeatsPerLine] = {0xB0000001ull, 0xB0000002ull, 0xB0000003ull, 0xB0000004ull};
static constexpr uint64_t g_repl_wC[kBeatsPerLine] = {0xC0000001ull, 0xC0000002ull, 0xC0000003ull, 0xC0000004ull};
} // namespace

DUAL_BACKEND_TEST_PAIR(
    DCacheBig,
    "ch-cache d-cache: reset clears replacement pointer",
    "[ch-cache][dcache][reset][dual]", [&]() {
    auto &io = dev.instance().io();
    // 同组（stride = 128 sets * 16B = 0x800），窗口 0x4000 内
    constexpr uint64_t kA = kWinBase + 0x300;
    constexpr uint64_t kB = kA + 0x800;
    constexpr uint64_t kC = kA + 0x1000;
    constexpr uint64_t kP = kA + 0x1800; // 预热用
    const auto &wP = g_repl_wP;
    const auto &wA = g_repl_wA;
    const auto &wB = g_repl_wB;
    const auto &wC = g_repl_wC;

    cache_idle(sim, io);
    cache_reset(sim, io);
    // step 1: fill P -> goes to way0, repl_ptr flips to 1
    cold_fill_line(sim, io, kP, wP, 1);
    // step 2: reset -> valid cleared AND repl_ptr cleared to 0
    cache_reset(sim, io);
    // step 3: fill A -> way0 (repl_ptr was 0), repl_ptr becomes 1
    cold_fill_line(sim, io, kA, wA, 2);
    // step 4: fill B -> way1 (invalid preferred), repl_ptr becomes 0
    cold_fill_line(sim, io, kB, wB, 3);
    // step 5: fill C -> both valid, victim = repl_ptr(0) = way0 => evicts A
    cold_fill_line(sim, io, kC, wC, 4);
    // step 6: B still warm hit
    expect_warm_hit(sim, io, kB, wB[0], 5);
    // step 7: A was evicted => cold fill (4 beats)
    cold_fill_line(sim, io, kA, wA, 6);
    expect_warm_hit(sim, io, kA, wA[0], 7);
});

// ── P2-8：响应反压保持 payload ─────────────────────────────────────────
DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache: response backpressure holds fill, write-through and bypass payloads",
    "[ch-cache][backpressure][dual]", [&]() {
    auto &io = dev.instance().io();
    constexpr uint64_t kAddr = kWinBase + 0x80;

    // (a) fill 完成响应反压
    cache_idle(sim, io);
    cache_reset(sim, io);
    sim.set_input_value(io.up.rd_beat_ready, 0);
    cold_fill_line(sim, io, kAddr, kWordsBase, 11); // fill completes (downstream side)
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordsBase[0]);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 11);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    sim.tick(); // held
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kWordsBase[0]);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 11);
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // (b) 写穿 Okay wr_resp 反压
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_resp_ready, 0);
    sim.set_input_value(io.up.wr_addr_addr, kAddr);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 12);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0x11223344ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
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
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 12);
    sim.tick(); // held
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 12);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // (c) 旁路读响应反压
    cache_reset(sim, io);
    constexpr uint64_t kOut = kWinBase + kWinSize;
    sim.set_input_value(io.up.rd_req_addr, kOut);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 13);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 0);
    sim.set_input_value(io.down.rd_beat_data, 0x5A5A5A5Aull);
    sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
    sim.set_input_value(io.down.rd_beat_corrupt, 0);
    sim.set_input_value(io.down.rd_beat_last, 1);
    sim.set_input_value(io.down.rd_beat_valid, 1);
    sim.tick(); // 捕获（寄存器式；上游 ready=0 时由内部 rsp_valid 保持）
    sim.set_input_value(io.down.rd_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x5A5A5A5Aull);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 13);
    sim.tick(); // 未握手 ⇒ 保持
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x5A5A5A5Aull);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // (d) 旁路写响应反压
    cache_reset(sim, io);
    sim.set_input_value(io.up.wr_addr_addr, kOut);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 14);
    sim.set_input_value(io.up.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0x99ull);
    sim.set_input_value(io.up.wr_beat_wstrb, 0b1111);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.up.wr_resp_ready, 0);
    sim.set_input_value(io.down.wr_resp_resp, kRespOkay);
    sim.set_input_value(io.down.wr_resp_corrupt, 0);
    sim.set_input_value(io.down.wr_resp_id, 14);
    sim.set_input_value(io.down.wr_resp_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 14);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.down.wr_resp_ready) == 0);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.set_input_value(io.down.wr_resp_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
});

// ── P2-9：PutFull / wstrb 边界 ────────────────────────────────────────
namespace {
static constexpr uint64_t g_wstrb_kBase[kBeatsPerLine] = {0x11223344ull, 0x55667788ull,
                                                          0x99AABBCCull, 0xDDEEFF00ull};
} // namespace

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: PutFull hit merge and wstrb boundaries",
    "[ch-cache][dcache][write][dual]", [&]() {
    auto &io = dev.instance().io();
    constexpr uint64_t kAddr = kWinBase + 0x180;
    const auto &kBase = g_wstrb_kBase;
    cache_idle(sim, io);
    cache_reset(sim, io);
    cold_fill_line(sim, io, kAddr, kBase, 1);
    // PutFull hit merge (opcode PutFull, wstrb=1111)
    write_through(sim, io, kAddr + 4, kOpPutFull, 0xAABBCCDDull, 0b1111, 2, kRespOkay, 0);
    expect_warm_hit(sim, io, kAddr + 4, 0xAABBCCDDull, 3);
    // wstrb=0 : no byte changed, but write still goes downstream and line stays valid
    write_through(sim, io, kAddr + 4, kOpPutPartial, 0xFFFFFFFFull, 0b0000, 4, kRespOkay, 0);
    expect_warm_hit(sim, io, kAddr + 4, 0xAABBCCDDull, 5);
    // wstrb=1111 full overwrite
    write_through(sim, io, kAddr + 4, kOpPutPartial, 0xDEADBEEFull, 0b1111, 6, kRespOkay, 0);
    expect_warm_hit(sim, io, kAddr + 4, 0xDEADBEEFull, 7);
    // partial wstrb=0b0110 on old 0x55667788 -> 0x55BBCC88 (bytes 1,2 from data 0xAABBCCDD)
    // restore base word1
    write_through(sim, io, kAddr + 4, kOpPutFull, 0x55667788ull, 0b1111, 8, kRespOkay, 0);
    write_through(sim, io, kAddr + 4, kOpPutPartial, 0xAABBCCDDull, 0b0110, 9, kRespOkay, 0);
    expect_warm_hit(sim, io, kAddr + 4, 0x55BBCC88ull, 10);
    // same-line other words unchanged
    expect_warm_hit(sim, io, kAddr + 0, kBase[0], 11);
    expect_warm_hit(sim, io, kAddr + 8, kBase[2], 12);
    expect_warm_hit(sim, io, kAddr + 12, kBase[3], 13);
});

// ── P2-11：低两位地址选字（addr[3:2]）──────────────────────────────────
namespace {
static constexpr uint64_t g_low_kW[kBeatsPerLine] = {0x11111111ull, 0x22222222ull,
                                                     0x33333333ull, 0x44444444ull};
static constexpr uint64_t g_low_wLast[kBeatsPerLine] = {0x71ull, 0x72ull, 0x73ull, 0x74ull};
} // namespace

DUAL_BACKEND_TEST_PAIR(
    DCache,
    "ch-cache d-cache: in-window low address bits select word by addr[3:2]",
    "[ch-cache][dcache][addr][dual]", [&]() {
    auto &io = dev.instance().io();
    constexpr uint64_t kLine = kWinBase + 0x200;
    const auto &kW = g_low_kW;
    cache_idle(sim, io);
    cache_reset(sim, io);
    // fill line
    cold_fill_line(sim, io, kLine, kW, 1);
    // addr low bits = 0x5 => addr[3:2]=1 selects word1
    sim.set_input_value(io.up.rd_req_addr, kLine + 0x5);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 2);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.down.rd_req_valid) == 0); // warm hit
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == kW[1]); // word1
    REQUIRE(pv(sim, io.up.rd_beat_id) == 2);
    sim.tick();

    // 先置 word1=0x55667788；再在 addr 低两位=1（kLine+5）处写 PutPartial
    // wstrb=0b0110 / data=0xAABBCCDD（不按 addr[1:0] 移位）：
    // old 0x55667788 bytes b0=0x88 b1=0x77 b2=0x66 b3=0x55
    // data 0xAABBCCDD bytes b0=0xDD b1=0xCC b2=0xBB b3=0xAA
    // wstrb 只选 b1/b2 ⇒ 0x55BBCC88
    write_through(sim, io, kLine + 4, kOpPutFull, 0x55667788ull, 0b1111, 3, kRespOkay, 0);
    write_through(sim, io, kLine + 5, kOpPutPartial, 0xAABBCCDDull, 0b0110, 4, kRespOkay, 0); // low2=1
    // read back word1
    sim.set_input_value(io.up.rd_req_addr, kLine + 4);
    sim.set_input_value(io.up.rd_req_id, 5);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == 0x55BBCC88ull);
    sim.tick();

    // window last line last word: kWinBase + kWinSize - 1 => 0x80000FFF
    constexpr uint64_t kLast = kWinBase + kWinSize - 1; // 0x80000FFF
    constexpr uint64_t kLastLine = kWinBase + kWinSize - 16; // 0x80000FF0
    const auto &wLast = g_low_wLast;
    // cold fill at line base, request word3
    sim.set_input_value(io.up.rd_req_addr, kLast);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 6);
    sim.set_input_value(io.up.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    for (unsigned k = 0; k < kBeatsPerLine; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.down.rd_req_addr) == kLastLine + k * 4);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_data, wLast[k]);
        sim.set_input_value(io.down.rd_beat_resp, kRespOkay);
        sim.set_input_value(io.down.rd_beat_corrupt, 0);
        sim.set_input_value(io.down.rd_beat_last, (k == kBeatsPerLine - 1) ? 1 : 0);
        sim.set_input_value(io.down.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.down.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.down.rd_beat_valid, 0);
        sim.set_input_value(io.down.rd_beat_last, 0);
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_data) == wLast[3]); // word3
    REQUIRE(pv(sim, io.up.rd_beat_id) == 6);
    sim.tick();
});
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

// tests/chlib/test_stream_gap.cpp
//
// ADR-091 stream 接口组件库补全 —— 裸 context 行为判据（V1~V10）。
// 期望值手推（模型写入各 TEST_CASE 注释）；双后端 parity 见
// tests/test_stream_gap_dual.cpp。

#include "catch_amalgamated.hpp"
#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "chlib/combinational.h"
#include "chlib/fifo.h"
#include "chlib/stream.h"
#include "chlib/stream_arbiter.h"
#include "chlib/stream_pipeline.h"
#include "chlib/stream_transaction.h"
#include "chlib/stream_width_adapter.h"
#include "core/context.h"
#include "core/operators.h"
#include "simulator.h"
// ⚠️ ch_stream 成员实现头 MUST 在 chlib/stream.h 等之后 include
#include "bundle/stream_bundle_member_inlines.h"

#include <array>
#include <cstdint>
#include <memory>
#include <tuple>
#include <type_traits>

using namespace ch;
using namespace ch::core;
using namespace chlib;

namespace {

template <typename X> uint64_t u64of(ch::Simulator &sim, const X &x) {
    return static_cast<uint64_t>(sim.get_value(x));
}

template <typename T> void as_master_helper(ch_stream<T> &s) {
    s.as_master();
}

struct GapPayload : public ch::core::bundle_base<GapPayload> {
    using Self = GapPayload;
    ch_uint<8> a;
    ch_uint<4> b;
    ch_bool flag;
    CH_BUNDLE_FIELDS_T(a, b, flag)
};

struct GapJoinOut : public ch::core::bundle_base<GapJoinOut> {
    using Self = GapJoinOut;
    ch_uint<8> x;
    ch_uint<4> y;
    CH_BUNDLE_FIELDS_T(x, y)
};

// 嵌套 Bundle：ADR-091 V3 要求「多字段 / 嵌套 / ch_uint 字段」均覆盖
struct GapNestedInner : public ch::core::bundle_base<GapNestedInner> {
    using Self = GapNestedInner;
    ch_uint<4> lo;
    ch_uint<4> hi;
    CH_BUNDLE_FIELDS_T(lo, hi)
};

struct GapNestedPayload : public ch::core::bundle_base<GapNestedPayload> {
    using Self = GapNestedPayload;
    ch_uint<8> a;
    GapNestedInner in;
    CH_BUNDLE_FIELDS_T(a, in)
};

// 3 路异构 join_combine 输出 Bundle（8 + 4 + 1 = 13 bits）
struct GapThreeOut : public ch::core::bundle_base<GapThreeOut> {
    using Self = GapThreeOut;
    ch_uint<8> x;
    ch_uint<4> y;
    ch_bool z;
    CH_BUNDLE_FIELDS_T(x, y, z)
};

} // namespace

// ===========================================================================
// V1：isFree() 真值 + queue<DEPTH>() 成员
// ===========================================================================
TEST_CASE("StreamGap: isFree truth table + queue member", "[chlib][stream][gap][v1]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v1_isfree");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v(false), r(false);
    ch_stream<ch_uint<8>> s;
    s.valid = v;
    s.ready = r;
    ch_bool free = s.isFree();
    ch_bool fire = s.fire();
    ch_bool stall = s.isStall();

    ch::Simulator sim(ctx.get());
    // 真值：!valid | ready
    sim.set_value(v, 0);
    sim.set_value(r, 0);
    sim.tick();
    REQUIRE(u64of(sim, free) == 1);
    sim.set_value(v, 0);
    sim.set_value(r, 1);
    sim.tick();
    REQUIRE(u64of(sim, free) == 1);
    sim.set_value(v, 1);
    sim.set_value(r, 0);
    sim.tick();
    REQUIRE(u64of(sim, free) == 0);
    sim.set_value(v, 1);
    sim.set_value(r, 1);
    sim.tick();
    REQUIRE(u64of(sim, free) == 1);

    // 既有 fire()/isStall() 回归不变
    REQUIRE(u64of(sim, fire) == 1);
    REQUIRE(u64of(sim, stall) == 0);
    sim.set_value(r, 0);
    sim.tick();
    REQUIRE(u64of(sim, fire) == 0);
    REQUIRE(u64of(sim, stall) == 1);
}

TEST_CASE("StreamGap: ch_stream::queue<DEPTH>() returns StreamFifoResult",
          "[chlib][stream][gap][v1]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v1_queue");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false);
    ch_bool consumer(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto q = in.queue<3>();
    STATIC_REQUIRE(std::is_same_v<decltype(q), StreamFifoResult<ch_uint<8>, 3>>);
    // 与 stream_queue<3> 行为等价：不自动改写调用方连接，消费端 ready 可覆盖
    stream_queue_connect_ready(q, consumer);

    ch::Simulator sim(ctx.get());
    sim.set_value(payload, 0x5A);
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    // 入队 1 个 ⇒ occupancy=1，队首 0x5A，未消费不弹出
    REQUIRE(u64of(sim, q.occupancy) == 1);
    REQUIRE(u64of(sim, q.pop_stream.valid) == 1);
    REQUIRE(u64of(sim, q.pop_stream.payload) == 0x5A);
    REQUIRE(u64of(sim, q.push_stream.ready) == 1);

    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    // 消费 ⇒ 弹出，empty=1
    REQUIRE(u64of(sim, q.occupancy) == 0);
    REQUIRE(u64of(sim, q.pop_stream.valid) == 0);
    REQUIRE(u64of(sim, q.empty) == 1);
}

// ===========================================================================
// V2：FIFO 任意深度（DEPTH=1 / 3 / 5）与 flush
// ===========================================================================
TEST_CASE("StreamGap: stream_fifo DEPTH=1 capacity is exactly 1",
          "[chlib][stream][gap][v2][fifo]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_depth1");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false);
    ch_bool consumer(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto fifo = stream_fifo<ch_uint<8>, 1>(in);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    sim.set_value(payload, 0x11);
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    // 手推：DEPTH=1 ⇒ 写入 1 个即满（容量 1，不是 2）
    REQUIRE(u64of(sim, fifo.occupancy) == 1);
    REQUIRE(u64of(sim, fifo.full) == 1);
    REQUIRE(u64of(sim, fifo.empty) == 0);
    REQUIRE(u64of(sim, fifo.push_stream.ready) == 0);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x11);

    // 满时再写 ⇒ 自保护（不覆写、计数保持 1）
    sim.set_value(payload, 0x22);
    sim.set_value(valid, 1);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x11);

    // 消费一个 ⇒ 清空
    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 0);
    REQUIRE(u64of(sim, fifo.empty) == 1);
    REQUIRE(u64of(sim, fifo.full) == 0);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 0);
}

TEST_CASE("StreamGap: stream_fifo DEPTH=3 (non power of 2) order/wrap/occupancy",
          "[chlib][stream][gap][v2][fifo]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_depth3");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false);
    ch_bool consumer(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto fifo = stream_fifo<ch_uint<8>, 3>(in);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    auto head = [&] { return u64of(sim, fifo.pop_stream.payload); };
    auto occ = [&] { return u64of(sim, fifo.occupancy); };
    auto full = [&] { return u64of(sim, fifo.full); };

    // 连续写入 3 个（consumer=0）⇒ occ 1,2,3，队首恒 0x11
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    const uint64_t in_val[3] = {0x11, 0x22, 0x33};
    for (int i = 0; i < 3; ++i) {
        sim.set_value(payload, in_val[i]);
        sim.tick();
        REQUIRE(occ() == static_cast<uint64_t>(i + 1));
        REQUIRE(head() == 0x11);
        REQUIRE(full() == static_cast<uint64_t>(i == 2 ? 1 : 0));
    }
    // 第 4 次写被满挡住（自保护）
    sim.set_value(payload, 0x44);
    sim.tick();
    REQUIRE(occ() == 3);
    REQUIRE(head() == 0x11);

    // 弹出 1 个：读指针 +1（wrap 逻辑：DEPTH=3 非 2 次幂）
    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(occ() == 2);
    REQUIRE(head() == 0x22);

    // 再写 1 个（0x44）⇒ 写指针回绕到槽 0；occ=3；顺序 0x22,0x33,0x44
    sim.set_value(valid, 1);
    sim.set_value(payload, 0x44);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(occ() == 3);
    REQUIRE(head() == 0x22);

    // 依次弹出剩余 3 个：0x33, 0x44, empty
    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(occ() == 2);
    REQUIRE(head() == 0x33);
    sim.tick();
    REQUIRE(occ() == 1);
    REQUIRE(head() == 0x44);
    sim.tick();
    REQUIRE(occ() == 0);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 0);
}

TEST_CASE("StreamGap: stream_fifo arbitrary depth 5", "[chlib][stream][gap][v2][fifo]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_depth5");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false);
    ch_bool consumer(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto fifo = stream_fifo<ch_uint<8>, 5>(in);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    for (int i = 0; i < 5; ++i) {
        sim.set_value(payload, static_cast<uint64_t>(0x10 + i));
        sim.tick();
        REQUIRE(u64of(sim, fifo.occupancy) == static_cast<uint64_t>(i + 1));
        REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x10);
    }
    REQUIRE(u64of(sim, fifo.full) == 1);
    REQUIRE(u64of(sim, fifo.push_stream.ready) == 0);
    // 第 6 个被挡住
    sim.set_value(payload, 0x99);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 5);

    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    for (int i = 0; i < 5; ++i) {
        REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
        REQUIRE(u64of(sim, fifo.pop_stream.payload) ==
                static_cast<uint64_t>(0x10 + i));
        sim.tick();
    }
    REQUIRE(u64of(sim, fifo.occupancy) == 0);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 0);
}

TEST_CASE("StreamGap: stream_fifo arbitrary depth 6",
          "[chlib][stream][gap][v2][fifo]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_depth6");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false), consumer(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto fifo = stream_fifo<ch_uint<8>, 6>(in);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    // 手推：DEPTH=6 ⇒ 第 6 个写入后 count=6/full=1；队首保持第 0 个
    for (int i = 0; i < 6; ++i) {
        sim.set_value(payload, static_cast<uint64_t>(0x20 + i));
        sim.tick();
        REQUIRE(u64of(sim, fifo.occupancy) == static_cast<uint64_t>(i + 1));
        REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x20);
    }
    REQUIRE(u64of(sim, fifo.full) == 1);
    REQUIRE(u64of(sim, fifo.push_stream.ready) == 0);
    // 满时第 7 个被挡住（不覆写）
    sim.set_value(payload, 0xEE);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 6);
    REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x20);

    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    for (int i = 0; i < 6; ++i) {
        REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
        REQUIRE(u64of(sim, fifo.pop_stream.payload) ==
                static_cast<uint64_t>(0x20 + i));
        sim.tick();
    }
    REQUIRE(u64of(sim, fifo.occupancy) == 0);
    REQUIRE(u64of(sim, fifo.empty) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 0);
}

TEST_CASE("StreamGap: sync_fifo arbitrary DEPTH + flush (internal)",
          "[chlib][stream][gap][v2][fifo]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_sync_fifo");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> din(0);
    ch_bool wren(false), rden(false), flush(false);

    auto f = sync_fifo<8, 2, 3>(wren, din, rden, flush);
    ch::Simulator sim(ctx.get());

    // 写 2 个（depth=3）
    sim.set_value(din, 0xA1);
    sim.set_value(wren, 1);
    sim.tick();
    REQUIRE(u64of(sim, f.count) == 1);
    REQUIRE(u64of(sim, f.empty) == 0);
    sim.set_value(din, 0xB2);
    sim.tick();
    REQUIRE(u64of(sim, f.count) == 2);
    REQUIRE(u64of(sim, f.full) == 0);

    // 第 3 个写满 ⇒ full=1（阈值 = DEPTH=3，而非 2^ADDR_WIDTH=4）
    sim.set_value(din, 0xC3);
    sim.tick();
    REQUIRE(u64of(sim, f.count) == 3);
    REQUIRE(u64of(sim, f.full) == 1);

    // flush=1 且 wren=1：本拍抑制写入，沿后 count=0
    sim.set_value(flush, 1);
    sim.set_value(wren, 1);
    sim.set_value(din, 0xD4);
    sim.tick();
    REQUIRE(u64of(sim, f.count) == 0);
    REQUIRE(u64of(sim, f.empty) == 1);
    REQUIRE(u64of(sim, f.full) == 0);

    // flush=0：恢复正常（新写入可用）
    sim.set_value(flush, 0);
    sim.set_value(din, 0xE5);
    sim.tick();
    REQUIRE(u64of(sim, f.count) == 1);
    REQUIRE(u64of(sim, f.q_async) == 0xE5);
}

TEST_CASE("StreamGap: stream_fifo flush truth table", "[chlib][stream][gap][v2][fifo][flush]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v2_flush");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false), consumer(false), flush(false);

    ch_stream<ch_uint<8>> in;
    in.payload = payload;
    in.valid = valid;

    auto fifo = stream_fifo<ch_uint<8>, 3>(in, flush);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    // 入队 2 个
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    sim.set_value(payload, 0x11);
    sim.tick();
    sim.set_value(payload, 0x22);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 2);

    // flush=1 拍：接口层不观测握手（push.ready=0 / pop.valid=0），
    // 内部沿后清空（occupancy=0, empty=1）；wren/valid 仍高也不得被接受
    sim.set_value(flush, 1);
    sim.set_value(valid, 1);
    sim.set_value(payload, 0x33);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, fifo.push_stream.ready) == 0);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 0);
    REQUIRE(u64of(sim, fifo.occupancy) == 0);
    REQUIRE(u64of(sim, fifo.empty) == 1);
    REQUIRE(u64of(sim, fifo.full) == 0);

    // flush=0 恢复：新写入 0x44 可被接收并弹出
    sim.set_value(flush, 0);
    sim.set_value(valid, 1);
    sim.set_value(payload, 0x44);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.payload) == 0x44);
    // 确认 flush 拍写入的 0x33 未留下
    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 0);
}

// ===========================================================================
// V3：Bundle payload（D3.1 封闭清单）
// ===========================================================================
TEST_CASE("StreamGap: Bundle payload fifo/queue roundtrip",
          "[chlib][stream][gap][v3][bundle]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_fifo");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> a(0);
    ch_uint<4> b4(0);
    ch_bool flag(false), valid(false), consumer(false);

    GapPayload pin;
    pin.a = a;
    pin.b = b4;
    pin.flag = flag;

    ch_stream<GapPayload> in;
    in.payload = pin;
    in.valid = valid;

    auto fifo = stream_fifo<GapPayload, 3>(in);
    stream_fifo_connect_ready(fifo, consumer);

    ch::Simulator sim(ctx.get());
    // push item1
    sim.set_value(a, 0xA5);
    sim.set_value(b4, 0x3);
    sim.set_value(flag, 1);
    sim.set_value(valid, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.a) == 0xA5);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.b) == 0x3);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.flag) == 1);

    // push item2
    sim.set_value(a, 0x5A);
    sim.set_value(b4, 0xC);
    sim.set_value(flag, 0);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 2);
    // head 仍是 item1
    REQUIRE(u64of(sim, fifo.pop_stream.payload.a) == 0xA5);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.b) == 0x3);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.flag) == 1);

    // pop item1 ⇒ head 变为 item2
    sim.set_value(valid, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, fifo.occupancy) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.a) == 0x5A);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.b) == 0xC);
    REQUIRE(u64of(sim, fifo.pop_stream.payload.flag) == 0);
}

TEST_CASE("StreamGap: Bundle payload mux/demux",
          "[chlib][stream][gap][v3][bundle]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_mux");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> a0(0), a1(0);
    ch_uint<4> b0(0), b1(0);
    ch_uint<1> sel(0_d);
    ch_bool f0(false), f1(false), v0(false), v1(false);
    ch_bool consumer(false);

    GapPayload p0, p1;
    p0.a = a0; p0.b = b0; p0.flag = f0;
    p1.a = a1; p1.b = b1; p1.flag = f1;

    ch_stream<GapPayload> s0, s1;
    s0.as_master();
    s1.as_master();
    s0.payload = p0; s0.valid = v0;
    s1.payload = p1; s1.valid = v1;
    std::array<ch_stream<GapPayload>, 2> ins = {s0, s1};

    auto m = stream_mux<2, GapPayload>(ins, sel);
    m.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(a0, 0x12); sim.set_value(b0, 0x3); sim.set_value(f0, 1);
    sim.set_value(a1, 0x34); sim.set_value(b1, 0x9); sim.set_value(f1, 0);
    sim.set_value(v0, 1); sim.set_value(v1, 1);
    sim.set_value(consumer, 1);

    sim.set_value(sel, 0);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 1);
    REQUIRE(u64of(sim, m.output_stream.payload.a) == 0x12);
    REQUIRE(u64of(sim, m.output_stream.payload.b) == 0x3);
    REQUIRE(u64of(sim, m.output_stream.payload.flag) == 1);

    sim.set_value(sel, 1);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 1);
    REQUIRE(u64of(sim, m.output_stream.payload.a) == 0x34);
    REQUIRE(u64of(sim, m.output_stream.payload.b) == 0x9);
    REQUIRE(u64of(sim, m.output_stream.payload.flag) == 0);
}

TEST_CASE("StreamGap: Bundle payload demux/fork/join/arbiter + join_combine",
          "[chlib][stream][gap][v3][bundle]") {
    // ── demux ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_demux");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> b(0);
        ch_bool flag(false), valid(false), sel(0_d);
        GapPayload p;
        p.a = a; p.b = b; p.flag = flag;
        ch_stream<GapPayload> in;
        in.as_master();
        in.payload = p;
        in.valid = valid;
        ch_bool consumer(false);

        auto d = stream_demux<GapPayload, 2>(in, sel);
        d.output_streams[0].ready <<= consumer;
        d.output_streams[1].ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x77); sim.set_value(b, 0xB); sim.set_value(flag, 1);
        sim.set_value(valid, 1);
        sim.set_value(sel, 0);
        sim.set_value(consumer, 1);
        sim.tick();
        REQUIRE(u64of(sim, d.output_streams[0].valid) == 1);
        REQUIRE(u64of(sim, d.output_streams[1].valid) == 0);
        REQUIRE(u64of(sim, d.output_streams[0].payload.a) == 0x77);
        REQUIRE(u64of(sim, d.output_streams[0].payload.b) == 0xB);
        REQUIRE(u64of(sim, d.output_streams[0].payload.flag) == 1);

        sim.set_value(sel, 1);
        sim.tick();
        REQUIRE(u64of(sim, d.output_streams[1].valid) == 1);
        REQUIRE(u64of(sim, d.output_streams[1].payload.a) == 0x77);
    }
    // ── fork ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_fork");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> b(0);
        ch_bool flag(false), valid(false);
        GapPayload p;
        p.a = a; p.b = b; p.flag = flag;
        ch_stream<GapPayload> in;
        in.as_master();
        in.payload = p;
        in.valid = valid;

        auto f = stream_fork<GapPayload, 2>(in); // synchronous
        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x21); sim.set_value(b, 0x4); sim.set_value(flag, 1);
        sim.set_value(valid, 1);
        sim.tick();
        REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
        REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
        REQUIRE(u64of(sim, f.output_streams[0].payload.a) == 0x21);
        REQUIRE(u64of(sim, f.output_streams[1].payload.b) == 0x4);
        REQUIRE(u64of(sim, f.output_streams[1].payload.flag) == 1);
    }
    // ── join (same-type) ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_join");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a0(0), a1(0);
        ch_bool v0(false), v1(false), consumer(false);
        GapPayload p0, p1;
        p0.a = a0; p1.a = a1;
        p0.b = ch_uint<4>(0_d);
        p1.b = ch_uint<4>(0_d);
        p0.flag = ch_bool(false);
        p1.flag = ch_bool(false);

        ch_stream<GapPayload> s0, s1;
        s0.as_master();
        s1.as_master();
        s0.payload = p0; s0.valid = v0;
        s1.payload = p1; s1.valid = v1;
        std::array<ch_stream<GapPayload>, 2> ins = {s0, s1};
        auto jn = stream_join<GapPayload, 2>(ins);
        jn.output_stream.ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(a0, 0xAB); sim.set_value(a1, 0xCD);
        sim.set_value(v0, 1); sim.set_value(v1, 0);
        sim.set_value(consumer, 1);
        sim.tick();
        // ADR-091 D3.3：错拍先到 ⇒ output.valid=0；先到输入 (0) ready=0 不被消费，
        // 缺的那路 (1) ready = out.ready & in0.valid = 1
        REQUIRE(u64of(sim, jn.output_stream.valid) == 0);
        REQUIRE(u64of(sim, jn.input_streams[0].ready) == 0);
        REQUIRE(u64of(sim, jn.input_streams[1].ready) == 1);

        sim.set_value(v1, 1);
        sim.tick();
        REQUIRE(u64of(sim, jn.output_stream.valid) == 1);
        REQUIRE(u64of(sim, jn.output_stream.payload.a) == 0xAB);
        REQUIRE(u64of(sim, jn.input_streams[0].ready) == 1);
        REQUIRE(u64of(sim, jn.input_streams[1].ready) == 1);
    }
    // ── arbiter priority with Bundle ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_arb");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a0(0), a1(0);
        ch_bool v0(false), v1(false);
        GapPayload p0, p1;
        p0.a = a0; p1.a = a1;
        p0.b = ch_uint<4>(0_d); p1.b = ch_uint<4>(0_d);
        p0.flag = ch_bool(false); p1.flag = ch_bool(false);
        ch_stream<GapPayload> s0, s1;
        s0.as_master(); s1.as_master();
        s0.payload = p0; s0.valid = v0;
        s1.payload = p1; s1.valid = v1;
        std::array<ch_stream<GapPayload>, 2> ins = {s0, s1};
        auto arb = stream_arbiter_priority<GapPayload, 2>(ins);

        ch::Simulator sim(ctx.get());
        sim.set_value(a0, 0x11); sim.set_value(a1, 0x22);
        sim.set_value(v0, 1); sim.set_value(v1, 1);
        sim.tick();
        // priority = 高位优先 ⇒ 选通道 1
        REQUIRE(u64of(sim, arb.output_stream.valid) == 1);
        REQUIRE(u64of(sim, arb.output_stream.payload.a) == 0x22);
        REQUIRE(u64of(sim, arb.selected) == 1);
    }
    // ── join_combine: heterogeneous 2-way → Bundle ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_join_combine");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> x(0);
        ch_uint<4> y(0);
        ch_bool vx(false), vy(false), consumer(false);

        ch_stream<ch_uint<8>> sx;
        ch_stream<ch_uint<4>> sy;
        sx.as_master();
        sy.as_master();
        sx.payload = x;
        sx.valid = vx;
        sy.payload = y;
        sy.valid = vy;

        auto jc = stream_join_combine<GapJoinOut>(std::make_tuple(sx, sy));
        jc.output_stream.ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(x, 0x9C);
        sim.set_value(y, 0x5);
        sim.set_value(vx, 1);
        sim.set_value(vy, 1);
        sim.set_value(consumer, 1);
        sim.tick();
        REQUIRE(u64of(sim, jc.output_stream.valid) == 1);
        REQUIRE(u64of(sim, jc.output_stream.payload.x) == 0x9C);
        REQUIRE(u64of(sim, jc.output_stream.payload.y) == 0x5);
        REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 1);
        REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 1);

        // 错拍：y 无效 ⇒ output.valid=0，x 的 ready=0（不被消费），y 的 ready=output.ready
        sim.set_value(vy, 0);
        sim.tick();
        REQUIRE(u64of(sim, jc.output_stream.valid) == 0);
        REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 0);
        REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 1);
    }
}

TEST_CASE("StreamGap: Bundle payload pipes (m2s/s2m/half)",
          "[chlib][stream][gap][v3][bundle]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v3_bundle_pipes");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> a(0);
    ch_uint<4> b(0);
    ch_bool flag(false), valid(false);
    GapPayload p;
    p.a = a; p.b = b; p.flag = flag;

    ch_stream<GapPayload> in_m2s, in_s2m, in_half;
    in_m2s.as_master();
    in_s2m.as_master();
    in_half.as_master();
    in_m2s.payload = p; in_m2s.valid = valid;
    in_s2m.payload = p; in_s2m.valid = valid;
    in_half.payload = p; in_half.valid = valid;

    auto m2s = stream_m2s_pipe(in_m2s);
    auto s2m = stream_s2m_pipe(in_s2m);
    auto half = stream_half_pipe(in_half);

    ch::Simulator sim(ctx.get());
    sim.set_value(a, 0x66);
    sim.set_value(b, 0xA);
    sim.set_value(flag, 1);
    sim.set_value(valid, 1);
    sim.tick(); // s2m 0 拍直通；m2s/half 寄存 +1
    REQUIRE(u64of(sim, s2m.output.valid) == 1);
    REQUIRE(u64of(sim, s2m.output.payload.a) == 0x66);
    REQUIRE(u64of(sim, s2m.output.payload.b) == 0xA);
    REQUIRE(u64of(sim, s2m.output.payload.flag) == 1);
    sim.tick(); // m2s/half 输出可见
    REQUIRE(u64of(sim, m2s.output.valid) == 1);
    REQUIRE(u64of(sim, m2s.output.payload.a) == 0x66);
    REQUIRE(u64of(sim, half.output.valid) == 1);
    REQUIRE(u64of(sim, half.output.payload.b) == 0xA);
    REQUIRE(u64of(sim, half.output.payload.flag) == 1);
}

// ===========================================================================
// V3（嵌套 Bundle）：多字段 / 嵌套 / ch_uint 字段均须覆盖（ADR-091 V3）
// ===========================================================================
TEST_CASE("StreamGap: nested Bundle payload fifo/mux/demux/pipes",
          "[chlib][stream][gap][v3][bundle][nested]") {
    // ── fifo ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_fifo");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> lo(0), hi(0);
        ch_bool valid(false), consumer(false);

        GapNestedPayload p;
        p.a = a;
        p.in.lo = lo;
        p.in.hi = hi;

        ch_stream<GapNestedPayload> in;
        in.payload = p;
        in.valid = valid;

        auto fifo = stream_fifo<GapNestedPayload, 3>(in);
        stream_fifo_connect_ready(fifo, consumer);

        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x5C);
        sim.set_value(lo, 0xA);
        sim.set_value(hi, 0x7);
        sim.set_value(valid, 1);
        sim.set_value(consumer, 0);
        sim.tick();
        REQUIRE(u64of(sim, fifo.occupancy) == 1);
        REQUIRE(u64of(sim, fifo.pop_stream.valid) == 1);
        REQUIRE(u64of(sim, fifo.pop_stream.payload.a) == 0x5C);
        REQUIRE(u64of(sim, fifo.pop_stream.payload.in.lo) == 0xA);
        REQUIRE(u64of(sim, fifo.pop_stream.payload.in.hi) == 0x7);
    }

    // ── mux ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_mux");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a0(0), a1(0);
        ch_uint<4> lo0(0), hi0(0), lo1(0), hi1(0);
        ch_bool v0(false), v1(false), consumer(false);
        ch_uint<1> sel(0_d);

        GapNestedPayload p0, p1;
        p0.a = a0; p0.in.lo = lo0; p0.in.hi = hi0;
        p1.a = a1; p1.in.lo = lo1; p1.in.hi = hi1;

        ch_stream<GapNestedPayload> s0, s1;
        s0.as_master();
        s1.as_master();
        s0.payload = p0; s0.valid = v0;
        s1.payload = p1; s1.valid = v1;
        std::array<ch_stream<GapNestedPayload>, 2> ins = {s0, s1};

        auto m = stream_mux<2, GapNestedPayload>(ins, sel);
        m.output_stream.ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(a0, 0x12); sim.set_value(lo0, 0x3); sim.set_value(hi0, 0x5);
        sim.set_value(a1, 0x34); sim.set_value(lo1, 0x9); sim.set_value(hi1, 0xC);
        sim.set_value(v0, 1); sim.set_value(v1, 1);
        sim.set_value(consumer, 1);

        sim.set_value(sel, 0);
        sim.tick();
        REQUIRE(u64of(sim, m.output_stream.valid) == 1);
        REQUIRE(u64of(sim, m.output_stream.payload.a) == 0x12);
        REQUIRE(u64of(sim, m.output_stream.payload.in.lo) == 0x3);
        REQUIRE(u64of(sim, m.output_stream.payload.in.hi) == 0x5);

        sim.set_value(sel, 1);
        sim.tick();
        REQUIRE(u64of(sim, m.output_stream.valid) == 1);
        REQUIRE(u64of(sim, m.output_stream.payload.a) == 0x34);
        REQUIRE(u64of(sim, m.output_stream.payload.in.lo) == 0x9);
        REQUIRE(u64of(sim, m.output_stream.payload.in.hi) == 0xC);
    }

    // ── demux ──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_demux");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> lo(0), hi(0);
        ch_bool valid(false), consumer(false);
        ch_uint<1> sel(0_d);

        GapNestedPayload p;
        p.a = a; p.in.lo = lo; p.in.hi = hi;

        ch_stream<GapNestedPayload> in;
        in.as_master();
        in.payload = p;
        in.valid = valid;

        auto d = stream_demux<GapNestedPayload, 2>(in, sel);
        d.output_streams[0].ready <<= consumer;
        d.output_streams[1].ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x77); sim.set_value(lo, 0xB); sim.set_value(hi, 0x2);
        sim.set_value(valid, 1);
        sim.set_value(sel, 1);
        sim.set_value(consumer, 1);
        sim.tick();
        REQUIRE(u64of(sim, d.output_streams[1].valid) == 1);
        REQUIRE(u64of(sim, d.output_streams[0].valid) == 0);
        REQUIRE(u64of(sim, d.output_streams[1].payload.a) == 0x77);
        REQUIRE(u64of(sim, d.output_streams[1].payload.in.lo) == 0xB);
        REQUIRE(u64of(sim, d.output_streams[1].payload.in.hi) == 0x2);
    }

    // ── pipes（m2s / s2m / half）──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_pipes");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> lo(0), hi(0);
        ch_bool valid(false);

        GapNestedPayload p;
        p.a = a; p.in.lo = lo; p.in.hi = hi;

        ch_stream<GapNestedPayload> in_m2s, in_s2m, in_half;
        in_m2s.as_master();
        in_s2m.as_master();
        in_half.as_master();
        in_m2s.payload = p; in_m2s.valid = valid;
        in_s2m.payload = p; in_s2m.valid = valid;
        in_half.payload = p; in_half.valid = valid;

        auto m2s = stream_m2s_pipe(in_m2s);
        auto s2m = stream_s2m_pipe(in_s2m);
        auto half = stream_half_pipe(in_half);

        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x66);
        sim.set_value(lo, 0xA);
        sim.set_value(hi, 0x3);
        sim.set_value(valid, 1);
        sim.tick();
        REQUIRE(u64of(sim, s2m.output.valid) == 1);
        REQUIRE(u64of(sim, s2m.output.payload.a) == 0x66);
        REQUIRE(u64of(sim, s2m.output.payload.in.lo) == 0xA);
        REQUIRE(u64of(sim, s2m.output.payload.in.hi) == 0x3);
        sim.tick();
        REQUIRE(u64of(sim, m2s.output.valid) == 1);
        REQUIRE(u64of(sim, m2s.output.payload.a) == 0x66);
        REQUIRE(u64of(sim, m2s.output.payload.in.lo) == 0xA);
        REQUIRE(u64of(sim, m2s.output.payload.in.hi) == 0x3);
        REQUIRE(u64of(sim, half.output.valid) == 1);
        REQUIRE(u64of(sim, half.output.payload.a) == 0x66);
        REQUIRE(u64of(sim, half.output.payload.in.lo) == 0xA);
        REQUIRE(u64of(sim, half.output.payload.in.hi) == 0x3);
    }
}

TEST_CASE("StreamGap: nested Bundle payload fork/join/arbiter/join_combine",
          "[chlib][stream][gap][v3][bundle][nested]") {
    // ── fork（同步）──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_fork");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a(0);
        ch_uint<4> lo(0), hi(0);
        ch_bool valid(false);

        GapNestedPayload p;
        p.a = a; p.in.lo = lo; p.in.hi = hi;

        ch_stream<GapNestedPayload> in;
        in.as_master();
        in.payload = p;
        in.valid = valid;

        auto f = stream_fork<GapNestedPayload, 2>(in);
        ch::Simulator sim(ctx.get());
        sim.set_value(a, 0x21);
        sim.set_value(lo, 0x4);
        sim.set_value(hi, 0xD);
        sim.set_value(valid, 1);
        sim.tick();
        REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
        REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
        REQUIRE(u64of(sim, f.output_streams[0].payload.a) == 0x21);
        REQUIRE(u64of(sim, f.output_streams[1].payload.in.lo) == 0x4);
        REQUIRE(u64of(sim, f.output_streams[1].payload.in.hi) == 0xD);
    }

    // ── join（同型）──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_join");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a0(0), a1(0);
        ch_bool v0(false), v1(false), consumer(false);
        GapNestedPayload p0, p1;
        p0.a = a0; p1.a = a1;
        p0.in.lo = ch_uint<4>(0_d);
        p0.in.hi = ch_uint<4>(0_d);
        p1.in.lo = ch_uint<4>(0_d);
        p1.in.hi = ch_uint<4>(0_d);

        ch_stream<GapNestedPayload> s0, s1;
        s0.as_master();
        s1.as_master();
        s0.payload = p0; s0.valid = v0;
        s1.payload = p1; s1.valid = v1;
        std::array<ch_stream<GapNestedPayload>, 2> ins = {s0, s1};

        auto jn = stream_join<GapNestedPayload, 2>(ins);
        jn.output_stream.ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(a0, 0xAB);
        sim.set_value(a1, 0xCD);
        sim.set_value(v0, 1);
        sim.set_value(v1, 1);
        sim.set_value(consumer, 1);
        sim.tick();
        REQUIRE(u64of(sim, jn.output_stream.valid) == 1);
        REQUIRE(u64of(sim, jn.output_stream.payload.a) == 0xAB);
        REQUIRE(u64of(sim, jn.input_streams[0].ready) == 1);
        REQUIRE(u64of(sim, jn.input_streams[1].ready) == 1);
    }

    // ── arbiter（priority = 高索引优先）──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_arb");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> a0(0), a1(0);
        ch_bool v0(false), v1(false);
        GapNestedPayload p0, p1;
        p0.a = a0; p1.a = a1;
        p0.in.lo = ch_uint<4>(0_d);
        p0.in.hi = ch_uint<4>(0_d);
        p1.in.lo = ch_uint<4>(0_d);
        p1.in.hi = ch_uint<4>(0_d);

        ch_stream<GapNestedPayload> s0, s1;
        s0.as_master();
        s1.as_master();
        s0.payload = p0; s0.valid = v0;
        s1.payload = p1; s1.valid = v1;
        std::array<ch_stream<GapNestedPayload>, 2> ins = {s0, s1};

        auto arb = stream_arbiter_priority<GapNestedPayload, 2>(ins);

        ch::Simulator sim(ctx.get());
        sim.set_value(a0, 0x11);
        sim.set_value(a1, 0x22);
        sim.set_value(v0, 1);
        sim.set_value(v1, 1);
        sim.tick();
        REQUIRE(u64of(sim, arb.output_stream.valid) == 1);
        REQUIRE(u64of(sim, arb.output_stream.payload.a) == 0x22);
        REQUIRE(u64of(sim, arb.selected) == 1);
    }

    // ── join_combine（嵌套 Bundle 输出 + 嵌套 Bundle 输入）──
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v3_nested_join_combine");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> x(0);
        ch_uint<4> lo(0), hi(0);
        ch_bool vx(false), vin(false), consumer(false);

        GapNestedInner inner;
        inner.lo = lo;
        inner.hi = hi;

        ch_stream<ch_uint<8>> sx;
        ch_stream<GapNestedInner> sinner;
        sx.as_master();
        sinner.as_master();
        sx.payload = x;
        sx.valid = vx;
        sinner.payload = inner;
        sinner.valid = vin;

        auto jc = stream_join_combine<GapNestedPayload>(std::make_tuple(sx, sinner));
        jc.output_stream.ready <<= consumer;

        ch::Simulator sim(ctx.get());
        sim.set_value(x, 0x74);
        sim.set_value(lo, 0x9);
        sim.set_value(hi, 0xD);
        sim.set_value(vx, 1);
        sim.set_value(vin, 1);
        sim.set_value(consumer, 1);
        sim.tick();
        REQUIRE(u64of(sim, jc.output_stream.valid) == 1);
        REQUIRE(u64of(sim, jc.output_stream.payload.a) == 0x74);
        REQUIRE(u64of(sim, jc.output_stream.payload.in.lo) == 0x9);
        REQUIRE(u64of(sim, jc.output_stream.payload.in.hi) == 0xD);
        REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 1);
        REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 1);

        // 错拍：x 无效 ⇒ output.valid=0；x.ready = out.ready & inner.valid = 1，
        // inner.ready = out.ready & x.valid = 0
        sim.set_value(vx, 0);
        sim.tick();
        REQUIRE(u64of(sim, jc.output_stream.valid) == 0);
        REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 1);
        REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 0);
    }
}

// ===========================================================================
// V4：仲裁策略 × 锁
// ===========================================================================
TEST_CASE("StreamGap: arbiter lowerFirst picks lowest valid index",
          "[chlib][stream][gap][v4][arbiter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v4_lower_first");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), v2(false), consumer(false);
    std::array<ch_stream<ch_uint<8>>, 3> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0xA0);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0xA1);
    ins[2].valid = v2; ins[2].payload = ch_uint<8>(0xA2);

    auto r = stream_arbiter_lower_first<ch_uint<8>, 3>(ins);
    r.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(consumer, 1);
    sim.set_value(v0, 1); sim.set_value(v1, 1); sim.set_value(v2, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 0);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xA0);
    REQUIRE(u64of(sim, r.output_stream.valid) == 1);
    REQUIRE(u64of(sim, r.input_streams[0].ready) == 1);
    REQUIRE(u64of(sim, r.input_streams[1].ready) == 0);

    sim.set_value(v0, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xA1);
    REQUIRE(u64of(sim, r.input_streams[1].ready) == 1);

    sim.set_value(v1, 0); sim.set_value(v2, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.output_stream.valid) == 0);
    REQUIRE(u64of(sim, r.input_streams[0].ready) == 0);
    REQUIRE(u64of(sim, r.input_streams[1].ready) == 0);
    REQUIRE(u64of(sim, r.input_streams[2].ready) == 0);
}

TEST_CASE("StreamGap: arbiter sequentialOrder strict order + head-of-line block",
          "[chlib][stream][gap][v4][arbiter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v4_seq");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), v2(false), consumer(false);
    std::array<ch_stream<ch_uint<8>>, 3> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0xB0);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0xB1);
    ins[2].valid = v2; ins[2].payload = ch_uint<8>(0xB2);

    auto r = stream_arbiter_sequential_order<ch_uint<8>, 3>(ins);
    r.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    // 初始 expected=0；0 无 valid 时阻塞 1/2（头阻塞）
    sim.set_value(v0, 0); sim.set_value(v1, 1); sim.set_value(v2, 1);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 0);
    REQUIRE(u64of(sim, r.output_stream.valid) == 0);
    REQUIRE(u64of(sim, r.input_streams[0].ready) == 0);
    REQUIRE(u64of(sim, r.input_streams[1].ready) == 0);
    REQUIRE(u64of(sim, r.input_streams[2].ready) == 0);

    // 0 有效但消费端不就绪 ⇒ 不推进
    sim.set_value(v0, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 0);
    REQUIRE(u64of(sim, r.output_stream.valid) == 1);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xB0);
    REQUIRE(u64of(sim, r.input_streams[0].ready) == 0);

    // 消费端就绪 ⇒ fire，expected 推进到 1（观测为下一拍状态）
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xB1);
    REQUIRE(u64of(sim, r.output_stream.valid) == 1);
    REQUIRE(u64of(sim, r.input_streams[1].ready) == 1);

    // 期望口 1 无有效 ⇒ 阻塞 2（头阻塞契约）
    sim.set_value(v1, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.valid) == 0);
    REQUIRE(u64of(sim, r.input_streams[2].ready) == 0);

    // 1 有效 ⇒ fire ⇒ expected 推进到 2
    sim.set_value(v1, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 2);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xB2);
    REQUIRE(u64of(sim, r.input_streams[2].ready) == 1);

    // 2 有效 ⇒ fire ⇒ 回绕到 0
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 0);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xB0);
}

TEST_CASE("StreamGap: arbiter roundRobin + transactionLock matrix",
          "[chlib][stream][gap][v4][arbiter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v4_rr_lock");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), v2(false), consumer(false);
    std::array<ch_stream<ch_uint<8>>, 3> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0xC0);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0xC1);
    ins[2].valid = v2; ins[2].payload = ch_uint<8>(0xC2);

    auto r = stream_arbiter_engine<ch_uint<8>, 3,
                                   stream_arbiter_policy::round_robin,
                                   stream_arbiter_lock_mode::transaction_lock>(ins);
    r.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    // 全部有效、消费端不就绪：首拍轮转（L=0 ⇒ start=1）选中 1，锁被捕获
    sim.set_value(v0, 1); sim.set_value(v1, 1); sim.set_value(v2, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xC1);
    REQUIRE(u64of(sim, r.output_stream.valid) == 1);

    // stall 期：仅 2 有效 ⇒ 锁定保持通道 1（valid=0 也不换人）
    sim.set_value(v0, 0); sim.set_value(v1, 0); sim.set_value(v2, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.valid) == 0);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xC1);

    // 全部恢复有效 + 消费端就绪 ⇒ 锁释放，last_grant 推进到 1 ⇒ 下一拍选 2
    sim.set_value(v0, 1); sim.set_value(v1, 1); sim.set_value(v2, 1);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 2);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xC2);
    REQUIRE(u64of(sim, r.input_streams[2].ready) == 1);
}

TEST_CASE("StreamGap: arbiter lowerFirst + transactionLock holds selection during stall",
          "[chlib][stream][gap][v4][arbiter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v4_lf_lock");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), consumer(false);
    std::array<ch_stream<ch_uint<8>>, 2> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0xD0);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0xD1);

    auto r = stream_arbiter_engine<ch_uint<8>, 2,
                                   stream_arbiter_policy::lower_first,
                                   stream_arbiter_lock_mode::transaction_lock>(ins);
    r.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(v0, 0); sim.set_value(v1, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, r.selected) == 1); // lowerFirst among valid {1} = 1，锁捕获
    sim.set_value(v0, 1); sim.set_value(v1, 1);
    sim.tick();
    // 锁定通道 1（即使 0 更低位有效也不抢）
    REQUIRE(u64of(sim, r.selected) == 1);
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xD1);
    sim.set_value(consumer, 1);
    sim.tick(); // 释放锁并推进
    REQUIRE(u64of(sim, r.output_stream.payload) == 0xD0); // 解锁后 lowerFirst 选 0
    REQUIRE(u64of(sim, r.selected) == 0);
}

// ===========================================================================
// V5：异步 fork（D3.6 方程）
// ===========================================================================
TEST_CASE("StreamGap: async fork per-output independent consumption",
          "[chlib][stream][gap][v5][fork]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v5_async_fork");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false), r0(false), r1(false);
    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = valid;

    auto f = stream_fork<ch_uint<8>, 2>(in, false);
    f.output_streams[0].ready <<= r0;
    f.output_streams[1].ready <<= r1;

    ch::Simulator sim(ctx.get());
    // 模型（consumed c0,c1）：
    //  pre: valid_i = iv & !c_i ; all_ready = (c0|r0)&(c1|r1) ; in_fire = iv & all_ready
    //  c_i' = in_fire ? 0 : (c_i | (valid_i & r_i))
    //  观测: out_valid_i = iv & !c_i' ; in_ready = (c0'|r0)&(c1'|r1)
    sim.set_value(payload, 0x11);
    sim.set_value(valid, 1);
    sim.set_value(r0, 1);
    sim.set_value(r1, 1);
    sim.tick(); // t1: 双输出同时消费 + 输入 fire ⇒ c'=(0,0)
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].payload) == 0x11);
    REQUIRE(u64of(sim, in.ready) == 1);

    // t2: r0=1, r1=0 ⇒ 只有输出 0 消费；输入不就绪（输出 1 待消费）
    sim.set_value(payload, 0x22);
    sim.set_value(r0, 1);
    sim.set_value(r1, 0);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 0); // 已消费
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1); // 仍待消费
    REQUIRE(u64of(sim, f.output_streams[1].payload) == 0x22);

    // t3: r1=1 ⇒ 输出 1 消费完，输入 fire 并清除全部 consumed
    sim.set_value(r0, 1);
    sim.set_value(r1, 1);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].payload) == 0x22);

    // t4: 新事务（上游换 payload）
    sim.set_value(payload, 0x44);
    sim.tick();
    REQUIRE(u64of(sim, f.output_streams[0].payload) == 0x44);
    REQUIRE(u64of(sim, f.output_streams[1].payload) == 0x44);

    // t5: r0=0, r1=1 ⇒ 输出 1 消费、输出 0 待消费
    sim.set_value(payload, 0x55);
    sim.set_value(r0, 0);
    sim.set_value(r1, 1);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 0);
    REQUIRE(u64of(sim, f.output_streams[0].payload) == 0x55);

    // t6: r0=1, r1=1 ⇒ 输出 0 消费完，in.fire 清 consumed
    sim.set_value(r0, 1);
    sim.set_value(r1, 1);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
}

TEST_CASE("StreamGap: async fork reset boundary clears consumed",
          "[chlib][stream][gap][v5][fork][reset]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v5_async_fork_reset");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false), r0(false), r1(false);
    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = valid;

    auto f = stream_fork<ch_uint<8>, 2>(in, false);
    f.output_streams[0].ready <<= r0;
    f.output_streams[1].ready <<= r1;

    ch::Simulator sim(ctx.get());
    // 进入部分消费状态：输出 0 已消费，输出 1 待消费（consumed[0]=1）
    sim.set_value(payload, 0x11);
    sim.set_value(valid, 1);
    sim.set_value(r0, 1);
    sim.set_value(r1, 0);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 0);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);

    // 复位边界：寄存器态清零 ⇒ consumed[0] 回到 0（两路重新呈现同一笔输入）
    sim.reset();
    sim.set_value(payload, 0x22);
    sim.set_value(valid, 1);
    sim.set_value(r0, 0);
    sim.set_value(r1, 0);
    sim.tick();
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].payload) == 0x22);
    REQUIRE(u64of(sim, f.output_streams[1].payload) == 0x22);
    REQUIRE(u64of(sim, in.ready) == 0);

    // 复位后正常事务仍可完成（同拍全消费 ⇒ in.fire 清 consumed）
    sim.set_value(r0, 1);
    sim.set_value(r1, 1);
    sim.tick();
    REQUIRE(u64of(sim, in.ready) == 1);
    REQUIRE(u64of(sim, f.output_streams[0].valid) == 1);
    REQUIRE(u64of(sim, f.output_streams[1].valid) == 1);
}

// ===========================================================================
// V6：Safe-select Mux/Demux（joinSel 式全同步握手）
// ===========================================================================
TEST_CASE("StreamGap: safe-select mux joinSel handshake + out-of-range",
          "[chlib][stream][gap][v6][mux]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v6_safe_mux");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), v2(false), sv(false);
    ch_uint<2> sel_idx(0_d);
    ch_bool consumer(false);

    std::array<ch_stream<ch_uint<8>>, 3> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0x10);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0x20);
    ins[2].valid = v2; ins[2].payload = ch_uint<8>(0x30);

    ch_stream<ch_uint<2>> sel;
    sel.as_master();
    sel.payload = sel_idx;
    sel.valid = sv;

    auto m = stream_mux_with_select<3, ch_uint<8>>(ins, sel);
    m.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(v0, 1); sim.set_value(v1, 1); sim.set_value(v2, 1);
    sim.set_value(sv, 1);
    sim.set_value(sel_idx, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    // out.ready=0 ⇒ select 不消费；out.valid=in[1].valid；payload=in[1]
    REQUIRE(u64of(sim, m.output_stream.valid) == 1);
    REQUIRE(u64of(sim, m.output_stream.payload) == 0x20);
    REQUIRE(u64of(sim, sel.ready) == 0);
    REQUIRE(u64of(sim, ins[0].ready) == 0);
    REQUIRE(u64of(sim, ins[1].ready) == 0);
    REQUIRE(u64of(sim, ins[2].ready) == 0);

    // out.ready=1 ⇒ 选中输入与 select 同拍消费
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 1);
    REQUIRE(u64of(sim, m.output_stream.payload) == 0x20);
    REQUIRE(u64of(sim, sel.ready) == 1);
    REQUIRE(u64of(sim, ins[1].ready) == 1);
    REQUIRE(u64of(sim, ins[0].ready) == 0);
    REQUIRE(u64of(sim, ins[2].ready) == 0);

    // sel.valid=0 ⇒ out.valid=0 且全部 input.ready=0
    sim.set_value(sv, 0);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 0);
    REQUIRE(u64of(sim, ins[0].ready) == 0);
    REQUIRE(u64of(sim, ins[1].ready) == 0);
    REQUIRE(u64of(sim, ins[2].ready) == 0);

    // 越界 select（3 >= N_INPUTS=3）⇒ out.valid=0、全 input.ready=0、sel.ready=0
    sim.set_value(sv, 1);
    sim.set_value(sel_idx, 3);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 0);
    REQUIRE(u64of(sim, sel.ready) == 0);
    REQUIRE(u64of(sim, ins[0].ready) == 0);
    REQUIRE(u64of(sim, ins[1].ready) == 0);
    REQUIRE(u64of(sim, ins[2].ready) == 0);

    // sel.valid=1 但 in[1].valid=0 ⇒ out.valid=0，sel.ready=0
    sim.set_value(sel_idx, 1);
    sim.set_value(v1, 0);
    sim.tick();
    REQUIRE(u64of(sim, m.output_stream.valid) == 0);
    REQUIRE(u64of(sim, sel.ready) == 0);
}

TEST_CASE("StreamGap: safe-select demux joinSel handshake + out-of-range",
          "[chlib][stream][gap][v6][demux]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v6_safe_demux");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool iv(false), sv(false);
    ch_uint<2> sel_idx(0_d);
    ch_bool r0(false), r1(false), r2(false);

    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = iv;

    ch_stream<ch_uint<2>> sel;
    sel.as_master();
    sel.payload = sel_idx;
    sel.valid = sv;

    auto d = stream_demux_with_select<ch_uint<8>, 3>(in, sel);
    d.output_streams[0].ready <<= r0;
    d.output_streams[1].ready <<= r1;
    d.output_streams[2].ready <<= r2;

    ch::Simulator sim(ctx.get());
    sim.set_value(payload, 0x77);
    sim.set_value(iv, 1);
    sim.set_value(sv, 1);
    sim.set_value(sel_idx, 1);
    sim.set_value(r0, 1); sim.set_value(r1, 1); sim.set_value(r2, 1);
    sim.tick();
    REQUIRE(u64of(sim, d.output_streams[1].valid) == 1);
    REQUIRE(u64of(sim, d.output_streams[1].payload) == 0x77);
    REQUIRE(u64of(sim, d.output_streams[0].valid) == 0);
    REQUIRE(u64of(sim, d.output_streams[2].valid) == 0);
    REQUIRE(u64of(sim, in.ready) == 1);
    REQUIRE(u64of(sim, sel.ready) == 1);

    // 被选输出 ready=0 ⇒ 输入与 select 均不消费
    sim.set_value(r1, 0);
    sim.tick();
    REQUIRE(u64of(sim, d.output_streams[1].valid) == 1);
    REQUIRE(u64of(sim, d.output_streams[1].payload) == 0x77);
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, sel.ready) == 0);

    // sel.valid=0 ⇒ 全输出 valid=0、in.ready=0、sel.ready=0
    sim.set_value(r1, 1);
    sim.set_value(sv, 0);
    sim.tick();
    REQUIRE(u64of(sim, d.output_streams[0].valid) == 0);
    REQUIRE(u64of(sim, d.output_streams[1].valid) == 0);
    REQUIRE(u64of(sim, d.output_streams[2].valid) == 0);
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, sel.ready) == 0);

    // 越界 select ⇒ 对称处理
    sim.set_value(sv, 1);
    sim.set_value(sel_idx, 3);
    sim.tick();
    REQUIRE(u64of(sim, d.output_streams[0].valid) == 0);
    REQUIRE(u64of(sim, d.output_streams[1].valid) == 0);
    REQUIRE(u64of(sim, d.output_streams[2].valid) == 0);
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, sel.ready) == 0);
}

// ===========================================================================
// V7：TransactionExtender / TransactionCounter
// ===========================================================================
TEST_CASE("StreamGap: transaction extender Idle→Working→done→Idle",
          "[chlib][stream][gap][v7][transaction]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v7_extender");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_uint<4> cnt(0);
    ch_bool iv(false), consumer(false);

    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = iv;

    auto ext = stream_transaction_extender<ch_uint<8>, 4>(
        in, cnt, [](ch_uint<4> id, ch_uint<8> p, ch_bool last) {
            return ch::core::select(
                last, ch_uint<8>(p | ch_uint<8>(0x80)),
                ch_uint<8>(p ^ ch_uint<8>(id)));
        });
    ext.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    // t1: Idle
    sim.set_value(payload, 0x10);
    sim.set_value(cnt, 2);
    sim.set_value(iv, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 0);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 0);
    REQUIRE(u64of(sim, in.ready) == 1);

    // t2: input.fire 拍捕获 payload & count（consumer=0 ⇒ 先看 working/id=0）
    sim.set_value(iv, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0x10); // id=0, last=0 ⇒ 0x10^0
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, ext.done) == 0);

    // t3: consumer=1 ⇒ id 推进到 1（观测下一拍的 id=1 输出）
    sim.set_value(iv, 0); // working 期 input 被忽略
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0x11); // 0x10 ^ 1
    REQUIRE(u64of(sim, in.ready) == 0);
    REQUIRE(u64of(sim, ext.done) == 0);

    // t4: id 推进到 2 == count ⇒ last 输出（done=1 在本拍 fire）
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0x90); // 0x10 | 0x80
    REQUIRE(u64of(sim, ext.done) == 1);

    // t5: 回 Idle（1 拍气泡）
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 0);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 0);
    REQUIRE(u64of(sim, in.ready) == 1);

    // t6: count=0 边界（输出 1 笔 last）
    sim.set_value(payload, 0x20);
    sim.set_value(cnt, 0);
    sim.set_value(iv, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0xA0);
    REQUIRE(u64of(sim, ext.done) == 0);
    sim.set_value(iv, 0);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 0);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 0);
}

TEST_CASE("StreamGap: transaction counter Idle/Working/done/available + count=0",
          "[chlib][stream][gap][v7][transaction]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v7_counter");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool trigger(false), target(false);
    ch_uint<4> cnt(0);

    auto c = stream_transaction_counter<4>(trigger, target, cnt);
    ch::Simulator sim(ctx.get());

    // t1: trigger 捕获 count=2，进入 working
    sim.set_value(trigger, 1);
    sim.set_value(target, 0);
    sim.set_value(cnt, 2);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    REQUIRE(u64of(sim, c.value) == 0);
    REQUIRE(u64of(sim, c.last) == 0);
    REQUIRE(u64of(sim, c.done) == 0);
    REQUIRE(u64of(sim, c.available) == 0);

    // t2: target 1 ⇒ counter 0→1
    sim.set_value(trigger, 0);
    sim.set_value(target, 1);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    REQUIRE(u64of(sim, c.value) == 1);
    REQUIRE(u64of(sim, c.last) == 0);
    REQUIRE(u64of(sim, c.done) == 0);

    // t3: target 1 ⇒ counter 1→2（count+1 = 3 笔中的第 2 笔）
    sim.tick();
    REQUIRE(u64of(sim, c.value) == 2);
    REQUIRE(u64of(sim, c.last) == 1);

    // t4: last & target ⇒ done 并清 counter/working（第 3 笔）
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 0);
    REQUIRE(u64of(sim, c.value) == 0);
    REQUIRE(u64of(sim, c.last) == 0);
    REQUIRE(u64of(sim, c.done) == 0);
    REQUIRE(u64of(sim, c.available) == 1);

    // count=0：1 次 target fire 即 done
    sim.set_value(trigger, 1);
    sim.set_value(target, 0);
    sim.set_value(cnt, 0);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    sim.set_value(trigger, 0);
    sim.set_value(target, 1);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 0);
    REQUIRE(u64of(sim, c.value) == 0);
    REQUIRE(u64of(sim, c.available) == 1);
}

// ===========================================================================
// V8：WidthAdapter order / padding
// ===========================================================================
TEST_CASE("StreamGap: width adapter HIGHER_FIRST placement + order",
          "[chlib][stream][gap][v8][width_adapter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v8_higher");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_bool valid(false), out_ready(false);
    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = valid;

    auto out = stream_narrow_to_wide<ch_uint<32>, ch_uint<8>,
                                     stream_width_order::HIGHER_FIRST>(in);
    out.ready <<= out_ready;

    ch::Simulator sim(ctx.get());
    // 与 kN2w 同激励；HIGHER_FIRST：第 k 个窄字放 (RATIO-1-k)*NB ⇒ 0xF0E1D2C3
    sim.set_value(out_ready, 1);
    sim.set_value(valid, 1);
    const uint64_t ws[4] = {0xF0, 0xE1, 0xD2, 0xC3};
    for (int i = 0; i < 3; ++i) {
        sim.set_value(payload, ws[i]);
        sim.tick();
        REQUIRE(u64of(sim, out.valid) == 0);
    }
    sim.set_value(payload, ws[3]);
    sim.tick();
    REQUIRE(u64of(sim, out.valid) == 1);
    REQUIRE(u64of(sim, out.payload) == 0xF0E1D2C3u);
}

TEST_CASE("StreamGap: width adapter padding=true non-integer ratio",
          "[chlib][stream][gap][v8][width_adapter][padding]") {
    // narrow→wide: 8 wide / 3 narrow => RATIO=3
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v8_pad_n2w");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<3> payload(0);
        ch_bool valid(false), out_ready(false);
        ch_stream<ch_uint<3>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;
        auto out = stream_narrow_to_wide<ch_uint<8>, ch_uint<3>,
                                         stream_width_order::LOWER_FIRST, true>(
            in);
        out.ready <<= out_ready;

        ch::Simulator sim(ctx.get());
        sim.set_value(out_ready, 1);
        sim.set_value(valid, 1);
        // w0=5 (101) at [0,3); w1=3 (011) at [3,6); w2=7 (111) at [6,9)
        // 截断到 8 位: 5 | (3<<3) | (7<<6) = 477 & 0xFF = 0xDD
        sim.set_value(payload, 5);
        sim.tick();
        sim.set_value(payload, 3);
        sim.tick();
        sim.set_value(payload, 7);
        sim.tick();
        REQUIRE(u64of(sim, out.valid) == 1);
        REQUIRE(u64of(sim, out.payload) == 0xDDu);
    }
    // narrow→wide HIGHER_FIRST padding: 截断高位 + 未覆盖位 0
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v8_pad_n2w_hi");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<3> payload(0);
        ch_bool valid(false), out_ready(false);
        ch_stream<ch_uint<3>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;
        auto out = stream_narrow_to_wide<ch_uint<8>, ch_uint<3>,
                                         stream_width_order::HIGHER_FIRST, true>(
            in);
        out.ready <<= out_ready;

        ch::Simulator sim(ctx.get());
        sim.set_value(out_ready, 1);
        sim.set_value(valid, 1);
        // w0=101 at (3-1-0)*3=6 ⇒ bits6..7 = low2(101)=01 → 0x40
        // w1=011 at 3 ⇒ 0x18 ; w2=111 at 0 ⇒ 0x07 ⇒ 0x5F
        sim.set_value(payload, 5);
        sim.tick();
        sim.set_value(payload, 3);
        sim.tick();
        sim.set_value(payload, 7);
        sim.tick();
        REQUIRE(u64of(sim, out.valid) == 1);
        REQUIRE(u64of(sim, out.payload) == 0x5Fu);
    }
    // wide→narrow padding: 8 wide / 3 narrow, wide = 0xDD
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v8_pad_w2n");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> payload(0);
        ch_bool valid(false), out_ready(false);
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;
        auto out = stream_wide_to_narrow<ch_uint<3>, ch_uint<8>,
                                         stream_width_order::LOWER_FIRST, true>(
            in);
        out.ready <<= out_ready;

        ch::Simulator sim(ctx.get());
        sim.set_value(out_ready, 1);
        sim.set_value(payload, 0xDD);
        sim.set_value(valid, 1);
        sim.tick(); // 装载 ⇒ 第 0 字 = bits[0..2] = 5
        REQUIRE(u64of(sim, out.valid) == 1);
        REQUIRE(u64of(sim, out.payload) == 5);
        sim.set_value(valid, 0);
        sim.tick(); // 第 1 字 = bits[3..5] = 3
        REQUIRE(u64of(sim, out.payload) == 3);
        sim.tick(); // 第 2 字 = bits[6..8] = 3（高位补 0）
        REQUIRE(u64of(sim, out.payload) == 3);
        sim.tick(); // 拆完
        REQUIRE(u64of(sim, out.valid) == 0);
    }
    // wide→narrow HIGHER_FIRST padding: 输出顺序 (3,3,5)
    {
        auto ctx = std::make_unique<ch::core::context>("gap_v8_pad_w2n_hi");
        ch::core::ctx_swap sw(ctx.get());

        ch_uint<8> payload(0);
        ch_bool valid(false), out_ready(false);
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;
        auto out = stream_wide_to_narrow<ch_uint<3>, ch_uint<8>,
                                         stream_width_order::HIGHER_FIRST, true>(
            in);
        out.ready <<= out_ready;
        ch::Simulator sim(ctx.get());
        sim.set_value(out_ready, 1);
        sim.set_value(payload, 0xDD);
        sim.set_value(valid, 1);
        sim.tick();
        REQUIRE(u64of(sim, out.payload) == 3);
        sim.set_value(valid, 0);
        sim.tick();
        REQUIRE(u64of(sim, out.payload) == 3);
        sim.tick();
        REQUIRE(u64of(sim, out.payload) == 5);
    }
}

TEST_CASE("StreamGap: width adapter large-width shift no 8-bit overflow",
          "[chlib][stream][gap][v8][width_adapter]") {
    // narrow→wide 256-bit from 8-bit: last shift = 31*8 = 248 (>255? no);
    // 32 words ⇒ k*8 = 248 fits 8 bits; use 520-bit wide from 8-bit to exceed 255
    auto ctx = std::make_unique<ch::core::context>("gap_v8_large_shift");
    ch::core::ctx_swap sw(ctx.get());

    // 512-bit wide from 8-bit: 64 words; last placement = 63*8 = 504 > 255
    ch_uint<8> payload(0);
    ch_bool valid(false), out_ready(false);
    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = valid;
    auto out = stream_narrow_to_wide<ch_uint<512>, ch_uint<8>>(in);
    out.ready <<= out_ready;
    // 在 Simulator 构造前建表达式节点（高 8 位 [504..511]）
    ch_uint<512> op = out.payload;
    auto hi = bits<8>(op, 504);

    ch::Simulator sim(ctx.get());
    sim.set_value(out_ready, 1);
    sim.set_value(valid, 1);
    for (int i = 0; i < 63; ++i) {
        sim.set_value(payload, 0);
        sim.tick();
    }
    sim.set_value(payload, 0xAB);
    sim.tick();
    REQUIRE(u64of(sim, out.valid) == 1);
    // 第 63 个窄字落在 bit 504..511 ⇒ 高字节 = 0xAB
    REQUIRE(static_cast<uint64_t>(sim.get_value(hi)) == 0xAB);
}

TEST_CASE("StreamGap: width adapter wide->narrow large-width shift no 8-bit overflow",
          "[chlib][stream][gap][v8][width_adapter]") {
    // 512-bit wide from 8-bit narrow: 64 words; last slice shift = 63*8 = 504 > 255
    auto ctx = std::make_unique<ch::core::context>("gap_v8_large_shift_w2n");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool valid(false), out_ready(false);
    ch_stream<ch_uint<512>> in;
    in.as_master();
    // 高字节 0xAB 位于 bit 504..511
    in.payload = ch_uint<512>(0xAB) << ch_uint<10>(504);
    in.valid = valid;

    auto out = stream_wide_to_narrow<ch_uint<8>, ch_uint<512>>(in);
    out.ready <<= out_ready;

    ch::Simulator sim(ctx.get());
    sim.set_value(out_ready, 1);
    sim.set_value(valid, 1);
    sim.tick(); // 装载：第 0 字 = bits[0..7] = 0
    REQUIRE(u64of(sim, out.valid) == 1);
    REQUIRE(u64of(sim, out.payload) == 0);
    sim.set_value(valid, 0);
    for (int k = 1; k < 64; ++k) {
        sim.tick();
        if (k < 63) {
            REQUIRE(u64of(sim, out.payload) == 0);
        } else {
            // 第 63 个窄字 = bits[504..511] = 0xAB
            REQUIRE(u64of(sim, out.payload) == 0xAB);
        }
    }
    sim.tick();
    REQUIRE(u64of(sim, out.valid) == 0);
}

// ===========================================================================
// V9 / V10：join 缺陷订正 + s2m skid（s2m 见 dual，这里补 join 边界）
// ===========================================================================
TEST_CASE("StreamGap: stream_join ready gating defect fix",
          "[chlib][stream][gap][v9][join]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v9_join");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool v0(false), v1(false), consumer(false);
    std::array<ch_stream<ch_uint<8>>, 2> ins;
    for (auto &s : ins) as_master_helper(s);
    ins[0].valid = v0; ins[0].payload = ch_uint<8>(0x11);
    ins[1].valid = v1; ins[1].payload = ch_uint<8>(0x22);

    auto jn = stream_join<ch_uint<8>, 2>(ins);
    jn.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(consumer, 1);
    // 错拍：只 in0 有效 ⇒ in0.ready 必须为 0（不被误消费），out.valid=0；
    // 缺的 in1 的 ready = out.ready & in0.valid = 1
    sim.set_value(v0, 1);
    sim.set_value(v1, 0);
    sim.tick();
    REQUIRE(u64of(sim, jn.output_stream.valid) == 0);
    REQUIRE(u64of(sim, jn.input_streams[0].ready) == 0);
    REQUIRE(u64of(sim, jn.input_streams[1].ready) == 1);

    // 同拍全有效 ⇒ out.valid=1，两路 ready=out.ready
    sim.set_value(v1, 1);
    sim.tick();
    REQUIRE(u64of(sim, jn.output_stream.valid) == 1);
    REQUIRE(u64of(sim, jn.output_stream.payload) == 0x11);
    REQUIRE(u64of(sim, jn.input_streams[0].ready) == 1);
    REQUIRE(u64of(sim, jn.input_streams[1].ready) == 1);

    // output.ready=0 ⇒ 两路 ready=0
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, jn.input_streams[0].ready) == 0);
    REQUIRE(u64of(sim, jn.input_streams[1].ready) == 0);
}

TEST_CASE("StreamGap: stream_join_combine 3-way heterogeneous + ready gating",
          "[chlib][stream][gap][v9][join][join_combine]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v9_join_combine3");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> x(0);
    ch_uint<4> y(0);
    ch_bool z(false), vx(false), vy(false), vz(false), consumer(false);

    ch_stream<ch_uint<8>> sx;
    ch_stream<ch_uint<4>> sy;
    ch_stream<ch_bool> sz;
    sx.as_master();
    sy.as_master();
    sz.as_master();
    sx.payload = x; sx.valid = vx;
    sy.payload = y; sy.valid = vy;
    sz.payload = z; sz.valid = vz;

    auto jc = stream_join_combine<GapThreeOut>(std::make_tuple(sx, sy, sz));
    jc.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(x, 0x9C);
    sim.set_value(y, 0x5);
    sim.set_value(z, 1);
    sim.set_value(vx, 1);
    sim.set_value(vy, 1);
    sim.set_value(vz, 1);
    sim.set_value(consumer, 1);
    sim.tick();
    REQUIRE(u64of(sim, jc.output_stream.valid) == 1);
    REQUIRE(u64of(sim, jc.output_stream.payload.x) == 0x9C);
    REQUIRE(u64of(sim, jc.output_stream.payload.y) == 0x5);
    REQUIRE(u64of(sim, jc.output_stream.payload.z) == 1);
    REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 1);
    REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 1);
    REQUIRE(u64of(sim, std::get<2>(jc.input_streams).ready) == 1);

    // 错拍：z 无效 ⇒ output.valid=0；
    // ready_i = out.ready & AND_{j≠i} valid[j]
    // x/y: 其余含 z.valid=0 ⇒ 0；z: 其余 x,y 均有效 ⇒ 1
    sim.set_value(vz, 0);
    sim.tick();
    REQUIRE(u64of(sim, jc.output_stream.valid) == 0);
    REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 0);
    REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 0);
    REQUIRE(u64of(sim, std::get<2>(jc.input_streams).ready) == 1);

    // 消费端不就绪 ⇒ 三路 ready 全 0
    sim.set_value(vz, 1);
    sim.set_value(consumer, 0);
    sim.tick();
    REQUIRE(u64of(sim, jc.output_stream.valid) == 1);
    REQUIRE(u64of(sim, std::get<0>(jc.input_streams).ready) == 0);
    REQUIRE(u64of(sim, std::get<1>(jc.input_streams).ready) == 0);
    REQUIRE(u64of(sim, std::get<2>(jc.input_streams).ready) == 0);
}

// ===========================================================================
// V7 补充：连续事务边界（extender 背靠背 + counter done/trigger 同拍）
// ===========================================================================
TEST_CASE("StreamGap: transaction extender back-to-back transactions after idle bubble",
          "[chlib][stream][gap][v7][transaction][extender]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v7_extender_b2b");
    ch::core::ctx_swap sw(ctx.get());

    ch_uint<8> payload(0);
    ch_uint<4> cnt(0);
    ch_bool iv(false), consumer(false);

    ch_stream<ch_uint<8>> in;
    in.as_master();
    in.payload = payload;
    in.valid = iv;

    auto ext = stream_transaction_extender<ch_uint<8>, 4>(
        in, cnt, [](ch_uint<4> id, ch_uint<8> p, ch_bool last) {
            return ch::core::select(
                last, ch_uint<8>(p | ch_uint<8>(0x80)),
                ch_uint<8>(p ^ ch_uint<8>(id)));
        });
    ext.output_stream.ready <<= consumer;

    ch::Simulator sim(ctx.get());
    sim.set_value(consumer, 1);

    // t1: 事务 1（payload=0x10, count=1）在 Idle 接受 → Working id=0（非 last）
    sim.set_value(payload, 0x10);
    sim.set_value(cnt, 1);
    sim.set_value(iv, 1);
    sim.tick();
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0x10);
    REQUIRE(u64of(sim, ext.done) == 0);
    REQUIRE(u64of(sim, in.ready) == 0);

    // 事务 2（payload=0x22, count=0）已在输入准备好，但 Working 期 in.ready=0 ⇒ 不接受
    sim.set_value(payload, 0x22);
    sim.set_value(cnt, 0);
    sim.tick(); // t2: 事务 1 的 id=0 fire → id=1 == count ⇒ last 输出（done=1）
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0x90);
    REQUIRE(u64of(sim, ext.done) == 1);
    REQUIRE(u64of(sim, in.ready) == 0);

    sim.tick(); // t3: 事务 1 last fire ⇒ 回 Idle（1 拍气泡）；事务 2 尚未接受
    REQUIRE(u64of(sim, ext.working) == 0);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 0);
    REQUIRE(u64of(sim, ext.done) == 0);
    REQUIRE(u64of(sim, in.ready) == 1);

    sim.tick(); // t4: Idle 立即接受事务 2（count=0）⇒ 单笔 last 输出
    REQUIRE(u64of(sim, ext.working) == 1);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 1);
    REQUIRE(u64of(sim, ext.output_stream.payload) == 0xA2);
    REQUIRE(u64of(sim, ext.done) == 1);
    REQUIRE(u64of(sim, in.ready) == 0);

    sim.set_value(iv, 0);
    sim.tick(); // t5: 事务 2 last fire ⇒ 回 Idle
    REQUIRE(u64of(sim, ext.working) == 0);
    REQUIRE(u64of(sim, ext.output_stream.valid) == 0);
    REQUIRE(u64of(sim, ext.done) == 0);
}

TEST_CASE("StreamGap: transaction counter done + trigger same cycle starts new transaction",
          "[chlib][stream][gap][v7][transaction][counter]") {
    auto ctx = std::make_unique<ch::core::context>("gap_v7_counter_done_trigger");
    ch::core::ctx_swap sw(ctx.get());

    ch_bool trigger(false), target(false);
    ch_uint<4> cnt(0);

    auto c = stream_transaction_counter<4>(trigger, target, cnt);
    ch::Simulator sim(ctx.get());

    // t1: trigger 捕获 count=1 → working，counter=0
    sim.set_value(trigger, 1);
    sim.set_value(target, 0);
    sim.set_value(cnt, 1);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    REQUIRE(u64of(sim, c.value) == 0);
    REQUIRE(u64of(sim, c.last) == 0);
    REQUIRE(u64of(sim, c.available) == 0);

    // t2: target fire ⇒ counter=1 ⇒ last=(1>=1)，done = last & target_fire = 1
    sim.set_value(trigger, 0);
    sim.set_value(target, 1);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    REQUIRE(u64of(sim, c.value) == 1);
    REQUIRE(u64of(sim, c.last) == 1);
    REQUIRE(u64of(sim, c.done) == 1);
    REQUIRE(u64of(sim, c.available) == 1);

    // t3: done 同拍 trigger（新 count=2）⇒ 旧事务同拍完成，新事务当拍开始
    sim.set_value(trigger, 1);
    sim.set_value(target, 1);
    sim.set_value(cnt, 2);
    sim.tick();
    REQUIRE(u64of(sim, c.working) == 1);
    REQUIRE(u64of(sim, c.value) == 0);
    REQUIRE(u64of(sim, c.last) == 0);
    REQUIRE(u64of(sim, c.done) == 0);
    REQUIRE(u64of(sim, c.available) == 0);

    // t4/t5: 新事务（count=2）计数：1 → 2（last 置位，等待下一次 target 完成）
    sim.set_value(trigger, 0);
    sim.tick();
    REQUIRE(u64of(sim, c.value) == 1);
    REQUIRE(u64of(sim, c.last) == 0);
    sim.tick();
    REQUIRE(u64of(sim, c.value) == 2);
    REQUIRE(u64of(sim, c.last) == 1);
}

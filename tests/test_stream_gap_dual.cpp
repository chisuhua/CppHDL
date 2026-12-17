// tests/test_stream_gap_dual.cpp
//
// ADR-091 stream 接口组件库补全 —— 双后端 parity 判据（新增有状态/契约点）。
// 期望值手推；覆盖 fifo depth/flush · sequential arbiter · async fork ·
// transaction extender · width adapter HIGHER_FIRST · Bundle payload fifo。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"

#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "chlib/stream.h"
#include "chlib/stream_pipeline.h"
#include "chlib/stream_transaction.h"
#include "chlib/stream_width_adapter.h"
#include "component.h"
#include "core/context.h"
#include "simulator.h"

#include <array>
#include <cstdint>
#include <tuple>

#include "bundle/stream_bundle_member_inlines.h"

using namespace ch;
using namespace ch::core;
using namespace chlib;

namespace {

constexpr uint64_t kA = 0xC0;
constexpr uint64_t kB = 0xC1;
constexpr uint64_t kC = 0xC2;

// ===========================================================================
// DUT 1：stream_fifo<8,3> + flush
// ===========================================================================
struct FifoFlushCase {
    uint64_t in_payload, in_valid, flush, consumer;
    uint64_t in_ready, out_valid, out_payload, occ, full, empty;
};

const FifoFlushCase kFifoFlush[] = {
    {0x11, 1, 0, 0, 1, 1, 0x11, 1, 0, 0},
    {0x22, 1, 0, 0, 1, 1, 0x11, 2, 0, 0},
    {0x33, 1, 0, 0, 0, 1, 0x11, 3, 1, 0}, // 满
    {0x44, 1, 0, 0, 0, 1, 0x11, 3, 1, 0}, // 满时写被自保护
    {0x55, 1, 1, 1, 0, 0, 0x11, 0, 0, 1}, // flush 拍：无握手 + 沿后清空
    {0x66, 1, 0, 0, 1, 1, 0x66, 1, 0, 0}, // flush=0 恢复
    {0x00, 0, 0, 1, 1, 0, 0x66, 0, 0, 1},
};

class GapFifoFlushDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> flush;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;
         ch_out<ch_uint<3>> occ;
         ch_out<ch_bool> full;
         ch_out<ch_bool> empty;)

    GapFifoFlushDut(ch::Component *parent = nullptr,
                    const std::string &name = "gap_fifo_flush")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto fifo = stream_fifo<ch_uint<8>, 3>(in,
                                               ch_bool(io().flush.impl()));
        stream_fifo_connect_ready(fifo, ch_bool(io().consumer_ready.impl()));
        io().in_ready = fifo.push_stream.ready;
        io().out_valid = fifo.pop_stream.valid;
        io().out_payload = fifo.pop_stream.payload;
        io().occ = fifo.occupancy;
        io().full = fifo.full;
        io().empty = fifo.empty;
    }
};

// ===========================================================================
// DUT 2：sequentialOrder arbiter
// ===========================================================================
struct SeqCase {
    uint64_t valid_mask, consumer;
    uint64_t selected, out_valid, out_payload;
    uint64_t r0, r1, r2;
};

const SeqCase kSeq[] = {
    {0b110, 1, 0, 0, 0xA0, 0, 0, 0}, // 期望口 0 无 valid ⇒ 头阻塞
    {0b111, 0, 0, 1, 0xA0, 0, 0, 0}, // 消费端不就绪 ⇒ 不推进
    {0b111, 1, 1, 1, 0xA1, 0, 1, 0}, // fire ⇒ 推进到 1
    {0b101, 1, 1, 0, 0xA1, 0, 0, 0}, // 期望口 1 无效 ⇒ 阻塞 2
    {0b111, 1, 2, 1, 0xA2, 0, 0, 1}, // fire ⇒ 推进到 2
    {0b111, 1, 0, 1, 0xA0, 1, 0, 0}, // fire ⇒ 回绕到 0
};

class GapSeqArbDut : public ch::Component {
public:
    __io(ch_in<ch_bool> in0_valid;
         ch_in<ch_uint<8>> in0_payload;
         ch_in<ch_bool> in1_valid;
         ch_in<ch_uint<8>> in1_payload;
         ch_in<ch_bool> in2_valid;
         ch_in<ch_uint<8>> in2_payload;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;
         ch_out<ch_uint<2>> selected;
         ch_out<ch_bool> r0_ready;
         ch_out<ch_bool> r1_ready;
         ch_out<ch_bool> r2_ready;)

    GapSeqArbDut(ch::Component *parent = nullptr,
                 const std::string &name = "gap_seq_arb")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        std::array<ch_stream<ch_uint<8>>, 3> ins;
        for (auto &s : ins) s.as_master();
        ins[0].valid = ch_bool(io().in0_valid.impl());
        ins[0].payload = io().in0_payload;
        ins[1].valid = ch_bool(io().in1_valid.impl());
        ins[1].payload = io().in1_payload;
        ins[2].valid = ch_bool(io().in2_valid.impl());
        ins[2].payload = io().in2_payload;

        auto r = stream_arbiter_sequential_order<ch_uint<8>, 3>(ins);
        io().out_valid = r.output_stream.valid;
        io().out_payload = r.output_stream.payload;
        io().selected = r.selected;
        io().r0_ready = ins[0].ready;
        io().r1_ready = ins[1].ready;
        io().r2_ready = ins[2].ready;
        r.output_stream.ready <<= ch_bool(io().consumer_ready.impl());
    }
};

// ===========================================================================
// DUT 3：async fork
// ===========================================================================
struct AsyncForkCase {
    uint64_t in_payload, in_valid, r0, r1;
    uint64_t in_ready, o0_valid, o1_valid, o_payload;
};

const AsyncForkCase kAsyncFork[] = {
    {0x11, 1, 1, 1, 1, 1, 1, 0x11}, // 双输出同拍消费 + 输入 fire
    {0x22, 1, 1, 0, 0, 0, 1, 0x22}, // 仅输出 0 消费；输入被挡
    {0x22, 1, 1, 1, 1, 1, 1, 0x22}, // 输出 1 消费完，in.fire 清 consumed
    {0x44, 1, 1, 1, 1, 1, 1, 0x44}, // 新事务
    {0x55, 1, 0, 1, 0, 1, 0, 0x55}, // 仅输出 1 消费
    {0x55, 1, 1, 1, 1, 1, 1, 0x55}, // 输出 0 消费完
};

class GapAsyncForkDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> r0;
         ch_in<ch_bool> r1;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> o0_valid;
         ch_out<ch_bool> o1_valid;
         ch_out<ch_uint<8>> o_payload;)

    GapAsyncForkDut(ch::Component *parent = nullptr,
                    const std::string &name = "gap_async_fork")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto f = stream_fork<ch_uint<8>, 2>(in, false);
        f.output_streams[0].ready <<= ch_bool(io().r0.impl());
        f.output_streams[1].ready <<= ch_bool(io().r1.impl());
        io().in_ready = in.ready;
        io().o0_valid = f.output_streams[0].valid;
        io().o1_valid = f.output_streams[1].valid;
        io().o_payload = f.output_streams[0].payload;
    }
};

// ===========================================================================
// DUT 4：transaction extender (count=2)
// ===========================================================================
struct ExtCase {
    uint64_t payload, in_valid, count, consumer;
    uint64_t in_ready, out_valid, out_payload, working, done;
};

const ExtCase kExt[] = {
    {0x10, 0, 2, 1, 1, 0, 0x80, 0, 0}, // Idle
    {0x10, 1, 2, 0, 0, 1, 0x10, 1, 0}, // 捕获（id=0,last=0 ⇒ 0x10^0）
    {0x99, 0, 0, 1, 0, 1, 0x11, 1, 0}, // id=1 ⇒ 0x10^1
    {0x00, 0, 0, 1, 0, 1, 0x90, 1, 1}, // id=2 last ⇒ 0x10|0x80, done
    {0x00, 0, 0, 1, 1, 0, 0x10, 0, 0}, // 回 Idle
    {0x20, 1, 0, 0, 0, 1, 0xA0, 1, 0}, // count=0 边界（单拍 last）
    {0x00, 0, 0, 1, 1, 0, 0xA0, 0, 0}, // 完成回 Idle
};

class GapTxExtDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_uint<4>> count;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;
         ch_out<ch_bool> working;
         ch_out<ch_bool> done;)

    GapTxExtDut(ch::Component *parent = nullptr,
                const std::string &name = "gap_tx_ext")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto ext = stream_transaction_extender<ch_uint<8>, 4>(
            in, io().count, [](ch_uint<4> id, ch_uint<8> p, ch_bool last) {
                return ch::core::select(
                    last, ch_uint<8>(p | ch_uint<8>(0x80)),
                    ch_uint<8>(p ^ ch_uint<8>(id)));
            });
        ext.output_stream.ready <<= ch_bool(io().consumer_ready.impl());
        io().in_ready = in.ready;
        io().out_valid = ext.output_stream.valid;
        io().out_payload = ext.output_stream.payload;
        io().working = ext.working;
        io().done = ext.done;
    }
};

// ===========================================================================
// DUT 5：narrow_to_wide 8→32 HIGHER_FIRST
// ===========================================================================
struct WCase {
    uint64_t in_payload, in_valid, out_ready;
    uint64_t in_ready, out_valid, out_payload;
};

const WCase kWidthHigher[] = {
    {0x00, 0, 1, 1, 0, 0x00000000},
    {0xF0, 1, 1, 1, 0, 0x00000000},
    {0xE1, 1, 1, 1, 0, 0x00000000},
    {0xD2, 1, 1, 1, 0, 0x00000000},
    {0xC3, 1, 1, 1, 1, 0xF0E1D2C3}, // HIGHER_FIRST: 0xF0 在最高字节
    {0x0F, 1, 1, 1, 0, 0xF0E1D2C3},
};

class GapWidthHigherDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> out_ready;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<32>> out_payload;)

    GapWidthHigherDut(ch::Component *parent = nullptr,
                      const std::string &name = "gap_width_higher")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto out = stream_narrow_to_wide<ch_uint<32>, ch_uint<8>,
                                         stream_width_order::HIGHER_FIRST>(in);
        out.ready <<= ch_bool(io().out_ready.impl());
        io().in_ready = in.ready;
        io().out_valid = out.valid;
        io().out_payload = out.payload;
    }
};

// ===========================================================================
// DUT 6：Bundle payload fifo
// ===========================================================================
struct GapBundle : public ch::core::bundle_base<GapBundle> {
    using Self = GapBundle;
    ch_uint<8> a;
    ch_uint<4> b;
    ch_bool flag;
    CH_BUNDLE_FIELDS_T(a, b, flag)
};

struct BundleFifoCase {
    uint64_t in_a, in_b, in_flag, in_valid, consumer;
    uint64_t out_valid, out_a, out_b, out_flag, in_ready, occ;
};

const BundleFifoCase kBundleFifo[] = {
    {0xA5, 0x3, 1, 1, 0, 1, 0xA5, 0x3, 1, 1, 1},
    {0x5A, 0xC, 0, 1, 0, 1, 0xA5, 0x3, 1, 1, 2},
    {0x00, 0x0, 0, 0, 1, 1, 0x5A, 0xC, 0, 1, 1},
    {0x00, 0x0, 0, 0, 1, 0, 0x00, 0x0, 0, 1, 0},
};

class GapBundleFifoDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_a;
         ch_in<ch_uint<4>> in_b;
         ch_in<ch_bool> in_flag;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_a;
         ch_out<ch_uint<4>> out_b;
         ch_out<ch_bool> out_flag;
         ch_out<ch_bool> in_ready;
         ch_out<ch_uint<3>> occ;)

    GapBundleFifoDut(ch::Component *parent = nullptr,
                     const std::string &name = "gap_bundle_fifo")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        GapBundle p;
        p.a = io().in_a;
        p.b = io().in_b;
        p.flag = ch_bool(io().in_flag.impl());

        ch_stream<GapBundle> in;
        in.payload = p;
        in.valid = ch_bool(io().in_valid.impl());

        auto fifo = stream_fifo<GapBundle, 3>(in);
        stream_fifo_connect_ready(fifo, ch_bool(io().consumer_ready.impl()));

        io().out_valid = fifo.pop_stream.valid;
        io().out_a = fifo.pop_stream.payload.a;
        io().out_b = fifo.pop_stream.payload.b;
        io().out_flag = fifo.pop_stream.payload.flag;
        io().in_ready = fifo.push_stream.ready;
        io().occ = fifo.occupancy;
    }
};

// ===========================================================================
// DUT 7：safe-select mux（V6 · ADR-091 D3.7）
// ===========================================================================
struct SafeMuxCase {
    uint64_t valid_mask, sv, sel, consumer;
    uint64_t out_valid, out_payload;
    uint64_t r0, r1, r2, sel_ready;
};

// 期望值手推（ADR-091 D3.7 公式）：
//   out.valid = sel.valid & in[sel].valid
//   sel.ready = in[sel].valid & out.ready
//   in[i].ready = (i==sel) & sel.valid & out.ready
// 固定 payload：in0=0x10 / in1=0x20 / in2=0x30
const SafeMuxCase kSafeMux[] = {
    {0b111, 1, 1, 0, 1, 0x20, 0, 0, 0, 0}, // out.ready=0 ⇒ 不消费 select、全 input.ready=0
    {0b111, 1, 1, 1, 1, 0x20, 0, 1, 0, 1}, // 正常 fire：选中输入与 select 同拍消费
    {0b111, 1, 0, 1, 1, 0x10, 1, 0, 0, 1}, // 选 0 ⇒ payload=0x10
    {0b111, 0, 1, 0, 0, 0x00, 0, 0, 0, 0}, // sel.valid=0 ⇒ out.valid=0
    {0b111, 1, 3, 1, 0, 0x00, 0, 0, 0, 0}, // 越界 select=3 ⇒ 全 0
    {0b101, 1, 1, 1, 0, 0x00, 0, 1, 0, 0}, // in[1].valid=0 ⇒ out.valid=0；in[1].ready=1（公式）
};

class GapSafeMuxDut : public ch::Component {
public:
    __io(ch_in<ch_bool> in0_valid;
         ch_in<ch_bool> in1_valid;
         ch_in<ch_bool> in2_valid;
         ch_in<ch_bool> select_valid;
         ch_in<ch_uint<2>> select_idx;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;
         ch_out<ch_bool> r0_ready;
         ch_out<ch_bool> r1_ready;
         ch_out<ch_bool> r2_ready;
         ch_out<ch_bool> select_ready;)

    GapSafeMuxDut(ch::Component *parent = nullptr,
                  const std::string &name = "gap_safe_mux")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        std::array<ch_stream<ch_uint<8>>, 3> ins;
        for (auto &s : ins) s.as_master();
        ins[0].valid = ch_bool(io().in0_valid.impl());
        ins[0].payload = ch_uint<8>(0x10);
        ins[1].valid = ch_bool(io().in1_valid.impl());
        ins[1].payload = ch_uint<8>(0x20);
        ins[2].valid = ch_bool(io().in2_valid.impl());
        ins[2].payload = ch_uint<8>(0x30);

        ch_stream<ch_uint<2>> sel;
        sel.as_master();
        sel.payload = io().select_idx;
        sel.valid = ch_bool(io().select_valid.impl());

        auto m = stream_mux_with_select<3, ch_uint<8>>(ins, sel);
        m.output_stream.ready <<= ch_bool(io().consumer_ready.impl());

        io().out_valid = m.output_stream.valid;
        io().out_payload = m.output_stream.payload;
        io().r0_ready = ins[0].ready;
        io().r1_ready = ins[1].ready;
        io().r2_ready = ins[2].ready;
        io().select_ready = sel.ready;
    }
};

// ===========================================================================
// DUT 8：safe-select demux（V6 · ADR-091 D3.7）
// ===========================================================================
struct SafeDemuxCase {
    uint64_t payload, in_valid, sv, sel, r0, r1, r2;
    uint64_t in_ready, sel_ready;
    uint64_t o0_valid, o1_valid, o2_valid;
    uint64_t o0_payload, o1_payload, o2_payload;
};

// 期望值手推（ADR-091 D3.7 公式）：
//   out[sel].valid = sel.valid & in.valid
//   in.ready = sel.valid & out[sel].ready
//   sel.ready = sel.valid & in.valid & out[sel].ready
const SafeDemuxCase kSafeDemux[] = {
    {0x77, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0x77, 0}, // 正常：仅 out1 valid + payload
    {0x77, 1, 1, 1, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0x77, 0}, // 被选输出 ready=0 ⇒ in/sel 不消费
    {0x77, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},    // sel.valid=0 ⇒ 全输出 valid=0
    {0x77, 1, 1, 3, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0},    // 越界 select ⇒ 全 0
    {0x77, 0, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0},    // in.valid=0 ⇒ in.ready=1（公式）、无输出
    {0x55, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0x55, 0, 0}, // 选 0 + 自定义 payload
};

class GapSafeDemuxDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> select_valid;
         ch_in<ch_uint<2>> select_idx;
         ch_in<ch_bool> r0;
         ch_in<ch_bool> r1;
         ch_in<ch_bool> r2;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> select_ready;
         ch_out<ch_bool> o0_valid;
         ch_out<ch_bool> o1_valid;
         ch_out<ch_bool> o2_valid;
         ch_out<ch_uint<8>> o0_payload;
         ch_out<ch_uint<8>> o1_payload;
         ch_out<ch_uint<8>> o2_payload;)

    GapSafeDemuxDut(ch::Component *parent = nullptr,
                    const std::string &name = "gap_safe_demux")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());

        ch_stream<ch_uint<2>> sel;
        sel.as_master();
        sel.payload = io().select_idx;
        sel.valid = ch_bool(io().select_valid.impl());

        auto d = stream_demux_with_select<ch_uint<8>, 3>(in, sel);
        d.output_streams[0].ready <<= ch_bool(io().r0.impl());
        d.output_streams[1].ready <<= ch_bool(io().r1.impl());
        d.output_streams[2].ready <<= ch_bool(io().r2.impl());

        io().in_ready = in.ready;
        io().select_ready = sel.ready;
        io().o0_valid = d.output_streams[0].valid;
        io().o1_valid = d.output_streams[1].valid;
        io().o2_valid = d.output_streams[2].valid;
        io().o0_payload = d.output_streams[0].payload;
        io().o1_payload = d.output_streams[1].payload;
        io().o2_payload = d.output_streams[2].payload;
    }
};

// ===========================================================================
// DUT 9：stream_join ready 门控（V9 · ADR-091 D3.3）
// ===========================================================================
struct JoinCase {
    uint64_t v0, v1, consumer;
    uint64_t out_valid, out_payload, r0, r1;
};

// out.valid = v0 & v1；payload = in0.payload = 0x11；
// r0 = consumer & v1；r1 = consumer & v0
const JoinCase kJoin2[] = {
    {1, 0, 1, 0, 0x00, 0, 1}, // 错拍：in0 有效、in1 无效 ⇒ in0.ready=0（不被误消费）
    {1, 1, 1, 1, 0x11, 1, 1}, // 同拍全有效 ⇒ out.valid=1
    {1, 1, 0, 1, 0x11, 0, 0}, // consumer=0 ⇒ 两路 ready=0
    {0, 1, 1, 0, 0x00, 1, 0}, // 反方向错拍 ⇒ in1.ready=0
};

class GapJoinDut : public ch::Component {
public:
    __io(ch_in<ch_bool> in0_valid;
         ch_in<ch_bool> in1_valid;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;
         ch_out<ch_bool> r0_ready;
         ch_out<ch_bool> r1_ready;)

    GapJoinDut(ch::Component *parent = nullptr,
               const std::string &name = "gap_join")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        std::array<ch_stream<ch_uint<8>>, 2> ins;
        for (auto &s : ins) s.as_master();
        ins[0].valid = ch_bool(io().in0_valid.impl());
        ins[0].payload = ch_uint<8>(0x11);
        ins[1].valid = ch_bool(io().in1_valid.impl());
        ins[1].payload = ch_uint<8>(0x22);

        auto jn = stream_join<ch_uint<8>, 2>(ins);
        jn.output_stream.ready <<= ch_bool(io().consumer_ready.impl());

        io().out_valid = jn.output_stream.valid;
        io().out_payload = jn.output_stream.payload;
        io().r0_ready = jn.input_streams[0].ready;
        io().r1_ready = jn.input_streams[1].ready;
    }
};

// ===========================================================================
// DUT 10：stream_join_combine 2 路异构（V9 · ADR-091 D2#19/D3.1）
// ===========================================================================
struct GapJoinOut2 : public ch::core::bundle_base<GapJoinOut2> {
    using Self = GapJoinOut2;
    ch_uint<8> x;
    ch_uint<4> y;
    CH_BUNDLE_FIELDS_T(x, y)
};

struct JoinCombineCase {
    uint64_t x, y, vx, vy, consumer;
    uint64_t out_valid, out_x, out_y, rx, ry;
};

// out.valid = vx & vy；rx = consumer & vy；ry = consumer & vx
const JoinCombineCase kJoinCombine2[] = {
    {0x9C, 0x5, 1, 0, 1, 0, 0, 0, 0, 1},       // 错拍：y 无效 ⇒ out.valid=0；ry=1
    {0x9C, 0x5, 1, 1, 1, 1, 0x9C, 0x5, 1, 1},  // 全有效 ⇒ out.valid=1 + 字段逐项
    {0x9C, 0x5, 1, 1, 0, 1, 0x9C, 0x5, 0, 0},  // consumer=0 ⇒ 两路 ready=0
    {0x11, 0xA, 0, 1, 1, 0, 0, 0, 1, 0},       // 反方向错拍 ⇒ rx=1, ry=0
};

class GapJoinCombineDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_x;
         ch_in<ch_uint<4>> in_y;
         ch_in<ch_bool> vx;
         ch_in<ch_bool> vy;
         ch_in<ch_bool> consumer_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_x;
         ch_out<ch_uint<4>> out_y;
         ch_out<ch_bool> rx_ready;
         ch_out<ch_bool> ry_ready;)

    GapJoinCombineDut(ch::Component *parent = nullptr,
                      const std::string &name = "gap_join_combine")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> sx;
        ch_stream<ch_uint<4>> sy;
        sx.as_master();
        sy.as_master();
        sx.payload = io().in_x;
        sx.valid = ch_bool(io().vx.impl());
        sy.payload = io().in_y;
        sy.valid = ch_bool(io().vy.impl());

        auto jc = stream_join_combine<GapJoinOut2>(std::make_tuple(sx, sy));
        jc.output_stream.ready <<= ch_bool(io().consumer_ready.impl());

        io().out_valid = jc.output_stream.valid;
        io().out_x = jc.output_stream.payload.x;
        io().out_y = jc.output_stream.payload.y;
        io().rx_ready = std::get<0>(jc.input_streams).ready;
        io().ry_ready = std::get<1>(jc.input_streams).ready;
    }
};

// ===========================================================================
// DUT 11：transaction counter（V7 · ADR-091 D3.8）
// ===========================================================================
struct CounterCase {
    uint64_t trigger, target, count;
    uint64_t working, value, last, done, available;
};

// 期望值手推（逐拍，含组合输出在 tick 后的观测值）：
const CounterCase kCounter[] = {
    {1, 0, 2, 1, 0, 0, 0, 0}, // t1: trigger 捕获 count=2 → working
    {0, 1, 2, 1, 1, 0, 0, 0}, // t2: 第 1 次 target ⇒ value=1
    {0, 1, 2, 1, 2, 1, 1, 1}, // t3: 第 2 次 target ⇒ value=2；last/done/available
    {0, 1, 2, 0, 0, 0, 0, 1}, // t4: last+target ⇒ done 清 counter/working
    {1, 0, 0, 1, 0, 1, 0, 0}, // t5: count=0 边界 ⇒ 捕获即 last=1
    {0, 1, 0, 0, 0, 0, 0, 1}, // t6: 1 次 target 即 done
};

class GapTxCounterDut : public ch::Component {
public:
    __io(ch_in<ch_bool> trigger;
         ch_in<ch_bool> target;
         ch_in<ch_uint<4>> count;
         ch_out<ch_bool> working;
         ch_out<ch_uint<4>> value;
         ch_out<ch_bool> last;
         ch_out<ch_bool> done;
         ch_out<ch_bool> available;)

    GapTxCounterDut(ch::Component *parent = nullptr,
                    const std::string &name = "gap_tx_counter")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        auto c = stream_transaction_counter<4>(
            ch_bool(io().trigger.impl()), ch_bool(io().target.impl()),
            io().count);
        io().working = c.working;
        io().value = c.value;
        io().last = c.last;
        io().done = c.done;
        io().available = c.available;
    }
};

// ===========================================================================
// DUT 12：width adapter padding=true narrow→wide（V8 · ADR-091 D3.5）
// ===========================================================================
struct PadN2WCase {
    uint64_t payload, in_valid, out_ready;
    uint64_t in_ready, out_valid, out_payload;
};

// 8 wide / 3 narrow，RATIO=3，LOWER_FIRST：5 放 [0,3)、3 放 [3,6)、7 放 [6,9)
// (7<<6) 截断到 8 位 ⇒ 5 | (3<<3) | (7<<6) = 0xDD
const PadN2WCase kPadN2W[] = {
    {5, 1, 1, 1, 0, 0x00}, // t1: 接受第 0 字 ⇒ count/accum 更新，输出尚未 valid
    {3, 1, 1, 1, 0, 0x00}, // t2: 接受第 1 字
    {7, 1, 1, 1, 1, 0xDD}, // t3: 第 2 字完成组 ⇒ out_valid=1, payload=0xDD
    {0, 0, 1, 1, 0, 0xDD}, // t4: 下游取走 ⇒ out_valid=0
};

class GapPadN2WDut : public ch::Component {
public:
    __io(ch_in<ch_uint<3>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> out_ready;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<8>> out_payload;)

    GapPadN2WDut(ch::Component *parent = nullptr,
                 const std::string &name = "gap_pad_n2w")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<3>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto out = stream_narrow_to_wide<ch_uint<8>, ch_uint<3>,
                                         stream_width_order::LOWER_FIRST, true>(
            in);
        out.ready <<= ch_bool(io().out_ready.impl());
        io().in_ready = in.ready;
        io().out_valid = out.valid;
        io().out_payload = out.payload;
    }
};

// ===========================================================================
// DUT 13：width adapter padding=true wide→narrow（V8 · ADR-091 D3.5）
// ===========================================================================
struct PadW2NCase {
    uint64_t payload, in_valid, out_ready;
    uint64_t in_ready, out_valid, out_payload;
};

// 8 wide / 3 narrow，RATIO=3，LOWER_FIRST，wide=0xDD（1101_1101）
// 第 0 字 bits[0..2]=5 / 第 1 字 bits[3..5]=3 / 第 2 字 bits[6..8]=3（高位补 0）
const PadW2NCase kPadW2N[] = {
    {0xDD, 1, 1, 0, 1, 5}, // t1: 装载 ⇒ out_valid=1，第 0 字=5（in_ready=!out_valid=0）
    {0, 0, 1, 0, 1, 3},    // t2: 第 1 字=3
    {0, 0, 1, 0, 1, 3},    // t3: 第 2 字=3
    {0, 0, 1, 1, 0, 0},    // t4: 拆完 ⇒ out_valid=0，输入可再次接收
};

class GapPadW2NDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload;
         ch_in<ch_bool> in_valid;
         ch_in<ch_bool> out_ready;
         ch_out<ch_bool> in_ready;
         ch_out<ch_bool> out_valid;
         ch_out<ch_uint<3>> out_payload;)

    GapPadW2NDut(ch::Component *parent = nullptr,
                 const std::string &name = "gap_pad_w2n")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto out = stream_wide_to_narrow<ch_uint<3>, ch_uint<8>,
                                         stream_width_order::LOWER_FIRST, true>(
            in);
        out.ready <<= ch_bool(io().out_ready.impl());
        io().in_ready = in.ready;
        io().out_valid = out.valid;
        io().out_payload = out.payload;
    }
};

} // namespace

// ===========================================================================
// pair 1: fifo depth=3 + flush
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapFifoFlushDut,
    "stream_fifo DEPTH=3 (non pow2) + flush truth table",
    "[chlib][stream][gap][v2][fifo][flush][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kFifoFlush) {
            sim.set_input_value(io.in_payload, tc.in_payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.flush, tc.flush);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("payload=0x" << std::hex << tc.in_payload << " valid="
                              << tc.in_valid << " flush=" << tc.flush
                              << " consumer=" << tc.consumer << std::dec);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            // empty / flush 拍 payload 是 don't-care（不锁实现细节）
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_payload)) ==
                        tc.out_payload);
            }
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.occ)) ==
                    tc.occ);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.full)) ==
                    tc.full);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.empty)) ==
                    tc.empty);
        }
    });

// ===========================================================================
// pair 2: sequentialOrder arbiter
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapSeqArbDut,
    "stream_arbiter_sequential_order: strict order / head-of-line block / wrap",
    "[chlib][stream][gap][v4][arbiter][sequential_order][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kSeq) {
            sim.set_input_value(io.in0_valid, (tc.valid_mask >> 0) & 1u);
            sim.set_input_value(io.in1_valid, (tc.valid_mask >> 1) & 1u);
            sim.set_input_value(io.in2_valid, (tc.valid_mask >> 2) & 1u);
            sim.set_input_value(io.in0_payload, 0xA0);
            sim.set_input_value(io.in1_payload, 0xA1);
            sim.set_input_value(io.in2_payload, 0xA2);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("valid=0b" << std::hex << tc.valid_mask << " consumer="
                            << std::dec << tc.consumer);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.selected)) ==
                    tc.selected);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_payload)) ==
                    tc.out_payload);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r0_ready)) ==
                    tc.r0);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r1_ready)) ==
                    tc.r1);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r2_ready)) ==
                    tc.r2);
        }
    });

// ===========================================================================
// pair 3: async fork
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapAsyncForkDut,
    "stream_fork(synchronous=false): per-output consumed + in.fire clear",
    "[chlib][stream][gap][v5][fork][async][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kAsyncFork) {
            sim.set_input_value(io.in_payload, tc.in_payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.r0, tc.r0);
            sim.set_input_value(io.r1, tc.r1);
            sim.tick();
            INFO("payload=0x" << std::hex << tc.in_payload << " r0=" << tc.r0
                              << " r1=" << tc.r1 << std::dec);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o0_valid)) ==
                    tc.o0_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o1_valid)) ==
                    tc.o1_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o_payload)) ==
                    tc.o_payload);
        }
    });

// ===========================================================================
// pair 4: transaction extender
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapTxExtDut,
    "stream_transaction_extender: Idle/Working/done/Idle + count=0",
    "[chlib][stream][gap][v7][transaction][extender][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kExt) {
            sim.set_input_value(io.in_payload, tc.payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.count, tc.count);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("payload=0x" << std::hex << tc.payload << " iv=" << tc.in_valid
                              << " count=" << tc.count << std::dec
                              << " consumer=" << tc.consumer);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_payload)) ==
                    tc.out_payload);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.working)) ==
                    tc.working);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.done)) ==
                    tc.done);
        }
    });

// ===========================================================================
// pair 5: width adapter HIGHER_FIRST
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapWidthHigherDut,
    "stream_narrow_to_wide HIGHER_FIRST: reversed byte placement",
    "[chlib][stream][gap][v8][width_adapter][higher_first][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kWidthHigher) {
            sim.set_input_value(io.in_payload, tc.in_payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.out_ready, tc.out_ready);
            sim.tick();
            INFO("in_payload=0x" << std::hex << tc.in_payload << std::dec
                                 << " in_valid=" << tc.in_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_payload)) ==
                    tc.out_payload);
        }
    });

// ===========================================================================
// pair 6: Bundle payload fifo
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapBundleFifoDut,
    "stream_fifo Bundle payload roundtrip (a/b/flag fields)",
    "[chlib][stream][gap][v3][bundle][fifo][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kBundleFifo) {
            sim.set_input_value(io.in_a, tc.in_a);
            sim.set_input_value(io.in_b, tc.in_b);
            sim.set_input_value(io.in_flag, tc.in_flag);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("a=0x" << std::hex << tc.in_a << " b=0x" << tc.in_b
                        << " flag=" << tc.in_flag << std::dec);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.occ)) ==
                    tc.occ);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_a)) == tc.out_a);
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_b)) == tc.out_b);
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_flag)) == tc.out_flag);
            }
        }
    });

// ===========================================================================
// pair 7: safe-select mux (V6)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapSafeMuxDut,
    "stream_mux_with_select: joinSel handshake + out-of-range",
    "[chlib][stream][gap][v6][mux][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kSafeMux) {
            sim.set_input_value(io.in0_valid, (tc.valid_mask >> 0) & 1u);
            sim.set_input_value(io.in1_valid, (tc.valid_mask >> 1) & 1u);
            sim.set_input_value(io.in2_valid, (tc.valid_mask >> 2) & 1u);
            sim.set_input_value(io.select_valid, tc.sv);
            sim.set_input_value(io.select_idx, tc.sel);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("valid=0b" << std::hex << tc.valid_mask << " sv=" << std::dec
                            << tc.sv << " sel=" << tc.sel
                            << " consumer=" << tc.consumer);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_payload)) ==
                        tc.out_payload);
            }
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r0_ready)) ==
                    tc.r0);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r1_ready)) ==
                    tc.r1);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r2_ready)) ==
                    tc.r2);
            REQUIRE(static_cast<uint64_t>(
                        sim.get_port_value(io.select_ready)) == tc.sel_ready);
        }
    });

// ===========================================================================
// pair 8: safe-select demux (V6)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapSafeDemuxDut,
    "stream_demux_with_select: joinSel handshake + out-of-range",
    "[chlib][stream][gap][v6][demux][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kSafeDemux) {
            sim.set_input_value(io.in_payload, tc.payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.select_valid, tc.sv);
            sim.set_input_value(io.select_idx, tc.sel);
            sim.set_input_value(io.r0, tc.r0);
            sim.set_input_value(io.r1, tc.r1);
            sim.set_input_value(io.r2, tc.r2);
            sim.tick();
            INFO("iv=" << tc.in_valid << " sv=" << tc.sv << " sel=" << tc.sel
                       << " r=" << tc.r0 << tc.r1 << tc.r2);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(
                        sim.get_port_value(io.select_ready)) == tc.sel_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o0_valid)) ==
                    tc.o0_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o1_valid)) ==
                    tc.o1_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.o2_valid)) ==
                    tc.o2_valid);
            if (tc.o0_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.o0_payload)) ==
                        tc.o0_payload);
            }
            if (tc.o1_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.o1_payload)) ==
                        tc.o1_payload);
            }
            if (tc.o2_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.o2_payload)) ==
                        tc.o2_payload);
            }
        }
    });

// ===========================================================================
// pair 9: stream_join ready gating (V9)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapJoinDut,
    "stream_join: ready gating fix (wrong-cycle input not consumed)",
    "[chlib][stream][gap][v9][join][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kJoin2) {
            sim.set_input_value(io.in0_valid, tc.v0);
            sim.set_input_value(io.in1_valid, tc.v1);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("v0=" << tc.v0 << " v1=" << tc.v1
                       << " consumer=" << tc.consumer);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_payload)) ==
                        tc.out_payload);
            }
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r0_ready)) ==
                    tc.r0);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.r1_ready)) ==
                    tc.r1);
        }
    });

// ===========================================================================
// pair 10: stream_join_combine 2-way heterogeneous (V9)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapJoinCombineDut,
    "stream_join_combine: 2-way heterogeneous bundle + ready gating",
    "[chlib][stream][gap][v9][join][join_combine][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kJoinCombine2) {
            sim.set_input_value(io.in_x, tc.x);
            sim.set_input_value(io.in_y, tc.y);
            sim.set_input_value(io.vx, tc.vx);
            sim.set_input_value(io.vy, tc.vy);
            sim.set_input_value(io.consumer_ready, tc.consumer);
            sim.tick();
            INFO("x=0x" << std::hex << tc.x << " y=0x" << tc.y
                        << std::dec << " vx=" << tc.vx << " vy=" << tc.vy);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_x)) == tc.out_x);
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_y)) == tc.out_y);
            }
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.rx_ready)) ==
                    tc.rx);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.ry_ready)) ==
                    tc.ry);
        }
    });

// ===========================================================================
// pair 11: transaction counter (V7)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapTxCounterDut,
    "stream_transaction_counter: Idle/Working/done/available + count=0",
    "[chlib][stream][gap][v7][transaction][counter][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kCounter) {
            sim.set_input_value(io.trigger, tc.trigger);
            sim.set_input_value(io.target, tc.target);
            sim.set_input_value(io.count, tc.count);
            sim.tick();
            INFO("trigger=" << tc.trigger << " target=" << tc.target
                            << " count=" << tc.count);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.working)) ==
                    tc.working);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.value)) ==
                    tc.value);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.last)) ==
                    tc.last);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.done)) ==
                    tc.done);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.available)) ==
                    tc.available);
        }
    });

// ===========================================================================
// pair 12: width adapter padding=true narrow→wide (V8)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapPadN2WDut,
    "stream_narrow_to_wide padding=true: 8/3 LOWER_FIRST truncated 0xDD",
    "[chlib][stream][gap][v8][width_adapter][padding][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kPadN2W) {
            sim.set_input_value(io.in_payload, tc.payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.out_ready, tc.out_ready);
            sim.tick();
            INFO("payload=" << tc.payload << " valid=" << tc.in_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_payload)) ==
                        tc.out_payload);
            }
        }
    });

// ===========================================================================
// pair 13: width adapter padding=true wide→narrow (V8)
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    GapPadW2NDut,
    "stream_wide_to_narrow padding=true: 8/3 LOWER_FIRST 0xDD -> 5,3,3",
    "[chlib][stream][gap][v8][width_adapter][padding][dual]", [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kPadW2N) {
            sim.set_input_value(io.in_payload, tc.payload);
            sim.set_input_value(io.in_valid, tc.in_valid);
            sim.set_input_value(io.out_ready, tc.out_ready);
            sim.tick();
            INFO("payload=0x" << std::hex << tc.payload << " valid="
                              << std::dec << tc.in_valid);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.in_ready)) ==
                    tc.in_ready);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.out_valid)) ==
                    tc.out_valid);
            if (tc.out_valid) {
                REQUIRE(static_cast<uint64_t>(
                            sim.get_port_value(io.out_payload)) ==
                        tc.out_payload);
            }
        }
    });

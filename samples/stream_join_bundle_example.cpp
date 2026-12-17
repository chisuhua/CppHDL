/**
 * @file stream_join_bundle_example.cpp
 * @brief ADR-091 V3 / V9 / D3.2 演示：
 *   - Bundle payload（`bundle_base` + `CH_BUNDLE_FIELDS_T`）经 `stream_fifo` 往返 + `flush`
 *   - `stream_join_combine`：2 路异构 payload 汇合为 Bundle（全部有效才 fire）
 */
#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "chlib/stream.h"
#include "chlib/stream_transaction.h"
#include <cstdint>
#include <iostream>
#include <tuple>

using namespace ch;
using namespace ch::core;
using namespace chlib;

namespace {

struct PairedPayload : public ch::core::bundle_base<PairedPayload> {
    using Self = PairedPayload;
    ch_uint<8> a;
    ch_uint<4> b;
    CH_BUNDLE_FIELDS_T(a, b)
};

struct JoinOut : public ch::core::bundle_base<JoinOut> {
    using Self = JoinOut;
    ch_uint<8> x;
    ch_uint<4> y;
    CH_BUNDLE_FIELDS_T(x, y)
};

template <typename X> uint64_t u64(ch::Simulator &sim, const X &x) {
    return static_cast<uint64_t>(sim.get_value(x));
}

} // namespace

int main() {
    std::cout << "Stream Join / Bundle Payload / Flush Example:" << std::endl;

    // ── Bundle payload 经 stream_fifo 往返 + flush ───────────────────────
    {
        ch::core::context ctx("stream_bundle_flush_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<8> in_a(0_d);
        ch_uint<4> in_b(0_d);
        ch_bool in_valid(false), consumer(false), flush(false);

        PairedPayload p;
        p.a = in_a;
        p.b = in_b;

        ch_stream<PairedPayload> in;
        in.payload = p;
        in.valid = in_valid;

        auto fifo = stream_fifo<PairedPayload, 2>(in, flush);
        stream_fifo_connect_ready(fifo, consumer);

        ch::Simulator sim(&ctx);

        // 写入一笔 Bundle：a=0xA5 / b=0x3；consumer=0 ⇒ 留在 FIFO
        sim.set_value(in_a, 0xA5);
        sim.set_value(in_b, 0x3);
        sim.set_value(in_valid, 1);
        sim.set_value(consumer, 0);
        sim.set_value(flush, 0);
        sim.tick();
        if (u64(sim, fifo.occupancy) != 1 ||
            u64(sim, fifo.pop_stream.valid) != 1 ||
            u64(sim, fifo.pop_stream.payload.a) != 0xA5 ||
            u64(sim, fifo.pop_stream.payload.b) != 0x3) {
            std::cerr << "ERROR: Bundle payload fifo roundtrip mismatch\n";
            return 1;
        }

        // flush=1 拍：接口层无握手（push.ready=0 / pop.valid=0），沿后清空
        sim.set_value(flush, 1);
        sim.set_value(in_valid, 1);
        sim.tick();
        if (u64(sim, fifo.occupancy) != 0 ||
            u64(sim, fifo.pop_stream.valid) != 0 ||
            u64(sim, fifo.push_stream.ready) != 0) {
            std::cerr << "ERROR: flush truth table mismatch\n";
            return 1;
        }

        // flush=0 恢复
        sim.set_value(flush, 0);
        sim.set_value(in_valid, 0);
        sim.tick();
        if (u64(sim, fifo.push_stream.ready) != 1 ||
            u64(sim, fifo.pop_stream.valid) != 0) {
            std::cerr << "ERROR: flush recovery mismatch\n";
            return 1;
        }
    }

    // ── stream_join_combine：2 路异构 → Bundle ───────────────────────────
    {
        ch::core::context ctx("stream_join_combine_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<8> x(0_d);
        ch_uint<4> y(0_d);
        ch_bool vx(false), vy(false), consumer(false);

        ch_stream<ch_uint<8>> sx;
        ch_stream<ch_uint<4>> sy;
        sx.as_master();
        sy.as_master();
        sx.payload = x;
        sx.valid = vx;
        sy.payload = y;
        sy.valid = vy;

        auto jc = stream_join_combine<JoinOut>(std::make_tuple(sx, sy));
        jc.output_stream.ready <<= consumer;

        ch::Simulator sim(&ctx);

        // 错拍：y 无效 ⇒ out.valid=0；ready_i = out.ready & AND_{j≠i} valid[j]
        sim.set_value(x, 0x9C);
        sim.set_value(y, 0x5);
        sim.set_value(vx, 1);
        sim.set_value(vy, 0);
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, jc.output_stream.valid) != 0 ||
            u64(sim, std::get<0>(jc.input_streams).ready) != 0 ||
            u64(sim, std::get<1>(jc.input_streams).ready) != 1) {
            std::cerr << "ERROR: join_combine ready gating mismatch\n";
            return 1;
        }

        // 全有效 ⇒ out.valid=1 + Bundle 字段逐项
        sim.set_value(vy, 1);
        sim.tick();
        if (u64(sim, jc.output_stream.valid) != 1 ||
            u64(sim, jc.output_stream.payload.x) != 0x9C ||
            u64(sim, jc.output_stream.payload.y) != 0x5 ||
            u64(sim, std::get<0>(jc.input_streams).ready) != 1 ||
            u64(sim, std::get<1>(jc.input_streams).ready) != 1) {
            std::cerr << "ERROR: join_combine payload/handshake mismatch\n";
            return 1;
        }
    }

    std::cout << "Stream Join / Bundle Payload example completed successfully!"
              << std::endl;
    return 0;
}

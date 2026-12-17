/**
 * @file stream_width_padding_example.cpp
 * @brief ADR-091 D3.5 WidthAdapter `order` / `padding` 演示
 *
 * padding=true 非整数倍宽度（8 wide / 3 narrow ⇒ RATIO=3）：
 *   - narrow→wide LOWER_FIRST：第 k 个窄字放 [k*3, (k+1)*3)，越界高位截断；
 *     5 / 3 / 7 ⇒ 5 | (3<<3) | (7<<6) = 0x1DD ⇒ 截断到 8 位 = 0xDD
 *   - wide→narrow HIGHER_FIRST：0xDD（1101_1101）⇒ 输出顺序 (3, 3, 5)
 *     （第 k 个输出取 [(RATIO-1-k)*3, (RATIO-k)*3)）
 */
#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "chlib/stream.h"
#include "chlib/stream_width_adapter.h"
#include <cstdint>
#include <iostream>

using namespace ch;
using namespace ch::core;
using namespace chlib;

namespace {
template <typename X> uint64_t u64(ch::Simulator &sim, const X &x) {
    return static_cast<uint64_t>(sim.get_value(x));
}
} // namespace

int main() {
    std::cout << "Stream Width Adapter order/padding Example:" << std::endl;

    // ── narrow→wide 8/3 padding=true LOWER_FIRST ─────────────────────────
    {
        ch::core::context ctx("stream_width_pad_n2w_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<3> payload(0_d);
        ch_bool valid(false), out_ready(false);

        ch_stream<ch_uint<3>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;

        auto out = stream_narrow_to_wide<ch_uint<8>, ch_uint<3>,
                                         stream_width_order::LOWER_FIRST, true>(
            in);
        out.ready <<= out_ready;

        ch::Simulator sim(&ctx);
        sim.set_value(out_ready, 1);
        sim.set_value(valid, 1);
        sim.set_value(payload, 5);
        sim.tick();
        sim.set_value(payload, 3);
        sim.tick();
        sim.set_value(payload, 7);
        sim.tick();
        if (u64(sim, out.valid) != 1 || u64(sim, out.payload) != 0xDD) {
            std::cerr << "ERROR: narrow->wide padding mismatch (expect 0xDD)\n";
            return 1;
        }
    }

    // ── wide→narrow 8/3 padding=true HIGHER_FIRST ────────────────────────
    {
        ch::core::context ctx("stream_width_pad_w2n_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<8> payload(0_d);
        ch_bool valid(false), out_ready(false);

        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = payload;
        in.valid = valid;

        auto out = stream_wide_to_narrow<ch_uint<3>, ch_uint<8>,
                                         stream_width_order::HIGHER_FIRST, true>(
            in);
        out.ready <<= out_ready;

        ch::Simulator sim(&ctx);
        sim.set_value(out_ready, 1);
        sim.set_value(payload, 0xDD);
        sim.set_value(valid, 1);
        sim.tick();
        if (u64(sim, out.payload) != 3) {
            std::cerr << "ERROR: wide->narrow HIGHER_FIRST word 0 mismatch\n";
            return 1;
        }
        sim.set_value(valid, 0);
        sim.tick();
        if (u64(sim, out.payload) != 3) {
            std::cerr << "ERROR: wide->narrow HIGHER_FIRST word 1 mismatch\n";
            return 1;
        }
        sim.tick();
        if (u64(sim, out.payload) != 5) {
            std::cerr << "ERROR: wide->narrow HIGHER_FIRST word 2 mismatch\n";
            return 1;
        }
    }

    std::cout << "Stream Width Adapter padding example completed successfully!"
              << std::endl;
    return 0;
}

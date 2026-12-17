/**
 * @file stream_safe_select_example.cpp
 * @brief ADR-091 D3.7 Safe-select Mux / Demux 演示（joinSel 全同步握手）
 *
 * select 是**一个 Stream token**（恰好随一笔数据事务消费一次）：
 *   Mux:   out.valid = sel.valid & in[sel].valid
 *          sel.ready = in[sel].valid & out.ready
 *          in[i].ready = (i==sel) & sel.valid & out.ready
 *   Demux: out[sel].valid = sel.valid & in.valid
 *          in.ready = sel.valid & out[sel].ready
 *          sel.ready = sel.valid & in.valid & out[sel].ready
 * 越界 select（>= N）⇒ 全 valid=0、upstream ready=0、select ready=0（不消费 token）。
 */
#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "chlib/stream.h"
#include <array>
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
    std::cout << "Safe-select Mux / Demux Example (ADR-091 D3.7):" << std::endl;

    // ── Mux：3 选 1，select 是 Stream token ─────────────────────────────
    {
        ch::core::context ctx("safe_select_mux_example");
        ch::core::ctx_swap sw(&ctx);

        ch_bool v0(false), v1(false), v2(false), sv(false), consumer(false);
        ch_uint<2> sel_idx(0_d);

        std::array<ch_stream<ch_uint<8>>, 3> ins;
        for (auto &s : ins) s.as_master();
        ins[0].payload = ch_uint<8>(0x10);
        ins[0].valid = v0;
        ins[1].payload = ch_uint<8>(0x20);
        ins[1].valid = v1;
        ins[2].payload = ch_uint<8>(0x30);
        ins[2].valid = v2;

        ch_stream<ch_uint<2>> sel;
        sel.as_master();
        sel.payload = sel_idx;
        sel.valid = sv;

        auto m = stream_mux_with_select<3, ch_uint<8>>(ins, sel);
        m.output_stream.ready <<= consumer;

        ch::Simulator sim(&ctx);

        // 场景 1：三路有效、sel=1、out.ready=0 ⇒ out.valid=1 但不消费 select
        sim.set_value(v0, 1);
        sim.set_value(v1, 1);
        sim.set_value(v2, 1);
        sim.set_value(sv, 1);
        sim.set_value(sel_idx, 1);
        sim.set_value(consumer, 0);
        sim.tick();
        if (u64(sim, m.output_stream.valid) != 1 ||
            u64(sim, m.output_stream.payload) != 0x20 ||
            u64(sim, sel.ready) != 0) {
            std::cerr << "ERROR: mux out.ready=0 must not consume select\n";
            return 1;
        }

        // 场景 2：out.ready=1 ⇒ 选中输入与 select 同拍消费
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, m.output_stream.valid) != 1 ||
            u64(sim, m.output_stream.payload) != 0x20 ||
            u64(sim, sel.ready) != 1 || u64(sim, ins[0].ready) != 0 ||
            u64(sim, ins[1].ready) != 1 || u64(sim, ins[2].ready) != 0) {
            std::cerr << "ERROR: mux handshake mismatch\n";
            return 1;
        }

        // 场景 3：越界 select=3 ⇒ 全 0（不消费 select）
        sim.set_value(sel_idx, 3);
        sim.tick();
        if (u64(sim, m.output_stream.valid) != 0 ||
            u64(sim, sel.ready) != 0 || u64(sim, ins[0].ready) != 0 ||
            u64(sim, ins[1].ready) != 0 || u64(sim, ins[2].ready) != 0) {
            std::cerr << "ERROR: mux out-of-range select mismatch\n";
            return 1;
        }
    }

    // ── Demux：1 选 3 ──────────────────────────────────────────────────
    {
        ch::core::context ctx("safe_select_demux_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<8> payload(0_d);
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

        ch::Simulator sim(&ctx);

        sim.set_value(payload, 0x77);
        sim.set_value(iv, 1);
        sim.set_value(sv, 1);
        sim.set_value(sel_idx, 1);
        sim.set_value(r0, 1);
        sim.set_value(r1, 1);
        sim.set_value(r2, 1);
        sim.tick();
        if (u64(sim, d.output_streams[1].valid) != 1 ||
            u64(sim, d.output_streams[1].payload) != 0x77 ||
            u64(sim, in.ready) != 1 || u64(sim, sel.ready) != 1) {
            std::cerr << "ERROR: demux handshake mismatch\n";
            return 1;
        }

        // 被选输出 ready=0 ⇒ 输入与 select 均不消费
        sim.set_value(r1, 0);
        sim.tick();
        if (u64(sim, d.output_streams[1].valid) != 1 ||
            u64(sim, in.ready) != 0 || u64(sim, sel.ready) != 0) {
            std::cerr << "ERROR: demux stall mismatch\n";
            return 1;
        }

        // 越界 select=3 ⇒ 全 0
        sim.set_value(r1, 1);
        sim.set_value(sel_idx, 3);
        sim.tick();
        if (u64(sim, d.output_streams[0].valid) != 0 ||
            u64(sim, d.output_streams[1].valid) != 0 ||
            u64(sim, d.output_streams[2].valid) != 0 ||
            u64(sim, in.ready) != 0 || u64(sim, sel.ready) != 0) {
            std::cerr << "ERROR: demux out-of-range select mismatch\n";
            return 1;
        }
    }

    std::cout << "Safe-select Mux / Demux example completed successfully!"
              << std::endl;
    return 0;
}

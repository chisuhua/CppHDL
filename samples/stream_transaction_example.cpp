/**
 * @file stream_transaction_example.cpp
 * @brief ADR-091 D3.8 事务控制组件演示：
 *   - `stream_transaction_extender`（Idle → Working → done → Idle）
 *   - `stream_transaction_counter`（trigger 捕获 count；target 计数；done / available）
 *
 * 两者均为 `noDelay=false` 形态（ADR-091 明确 `noDelay=true` 不入本期）。
 */
#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "chlib/stream.h"
#include "chlib/stream_transaction.h"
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
    std::cout << "Stream Transaction Example (ADR-091 D3.8):" << std::endl;

    // ── StreamTransactionExtender ────────────────────────────────────────
    {
        ch::core::context ctx("stream_transaction_extender_example");
        ch::core::ctx_swap sw(&ctx);

        ch_uint<8> payload(0_d);
        ch_uint<4> cnt(0_d);
        ch_bool iv(false), consumer(false);

        ch_stream<ch_uint<8>> in;
        in.as_master();
        in.payload = payload;
        in.valid = iv;

        // driver(id, captured_payload, last)：
        //   last 拍 ⇒ payload | 0x80；否则 payload ^ id
        auto ext = stream_transaction_extender<ch_uint<8>, 4>(
            in, cnt, [](ch_uint<4> id, ch_uint<8> p, ch_bool last) {
                return ch::core::select(
                    last, ch_uint<8>(p | ch_uint<8>(0x80)),
                    ch_uint<8>(p ^ ch_uint<8>(id)));
            });
        ext.output_stream.ready <<= consumer;

        ch::Simulator sim(&ctx);

        // Idle：input.ready=1
        sim.set_value(payload, 0x10);
        sim.set_value(cnt, 2);
        sim.set_value(iv, 0);
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, ext.working) != 0 || u64(sim, in.ready) != 1) {
            std::cerr << "ERROR: extender should start in Idle\n";
            return 1;
        }

        // input.fire 拍捕获 payload 与 count（id=0,last=0 ⇒ 0x10^0）
        sim.set_value(iv, 1);
        sim.set_value(consumer, 0);
        sim.tick();
        if (u64(sim, ext.working) != 1 ||
            u64(sim, ext.output_stream.valid) != 1 ||
            u64(sim, ext.output_stream.payload) != 0x10 ||
            u64(sim, ext.done) != 0 || u64(sim, in.ready) != 0) {
            std::cerr << "ERROR: extender capture mismatch\n";
            return 1;
        }

        // output.fire ⇒ id 推进到 1
        sim.set_value(iv, 0);
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, ext.output_stream.payload) != 0x11 ||
            u64(sim, ext.done) != 0) {
            std::cerr << "ERROR: extender id=1 mismatch\n";
            return 1;
        }

        // id==count ⇒ last 拍（done=1）
        sim.tick();
        if (u64(sim, ext.output_stream.payload) != 0x90 ||
            u64(sim, ext.done) != 1) {
            std::cerr << "ERROR: extender last/done mismatch\n";
            return 1;
        }

        // 回 Idle（允许 1 拍气泡）
        sim.tick();
        if (u64(sim, ext.working) != 0 || u64(sim, in.ready) != 1) {
            std::cerr << "ERROR: extender should return to Idle\n";
            return 1;
        }
    }

    // ── StreamTransactionCounter ─────────────────────────────────────────
    {
        ch::core::context ctx("stream_transaction_counter_example");
        ch::core::ctx_swap sw(&ctx);

        ch_bool trigger(false), target(false);
        ch_uint<4> cnt(0_d);

        auto c = stream_transaction_counter<4>(trigger, target, cnt);

        ch::Simulator sim(&ctx);

        // trigger 捕获 count=2 → working
        sim.set_value(trigger, 1);
        sim.set_value(target, 0);
        sim.set_value(cnt, 2);
        sim.tick();
        if (u64(sim, c.working) != 1 || u64(sim, c.value) != 0 ||
            u64(sim, c.available) != 0) {
            std::cerr << "ERROR: counter trigger capture mismatch\n";
            return 1;
        }

        // 第 1 次 target ⇒ value=1
        sim.set_value(trigger, 0);
        sim.set_value(target, 1);
        sim.tick();
        if (u64(sim, c.value) != 1 || u64(sim, c.last) != 0 ||
            u64(sim, c.done) != 0) {
            std::cerr << "ERROR: counter target 1 mismatch\n";
            return 1;
        }

        // 第 2 次 target ⇒ value=2, last/done/available
        sim.tick();
        if (u64(sim, c.value) != 2 || u64(sim, c.last) != 1 ||
            u64(sim, c.done) != 1 || u64(sim, c.available) != 1) {
            std::cerr << "ERROR: counter last/done mismatch\n";
            return 1;
        }

        // done 生效 ⇒ 清 counter / working
        sim.tick();
        if (u64(sim, c.working) != 0 || u64(sim, c.value) != 0 ||
            u64(sim, c.done) != 0 || u64(sim, c.available) != 1) {
            std::cerr << "ERROR: counter done reset mismatch\n";
            return 1;
        }
    }

    std::cout << "Stream Transaction example completed successfully!"
              << std::endl;
    return 0;
}

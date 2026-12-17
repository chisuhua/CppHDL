/**
 * @file stream_arbiter_strategies_example.cpp
 * @brief ADR-091 D3.4 仲裁策略 + 核心接口演示：
 *   - `stream_arbiter_lower_first`（低索引优先，与 `stream_arbiter_priority` 高索引优先对照）
 *   - `stream_arbiter_sequential_order`（严格顺序：当前期望口无 valid ⇒ 头阻塞）
 *   - `ch_stream::isFree()` / `ch_stream::queue<DEPTH>()` 成员（ADR-091 V1）
 */
#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "chlib/stream.h"
#include "chlib/stream_pipeline.h"
// ⚠️ `ch_stream::queue<DEPTH>()` 的定义在 member inlines 头 ⇒ 须在
//    `stream_bundle.h` 与 `stream_pipeline.h` 之后包含
#include "bundle/stream_bundle_member_inlines.h"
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
    std::cout << "Stream Arbiter Strategies / isFree / queue Example:" << std::endl;

    // ── lowerFirst：0/1/2 同时有效 ⇒ 选最低索引 0 ───────────────────────
    {
        ch::core::context ctx("stream_arbiter_lower_first_example");
        ch::core::ctx_swap sw(&ctx);

        ch_bool v0(false), v1(false), v2(false);
        std::array<ch_stream<ch_uint<8>>, 3> ins;
        for (auto &s : ins) s.as_master();
        ins[0].payload = ch_uint<8>(0x10);
        ins[0].valid = v0;
        ins[1].payload = ch_uint<8>(0x20);
        ins[1].valid = v1;
        ins[2].payload = ch_uint<8>(0x30);
        ins[2].valid = v2;

        auto r = stream_arbiter_lower_first<ch_uint<8>, 3>(ins);

        ch::Simulator sim(&ctx);
        sim.set_value(v0, 1);
        sim.set_value(v1, 1);
        sim.set_value(v2, 1);
        sim.tick();
        if (u64(sim, r.selected) != 0 ||
            u64(sim, r.output_stream.valid) != 1 ||
            u64(sim, r.output_stream.payload) != 0x10) {
            std::cerr << "ERROR: lowerFirst must pick index 0\n";
            return 1;
        }
    }

    // ── sequentialOrder：头阻塞 + 仅 out.fire 推进 ───────────────────────
    {
        ch::core::context ctx("stream_arbiter_sequential_order_example");
        ch::core::ctx_swap sw(&ctx);

        ch_bool v0(false), v1(false), v2(false), consumer(false);
        std::array<ch_stream<ch_uint<8>>, 3> ins;
        for (auto &s : ins) s.as_master();
        ins[0].payload = ch_uint<8>(0xA0);
        ins[0].valid = v0;
        ins[1].payload = ch_uint<8>(0xA1);
        ins[1].valid = v1;
        ins[2].payload = ch_uint<8>(0xA2);
        ins[2].valid = v2;

        auto r = stream_arbiter_sequential_order<ch_uint<8>, 3>(ins);
        r.output_stream.ready <<= consumer;

        ch::Simulator sim(&ctx);

        // 期望口 0 无 valid ⇒ 阻塞后续口（out.valid=0 且全部 input.ready=0）
        sim.set_value(v0, 0);
        sim.set_value(v1, 1);
        sim.set_value(v2, 1);
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, r.output_stream.valid) != 0 ||
            u64(sim, ins[0].ready) != 0 || u64(sim, ins[1].ready) != 0 ||
            u64(sim, ins[2].ready) != 0) {
            std::cerr << "ERROR: sequentialOrder head-of-line block mismatch\n";
            return 1;
        }

        // 三路有效但 consumer=0 ⇒ 展示期望口 0 但 out.fire 未发生（不推进）
        sim.set_value(v0, 1);
        sim.set_value(consumer, 0);
        sim.tick();
        if (u64(sim, r.output_stream.valid) != 1 ||
            u64(sim, r.output_stream.payload) != 0xA0 ||
            u64(sim, ins[0].ready) != 0 || u64(sim, ins[1].ready) != 0 ||
            u64(sim, ins[2].ready) != 0) {
            std::cerr << "ERROR: sequentialOrder stall mismatch\n";
            return 1;
        }

        // consumer=1 ⇒ out.fire 推进到期望口 1
        sim.set_value(consumer, 1);
        sim.tick();
        if (u64(sim, r.selected) != 1 ||
            u64(sim, r.output_stream.payload) != 0xA1 ||
            u64(sim, ins[0].ready) != 0 || u64(sim, ins[1].ready) != 1 ||
            u64(sim, ins[2].ready) != 0) {
            std::cerr << "ERROR: sequentialOrder advance mismatch\n";
            return 1;
        }
    }

    // ── isFree() 真值 + queue<DEPTH>() 成员 ──────────────────────────────
    {
        ch::core::context ctx("stream_queue_member_example");
        ch::core::ctx_swap sw(&ctx);

        ch_bool v(false), r(false);
        ch_stream<ch_uint<8>> s;
        s.valid = v;
        s.ready = r;
        ch_bool free_flag = s.isFree(); // = !valid | ready

        ch_uint<8> qpayload = ch_uint<8>(0x42);
        ch_bool qvalid(false);
        ch_stream<ch_uint<8>> qin;
        qin.payload = qpayload;
        qin.valid = qvalid;
        // queue<DEPTH>() 返回 StreamFifoResult<T,DEPTH>；不自动接管上游/消费端 ready
        auto q = qin.queue<3>();

        ch::Simulator sim(&ctx);

        // valid=1 & ready=0 ⇒ 非 free
        sim.set_value(v, 1);
        sim.set_value(r, 0);
        sim.tick();
        if (u64(sim, free_flag) != 0) {
            std::cerr << "ERROR: isFree must be 0 when valid && !ready\n";
            return 1;
        }
        // valid=1 & ready=1 ⇒ free
        sim.set_value(r, 1);
        sim.tick();
        if (u64(sim, free_flag) != 1) {
            std::cerr << "ERROR: isFree must be 1 when valid && ready\n";
            return 1;
        }

        // queue<3>()：写入 1 拍 ⇒ 默认消费端恒就绪，第 1 拍占 1
        sim.set_value(qvalid, 1);
        sim.tick();
        if (u64(sim, q.occupancy) != 1) {
            std::cerr << "ERROR: queue<3>() occupancy after push must be 1\n";
            return 1;
        }
        sim.set_value(qvalid, 0);
        sim.tick();
        if (u64(sim, q.occupancy) != 0) {
            std::cerr << "ERROR: queue<3>() occupancy after drain must be 0\n";
            return 1;
        }
    }

    std::cout << "Stream Arbiter Strategies example completed successfully!"
              << std::endl;
    return 0;
}

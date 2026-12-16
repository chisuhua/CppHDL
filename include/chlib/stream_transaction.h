#pragma once

/**
 * @file stream_transaction.h
 * @brief Stream transaction helpers（ADR-091 D3.8）
 *
 * - `stream_transaction_extender` —— StreamTransactionExtender（noDelay=false）
 * - `stream_transaction_counter`  —— StreamTransactionCounter（noDelay=false）
 *
 * ⚠️ `noDelay=true` 形态明确不入本期（ADR-091 D2#18 / D3.8）。
 */

#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"

namespace chlib {

using namespace ch::core;

/**
 * StreamTransactionExtenderResult - 事务展长结果
 */
template <typename T> struct StreamTransactionExtenderResult {
    ch_stream<T> input_stream;
    ch_stream<T> output_stream;
    ch_bool working;
    ch_bool done;
};

/**
 * stream_transaction_extender - 把一笔输入事务展长成 `count + 1` 笔输出事务
 *
 * 状态机（ADR-091 D3.8）：
 * - `Idle`（`working=0`，`input.ready=1`）→ `input.fire` 拍捕获 payload 与 `count`，
 *   进入 `Working`（`id=0`）；
 * - `Working` 期 `output.valid=1`，
 *   `output.payload = driver(id, captured_payload, last=(id==count))`；
 *   仅 `output.fire` 推进 `id`；`id==count` 且 `output.fire` ⇒ `done=1` 并回 `Idle`
 *   （允许 1 拍气泡）；
 * - `Working` 期 `input.ready=0`。
 */
template <typename T, unsigned COUNT_W, typename Driver>
StreamTransactionExtenderResult<T>
stream_transaction_extender(ch_stream<T> input_stream, ch_uint<COUNT_W> count,
                            Driver driver) {
    static_assert(COUNT_W > 0, "count width must be > 0");
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;

    StreamTransactionExtenderResult<T> result;

    ch_reg<ch_bool> working_reg(ch_bool(false), "tx_ext_working");
    ch_reg<ch_uint<COUNT_W>> id_reg(ch_uint<COUNT_W>(0_d), "tx_ext_id");
    ch_reg<StorageT> captured_payload_reg(StorageT(0_d), "tx_ext_payload");
    ch_reg<ch_uint<COUNT_W>> captured_count_reg(ch_uint<COUNT_W>(0_d),
                                                "tx_ext_count");

    ch_bool working_now = working_reg;
    ch_uint<COUNT_W> id_now = id_reg;
    ch_uint<COUNT_W> captured_count_now = captured_count_reg;

    // Idle 接收输入；Working 期 input.ready=0
    ch_bool input_ready = !working_now;
    detail::drive_master_ready(input_stream, input_ready,
                               "stream_transaction_extender");
    ch_bool in_fire = input_stream.valid & input_ready;

    // 输出侧 ready（可被消费端覆盖；形态 E）
    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;

    ch_bool last = (id_now == captured_count_now);
    StorageT captured_bits = captured_payload_reg;
    T captured_value = Traits::unpack(captured_bits);
    result.output_stream.payload = driver(id_now, captured_value, last);
    result.output_stream.valid = working_now;

    ch_bool out_fire = working_now & result.output_stream.ready;

    result.working = working_now;
    result.done = out_fire & last;

    // ── 状态更新 ─────────────────────────────────────────────────────
    StorageT packed_in = Traits::pack(input_stream.payload);
    captured_payload_reg->next =
        select(in_fire, packed_in, captured_bits);
    captured_count_reg->next =
        select(in_fire, count, captured_count_now);

    working_reg->next = select(
        working_now,
        select(out_fire & last, ch_bool(false), ch_bool(true)),
        select(in_fire, ch_bool(true), ch_bool(false)));

    ch_uint<COUNT_W> inc_id =
        select(last, ch_uint<COUNT_W>(0_d), id_now + 1_d);
    ch_uint<COUNT_W> working_id_next =
        select(out_fire, inc_id, id_now);
    id_reg->next = select(
        working_now, working_id_next,
        select(in_fire, ch_uint<COUNT_W>(0_d), id_now));

    result.input_stream = input_stream;

    return result;
}

/**
 * StreamTransactionCounterResult - 事务计数结果
 */
template <unsigned COUNT_W> struct StreamTransactionCounterResult {
    ch_uint<COUNT_W> value; // 当前计数（working 期递增）
    ch_bool working;
    ch_bool last;
    ch_bool done;
    ch_bool available;
};

/**
 * stream_transaction_counter - 目标事件计数到 `count + 1` 笔（noDelay=false）
 *
 * 语义（ADR-091 D3.8）：
 * - `trigger_fire` 捕获 `count` 并进入 `working`（`available = !working | done`）；
 * - `working` 期 `target_fire` 递增 `value`；
 * - `last = (counter >= captured_count) & working`；
 * - `done = last & target_fire`（清 counter、`working` 置 0）。
 */
template <unsigned COUNT_W>
StreamTransactionCounterResult<COUNT_W>
stream_transaction_counter(ch_bool trigger_fire, ch_bool target_fire,
                           ch_uint<COUNT_W> count) {
    static_assert(COUNT_W > 0, "count width must be > 0");
    StreamTransactionCounterResult<COUNT_W> result;

    ch_reg<ch_bool> working_reg(ch_bool(false), "tx_cnt_working");
    ch_reg<ch_uint<COUNT_W>> counter_reg(ch_uint<COUNT_W>(0_d),
                                         "tx_cnt_value");
    ch_reg<ch_uint<COUNT_W>> captured_reg(ch_uint<COUNT_W>(0_d),
                                          "tx_cnt_count");

    ch_bool working_now = working_reg;
    ch_uint<COUNT_W> counter_now = counter_reg;
    ch_uint<COUNT_W> captured_now = captured_reg;

    ch_bool last = (counter_now >= captured_now) & working_now;
    ch_bool done = last & target_fire;
    ch_bool available = !working_now | done;
    ch_bool start = trigger_fire & available;

    result.value = counter_now;
    result.working = working_now;
    result.last = last;
    result.done = done;
    result.available = available;

    // ── 状态更新 ─────────────────────────────────────────────────────
    working_reg->next =
        select(start, ch_bool(true),
               select(done, ch_bool(false), working_now));

    ch_uint<COUNT_W> inc =
        select(last, ch_uint<COUNT_W>(0_d), counter_now + 1_d);
    ch_uint<COUNT_W> after_target = select(target_fire, inc, counter_now);
    counter_reg->next = select(
        start, ch_uint<COUNT_W>(0_d),
        select(done, ch_uint<COUNT_W>(0_d),
               select(working_now, after_target, counter_now)));

    captured_reg->next = select(start, count, captured_now);

    return result;
}

} // namespace chlib

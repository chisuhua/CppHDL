// include/chlib/stream_arbiter.h
// Stream arbiter locking wrapper (delegates to the single parameterized
// engine `stream_arbiter_engine` in include/chlib/stream.h; ADR-091 D3.4).

#pragma once

#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "core/bool.h"
#include "core/literal.h"
#include "core/operators.h"
#include "core/uint.h"

namespace chlib {

using namespace ch::core;

/**
 * Stream Arbiter Lock Result - 锁定仲裁器结果
 * Once selected, stays locked until transaction completes
 */
template <typename T, unsigned N_INPUTS> struct StreamArbiterLockResult {
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_stream<T> output_stream;
    ch_uint<compute_idx_width(N_INPUTS)> selected; // 选择的输入索引
};

/**
 * Stream Arbiter Lock - 锁定仲裁器（固定优先级 + 事务锁）
 *
 * 薄封装：委托 `stream_arbiter_engine<higher_first, transaction_lock>`
 * （ADR-091 D3.4）。选中后在 `output.fire` 前保持通道 / payload 不变；
 * 输出 `valid` = 选中通道的 valid（ADR-065 语义不变）。
 */
template <typename T, unsigned N_INPUTS>
StreamArbiterLockResult<T, N_INPUTS>
stream_arbiter_lock(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    static_assert(N_INPUTS >= 2, "Lock arbiter requires at least 2 inputs");
    auto r = stream_arbiter_engine<T, N_INPUTS,
                                   stream_arbiter_policy::higher_first,
                                   stream_arbiter_lock_mode::transaction_lock>(
        input_streams);
    StreamArbiterLockResult<T, N_INPUTS> out;
    out.input_streams = r.input_streams;
    out.output_stream = r.output_stream;
    out.selected = r.selected;
    return out;
}

} // namespace chlib

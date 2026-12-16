#pragma once

#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/bundle/bundle_serialization.h"
#include "core/uint.h"

namespace ch {

using ch::core::ch_bool;
using ch::core::bundle_base;

/**
 * @brief ch_stream bundle - 带反压的数据流接口
 * 包含 payload, valid, ready 信号
 */
template <typename T> struct ch_stream : public bundle_base<ch_stream<T>> {
    using Self = ch_stream<T>;
    T payload;     // 数据载荷
    ch_bool valid; // 有效信号
    ch_bool ready; // 就绪信号

    ch_stream() = default;
    // explicit ch_stream(const std::string &prefix) {
    //     this->set_name_prefix(prefix);
    // }

    CH_BUNDLE_FIELDS_T(payload, valid, ready)

    void as_master_direction() {
        // Master: 输出数据和有效信号，接收就绪信号
        this->make_output(payload, valid);
        this->make_input(ready);
    }

    void as_slave_direction() {
        // Slave: 接收数据和有效信号，输出就绪信号
        this->make_input(payload, valid);
        this->make_output(ready);
    }

    [[nodiscard]] ch_bool fire() const { return this->valid & this->ready; }
    
    // Check if stream is stalled (valid but not ready)
    [[nodiscard]] ch_bool isStall() const { return this->valid & !(this->ready); }

    // 流是否空闲可接受数据（SpinalHDL `isFree` 语义：`!valid | ready`）
    [[nodiscard]] ch_bool isFree() const { return !(this->valid) | this->ready; }

    // FIFO queue member（返回 `StreamFifoResult<T, DEPTH>`；定义在
    // stream_bundle_member_inlines.h —— 不自动接管上游/消费端 ready）
    template <unsigned DEPTH> auto queue();

    // Pipeline member functions - declarations
    // The implementations are defined in stream_bundle_member_inlines.h
    // which must be included AFTER chlib::stream_pipeline.h
    
    // m2sPipe - Master-to-Slave pipeline (1-cycle delay for valid and payload)
    auto m2sPipe();
    
    // stage - Alias for m2sPipe
    auto stage();
    
    // s2mPipe - Slave-to-Master pipeline (0-cycle payload delay, 1-cycle ready delay)
    auto s2mPipe();
    
    // halfPipe - Half-bandwidth pipeline (all signals registered)
    auto halfPipe();
};

// Alias for ch_stream
template <typename T> using Stream = ch_stream<T>;

} // namespace ch

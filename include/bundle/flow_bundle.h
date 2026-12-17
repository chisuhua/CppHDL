#pragma once

#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"

namespace ch {

using ch::core::ch_bool;
using ch::core::bundle_base;

/**
 * ch_flow - 无反压的数据流接口
 * 包含 payload, valid 信号（无ready信号）
 *
 * ⚠️ Flow 没有 ready 字段 ⇒ 不承载反压语义，MUST NOT 直接接入需要停等的
 * 链路。需要反压时用 `toStream(ready)` 显式给出 ready，或把 Flow 视为
 * 「有效即消费」的单拍脉冲。`toStream()` 的无参重载把 ready 恒置为 1，
 * 只适用于下游**永远接收**的场合。
 */
template <typename T> struct ch_flow : public bundle_base<ch_flow<T>> {
    using Self = ch_flow<T>;
    T payload;     // 数据载荷
    ch_bool valid; // 有效信号

    ch_flow() = default;
    // explicit ch_flow(const std::string &prefix) {
    // this->set_name_prefix(prefix); }

    CH_BUNDLE_FIELDS_T(payload, valid)

    void as_master_direction() {
        // Master: 输出数据和有效信号
        this->make_output(payload, valid);
    }

    void as_slave_direction() {
        // Slave: 接收数据和有效信号
        this->make_input(payload, valid);
    }
    
    // Check if flow is firing (valid is true)
    [[nodiscard]] ch_bool fire() const { return this->valid; }

    /**
     * Flow → Stream，由调用方指定 ready。
     * payload / valid 与源 Flow 共享同一组节点；ready 由 `ready` 实参驱动。
     * `ready` 可为 `ch_bool` / `ch_in<ch_bool>` / `ch_out<ch_bool>` 等任意可
     * 取操作数的硬件值（经 `to_operand` 归一化，端口可绑）。
     * ⚠️ 调用方 MUST 负责把 ready 接到真实的下游就绪信号；传常量 1 等价于
     * 无参重载（下游永不反压）。
     */
    template <typename ReadyT>
    ch_stream<T> toStream(const ReadyT &ready) const {
        ch_stream<T> result;
        result.payload = this->payload;
        result.valid = this->valid;
        result.ready = ch_bool(ch::core::to_operand(ready).impl());
        return result;
    }

    /**
     * Flow → Stream 的便捷重载：ready 恒为 1（下游永远接收）。
     * ⚠️ 该重载会**丢弃反压**：下游若可能停等，MUST 改用 `toStream(ready)`。
     */
    ch_stream<T> toStream() const { return toStream(ch_bool(true)); }

    /**
     * Stream → Flow：只取 payload / valid，**丢弃 ready**（反压信息丢失）。
     * 调用方 MUST 保证下游不会因停止消费而丢数据。
     */
    static ch_flow<T> fromStream(const ch_stream<T> &src) {
        ch_flow<T> result;
        result.payload = src.payload;
        result.valid = src.valid;
        return result;
    }
};

} // namespace ch
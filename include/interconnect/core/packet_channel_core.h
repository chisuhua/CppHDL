#pragma once
// ────────────────────────────────────────────────────────────────
// core/packet_channel_core.h —— L1 协议无关 PacketChannel Core
//
// 每通道独立缓冲（独立实例 / 禁止跨通道共享 outstanding 锁）；Core 只解释规范
// 强制字段 `dst` / `opcode` / `last`，其余字段（含 ExtraHeader）逐位透传。
// 本文件 MUST NOT 出现任何具体协议字段名/扩展头字段名（协议无关性扫描守）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/packet_channel.h"

namespace ch::interconnect {

using ch::core::ch_bool;
using ch::core::ch_uint;

template <unsigned DST_W>
struct PacketChannelCoreTraits {
    static constexpr unsigned dst_width = DST_W;
};

template <typename PayloadT>
struct PacketChannelCore {
    static_assert(requires(PayloadT &p) {
        p.dst;
        p.opcode;
        p.last;
    }, "interconnect-packet-missing-standard-field: PacketChannel payload MUST 含 dst/opcode/last 规范字段");

    // 单通道独立链路：独立 1 深度缓冲（reset 经 flush 清空）；返回 FIFO 结果由调用方
    // 以 `stream_fifo_connect_ready` 接下游 ready（每通道一个实例，天然无跨通道共享锁）。
    static auto build_one(ch_stream<PayloadT> &in, ch_bool rst_n) {
        return chlib::stream_fifo<PayloadT, 1>(in, !rst_n);
    }
};

} // namespace ch::interconnect

#pragma once
// include/ch-cpu/core/stream_ports.h —— ISA-independent stream port wrappers
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_meta.h"
#include "core/bundle/bundle_traits.h"
#include "core/uint.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::get_bundle_width;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

// ── 流端口扁平包装（组件 IO 用）──────────────────────────────────
template <typename P> struct StreamOutPorts {
    static constexpr unsigned W = get_bundle_width<P>();
    ch_out<ch_uint<W>> payload{"payload"};
    ch_out<ch_bool> valid{"valid"};
    ch_in<ch_bool> ready{"ready"};
    explicit StreamOutPorts(const std::string &p = "")
        : payload{p + "payload"}, valid{p + "valid"}, ready{p + "ready"} {}
};
template <typename P> struct StreamInPorts {
    static constexpr unsigned W = get_bundle_width<P>();
    ch_in<ch_uint<W>> payload{"payload"};
    ch_in<ch_bool> valid{"valid"};
    ch_out<ch_bool> ready{"ready"};
    explicit StreamInPorts(const std::string &p = "")
        : payload{p + "payload"}, valid{p + "valid"}, ready{p + "ready"} {}
};

// ── 流端口接线助手：语义 = ch_stream<StagePayload>（payload/valid/ready 直连）──
// 两侧 payload 都是打包后的 ch_uint<W>；直连避免每拍 bundle 解包→重打包往返
// （宽 payload 的 bits_update 链在解释器后端代价极高）。字段解码由各 stage 按需做。
template <typename P>
inline void wire_stream(StreamOutPorts<P> &up, StreamInPorts<P> &down) {
    down.payload <<= up.payload;
    down.valid <<= up.valid;
    up.ready <<= down.ready;
}

} // namespace ch::ch_cpu

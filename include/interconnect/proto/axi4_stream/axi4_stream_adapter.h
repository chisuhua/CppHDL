#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_stream/axi4_stream_adapter.h —— AXI4-Stream ↔ StreamLink 适配器（L2）
//
// TLAST 强制（缺 TLAST 的多拍/连续流在 `StreamLinkFraming` 处编译期拒收）。
// 可选 sideband（tkeep/tstrb/tuser）缺省时按字段契约表 tie：
// keep=all-ones · strb=all-ones · user=0（字段契约表逐项登记 + 捕获测试名）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/stream_link.h"
#include "interconnect/proto/axi4_stream/axi4_stream_ports.h"
#include <cstdint>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;

template <unsigned DW, unsigned SW = (DW + 7) / 8, bool HAS_KEEP = false,
          bool HAS_STRB = false, bool HAS_USER = false, bool MULTI_BEAT = true>
struct Axi4StreamAdapter {
    using Sink = Axi4StreamSinkPorts<DW, SW, HAS_KEEP, HAS_STRB, HAS_USER>;
    using Source = Axi4StreamSourcePorts<DW, SW, HAS_KEEP, HAS_STRB, HAS_USER>;
    using Beat = canonical::StreamLinkBeat<DW, SW>;

    // 多拍/分帧必须带 TLAST（端口 tlast 恒存在）；配置守卫见 StreamLinkFraming。
    using Framing = canonical::StreamLinkFraming<MULTI_BEAT, true>;
    static_assert(Framing::multi_beat_allowed || !MULTI_BEAT,
                  "interconnect-streamlink-no-tlast-multibeat: 无 TLAST 的多拍/连续流在编译期拒收");

    static constexpr uint64_t all_ones() {
        return (SW >= 64) ? ~uint64_t(0) : ((uint64_t(1) << SW) - 1);
    }

    // 外部 AXI4-Stream master → 规范 StreamLink 流
    static void sink_in(Sink &p, ch_stream<Beat> &out) {
        Beat b;
        b.payload = ch_uint<DW>(p.tdata.impl());
        b.last = ch_bool(p.tlast.impl());
        if constexpr (HAS_KEEP) {
            b.keep = ch_uint<SW>(p.tkeep.impl());
        } else {
            b.keep = ch_uint<SW>(all_ones());  // tie：缺省 sideband = all-ones
        }
        if constexpr (HAS_STRB) {
            b.strb = ch_uint<SW>(p.tstrb.impl());
        } else {
            b.strb = ch_uint<SW>(all_ones());  // tie：缺省 sideband = all-ones
        }
        if constexpr (HAS_USER) {
            b.user = ch_bool(p.tuser.impl());
        } else {
            b.user = ch_bool(false);           // tie：缺省 sideband = 0
        }
        out.payload = b;
        out.valid = ch_bool(p.tvalid.impl());
    }

    // 规范 StreamLink 流 → 外部 AXI4-Stream slave
    static void link_to_source(ch_stream<Beat> &in, Source &p) {
        p.tdata <<= ch_uint<DW>(in.payload.payload.impl());
        p.tvalid <<= ch_bool(in.valid.impl());
        p.tlast <<= ch_bool(in.payload.last.impl());
        if constexpr (HAS_KEEP) {
            p.tkeep <<= ch_uint<SW>(in.payload.keep.impl());
        }
        if constexpr (HAS_STRB) {
            p.tstrb <<= ch_uint<SW>(in.payload.strb.impl());
        }
        if constexpr (HAS_USER) {
            p.tuser <<= ch_bool(in.payload.user.impl());
        }
        in.ready <<= ch_bool(p.tready.impl());
    }

    static void sink_out(Sink &p, ch_stream<Beat> &in) {
        p.tready <<= ch_bool(in.ready.impl());
    }
};

} // namespace ch::interconnect::proto

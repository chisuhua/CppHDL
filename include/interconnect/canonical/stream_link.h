#pragma once
// ────────────────────────────────────────────────────────────────
// canonical/stream_link.h —— StreamLink 规范 profile（ADR-092 D2b）
//
// 纯流：`ch_stream<StreamLinkBeat<DW,SW>>` = payload + 可选 sideband（last/keep/strb/user）。
// 多拍/分帧 MUST 带 TLAST（显式 sideband）；无 TLAST 的连续流为显式排除项（编译期拒收配置）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"

namespace ch::interconnect::canonical {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_uint;

template <unsigned DW, unsigned SW = (DW + 7) / 8>
struct StreamLinkBeat : public bundle_base<StreamLinkBeat<DW, SW>> {
    using Self = StreamLinkBeat<DW, SW>;
    ch_uint<DW> payload;
    ch_bool last;     // 多拍/分帧必须使用（AXI4-Stream 的 TLAST）
    ch_uint<SW> keep; // 可选 sideband（缺省 all-ones）
    ch_uint<SW> strb; // 可选 sideband（缺省 all-ones）
    ch_bool user;     // 可选 sideband（缺省 0）
    CH_BUNDLE_FIELDS_T(payload, last, keep, strb, user)
};

// 分帧配置守卫：无 TLAST 的多拍/连续流在编译期拒收。
template <bool MULTI_BEAT, bool HAS_TLAST>
struct StreamLinkFraming {
    static_assert(!MULTI_BEAT || HAS_TLAST,
                  "interconnect-streamlink-no-tlast-multibeat: 无 TLAST 的多拍/连续流在编译期拒收");
    static constexpr bool multi_beat_allowed = HAS_TLAST;
};

} // namespace ch::interconnect::canonical

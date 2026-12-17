#pragma once
// ────────────────────────────────────────────────────────────────
// canonical/packet_channel.h —— PacketChannel 规范 profile（ADR-092 D2c）
//
// 每通道独立 `ch_stream<Payload_c>`：真实的每通道字段 + 强制规范字段
// `dst`（路由键）/ `opcode`（ch_uint<4>；一致性 opcode 预留载体）/ `last`；
// 可选固定宽度 `ExtraHeader`（Bundle）由 Core 逐位透传（Core 不解释其字段）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"

namespace ch::interconnect::canonical {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_uint;

// 每通道真实字段（FieldsBundle，非空 Bundle） + 规范强制字段 + 可选扩展头
template <typename FieldsBundle, typename ExtraHeader, unsigned DST_W = 4>
struct PacketChannelPayload
    : public bundle_base<PacketChannelPayload<FieldsBundle, ExtraHeader, DST_W>> {
    using Self = PacketChannelPayload<FieldsBundle, ExtraHeader, DST_W>;
    FieldsBundle fields;
    ch_uint<DST_W> dst;
    ch_uint<kOpcodeWidth> opcode;
    ch_bool last;
    ExtraHeader extra;
    CH_BUNDLE_FIELDS_T(fields, dst, opcode, last, extra)
};

// 无 ExpansionHeader 的特化（可选 ExtraHeader 缺省：字段不存在，不占位）
template <typename FieldsBundle, unsigned DST_W>
struct PacketChannelPayload<FieldsBundle, void, DST_W>
    : public bundle_base<PacketChannelPayload<FieldsBundle, void, DST_W>> {
    using Self = PacketChannelPayload<FieldsBundle, void, DST_W>;
    FieldsBundle fields;
    ch_uint<DST_W> dst;
    ch_uint<kOpcodeWidth> opcode;
    ch_bool last;
    CH_BUNDLE_FIELDS_T(fields, dst, opcode, last)
};

} // namespace ch::interconnect::canonical

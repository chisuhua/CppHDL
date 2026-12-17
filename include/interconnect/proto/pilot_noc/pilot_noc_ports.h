#pragma once
// ────────────────────────────────────────────────────────────────
// proto/pilot_noc/pilot_noc_ports.h —— 自定义 NoC 协议 pilot `pilot_noc` 端口面
//
// 通道：fwd-A(ch0) / fwd-B(ch1)（≥2 正向通道）+ rev（反向通道，最少字段：仅 sink）。
// ch0 带 8 位 ExtraHeader 哨兵（反压/多拍下逐位透传）；ch1/rev 无扩展头（字段缺省）。
// 本协议是自定义 NoC 合成协议（合成命名，不是产品协议矩阵新增行）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include "interconnect/canonical/packet_channel.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

// 每通道真实字段（不出现 ExtraHeader 字段名于 Core；仅在 L2/Ports）
struct PilotNocCh0Fields : public bundle_base<PilotNocCh0Fields> {
    using Self = PilotNocCh0Fields;
    ch_uint<16> data;
    ch_uint<4> tag;
    CH_BUNDLE_FIELDS_T(data, tag)
};

struct PilotNocCh1Fields : public bundle_base<PilotNocCh1Fields> {
    using Self = PilotNocCh1Fields;
    ch_uint<8> data;
    CH_BUNDLE_FIELDS_T(data)
};

struct PilotNocRevFields : public bundle_base<PilotNocRevFields> {
    using Self = PilotNocRevFields;
    ch_uint<4> sink;
    CH_BUNDLE_FIELDS_T(sink)
};

struct PilotNocExtraHeader : public bundle_base<PilotNocExtraHeader> {
    using Self = PilotNocExtraHeader;
    ch_uint<8> sentinel;
    CH_BUNDLE_FIELDS_T(sentinel)
};

using PilotNocCh0Payload =
    canonical::PacketChannelPayload<PilotNocCh0Fields, PilotNocExtraHeader, 4>;
using PilotNocCh1Payload =
    canonical::PacketChannelPayload<PilotNocCh1Fields, void, 4>;
using PilotNocRevPayload =
    canonical::PacketChannelPayload<PilotNocRevFields, void, 4>;

template <unsigned DST_W = 4, unsigned OP_W = canonical::kOpcodeWidth>
struct PilotNocMasterPorts {
    // fwd-A (ch0) master → core，带 ExtraHeader
    ch_in<ch_uint<16>> ch0_data;
    ch_in<ch_uint<4>> ch0_tag;
    ch_in<ch_uint<DST_W>> ch0_dst;
    ch_in<ch_uint<OP_W>> ch0_opcode;
    ch_in<ch_bool> ch0_last;
    ch_in<ch_uint<8>> ch0_extra;
    ch_in<ch_bool> ch0_valid;
    ch_out<ch_bool> ch0_ready;
    // fwd-B (ch1) master → core（无 ExtraHeader）
    ch_in<ch_uint<8>> ch1_data;
    ch_in<ch_uint<DST_W>> ch1_dst;
    ch_in<ch_uint<OP_W>> ch1_opcode;
    ch_in<ch_bool> ch1_last;
    ch_in<ch_bool> ch1_valid;
    ch_out<ch_bool> ch1_ready;
    // rev 反向通道 core → master（最少字段：仅 sink）
    ch_out<ch_uint<4>> rev_sink;
    ch_out<ch_uint<DST_W>> rev_dst;
    ch_out<ch_uint<OP_W>> rev_opcode;
    ch_out<ch_bool> rev_last;
    ch_out<ch_bool> rev_valid;
    ch_in<ch_bool> rev_ready;

    explicit PilotNocMasterPorts(const std::string &p)
        : ch0_data{p + "ch0_data"}, ch0_tag{p + "ch0_tag"}, ch0_dst{p + "ch0_dst"},
          ch0_opcode{p + "ch0_opcode"}, ch0_last{p + "ch0_last"},
          ch0_extra{p + "ch0_extra"}, ch0_valid{p + "ch0_valid"},
          ch0_ready{p + "ch0_ready"}, ch1_data{p + "ch1_data"},
          ch1_dst{p + "ch1_dst"}, ch1_opcode{p + "ch1_opcode"},
          ch1_last{p + "ch1_last"}, ch1_valid{p + "ch1_valid"},
          ch1_ready{p + "ch1_ready"}, rev_sink{p + "rev_sink"},
          rev_dst{p + "rev_dst"}, rev_opcode{p + "rev_opcode"},
          rev_last{p + "rev_last"}, rev_valid{p + "rev_valid"},
          rev_ready{p + "rev_ready"} {}
};

template <unsigned DST_W = 4, unsigned OP_W = canonical::kOpcodeWidth>
struct PilotNocSlavePorts {
    // fwd-A (ch0) core → slave
    ch_out<ch_uint<16>> ch0_data;
    ch_out<ch_uint<4>> ch0_tag;
    ch_out<ch_uint<DST_W>> ch0_dst;
    ch_out<ch_uint<OP_W>> ch0_opcode;
    ch_out<ch_bool> ch0_last;
    ch_out<ch_uint<8>> ch0_extra;
    ch_out<ch_bool> ch0_valid;
    ch_in<ch_bool> ch0_ready;
    // fwd-B (ch1) core → slave
    ch_out<ch_uint<8>> ch1_data;
    ch_out<ch_uint<DST_W>> ch1_dst;
    ch_out<ch_uint<OP_W>> ch1_opcode;
    ch_out<ch_bool> ch1_last;
    ch_out<ch_bool> ch1_valid;
    ch_in<ch_bool> ch1_ready;
    // rev 反向通道 slave → core
    ch_in<ch_uint<4>> rev_sink;
    ch_in<ch_uint<DST_W>> rev_dst;
    ch_in<ch_uint<OP_W>> rev_opcode;
    ch_in<ch_bool> rev_last;
    ch_in<ch_bool> rev_valid;
    ch_out<ch_bool> rev_ready;

    explicit PilotNocSlavePorts(const std::string &p)
        : ch0_data{p + "ch0_data"}, ch0_tag{p + "ch0_tag"}, ch0_dst{p + "ch0_dst"},
          ch0_opcode{p + "ch0_opcode"}, ch0_last{p + "ch0_last"},
          ch0_extra{p + "ch0_extra"}, ch0_valid{p + "ch0_valid"},
          ch0_ready{p + "ch0_ready"}, ch1_data{p + "ch1_data"},
          ch1_dst{p + "ch1_dst"}, ch1_opcode{p + "ch1_opcode"},
          ch1_last{p + "ch1_last"}, ch1_valid{p + "ch1_valid"},
          ch1_ready{p + "ch1_ready"}, rev_sink{p + "rev_sink"},
          rev_dst{p + "rev_dst"}, rev_opcode{p + "rev_opcode"},
          rev_last{p + "rev_last"}, rev_valid{p + "rev_valid"},
          rev_ready{p + "rev_ready"} {}
};

} // namespace ch::interconnect::proto

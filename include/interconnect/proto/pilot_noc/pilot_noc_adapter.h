#pragma once
// ────────────────────────────────────────────────────────────────
// proto/pilot_noc/pilot_noc_adapter.h —— 自定义 NoC pilot 的 L2 适配器
//
// 协议端口 ↔ PacketChannel 规范 payload；ExtraHeader 逐位透传（Core 零感知）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/pilot_noc/pilot_noc_ports.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;

struct PilotNocAdapter {
    using MP = PilotNocMasterPorts<4, canonical::kOpcodeWidth>;
    using SP = PilotNocSlavePorts<4, canonical::kOpcodeWidth>;
    using PCh0 = PilotNocCh0Payload;
    using PCh1 = PilotNocCh1Payload;
    using PRev = PilotNocRevPayload;

    // master 正向通道输入（build 前）
    static void master_forward_in(MP &p, ch_stream<PCh0> &ch0, ch_stream<PCh1> &ch1) {
        PCh0 a;
        a.fields.data = ch_uint<16>(p.ch0_data.impl());
        a.fields.tag = ch_uint<4>(p.ch0_tag.impl());
        a.dst = ch_uint<4>(p.ch0_dst.impl());
        a.opcode = ch_uint<canonical::kOpcodeWidth>(p.ch0_opcode.impl());
        a.last = ch_bool(p.ch0_last.impl());
        a.extra.sentinel = ch_uint<8>(p.ch0_extra.impl());
        ch0.payload = a;
        ch0.valid = ch_bool(p.ch0_valid.impl());

        PCh1 b;
        b.fields.data = ch_uint<8>(p.ch1_data.impl());
        b.dst = ch_uint<4>(p.ch1_dst.impl());
        b.opcode = ch_uint<canonical::kOpcodeWidth>(p.ch1_opcode.impl());
        b.last = ch_bool(p.ch1_last.impl());
        ch1.payload = b;
        ch1.valid = ch_bool(p.ch1_valid.impl());
    }

    // slave 正向通道输出（build 后）
    static void slave_forward_out(SP &s, ch_stream<PCh0> &ch0, ch_stream<PCh1> &ch1) {
        s.ch0_data <<= ch_uint<16>(ch0.payload.fields.data.impl());
        s.ch0_tag <<= ch_uint<4>(ch0.payload.fields.tag.impl());
        s.ch0_dst <<= ch_uint<4>(ch0.payload.dst.impl());
        s.ch0_opcode <<= ch_uint<canonical::kOpcodeWidth>(ch0.payload.opcode.impl());
        s.ch0_last <<= ch_bool(ch0.payload.last.impl());
        s.ch0_extra <<= ch_uint<8>(ch0.payload.extra.sentinel.impl());
        s.ch0_valid <<= ch_bool(ch0.valid.impl());

        s.ch1_data <<= ch_uint<8>(ch1.payload.fields.data.impl());
        s.ch1_dst <<= ch_uint<4>(ch1.payload.dst.impl());
        s.ch1_opcode <<= ch_uint<canonical::kOpcodeWidth>(ch1.payload.opcode.impl());
        s.ch1_last <<= ch_bool(ch1.payload.last.impl());
        s.ch1_valid <<= ch_bool(ch1.valid.impl());
    }

    // slave 反向通道输入（build 前）
    static void slave_reverse_in(SP &s, ch_stream<PRev> &rev) {
        PRev r;
        r.fields.sink = ch_uint<4>(s.rev_sink.impl());
        r.dst = ch_uint<4>(s.rev_dst.impl());
        r.opcode = ch_uint<canonical::kOpcodeWidth>(s.rev_opcode.impl());
        r.last = ch_bool(s.rev_last.impl());
        rev.payload = r;
        rev.valid = ch_bool(s.rev_valid.impl());
    }

    // master 反向通道输出（build 后）
    static void master_reverse_out(MP &m, ch_stream<PRev> &rev) {
        m.rev_sink <<= ch_uint<4>(rev.payload.fields.sink.impl());
        m.rev_dst <<= ch_uint<4>(rev.payload.dst.impl());
        m.rev_opcode <<= ch_uint<canonical::kOpcodeWidth>(rev.payload.opcode.impl());
        m.rev_last <<= ch_bool(rev.payload.last.impl());
        m.rev_valid <<= ch_bool(rev.valid.impl());
    }
};

} // namespace ch::interconnect::proto

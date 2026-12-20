#pragma once
// include/ch-cpu/core/channel_profile.h —— stream-native CPU 通道端口面（canonical PacketChannel）
// ADR-096 D2 / D7 R1 + ADR-097 D1（ISA-independent channel layer）：
//   · CPU 是 core 级 master（不并入 include/interconnect/proto/**）
//   · A / DW / R 三通道，各独立 ch_stream<Payload_c>；payload = PacketChannelPayload
//   · opcode = CPU profile 自有常量 ChCpuChannelProfile::kOp* (0/1/2)，不引用 fields.h 的 kOp*
//   · namespace: ch::ch_cpu（D7 R2）
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/packet_channel.h"
#include <cstdint>
#include <string>

namespace ch::ch_cpu {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::interconnect::canonical::kLenWidth;
using ch::interconnect::canonical::kOpcodeWidth;
using ch::interconnect::canonical::kRespWidth;
using ch::interconnect::canonical::kSizeWidth;

// CPU profile channel opcodes (0=Get / 1=PutFull / 2=PutPartial)
struct ChCpuChannelProfile {
    static constexpr uint64_t kOpGet = 0;
    static constexpr uint64_t kOpPutFull = 1;
    static constexpr uint64_t kOpPutPartial = 2;
};

// 路由键宽度（与 TL-C 的 kTlCDstWidth 同宽）
inline constexpr unsigned kChCpuDstWidth = 4;

/// 字节道数 SW 的 log2（CPU profile 的 A.size 常量；SW 为 2 的幂）
constexpr unsigned ch_cpu_size_log2(unsigned sw) {
    unsigned r = 0;
    while (sw > 1) { sw >>= 1; ++r; }
    return r;
}

// ── A 通道字段（请求）────────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned SW>
struct ChCpuAddrFields : public bundle_base<ChCpuAddrFields<AW, IDW, SW>> {
    using Self = ChCpuAddrFields<AW, IDW, SW>;
    ch_uint<AW> addr;         // 字节地址
    ch_uint<kSizeWidth> size; // 每 beat 字节数的 log2
    ch_uint<kLenWidth> len;   // beat 数 - 1（首期恒 0）
    ch_uint<SW> mask;         // 字节道掩码（读全 1；写 = 实际掩码，与 DW.mask 同源）
    ch_uint<IDW> tag;         // 事务标识（每腿唯一递增；回显）
    CH_BUNDLE_FIELDS_T(addr, size, len, mask, tag)
};

// ── DW 通道字段（写数据）─────────────────────────────────────────
template <unsigned DW, unsigned SW, unsigned IDW>
struct ChCpuDataFields : public bundle_base<ChCpuDataFields<DW, SW, IDW>> {
    using Self = ChCpuDataFields<DW, SW, IDW>;
    ch_uint<DW> data;
    ch_uint<SW> mask;
    ch_uint<IDW> tag;
    CH_BUNDLE_FIELDS_T(data, mask, tag)
};

// ── R 通道字段（响应：读数据 + 事务状态）────────────────────────
template <unsigned DW, unsigned SW, unsigned IDW>
struct ChCpuRspFields : public bundle_base<ChCpuRspFields<DW, SW, IDW>> {
    using Self = ChCpuRspFields<DW, SW, IDW>;
    ch_uint<DW> data;           // 读数据（写事务为 0）
    ch_uint<SW> mask;           // 读字节道（读全 1 / 写为 0）
    ch_uint<kRespWidth> status; // Okay / SlaveErr / DecErr / Denied …
    ch_uint<IDW> tag;           // 事务标识（MUST 回显请求 tag）
    ch_bool bad;                // bad = (status != Okay)
    CH_BUNDLE_FIELDS_T(data, mask, status, tag, bad)
};

// ── canonical payload（强制字段 dst / opcode / last）──────────────
template <unsigned AW, unsigned IDW, unsigned SW>
using ChCpuAddrPayload =
    ch::interconnect::canonical::PacketChannelPayload<ChCpuAddrFields<AW, IDW, SW>, void,
                                                      kChCpuDstWidth>;
template <unsigned DW, unsigned SW, unsigned IDW>
using ChCpuDataPayload =
    ch::interconnect::canonical::PacketChannelPayload<ChCpuDataFields<DW, SW, IDW>, void,
                                                      kChCpuDstWidth>;
template <unsigned DW, unsigned SW, unsigned IDW>
using ChCpuRspPayload =
    ch::interconnect::canonical::PacketChannelPayload<ChCpuRspFields<DW, SW, IDW>, void,
                                                      kChCpuDstWidth>;

// ── master 视角平铺端口面（CPU 侧；顶层对外面用，ADR-042 D5）──────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct ChCpuMasterPorts {
    ch_out<ch_uint<AW>> a_addr{"a_addr"};
    ch_out<ch_uint<kSizeWidth>> a_size{"a_size"};
    ch_out<ch_uint<kLenWidth>> a_len{"a_len"};
    ch_out<ch_uint<SW>> a_mask{"a_mask"};
    ch_out<ch_uint<IDW>> a_tag{"a_tag"};
    ch_out<ch_uint<kOpcodeWidth>> a_opcode{"a_opcode"};
    ch_out<ch_uint<kChCpuDstWidth>> a_dst{"a_dst"};
    ch_out<ch_bool> a_valid{"a_valid"};
    ch_in<ch_bool> a_ready{"a_ready"};

    ch_out<ch_uint<DW>> dw_data{"dw_data"};
    ch_out<ch_uint<SW>> dw_mask{"dw_mask"};
    ch_out<ch_uint<IDW>> dw_tag{"dw_tag"};
    ch_out<ch_bool> dw_valid{"dw_valid"};
    ch_in<ch_bool> dw_ready{"dw_ready"};

    ch_in<ch_uint<DW>> r_data{"r_data"};
    ch_in<ch_uint<SW>> r_mask{"r_mask"};
    ch_in<ch_uint<kRespWidth>> r_status{"r_status"};
    ch_in<ch_uint<IDW>> r_tag{"r_tag"};
    ch_in<ch_bool> r_bad{"r_bad"};
    ch_in<ch_bool> r_valid{"r_valid"};
    ch_out<ch_bool> r_ready{"r_ready"};

    ch_out<ch_bool> opcode_err{"opcode_err"};

    explicit ChCpuMasterPorts(const std::string &p)
        : a_addr{p + "a_addr"}, a_size{p + "a_size"}, a_len{p + "a_len"}, a_mask{p + "a_mask"},
          a_tag{p + "a_tag"}, a_opcode{p + "a_opcode"}, a_dst{p + "a_dst"}, a_valid{p + "a_valid"},
          a_ready{p + "a_ready"},
          dw_data{p + "dw_data"}, dw_mask{p + "dw_mask"}, dw_tag{p + "dw_tag"}, dw_valid{p + "dw_valid"},
          dw_ready{p + "dw_ready"},
          r_data{p + "r_data"}, r_mask{p + "r_mask"}, r_status{p + "r_status"}, r_tag{p + "r_tag"},
          r_bad{p + "r_bad"}, r_valid{p + "r_valid"}, r_ready{p + "r_ready"},
          opcode_err{p + "opcode_err"} {}
};

// ── slave 视角平铺端口面（从端侧，供内存从端使用）────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct ChCpuSlavePorts {
    ch_in<ch_uint<AW>> a_addr{"a_addr"};
    ch_in<ch_uint<kSizeWidth>> a_size{"a_size"};
    ch_in<ch_uint<kLenWidth>> a_len{"a_len"};
    ch_in<ch_uint<SW>> a_mask{"a_mask"};
    ch_in<ch_uint<IDW>> a_tag{"a_tag"};
    ch_in<ch_uint<kOpcodeWidth>> a_opcode{"a_opcode"};
    ch_in<ch_uint<kChCpuDstWidth>> a_dst{"a_dst"};
    ch_in<ch_bool> a_valid{"a_valid"};
    ch_out<ch_bool> a_ready{"a_ready"};

    ch_in<ch_uint<DW>> dw_data{"dw_data"};
    ch_in<ch_uint<SW>> dw_mask{"dw_mask"};
    ch_in<ch_uint<IDW>> dw_tag{"dw_tag"};
    ch_in<ch_bool> dw_valid{"dw_valid"};
    ch_out<ch_bool> dw_ready{"dw_ready"};

    ch_out<ch_uint<DW>> r_data{"r_data"};
    ch_out<ch_uint<SW>> r_mask{"r_mask"};
    ch_out<ch_uint<kRespWidth>> r_status{"r_status"};
    ch_out<ch_uint<IDW>> r_tag{"r_tag"};
    ch_out<ch_bool> r_bad{"r_bad"};
    ch_out<ch_bool> r_valid{"r_valid"};
    ch_in<ch_bool> r_ready{"r_ready"};

    ch_out<ch_bool> opcode_err{"opcode_err"};

    explicit ChCpuSlavePorts(const std::string &p)
        : a_addr{p + "a_addr"}, a_size{p + "a_size"}, a_len{p + "a_len"}, a_mask{p + "a_mask"},
          a_tag{p + "a_tag"}, a_opcode{p + "a_opcode"}, a_dst{p + "a_dst"}, a_valid{p + "a_valid"},
          a_ready{p + "a_ready"},
          dw_data{p + "dw_data"}, dw_mask{p + "dw_mask"}, dw_tag{p + "dw_tag"}, dw_valid{p + "dw_valid"},
          dw_ready{p + "dw_ready"},
          r_data{p + "r_data"}, r_mask{p + "r_mask"}, r_status{p + "r_status"}, r_tag{p + "r_tag"},
          r_bad{p + "r_bad"}, r_valid{p + "r_valid"}, r_ready{p + "r_ready"},
          opcode_err{p + "opcode_err"} {}
};

// ── 模板参数编译期 fail-closed（带固定诊断 token；V2 编译负例 TU ×4）──
template <bool POWER_OF_TWO> struct ChCpuSwPow2Guard {
    static_assert(POWER_OF_TWO,
                  "ch_cpu_sw_pow2_violation: SW MUST be a power of two (SW ∈ {1,2,4,8,...})");
    static constexpr bool ok = true;
};
template <bool DW_EQ_8SW> struct ChCpuDwWidthGuard {
    static_assert(DW_EQ_8SW,
                  "ch_cpu_dw_width_violation: DW MUST equal 8*SW");
    static constexpr bool ok = true;
};
template <bool IDW_GE_1> struct ChCpuIdwGuard {
    static_assert(IDW_GE_1,
                  "ch_cpu_idw_violation: IDW MUST be >= 1");
    static constexpr bool ok = true;
};
template <bool SW_EQ_4> struct ChCpuCoreSw4Guard {
    static_assert(SW_EQ_4,
                  "ch_cpu_core_sw4_violation: core front-end requires SW == kDataBytes");
    static constexpr bool ok = true;
};

} // namespace ch::ch_cpu

#pragma once
// ────────────────────────────────────────────────────────────────
// proto/tilelink_c/tilelink_c_ports.h —— TileLink TL-C 通道视图端口面
//
// ADR-094 D2/D2b/§6.1：A/B/C/D/E 通道视图（仅协议层接口，不含一致性引擎）；
// canonical opcode 命名空间见 `.rddf/checks/interconnect-canonical-fields.md` 末节；
// TL-C 无原生 dst ⇒ L2 填对端常量（DST_W=4）；E 通道协议无 opcode ⇒ tie 0。
// `opcode_err` = 表外 opcode 闭集拒收的观测口（拍级）。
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

inline constexpr unsigned kTlCDstWidth = 4;

template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
struct TlCChAFields : public bundle_base<TlCChAFields<IDW, AW, DW, SW>> {
    using Self = TlCChAFields<IDW, AW, DW, SW>;
    ch_uint<3> param;
    ch_uint<3> size;
    ch_uint<IDW> source;
    ch_uint<AW> address;
    ch_uint<SW> mask;
    ch_uint<DW> data;
    ch_bool corrupt;
    CH_BUNDLE_FIELDS_T(param, size, source, address, mask, data, corrupt)
};

template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
struct TlCChBFields : public bundle_base<TlCChBFields<IDW, AW, DW, SW>> {
    using Self = TlCChBFields<IDW, AW, DW, SW>;
    ch_uint<2> param;
    ch_uint<3> size;
    ch_uint<IDW> source;
    ch_uint<AW> address;
    ch_uint<SW> mask;
    ch_uint<DW> data;
    ch_bool corrupt;
    CH_BUNDLE_FIELDS_T(param, size, source, address, mask, data, corrupt)
};

template <unsigned IDW, unsigned AW, unsigned DW>
struct TlCChCFields : public bundle_base<TlCChCFields<IDW, AW, DW>> {
    using Self = TlCChCFields<IDW, AW, DW>;
    ch_uint<3> param;
    ch_uint<IDW> source;
    ch_uint<AW> address;
    ch_uint<DW> data;
    ch_bool corrupt;
    CH_BUNDLE_FIELDS_T(param, source, address, data, corrupt)
};

template <unsigned IDW, unsigned DW>
struct TlCChDFields : public bundle_base<TlCChDFields<IDW, DW>> {
    using Self = TlCChDFields<IDW, DW>;
    ch_uint<2> param;
    ch_uint<3> size;
    ch_uint<IDW> source;
    ch_bool sink;
    ch_uint<DW> data;
    ch_bool denied;
    ch_bool corrupt;
    CH_BUNDLE_FIELDS_T(param, size, source, sink, data, denied, corrupt)
};

struct TlCChEFields : public bundle_base<TlCChEFields> {
    using Self = TlCChEFields;
    ch_bool sink;
    CH_BUNDLE_FIELDS_T(sink)
};

template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
using TlCChAPayload =
    canonical::PacketChannelPayload<TlCChAFields<IDW, AW, DW, SW>, void, kTlCDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
using TlCChBPayload =
    canonical::PacketChannelPayload<TlCChBFields<IDW, AW, DW, SW>, void, kTlCDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
using TlCChCPayload =
    canonical::PacketChannelPayload<TlCChCFields<IDW, AW, DW>, void, kTlCDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
using TlCChDPayload =
    canonical::PacketChannelPayload<TlCChDFields<IDW, DW>, void, kTlCDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW, unsigned SW>
using TlCChEPayload =
    canonical::PacketChannelPayload<TlCChEFields, void, kTlCDstWidth>;

// 上游（master）视角：A/C/E 由外部 master 驱动 → L2（input）；
// B/D 由 L2 驱动回外部 master（output）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkCMasterPorts {
    // A
    ch_in<ch_uint<3>> a_opcode;
    ch_in<ch_uint<3>> a_param;
    ch_in<ch_uint<3>> a_size;
    ch_in<ch_uint<IDW>> a_source;
    ch_in<ch_uint<AW>> a_address;
    ch_in<ch_uint<SW>> a_mask;
    ch_in<ch_uint<DW>> a_data;
    ch_in<ch_bool> a_corrupt;
    ch_in<ch_bool> a_valid;
    ch_out<ch_bool> a_ready;
    // B
    ch_out<ch_uint<3>> b_opcode;
    ch_out<ch_uint<2>> b_param;
    ch_out<ch_uint<3>> b_size;
    ch_out<ch_uint<IDW>> b_source;
    ch_out<ch_uint<AW>> b_address;
    ch_out<ch_uint<SW>> b_mask;
    ch_out<ch_uint<DW>> b_data;
    ch_out<ch_bool> b_corrupt;
    ch_out<ch_bool> b_valid;
    ch_in<ch_bool> b_ready;
    // C
    ch_in<ch_uint<3>> c_opcode;
    ch_in<ch_uint<3>> c_param;
    ch_in<ch_uint<IDW>> c_source;
    ch_in<ch_uint<AW>> c_address;
    ch_in<ch_uint<DW>> c_data;
    ch_in<ch_bool> c_corrupt;
    ch_in<ch_bool> c_valid;
    ch_out<ch_bool> c_ready;
    // D
    ch_out<ch_uint<3>> d_opcode;
    ch_out<ch_uint<2>> d_param;
    ch_out<ch_uint<3>> d_size;
    ch_out<ch_uint<IDW>> d_source;
    ch_out<ch_uint<1>> d_sink;
    ch_out<ch_uint<DW>> d_data;
    ch_out<ch_bool> d_denied;
    ch_out<ch_bool> d_corrupt;
    ch_out<ch_bool> d_valid;
    ch_in<ch_bool> d_ready;
    // E
    ch_in<ch_uint<1>> e_sink;
    ch_in<ch_bool> e_valid;
    ch_out<ch_bool> e_ready;
    // 表外 opcode 闭集拒收观测口
    ch_out<ch_bool> opcode_err;

    explicit TileLinkCMasterPorts(const std::string &p)
        : a_opcode{p + "a_opcode"}, a_param{p + "a_param"}, a_size{p + "a_size"},
          a_source{p + "a_source"}, a_address{p + "a_address"}, a_mask{p + "a_mask"},
          a_data{p + "a_data"}, a_corrupt{p + "a_corrupt"}, a_valid{p + "a_valid"},
          a_ready{p + "a_ready"},
          b_opcode{p + "b_opcode"}, b_param{p + "b_param"}, b_size{p + "b_size"},
          b_source{p + "b_source"}, b_address{p + "b_address"}, b_mask{p + "b_mask"},
          b_data{p + "b_data"}, b_corrupt{p + "b_corrupt"}, b_valid{p + "b_valid"},
          b_ready{p + "b_ready"},
          c_opcode{p + "c_opcode"}, c_param{p + "c_param"}, c_source{p + "c_source"},
          c_address{p + "c_address"}, c_data{p + "c_data"}, c_corrupt{p + "c_corrupt"},
          c_valid{p + "c_valid"}, c_ready{p + "c_ready"},
          d_opcode{p + "d_opcode"}, d_param{p + "d_param"}, d_size{p + "d_size"},
          d_source{p + "d_source"}, d_sink{p + "d_sink"}, d_data{p + "d_data"},
          d_denied{p + "d_denied"}, d_corrupt{p + "d_corrupt"}, d_valid{p + "d_valid"},
          d_ready{p + "d_ready"},
          e_sink{p + "e_sink"}, e_valid{p + "e_valid"}, e_ready{p + "e_ready"},
          opcode_err{p + "opcode_err"} {}
};

// 下游（slave）视角：方向镜像。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkCSlavePorts {
    // A
    ch_out<ch_uint<3>> a_opcode;
    ch_out<ch_uint<3>> a_param;
    ch_out<ch_uint<3>> a_size;
    ch_out<ch_uint<IDW>> a_source;
    ch_out<ch_uint<AW>> a_address;
    ch_out<ch_uint<SW>> a_mask;
    ch_out<ch_uint<DW>> a_data;
    ch_out<ch_bool> a_corrupt;
    ch_out<ch_bool> a_valid;
    ch_in<ch_bool> a_ready;
    // B
    ch_in<ch_uint<3>> b_opcode;
    ch_in<ch_uint<2>> b_param;
    ch_in<ch_uint<3>> b_size;
    ch_in<ch_uint<IDW>> b_source;
    ch_in<ch_uint<AW>> b_address;
    ch_in<ch_uint<SW>> b_mask;
    ch_in<ch_uint<DW>> b_data;
    ch_in<ch_bool> b_corrupt;
    ch_in<ch_bool> b_valid;
    ch_out<ch_bool> b_ready;
    // C
    ch_out<ch_uint<3>> c_opcode;
    ch_out<ch_uint<3>> c_param;
    ch_out<ch_uint<IDW>> c_source;
    ch_out<ch_uint<AW>> c_address;
    ch_out<ch_uint<DW>> c_data;
    ch_out<ch_bool> c_corrupt;
    ch_out<ch_bool> c_valid;
    ch_in<ch_bool> c_ready;
    // D
    ch_in<ch_uint<3>> d_opcode;
    ch_in<ch_uint<2>> d_param;
    ch_in<ch_uint<3>> d_size;
    ch_in<ch_uint<IDW>> d_source;
    ch_in<ch_uint<1>> d_sink;
    ch_in<ch_uint<DW>> d_data;
    ch_in<ch_bool> d_denied;
    ch_in<ch_bool> d_corrupt;
    ch_in<ch_bool> d_valid;
    ch_out<ch_bool> d_ready;
    // E
    ch_out<ch_uint<1>> e_sink;
    ch_out<ch_bool> e_valid;
    ch_in<ch_bool> e_ready;
    // 表外 opcode 闭集拒收观测口
    ch_out<ch_bool> opcode_err;

    explicit TileLinkCSlavePorts(const std::string &p)
        : a_opcode{p + "a_opcode"}, a_param{p + "a_param"}, a_size{p + "a_size"},
          a_source{p + "a_source"}, a_address{p + "a_address"}, a_mask{p + "a_mask"},
          a_data{p + "a_data"}, a_corrupt{p + "a_corrupt"}, a_valid{p + "a_valid"},
          a_ready{p + "a_ready"},
          b_opcode{p + "b_opcode"}, b_param{p + "b_param"}, b_size{p + "b_size"},
          b_source{p + "b_source"}, b_address{p + "b_address"}, b_mask{p + "b_mask"},
          b_data{p + "b_data"}, b_corrupt{p + "b_corrupt"}, b_valid{p + "b_valid"},
          b_ready{p + "b_ready"},
          c_opcode{p + "c_opcode"}, c_param{p + "c_param"}, c_source{p + "c_source"},
          c_address{p + "c_address"}, c_data{p + "c_data"}, c_corrupt{p + "c_corrupt"},
          c_valid{p + "c_valid"}, c_ready{p + "c_ready"},
          d_opcode{p + "d_opcode"}, d_param{p + "d_param"}, d_size{p + "d_size"},
          d_source{p + "d_source"}, d_sink{p + "d_sink"}, d_data{p + "d_data"},
          d_denied{p + "d_denied"}, d_corrupt{p + "d_corrupt"}, d_valid{p + "d_valid"},
          d_ready{p + "d_ready"},
          e_sink{p + "e_sink"}, e_valid{p + "e_valid"}, e_ready{p + "e_ready"},
          opcode_err{p + "opcode_err"} {}
};

} // namespace ch::interconnect::proto

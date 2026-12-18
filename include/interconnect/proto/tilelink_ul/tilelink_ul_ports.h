#pragma once
// ────────────────────────────────────────────────────────────────
// proto/tilelink_ul/tilelink_ul_ports.h —— TileLink TL-UL 端口面（TileLink A/D 通道视图）
// ADR-094 D2 表：A/D 通道；`a_opcode` 显式映射；`a_mask` 分方向；source ID；
// `d_denied`/`d_corrupt`。宿主 `__io` · 叶子全 ch_in/ch_out · rst_n 留根级。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkUlMasterPorts {
    // A 通道（外部 TL master → L2）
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
    // D 通道（L2 → 外部 TL master）
    ch_out<ch_uint<3>> d_opcode;
    ch_out<ch_uint<3>> d_param;
    ch_out<ch_uint<3>> d_size;
    ch_out<ch_uint<IDW>> d_source;
    ch_out<ch_uint<DW>> d_data;
    ch_out<ch_bool> d_denied;
    ch_out<ch_bool> d_corrupt;
    ch_out<ch_bool> d_valid;
    ch_in<ch_bool> d_ready;

    explicit TileLinkUlMasterPorts(const std::string &p)
        : a_opcode{p + "a_opcode"}, a_param{p + "a_param"}, a_size{p + "a_size"},
          a_source{p + "a_source"}, a_address{p + "a_address"},
          a_mask{p + "a_mask"}, a_data{p + "a_data"}, a_corrupt{p + "a_corrupt"},
          a_valid{p + "a_valid"}, a_ready{p + "a_ready"},
          d_opcode{p + "d_opcode"}, d_param{p + "d_param"}, d_size{p + "d_size"},
          d_source{p + "d_source"}, d_data{p + "d_data"},
          d_denied{p + "d_denied"}, d_corrupt{p + "d_corrupt"},
          d_valid{p + "d_valid"}, d_ready{p + "d_ready"} {}
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkUlSlavePorts {
    // A 通道（L2 → 外部 TL slave）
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
    // D 通道（外部 TL slave → L2）
    ch_in<ch_uint<3>> d_opcode;
    ch_in<ch_uint<3>> d_param;
    ch_in<ch_uint<3>> d_size;
    ch_in<ch_uint<IDW>> d_source;
    ch_in<ch_uint<DW>> d_data;
    ch_in<ch_bool> d_denied;
    ch_in<ch_bool> d_corrupt;
    ch_in<ch_bool> d_valid;
    ch_out<ch_bool> d_ready;

    explicit TileLinkUlSlavePorts(const std::string &p)
        : a_opcode{p + "a_opcode"}, a_param{p + "a_param"}, a_size{p + "a_size"},
          a_source{p + "a_source"}, a_address{p + "a_address"},
          a_mask{p + "a_mask"}, a_data{p + "a_data"}, a_corrupt{p + "a_corrupt"},
          a_valid{p + "a_valid"}, a_ready{p + "a_ready"},
          d_opcode{p + "d_opcode"}, d_param{p + "d_param"}, d_size{p + "d_size"},
          d_source{p + "d_source"}, d_data{p + "d_data"},
          d_denied{p + "d_denied"}, d_corrupt{p + "d_corrupt"},
          d_valid{p + "d_valid"}, d_ready{p + "d_ready"} {}
};

} // namespace ch::interconnect::proto

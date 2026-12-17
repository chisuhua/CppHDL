#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_stream/axi4_stream_ports.h —— 真实 AXI4-Stream 协议端口面
//
// TLAST 强制（多拍/分帧）；可选 sideband `tkeep`/`tstrb`/`tuser` 由模板参数选择
// （关闭时该端口不存在，规范 StreamLinkBeat 侧按字段契约表 tie 缺省值）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include <string>
#include <type_traits>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

struct EmptyPortField {
    explicit EmptyPortField(const std::string &) {}
    EmptyPortField() = default;
};

template <bool E, typename P> using OptPort = std::conditional_t<E, P, EmptyPortField>;

// 本适配器作为 AXI4-Stream 从端（外部 master → 本适配器）
template <unsigned DW, unsigned SW = (DW + 7) / 8, bool HAS_KEEP = false,
          bool HAS_STRB = false, bool HAS_USER = false>
struct Axi4StreamSinkPorts {
    ch_in<ch_uint<DW>> tdata;
    ch_in<ch_bool> tvalid;
    ch_in<ch_bool> tlast;
    OptPort<HAS_KEEP, ch_in<ch_uint<SW>>> tkeep;
    OptPort<HAS_STRB, ch_in<ch_uint<SW>>> tstrb;
    OptPort<HAS_USER, ch_in<ch_bool>> tuser;
    ch_out<ch_bool> tready;

    explicit Axi4StreamSinkPorts(const std::string &p)
        : tdata{p + "tdata"}, tvalid{p + "tvalid"}, tlast{p + "tlast"},
          tkeep{p + "tkeep"}, tstrb{p + "tstrb"}, tuser{p + "tuser"},
          tready{p + "tready"} {}
};

// 本适配器作为 AXI4-Stream 主端（本适配器 → 外部 slave）
template <unsigned DW, unsigned SW = (DW + 7) / 8, bool HAS_KEEP = false,
          bool HAS_STRB = false, bool HAS_USER = false>
struct Axi4StreamSourcePorts {
    ch_out<ch_uint<DW>> tdata;
    ch_out<ch_bool> tvalid;
    ch_out<ch_bool> tlast;
    OptPort<HAS_KEEP, ch_out<ch_uint<SW>>> tkeep;
    OptPort<HAS_STRB, ch_out<ch_uint<SW>>> tstrb;
    OptPort<HAS_USER, ch_out<ch_bool>> tuser;
    ch_in<ch_bool> tready;

    explicit Axi4StreamSourcePorts(const std::string &p)
        : tdata{p + "tdata"}, tvalid{p + "tvalid"}, tlast{p + "tlast"},
          tkeep{p + "tkeep"}, tstrb{p + "tstrb"}, tuser{p + "tuser"},
          tready{p + "tready"} {}
};

} // namespace ch::interconnect::proto

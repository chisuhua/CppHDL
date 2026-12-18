#pragma once
// ────────────────────────────────────────────────────────────────
// proto/ahb_lite/ahb_lite_ports.h —— AHB-Lite 端口面
// ADR-094 D2 表（含 dated addendum）：Ports 含 HSIZE/HTRANS/HBURST/HPROT；
// 单拍基础；无 ID；OKAY/ERROR（hresp 1 位）。宿主 `__io` · 叶子全 ch_in/ch_out。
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

template <unsigned AW, unsigned DW, unsigned SW>
struct AhbLiteMasterPorts {
    // 外部 AHB master → L2（L2 充当 AHB slave）
    ch_in<ch_uint<AW>> haddr;
    ch_in<ch_uint<2>> htrans;
    ch_in<ch_bool> hwrite;
    ch_in<ch_uint<3>> hsize;
    ch_in<ch_uint<3>> hburst;
    ch_in<ch_uint<4>> hprot;
    ch_in<ch_uint<DW>> hwdata;
    ch_out<ch_uint<DW>> hrdata;
    ch_out<ch_bool> hready;
    ch_out<ch_bool> hresp;

    explicit AhbLiteMasterPorts(const std::string &p)
        : haddr{p + "haddr"}, htrans{p + "htrans"}, hwrite{p + "hwrite"},
          hsize{p + "hsize"}, hburst{p + "hburst"}, hprot{p + "hprot"},
          hwdata{p + "hwdata"}, hrdata{p + "hrdata"}, hready{p + "hready"},
          hresp{p + "hresp"} {}
};

template <unsigned AW, unsigned DW, unsigned SW>
struct AhbLiteSlavePorts {
    // L2（AHB master）→ 外部 AHB slave
    ch_out<ch_uint<AW>> haddr;
    ch_out<ch_uint<2>> htrans;
    ch_out<ch_bool> hwrite;
    ch_out<ch_uint<3>> hsize;
    ch_out<ch_uint<3>> hburst;
    ch_out<ch_uint<4>> hprot;
    ch_out<ch_uint<DW>> hwdata;
    ch_in<ch_uint<DW>> hrdata;
    ch_in<ch_bool> hready;
    ch_in<ch_bool> hresp;

    explicit AhbLiteSlavePorts(const std::string &p)
        : haddr{p + "haddr"}, htrans{p + "htrans"}, hwrite{p + "hwrite"},
          hsize{p + "hsize"}, hburst{p + "hburst"}, hprot{p + "hprot"},
          hwdata{p + "hwdata"}, hrdata{p + "hrdata"}, hready{p + "hready"},
          hresp{p + "hresp"} {}
};

} // namespace ch::interconnect::proto

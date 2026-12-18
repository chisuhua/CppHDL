#pragma once
// ────────────────────────────────────────────────────────────────
// proto/wishbone_classic/wishbone_classic_ports.h —— Wishbone classic 端口面
// ADR-094 D2 表：单拍；`cti/bte` 突发延后/排除；`ack/err/rty → Okay/SlaveErr/Retry`；
// ID tie 0；size tie log2(DW/8)。宿主 `__io` · 叶子全 ch_in/ch_out · rst_n 留根级。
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
struct WishboneClassicMasterPorts {
    // 外部 WB master → 本适配器（L2 充当 WB target）
    ch_in<ch_bool> cyc;
    ch_in<ch_bool> stb;
    ch_in<ch_bool> we;
    ch_in<ch_uint<AW>> adr;
    ch_in<ch_uint<DW>> wdata;
    ch_in<ch_uint<SW>> sel;
    ch_out<ch_uint<DW>> rdata;
    ch_out<ch_bool> ack;
    ch_out<ch_bool> err;
    ch_out<ch_bool> rty;

    explicit WishboneClassicMasterPorts(const std::string &p)
        : cyc{p + "cyc"}, stb{p + "stb"}, we{p + "we"}, adr{p + "adr"},
          wdata{p + "wdata"}, sel{p + "sel"}, rdata{p + "rdata"},
          ack{p + "ack"}, err{p + "err"}, rty{p + "rty"} {}
};

template <unsigned AW, unsigned DW, unsigned SW>
struct WishboneClassicSlavePorts {
    // 本适配器（WB master）→ 外部 WB target
    ch_out<ch_bool> cyc;
    ch_out<ch_bool> stb;
    ch_out<ch_bool> we;
    ch_out<ch_uint<AW>> adr;
    ch_out<ch_uint<DW>> wdata;
    ch_out<ch_uint<SW>> sel;
    ch_in<ch_uint<DW>> rdata;
    ch_in<ch_bool> ack;
    ch_in<ch_bool> err;
    ch_in<ch_bool> rty;

    explicit WishboneClassicSlavePorts(const std::string &p)
        : cyc{p + "cyc"}, stb{p + "stb"}, we{p + "we"}, adr{p + "adr"},
          wdata{p + "wdata"}, sel{p + "sel"}, rdata{p + "rdata"},
          ack{p + "ack"}, err{p + "err"}, rty{p + "rty"} {}
};

} // namespace ch::interconnect::proto

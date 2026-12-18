#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_lite/axi4_lite_ports.h —— AXI4-Lite 端口面（新通用层）
//
// ADR-094 D2 表（含 2026-12-18 dated addendum）：单拍 AW/W/B/AR/R；
// 含 `awsize/arsize`（转接，非 tie）与 3-bit `awprot/arprot`（丢弃）；
// 无 `len`/`burst`/`id`。端口结构体位于宿主 `__io`；`rst_n` 留 wrapper 根级。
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
struct Axi4LiteMasterPorts {
    // AW
    ch_in<ch_uint<AW>> awaddr;
    ch_in<ch_uint<3>> awsize;
    ch_in<ch_uint<3>> awprot;
    ch_in<ch_bool> awvalid;
    ch_out<ch_bool> awready;
    // W
    ch_in<ch_uint<DW>> wdata;
    ch_in<ch_uint<SW>> wstrb;
    ch_in<ch_bool> wvalid;
    ch_out<ch_bool> wready;
    // B
    ch_out<ch_uint<2>> bresp;
    ch_out<ch_bool> bvalid;
    ch_in<ch_bool> bready;
    // AR
    ch_in<ch_uint<AW>> araddr;
    ch_in<ch_uint<3>> arsize;
    ch_in<ch_uint<3>> arprot;
    ch_in<ch_bool> arvalid;
    ch_out<ch_bool> arready;
    // R
    ch_out<ch_uint<DW>> rdata;
    ch_out<ch_uint<2>> rresp;
    ch_out<ch_bool> rvalid;
    ch_in<ch_bool> rready;

    explicit Axi4LiteMasterPorts(const std::string &p)
        : awaddr{p + "awaddr"}, awsize{p + "awsize"}, awprot{p + "awprot"},
          awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wvalid{p + "wvalid"},
          wready{p + "wready"}, bresp{p + "bresp"}, bvalid{p + "bvalid"},
          bready{p + "bready"}, araddr{p + "araddr"}, arsize{p + "arsize"},
          arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"},
          rready{p + "rready"} {}
};

template <unsigned AW, unsigned DW, unsigned SW>
struct Axi4LiteSlavePorts {
    // AW
    ch_out<ch_uint<AW>> awaddr;
    ch_out<ch_uint<3>> awsize;
    ch_out<ch_uint<3>> awprot;
    ch_out<ch_bool> awvalid;
    ch_in<ch_bool> awready;
    // W
    ch_out<ch_uint<DW>> wdata;
    ch_out<ch_uint<SW>> wstrb;
    ch_out<ch_bool> wvalid;
    ch_in<ch_bool> wready;
    // B
    ch_in<ch_uint<2>> bresp;
    ch_in<ch_bool> bvalid;
    ch_out<ch_bool> bready;
    // AR
    ch_out<ch_uint<AW>> araddr;
    ch_out<ch_uint<3>> arsize;
    ch_out<ch_uint<3>> arprot;
    ch_out<ch_bool> arvalid;
    ch_in<ch_bool> arready;
    // R
    ch_in<ch_uint<DW>> rdata;
    ch_in<ch_uint<2>> rresp;
    ch_in<ch_bool> rvalid;
    ch_out<ch_bool> rready;

    explicit Axi4LiteSlavePorts(const std::string &p)
        : awaddr{p + "awaddr"}, awsize{p + "awsize"}, awprot{p + "awprot"},
          awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wvalid{p + "wvalid"},
          wready{p + "wready"}, bresp{p + "bresp"}, bvalid{p + "bvalid"},
          bready{p + "bready"}, araddr{p + "araddr"}, arsize{p + "arsize"},
          arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"},
          rready{p + "rready"} {}
};

} // namespace ch::interconnect::proto

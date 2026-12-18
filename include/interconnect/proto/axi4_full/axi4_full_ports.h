#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_full/axi4_full_ports.h —— AXI4 Full 标准 AMBA 端口面（新通用层）
//
// ADR-094 D1：标准 AMBA 端口面（`awlen/arlen` 8 位、无已废弃的 `wid`、
// 含 3-bit `awprot/arprot`）；`cache/qos/region/lock` 不属首期 Ports。
// 与既有 `include/axi4/**` 旧实现**并行**（不包装、不复用其信号结构）。
// 端口结构体位于宿主 `__io`；叶子全 ch_in/ch_out；`rst_n` 留在 wrapper 根级。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/io.h"
#include "core/traits.h"
#include "core/uint.h"
#include <string>
#include <type_traits>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct Axi4FullMasterPorts {
    // AW
    ch_in<ch_uint<IDW>> awid;
    ch_in<ch_uint<AW>> awaddr;
    ch_in<ch_uint<8>> awlen;
    ch_in<ch_uint<3>> awsize;
    ch_in<ch_uint<2>> awburst;
    ch_in<ch_uint<3>> awprot;
    ch_in<ch_bool> awvalid;
    ch_out<ch_bool> awready;
    // W
    ch_in<ch_uint<DW>> wdata;
    ch_in<ch_uint<SW>> wstrb;
    ch_in<ch_bool> wlast;
    ch_in<ch_bool> wvalid;
    ch_out<ch_bool> wready;
    // B
    ch_out<ch_uint<IDW>> bid;
    ch_out<ch_uint<2>> bresp;
    ch_out<ch_bool> bvalid;
    ch_in<ch_bool> bready;
    // AR
    ch_in<ch_uint<IDW>> arid;
    ch_in<ch_uint<AW>> araddr;
    ch_in<ch_uint<8>> arlen;
    ch_in<ch_uint<3>> arsize;
    ch_in<ch_uint<2>> arburst;
    ch_in<ch_uint<3>> arprot;
    ch_in<ch_bool> arvalid;
    ch_out<ch_bool> arready;
    // R
    ch_out<ch_uint<IDW>> rid;
    ch_out<ch_uint<DW>> rdata;
    ch_out<ch_uint<2>> rresp;
    ch_out<ch_bool> rlast;
    ch_out<ch_bool> rvalid;
    ch_in<ch_bool> rready;

    explicit Axi4FullMasterPorts(const std::string &p)
        : awid{p + "awid"}, awaddr{p + "awaddr"}, awlen{p + "awlen"},
          awsize{p + "awsize"}, awburst{p + "awburst"}, awprot{p + "awprot"},
          awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wlast{p + "wlast"},
          wvalid{p + "wvalid"}, wready{p + "wready"},
          bid{p + "bid"}, bresp{p + "bresp"}, bvalid{p + "bvalid"},
          bready{p + "bready"},
          arid{p + "arid"}, araddr{p + "araddr"}, arlen{p + "arlen"},
          arsize{p + "arsize"}, arburst{p + "arburst"}, arprot{p + "arprot"},
          arvalid{p + "arvalid"}, arready{p + "arready"},
          rid{p + "rid"}, rdata{p + "rdata"}, rresp{p + "rresp"},
          rlast{p + "rlast"}, rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct Axi4FullSlavePorts {
    // AW
    ch_out<ch_uint<IDW>> awid;
    ch_out<ch_uint<AW>> awaddr;
    ch_out<ch_uint<8>> awlen;
    ch_out<ch_uint<3>> awsize;
    ch_out<ch_uint<2>> awburst;
    ch_out<ch_uint<3>> awprot;
    ch_out<ch_bool> awvalid;
    ch_in<ch_bool> awready;
    // W
    ch_out<ch_uint<DW>> wdata;
    ch_out<ch_uint<SW>> wstrb;
    ch_out<ch_bool> wlast;
    ch_out<ch_bool> wvalid;
    ch_in<ch_bool> wready;
    // B
    ch_in<ch_uint<IDW>> bid;
    ch_in<ch_uint<2>> bresp;
    ch_in<ch_bool> bvalid;
    ch_out<ch_bool> bready;
    // AR
    ch_out<ch_uint<IDW>> arid;
    ch_out<ch_uint<AW>> araddr;
    ch_out<ch_uint<8>> arlen;
    ch_out<ch_uint<3>> arsize;
    ch_out<ch_uint<2>> arburst;
    ch_out<ch_uint<3>> arprot;
    ch_out<ch_bool> arvalid;
    ch_in<ch_bool> arready;
    // R
    ch_in<ch_uint<IDW>> rid;
    ch_in<ch_uint<DW>> rdata;
    ch_in<ch_uint<2>> rresp;
    ch_in<ch_bool> rlast;
    ch_in<ch_bool> rvalid;
    ch_out<ch_bool> rready;

    explicit Axi4FullSlavePorts(const std::string &p)
        : awid{p + "awid"}, awaddr{p + "awaddr"}, awlen{p + "awlen"},
          awsize{p + "awsize"}, awburst{p + "awburst"}, awprot{p + "awprot"},
          awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wlast{p + "wlast"},
          wvalid{p + "wvalid"}, wready{p + "wready"},
          bid{p + "bid"}, bresp{p + "bresp"}, bvalid{p + "bvalid"},
          bready{p + "bready"},
          arid{p + "arid"}, araddr{p + "araddr"}, arlen{p + "arlen"},
          arsize{p + "arsize"}, arburst{p + "arburst"}, arprot{p + "arprot"},
          arvalid{p + "arvalid"}, arready{p + "arready"},
          rid{p + "rid"}, rdata{p + "rdata"}, rresp{p + "rresp"},
          rlast{p + "rlast"}, rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

// 端口是否有旧方言 `wid` 成员（模板上下文里检查，缺失 ⇒ false 而非硬错误）
template <typename P>
inline constexpr bool axi4_full_has_wid_v = requires { std::declval<P &>().wid; };

// 标准 AMBA 端口面契约（ADR-094 D1）：无 `wid`、`awlen/arlen`=8 位、`awprot/arprot`=3 位。
// 旧方言（4-bit len / wid）作为**负例**在此编译期拒收（固定诊断子串）。
template <typename P>
struct Axi4FullPortContract {
    static_assert(!requires { std::declval<P &>().wid; },
                  "interconnect-axi4-full-no-wid: AXI4 Full 标准端口面禁止旧方言 wid");
    static_assert(
        ch::core::ch_width_v<std::remove_cvref_t<decltype(std::declval<P &>().awlen)>> == 8,
        "interconnect-axi4-full-len8: awlen MUST 为 8 位");
    static_assert(
        ch::core::ch_width_v<std::remove_cvref_t<decltype(std::declval<P &>().arlen)>> == 8,
        "interconnect-axi4-full-len8: arlen MUST 为 8 位");
    static_assert(
        ch::core::ch_width_v<std::remove_cvref_t<decltype(std::declval<P &>().awprot)>> == 3,
        "interconnect-axi4-full-prot3: awprot MUST 为 3 位");
    static_assert(
        ch::core::ch_width_v<std::remove_cvref_t<decltype(std::declval<P &>().arprot)>> == 3,
        "interconnect-axi4-full-prot3: arprot MUST 为 3 位");
    static constexpr bool ok = true;
};

} // namespace ch::interconnect::proto

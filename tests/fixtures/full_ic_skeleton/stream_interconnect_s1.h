#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s1.h —— 通用 stream 互连引擎 · **切片 S1：1×1 直通**
//
// ADR-087 P3 的**最小可验证切片**：1 master × 1 slave，5 平面全直通
// （AW/W/B/AR/R 逐信号连线，无仲裁、无地址路由、无在途门控）。
//
// 目的：先把「端口 → stream 组合 → 端口」的接线骨架跑通并**仿真实测**，
//       再在 S2/S3/S4 逐片加地址路由 / 仲裁 / act 状态机。
//
// 分工不变（D3.1）：引擎 = 类模板（**非 Component**）；端口面 = 结构体（D3 形态）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "axi4/stream_interconnect.h"  // 复用 FullMasterPorts / FullSlavePorts
#include <array>

namespace axi4 {

using namespace ch::core;

// S1：1 master × 1 slave，5 平面直通。
// ⚠️ 本切片**不参数化** M/S（固定 1×1）—— 只为验证 5 平面接线正确；
//    参数化 + 仲裁在后续切片。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct PassThrough11 {
    template <typename MP, typename SP>
    static void build(MP &m, SP &s) {
        // AW
        s.awvalid = ch_bool(m.awvalid.impl());
        s.awaddr = ch_uint<AW>(m.awaddr.impl());
        s.awid = ch_uint<IDW>(m.awid.impl());
        s.awlen = ch_uint<4>(m.awlen.impl());
        s.awsize = ch_uint<3>(m.awsize.impl());
        s.awburst = ch_uint<2>(m.awburst.impl());
        m.awready = ch_bool(s.awready.impl());
        // W
        s.wvalid = ch_bool(m.wvalid.impl());
        s.wdata = ch_uint<DW>(m.wdata.impl());
        s.wid = ch_uint<IDW>(m.wid.impl());
        s.wstrb = ch_uint<NB>(m.wstrb.impl());
        s.wlast = ch_bool(m.wlast.impl());
        m.wready = ch_bool(s.wready.impl());
        // B
        m.bid = ch_uint<IDW>(s.bid.impl());
        m.bresp = ch_uint<2>(s.bresp.impl());
        m.bvalid = ch_bool(s.bvalid.impl());
        s.bready = ch_bool(m.bready.impl());
        // AR
        s.arvalid = ch_bool(m.arvalid.impl());
        s.araddr = ch_uint<AW>(m.araddr.impl());
        s.arid = ch_uint<IDW>(m.arid.impl());
        s.arlen = ch_uint<4>(m.arlen.impl());
        s.arsize = ch_uint<3>(m.arsize.impl());
        s.arburst = ch_uint<2>(m.arburst.impl());
        m.arready = ch_bool(s.arready.impl());
        // R
        m.rdata = ch_uint<DW>(s.rdata.impl());
        m.rid = ch_uint<IDW>(s.rid.impl());
        m.rresp = ch_uint<2>(s.rresp.impl());
        m.rlast = ch_bool(s.rlast.impl());
        m.rvalid = ch_bool(s.rvalid.impl());
        s.rready = ch_bool(m.rready.impl());
    }
};

}  // namespace axi4

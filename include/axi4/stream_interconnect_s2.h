#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s2.h —— 通用 stream 互连引擎 · **切片 S2：1 master × 2 slave 地址路由**
//
// 在 S1（1×1 直通）基础上加**地址解码转发**：
//   master 的 AW/AR 地址 ⇒ desc.decode ⇒ 选中一个 slave；只把请求转发给它。
//   B/R 反向按**同一地址**（当拍解码）反查回 master。
//
// ⚠️ S2 **仍无在途状态机（act）**：B/R 反查用**当拍地址解码**（假设 master 在响应期间
//    保持地址不变）。真正的「锁存路由」在 S4（act + wr_route/rd_route）补。
//    ⇒ 本切片的判据只覆盖「选对 slave」这一层。
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = 结构体（D3）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "axi4/stream_interconnect.h"
#include <array>

namespace axi4 {

using namespace ch::core;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB, typename Desc>
struct Route1x2 {
    // desc: 窗口描述符（decode(addr) ⇒ 0/1 或 N=ERR）
    template <typename MP, typename S0, typename S1>
    static void build(MP &m, S0 &s0, S1 &s1, const Desc &desc) {
        constexpr unsigned S = 2;

        // ── 当拍地址解码（写用 awaddr、读用 araddr）──
        ch_uint<32> wt = desc.decode(ch_uint<32>(m.awaddr.impl()));
        ch_uint<32> rt = desc.decode(ch_uint<32>(m.araddr.impl()));
        ch_bool w_map = (wt != ch_uint<32>(S));  // 落在某个窗口
        ch_bool r_map = (rt != ch_uint<32>(S));

        // ── 选中信号（命中 slave0 / slave1）──
        ch_bool w_sel0 = w_map & (wt == ch_uint<32>(0_d));
        ch_bool w_sel1 = w_map & (wt == ch_uint<32>(1_d));
        ch_bool r_sel0 = r_map & (rt == ch_uint<32>(0_d));
        ch_bool r_sel1 = r_map & (rt == ch_uint<32>(1_d));

        // ── AW 正向：只转发给选中的 slave ──
        ch_bool awv = ch_bool(m.awvalid.impl());
        s0.awvalid = awv & w_sel0;
        s1.awvalid = awv & w_sel1;
        s0.awaddr = ch_uint<AW>(m.awaddr.impl());
        s1.awaddr = ch_uint<AW>(m.awaddr.impl());
        s0.awid = ch_uint<IDW>(m.awid.impl());
        s1.awid = ch_uint<IDW>(m.awid.impl());
        s0.awlen = ch_uint<4>(m.awlen.impl());
        s1.awlen = ch_uint<4>(m.awlen.impl());
        s0.awsize = ch_uint<3>(m.awsize.impl());
        s1.awsize = ch_uint<3>(m.awsize.impl());
        s0.awburst = ch_uint<2>(m.awburst.impl());
        s1.awburst = ch_uint<2>(m.awburst.impl());
        // awready 反查：选中的 slave 的 ready
        m.awready = (w_sel0 & ch_bool(s0.awready.impl())) |
                    (w_sel1 & ch_bool(s1.awready.impl()));

        // ── W 正向：与 AW 同一路由（S2 用当拍地址；S4 换锁存）──
        ch_bool wv = ch_bool(m.wvalid.impl());
        s0.wvalid = wv & w_sel0;
        s1.wvalid = wv & w_sel1;
        s0.wdata = ch_uint<DW>(m.wdata.impl());
        s1.wdata = ch_uint<DW>(m.wdata.impl());
        s0.wid = ch_uint<IDW>(m.wid.impl());
        s1.wid = ch_uint<IDW>(m.wid.impl());
        s0.wstrb = ch_uint<NB>(m.wstrb.impl());
        s1.wstrb = ch_uint<NB>(m.wstrb.impl());
        s0.wlast = ch_bool(m.wlast.impl());
        s1.wlast = ch_bool(m.wlast.impl());
        m.wready = (w_sel0 & ch_bool(s0.wready.impl())) |
                   (w_sel1 & ch_bool(s1.wready.impl()));

        // ── B 反向：按写地址解码反查（S2 当拍地址）──
        m.bvalid = (w_sel0 & ch_bool(s0.bvalid.impl())) |
                   (w_sel1 & ch_bool(s1.bvalid.impl()));
        m.bid = select(w_sel1, ch_uint<IDW>(s1.bid.impl()), ch_uint<IDW>(s0.bid.impl()));
        m.bresp = select(w_sel1, ch_uint<2>(s1.bresp.impl()), ch_uint<2>(s0.bresp.impl()));
        s0.bready = ch_bool(m.bready.impl()) & w_sel0;
        s1.bready = ch_bool(m.bready.impl()) & w_sel1;

        // ── AR 正向 ──
        ch_bool arv = ch_bool(m.arvalid.impl());
        s0.arvalid = arv & r_sel0;
        s1.arvalid = arv & r_sel1;
        s0.araddr = ch_uint<AW>(m.araddr.impl());
        s1.araddr = ch_uint<AW>(m.araddr.impl());
        s0.arid = ch_uint<IDW>(m.arid.impl());
        s1.arid = ch_uint<IDW>(m.arid.impl());
        s0.arlen = ch_uint<4>(m.arlen.impl());
        s1.arlen = ch_uint<4>(m.arlen.impl());
        s0.arsize = ch_uint<3>(m.arsize.impl());
        s1.arsize = ch_uint<3>(m.arsize.impl());
        s0.arburst = ch_uint<2>(m.arburst.impl());
        s1.arburst = ch_uint<2>(m.arburst.impl());
        m.arready = (r_sel0 & ch_bool(s0.arready.impl())) |
                    (r_sel1 & ch_bool(s1.arready.impl()));

        // ── R 反向：按读地址解码反查 ──
        m.rvalid = (r_sel0 & ch_bool(s0.rvalid.impl())) |
                   (r_sel1 & ch_bool(s1.rvalid.impl()));
        m.rdata = select(r_sel1, ch_uint<DW>(s1.rdata.impl()), ch_uint<DW>(s0.rdata.impl()));
        m.rid = select(r_sel1, ch_uint<IDW>(s1.rid.impl()), ch_uint<IDW>(s0.rid.impl()));
        m.rresp = select(r_sel1, ch_uint<2>(s1.rresp.impl()), ch_uint<2>(s0.rresp.impl()));
        m.rlast = select(r_sel1, ch_bool(s1.rlast.impl()), ch_bool(s0.rlast.impl()));
        s0.rready = ch_bool(m.rready.impl()) & r_sel0;
        s1.rready = ch_bool(m.rready.impl()) & r_sel1;
    }
};

}  // namespace axi4

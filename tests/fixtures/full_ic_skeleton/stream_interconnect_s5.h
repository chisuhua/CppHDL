#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s5.h —— 通用 stream 互连引擎 · **切片 S5：2×1 完整（写+读+完成转指针）**
//
// = S4 写侧 + 读侧（AR/R）+ **指针改「事务完成」转**（V13 / 主 spec :136 第 4 点）：
//   · 写指针 aw_lg：**B 握手**（写事务完成）时转；
//   · 读指针 ar_lg：**末拍 R**（rvalid & rready & rlast）时转。
//   （S3/S4 是命令握手转 —— 本轮订正为完成转）
//
// 读写**各自独立**（主 spec :364「读方向同型，且读写各自独立（一读一写到同一 slave 可并存）」）：
//   写 busy = wr_act0|wr_act1；读 busy = rd_act0|rd_act1（分开门控）。
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = 结构体（D3）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "axi4/stream_interconnect.h"

namespace axi4 {

using namespace ch::core;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct Arb2x1Full {
    template <typename M0, typename M1, typename S>
    static void build(M0 &m0, M1 &m1, S &s) {
        build_write(m0, m1, s);
        build_read(m0, m1, s);
    }

private:
    template <typename M0, typename M1, typename S>
    static void build_write(M0 &m0, M1 &m1, S &s) {
        ch_reg<ch_bool> wr_act0(0_b), wr_act1(0_b);
        ch_reg<ch_uint<2>> aw_lg(0_d);
        ch_bool wbusy = ch_bool(wr_act0 | wr_act1);
        ch_bool wnot_busy = (wbusy == ch_bool(false));

        ch_uint<2> aw_req = select(ch_bool(m0.awvalid.impl()) & wnot_busy, ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                            select(ch_bool(m1.awvalid.impl()) & wnot_busy, ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto aw_rr = chlib::round_robin_selector<2>(aw_req, aw_lg);
        ch_bool aw_g0 = (aw_rr.grant == ch_uint<2>(1_d));
        ch_bool aw_g1 = (aw_rr.grant == ch_uint<2>(2_d));

        ch_bool s_awready = ch_bool(s.awready.impl());
        s.awvalid = aw_rr.valid;
        s.awaddr = ch_uint<AW>(select(aw_g1, ch_uint<AW>(m1.awaddr.impl()), ch_uint<AW>(m0.awaddr.impl())));
        s.awid = ch_uint<IDW>(select(aw_g1, ch_uint<IDW>(m1.awid.impl()), ch_uint<IDW>(m0.awid.impl())));
        s.awlen = ch_uint<4>(select(aw_g1, ch_uint<4>(m1.awlen.impl()), ch_uint<4>(m0.awlen.impl())));
        s.awsize = ch_uint<3>(select(aw_g1, ch_uint<3>(m1.awsize.impl()), ch_uint<3>(m0.awsize.impl())));
        s.awburst = ch_uint<2>(select(aw_g1, ch_uint<2>(m1.awburst.impl()), ch_uint<2>(m0.awburst.impl())));
        m0.awready = aw_g0 & s_awready;
        m1.awready = aw_g1 & s_awready;

        ch_bool wv0 = wr_act0 & ch_bool(m0.wvalid.impl());
        ch_bool wv1 = wr_act1 & ch_bool(m1.wvalid.impl());
        s.wvalid = wv0 | wv1;
        s.wdata = ch_uint<DW>(select(wr_act1, ch_uint<DW>(m1.wdata.impl()), ch_uint<DW>(m0.wdata.impl())));
        s.wid = ch_uint<IDW>(select(wr_act1, ch_uint<IDW>(m1.wid.impl()), ch_uint<IDW>(m0.wid.impl())));
        s.wstrb = ch_uint<NB>(select(wr_act1, ch_uint<NB>(m1.wstrb.impl()), ch_uint<NB>(m0.wstrb.impl())));
        s.wlast = select(wr_act1, ch_bool(m1.wlast.impl()), ch_bool(m0.wlast.impl()));
        ch_bool s_wready = ch_bool(s.wready.impl());
        m0.wready = wr_act0 & s_wready;
        m1.wready = wr_act1 & s_wready;

        ch_bool s_bvalid = ch_bool(s.bvalid.impl());
        m0.bvalid = wr_act0 & s_bvalid;
        m1.bvalid = wr_act1 & s_bvalid;
        m0.bid = ch_uint<IDW>(s.bid.impl());
        m1.bid = ch_uint<IDW>(s.bid.impl());
        m0.bresp = ch_uint<2>(s.bresp.impl());
        m1.bresp = ch_uint<2>(s.bresp.impl());
        ch_bool b_fire0 = wr_act0 & s_bvalid & ch_bool(m0.bready.impl());
        ch_bool b_fire1 = wr_act1 & s_bvalid & ch_bool(m1.bready.impl());
        s.bready = (wr_act0 & ch_bool(m0.bready.impl())) | (wr_act1 & ch_bool(m1.bready.impl()));

        ch_bool aw_fire0 = aw_g0 & s_awready;
        ch_bool aw_fire1 = aw_g1 & s_awready;
        wr_act0->next = select(aw_fire0, ch_bool(true), select(b_fire0, ch_bool(false), wr_act0));
        wr_act1->next = select(aw_fire1, ch_bool(true), select(b_fire1, ch_bool(false), wr_act1));

        // ⚠️ 指针 = **事务完成（B 握手）** 时转到完成该事务的 master（V13 / :136 第 4 点）
        aw_lg->next = select(b_fire1, ch_uint<2>(2_d),
                       select(b_fire0, ch_uint<2>(1_d), aw_lg));
    }

    template <typename M0, typename M1, typename S>
    static void build_read(M0 &m0, M1 &m1, S &s) {
        ch_reg<ch_bool> rd_act0(0_b), rd_act1(0_b);
        ch_reg<ch_uint<2>> ar_lg(0_d);
        ch_bool rbusy = ch_bool(rd_act0 | rd_act1);
        ch_bool rnot_busy = (rbusy == ch_bool(false));

        ch_uint<2> ar_req = select(ch_bool(m0.arvalid.impl()) & rnot_busy, ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                            select(ch_bool(m1.arvalid.impl()) & rnot_busy, ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto ar_rr = chlib::round_robin_selector<2>(ar_req, ar_lg);
        ch_bool ar_g0 = (ar_rr.grant == ch_uint<2>(1_d));
        ch_bool ar_g1 = (ar_rr.grant == ch_uint<2>(2_d));

        ch_bool s_arready = ch_bool(s.arready.impl());
        s.arvalid = ar_rr.valid;
        s.araddr = ch_uint<AW>(select(ar_g1, ch_uint<AW>(m1.araddr.impl()), ch_uint<AW>(m0.araddr.impl())));
        s.arid = ch_uint<IDW>(select(ar_g1, ch_uint<IDW>(m1.arid.impl()), ch_uint<IDW>(m0.arid.impl())));
        s.arlen = ch_uint<4>(select(ar_g1, ch_uint<4>(m1.arlen.impl()), ch_uint<4>(m0.arlen.impl())));
        s.arsize = ch_uint<3>(select(ar_g1, ch_uint<3>(m1.arsize.impl()), ch_uint<3>(m0.arsize.impl())));
        s.arburst = ch_uint<2>(select(ar_g1, ch_uint<2>(m1.arburst.impl()), ch_uint<2>(m0.arburst.impl())));
        m0.arready = ar_g0 & s_arready;
        m1.arready = ar_g1 & s_arready;

        ch_bool s_rvalid = ch_bool(s.rvalid.impl());
        ch_bool s_rlast = ch_bool(s.rlast.impl());
        m0.rvalid = rd_act0 & s_rvalid;
        m1.rvalid = rd_act1 & s_rvalid;
        m0.rdata = ch_uint<DW>(s.rdata.impl());
        m1.rdata = ch_uint<DW>(s.rdata.impl());
        m0.rid = ch_uint<IDW>(s.rid.impl());
        m1.rid = ch_uint<IDW>(s.rid.impl());
        m0.rresp = ch_uint<2>(s.rresp.impl());
        m1.rresp = ch_uint<2>(s.rresp.impl());
        m0.rlast = select(rd_act0, s_rlast, ch_bool(false));
        m1.rlast = select(rd_act1, s_rlast, ch_bool(false));

        ch_bool r_fire0 = rd_act0 & s_rvalid & ch_bool(m0.rready.impl());
        ch_bool r_fire1 = rd_act1 & s_rvalid & ch_bool(m1.rready.impl());
        ch_bool r_done0 = r_fire0 & s_rlast;  // 末拍完成
        ch_bool r_done1 = r_fire1 & s_rlast;
        s.rready = (rd_act0 & ch_bool(m0.rready.impl())) | (rd_act1 & ch_bool(m1.rready.impl()));

        ch_bool ar_fire0 = ar_g0 & s_arready;
        ch_bool ar_fire1 = ar_g1 & s_arready;
        rd_act0->next = select(ar_fire0, ch_bool(true), select(r_done0, ch_bool(false), rd_act0));
        rd_act1->next = select(ar_fire1, ch_bool(true), select(r_done1, ch_bool(false), rd_act1));

        // ⚠️ 读指针 = **末拍 R 完成** 时转到完成该事务的 master（多拍 = 末拍，Lite 单拍 = 唯一响应拍）
        ar_lg->next = select(r_done1, ch_uint<2>(2_d),
                       select(r_done0, ch_uint<2>(1_d), ar_lg));
    }
};

}  // namespace axi4

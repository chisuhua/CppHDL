#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s3.h —— 通用 stream 互连引擎 · **切片 S3：2×1 命令平面仲裁**
//
// 在 S2（地址路由）之外加**仲裁**：2 master 竞争同一 slave 的 AW / AR 通道，
// 各自独立 round-robin，指针在**命令握手（fire）**时推进（S4 改为事务完成）。
//
// ⚠️ 本切片**只做命令平面（AW/AR）仲裁**：W/B/R 交给 S4（act + 锁存路由）。
//    S3 的判据 = 「选对获授权的 master」+「争用下轮转交替」。
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = 结构体（D3）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "axi4/stream_interconnect.h"
#include <array>

namespace axi4 {

using namespace ch::core;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct Arb2x1 {
    template <typename M0, typename M1, typename S>
    static void build(M0 &m0, M1 &m1, S &s) {
        // ── AW 仲裁（2 master round-robin，指针 one-hot）──
        ch_reg<ch_uint<2>> aw_lg(0_d);  // one-hot last-grant（带初值）
        ch_uint<2> aw_req = select(ch_bool(m0.awvalid.impl()), ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                            select(ch_bool(m1.awvalid.impl()), ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto aw_rr = chlib::round_robin_selector<2>(aw_req, aw_lg);
        ch_bool aw_g0 = (aw_rr.grant == ch_uint<2>(1_d));
        ch_bool aw_g1 = (aw_rr.grant == ch_uint<2>(2_d));

        // 转发到 slave（选中的 master 的字段）
        s.awvalid = aw_rr.valid;
        s.awaddr = ch_uint<AW>(select(aw_g1, ch_uint<AW>(m1.awaddr.impl()), ch_uint<AW>(m0.awaddr.impl())));
        s.awid = ch_uint<IDW>(select(aw_g1, ch_uint<IDW>(m1.awid.impl()), ch_uint<IDW>(m0.awid.impl())));
        s.awlen = ch_uint<4>(select(aw_g1, ch_uint<4>(m1.awlen.impl()), ch_uint<4>(m0.awlen.impl())));
        s.awsize = ch_uint<3>(select(aw_g1, ch_uint<3>(m1.awsize.impl()), ch_uint<3>(m0.awsize.impl())));
        s.awburst = ch_uint<2>(select(aw_g1, ch_uint<2>(m1.awburst.impl()), ch_uint<2>(m0.awburst.impl())));
        // awready 反查：获授权的 master
        ch_bool s_awready = ch_bool(s.awready.impl());
        m0.awready = aw_g0 & s_awready;
        m1.awready = aw_g1 & s_awready;
        // 指针推进：命令握手（选中一方且 slave ready）
        ch_bool aw_fire = aw_rr.valid & s_awready;
        aw_lg->next = select(aw_fire, aw_rr.grant, aw_lg);

        // ── AR 仲裁（同型，独立指针）──
        ch_reg<ch_uint<2>> ar_lg(0_d);
        ch_uint<2> ar_req = select(ch_bool(m0.arvalid.impl()), ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                            select(ch_bool(m1.arvalid.impl()), ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto ar_rr = chlib::round_robin_selector<2>(ar_req, ar_lg);
        ch_bool ar_g0 = (ar_rr.grant == ch_uint<2>(1_d));
        ch_bool ar_g1 = (ar_rr.grant == ch_uint<2>(2_d));

        s.arvalid = ar_rr.valid;
        s.araddr = ch_uint<AW>(select(ar_g1, ch_uint<AW>(m1.araddr.impl()), ch_uint<AW>(m0.araddr.impl())));
        s.arid = ch_uint<IDW>(select(ar_g1, ch_uint<IDW>(m1.arid.impl()), ch_uint<IDW>(m0.arid.impl())));
        s.arlen = ch_uint<4>(select(ar_g1, ch_uint<4>(m1.arlen.impl()), ch_uint<4>(m0.arlen.impl())));
        s.arsize = ch_uint<3>(select(ar_g1, ch_uint<3>(m1.arsize.impl()), ch_uint<3>(m0.arsize.impl())));
        s.arburst = ch_uint<2>(select(ar_g1, ch_uint<2>(m1.arburst.impl()), ch_uint<2>(m0.arburst.impl())));
        ch_bool s_arready = ch_bool(s.arready.impl());
        m0.arready = ar_g0 & s_arready;
        m1.arready = ar_g1 & s_arready;
        ch_bool ar_fire = ar_rr.valid & s_arready;
        ar_lg->next = select(ar_fire, ar_rr.grant, ar_lg);

        // ── W/B/R：S3 不处理（S4 补 act + 锁存路由）⇒ tie-off ──
        s.wvalid = ch_bool(false);
        s.wdata = ch_uint<DW>(0_d); s.wid = ch_uint<IDW>(0_d); s.wstrb = ch_uint<NB>(0_d);
        s.wlast = ch_bool(false);
        m0.wready = ch_bool(false); m1.wready = ch_bool(false);
        m0.bvalid = ch_bool(false); m1.bvalid = ch_bool(false);
        m0.bid = ch_uint<IDW>(0_d); m1.bid = ch_uint<IDW>(0_d);
        m0.bresp = ch_uint<2>(0_d); m1.bresp = ch_uint<2>(0_d);
        s.bready = ch_bool(false);
        m0.rvalid = ch_bool(false); m1.rvalid = ch_bool(false);
        m0.rdata = ch_uint<DW>(0_d); m1.rdata = ch_uint<DW>(0_d);
        m0.rid = ch_uint<IDW>(0_d); m1.rid = ch_uint<IDW>(0_d);
        m0.rresp = ch_uint<2>(0_d); m1.rresp = ch_uint<2>(0_d);
        m0.rlast = ch_bool(false); m1.rlast = ch_bool(false);
        s.rready = ch_bool(false);
    }
};

}  // namespace axi4

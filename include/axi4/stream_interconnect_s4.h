#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s4.h —— 通用 stream 互连引擎 · **切片 S4：2×1 写侧完整**
//
// 在 S3（命令平面仲裁）上加**在途状态机（act）**，把写侧走完整：
//   AW（per-slave 仲裁 + 同 slave 串行门控）→ W（仅转发在途 master）→ B（反查在途 master）。
//
// 关键契约（ADR-087 D4 / 主 spec 第 364-369「同一 slave 串行」）：
//   · **同 slave 串行**：某 master 在途（wr_act）时，该 slave MUST NOT 接受新的 AW
//     （slave_busy = wr_act0 | wr_act1 ⇒ AW 仲裁请求被门掉）⇒ master 侧 awready=0。
//   · **W 只在途转发**：只有自己的写事务在途的 master 的 W 被转发（防幻影 W）。
//   · **B 反查在途 master**：在途 master 收 B；B 握手清 act。
//
// ⚠️ 本切片**只做写侧**：读侧（AR/R）tie-off，S5 补。
// ⚠️ 指针本轮仍在**命令握手**推进（S5 改为「事务完成（B 握手）」—— 见 tasks / V13）。
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = 结构体（D3）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "axi4/stream_interconnect.h"

namespace axi4 {

using namespace ch::core;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct Arb2x1Write {
    template <typename M0, typename M1, typename S>
    static void build(M0 &m0, M1 &m1, S &s) {
        // 状态（带初值 —— ch_reg 无初值 ctor 会让仿真初值不确定）
        ch_reg<ch_bool> wr_act0(0_b), wr_act1(0_b);
        ch_reg<ch_uint<2>> aw_lg(0_d);

        // 同 slave 串行：任一 master 写事务在途 ⇒ 该 slave 忙 ⇒ 新 AW 都不接
        ch_bool slave_busy = ch_bool(ch_bool(wr_act0.impl()) | ch_bool(wr_act1.impl()));
        ch_bool not_busy = (slave_busy == ch_bool(false));

        // AW 仲裁（吃 slave_busy 门控）
        ch_uint<2> aw_req = select(ch_bool(m0.awvalid.impl()) & not_busy, ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                            select(ch_bool(m1.awvalid.impl()) & not_busy, ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto aw_rr = chlib::round_robin_selector<2>(aw_req, aw_lg);
        ch_bool aw_g0 = (aw_rr.grant == ch_uint<2>(1_d));
        ch_bool aw_g1 = (aw_rr.grant == ch_uint<2>(2_d));

        // AW 转发
        ch_bool s_awready = ch_bool(s.awready.impl());
        s.awvalid = aw_rr.valid;
        s.awaddr = ch_uint<AW>(select(aw_g1, ch_uint<AW>(m1.awaddr.impl()), ch_uint<AW>(m0.awaddr.impl())));
        s.awid = ch_uint<IDW>(select(aw_g1, ch_uint<IDW>(m1.awid.impl()), ch_uint<IDW>(m0.awid.impl())));
        s.awlen = ch_uint<4>(select(aw_g1, ch_uint<4>(m1.awlen.impl()), ch_uint<4>(m0.awlen.impl())));
        s.awsize = ch_uint<3>(select(aw_g1, ch_uint<3>(m1.awsize.impl()), ch_uint<3>(m0.awsize.impl())));
        s.awburst = ch_uint<2>(select(aw_g1, ch_uint<2>(m1.awburst.impl()), ch_uint<2>(m0.awburst.impl())));
        m0.awready = aw_g0 & s_awready;
        m1.awready = aw_g1 & s_awready;

        // W 平面：只转发在途 master 的 W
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

        // B 平面：反查在途 master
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

        // act 状态：AW 握手置 / B 握手清
        ch_bool aw_fire0 = aw_g0 & s_awready;
        ch_bool aw_fire1 = aw_g1 & s_awready;
        wr_act0->next = select(aw_fire0, ch_bool(true), select(b_fire0, ch_bool(false), wr_act0));
        wr_act1->next = select(aw_fire1, ch_bool(true), select(b_fire1, ch_bool(false), wr_act1));

        // 指针推进（⚠️ 本轮 = 命令握手；S5 改为事务完成）
        ch_bool aw_fire = aw_fire0 | aw_fire1;
        aw_lg->next = select(aw_fire, aw_rr.grant, aw_lg);

        // 读侧 tie-off（S5 补）
        s.arvalid = ch_bool(false);
        s.araddr = ch_uint<AW>(0_d); s.arid = ch_uint<IDW>(0_d);
        s.arlen = ch_uint<4>(0_d); s.arsize = ch_uint<3>(0_d); s.arburst = ch_uint<2>(0_d);
        m0.arready = ch_bool(false); m1.arready = ch_bool(false);
        m0.rvalid = ch_bool(false); m1.rvalid = ch_bool(false);
        m0.rdata = ch_uint<DW>(0_d); m1.rdata = ch_uint<DW>(0_d);
        m0.rid = ch_uint<IDW>(0_d); m1.rid = ch_uint<IDW>(0_d);
        m0.rresp = ch_uint<2>(0_d); m1.rresp = ch_uint<2>(0_d);
        m0.rlast = ch_bool(false); m1.rlast = ch_bool(false);
        s.rready = ch_bool(false);
    }
};

}  // namespace axi4

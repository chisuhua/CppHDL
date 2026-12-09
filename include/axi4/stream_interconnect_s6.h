#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_s6.h —— 通用 stream 互连引擎 · **切片 S6：M×S 通用 + 完成转指针**
//
// 把 S1–S5 的切片算法**参数化**成 M master × S slave：
//   · 每 master 当拍地址解码（awaddr/araddr ⇒ target / mapped）
//   · **per-slave 独立仲裁**（D4 / 主 spec :364-369 第 5 条：异 slave 并发 MUST NOT 被阻塞）
//   · per-slave 串行门控（该 slave 在途 ⇒ 不接新事务）
//   · per-master act / route 锁存；写=B 握手完成转指针、读=末拍 R 完成转指针（V13）
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = 结构体（D3）。
//
// ⚠️ **已知残留（如实登记）**：
//   · V13 的「同拍多笔事务完成时指针推进几次」= 规范空白（ADR-087 残留⑱）。
//   ✅ ERR 自应答（未映射 ⇒ per-master DECERR：写 = 末 W 后保持型 B；读 = len+1 拍
//      逐拍 DECERR 末拍 rlast）与 `build(...,rst_n)` 复位入口**均已实现**
//      （change `stream-bus-composition-compliance-2026-12` · `tests/fixtures/full_ic_skeleton/`
//      err_*/b2_reset 判别性用例）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "axi4/stream_interconnect.h"
#include <array>
#include <memory>
#include <vector>

namespace axi4 {

using namespace ch::core;

template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW, unsigned NB, typename Desc>
struct EngineMS {
    using MP = FullMasterPorts<AW, IDW, DW, NB>;
    using SP = FullSlavePorts<AW, IDW, DW, NB>;

    // 编译期纯常量（ADR-088 D3 N==S 守卫的 S 派生源 · 零行为；装配 TU 写
    // `static_assert(FullWindowDesc<Map>::N == EngineMS<...>::kS)`，禁第二份地址真相）
    static constexpr unsigned kM = M;
    static constexpr unsigned kS = S;

    // M 位 one-hot idx ⇔ 二进制（idx 位宽）
    static ch_uint<M> idx_to_onehot(ch_uint<8> idx, ch_bool valid) {
        ch_uint<M> acc = ch_uint<M>(0_d);
        for (int i = 0; i < static_cast<int>(M); ++i) {
            acc = select(valid & (idx == ch_uint<8>(static_cast<uint64_t>(i))),
                         ch_uint<M>(uint64_t(1) << i), acc);
        }
        return acc;
    }

    template <typename MPtrArr, typename SPtrArr>
    static void build(MPtrArr &m, SPtrArr &s, const Desc &desc) {
        build(m, s, desc, ch_bool(true));  // no-reset 入口（既有 fixture 零改动）
    }
    template <typename MPtrArr, typename SPtrArr>
    static void build(MPtrArr &m, SPtrArr &s, const Desc &desc, ch_bool rst_n) {
        build_write(m, s, desc, rst_n);
        build_read(m, s, desc, rst_n);
    }

    // b2：寄存器复位包装 —— next = rst_n ? init : expr（rst_n 低有效；复位是 next 最外层分支）
    template <typename R, typename I, typename E>
    static void setn(R &reg, I init, E expr, ch_bool rs) {
        (*reg)->next = select(rs, init, expr);
    }

private:
    // ══════════════════════════════════════════════════════════════════
    template <typename MPtrArr, typename SPtrArr>
    static void build_write(MPtrArr &m, SPtrArr &s, const Desc &desc, ch_bool rst_n) {
        ch_bool rs = !rst_n;
        // 状态（带初值；vector<unique_ptr> 因 ch_reg 不可拷贝/无默认初值）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> act(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> route(M);  // 锁存目标 slave idx
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ptr(S);    // per-slave 指针（二进制 idx）
        for (unsigned i = 0; i < M; ++i) {
            act[i] = std::make_unique<ch_reg<ch_bool>>(0_b);
            route[i] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }
        for (unsigned j = 0; j < S; ++j) ptr[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        // B1 命令面 live-until-locked：每 slave 一套「已发出未握手」锁（探针原 grant）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> aw_locked(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> aw_glat(S);
        for (unsigned j = 0; j < S; ++j) {
            aw_locked[j] = std::make_unique<ch_reg<ch_bool>>(0_b);
            aw_glat[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }
        // ERR 写（per-master · 未映射自应答 DECERR · 不碰 act/route/ptr/busy）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> ew_act(M), ew_bpend(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<8>>> > ew_rem(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<IDW>>> > ew_id(M);
        for (unsigned i = 0; i < M; ++i) {
            ew_act[i] = std::make_unique<ch_reg<ch_bool>>(0_b);
            ew_bpend[i] = std::make_unique<ch_reg<ch_bool>>(0_b);
            ew_rem[i] = std::make_unique<ch_reg<ch_uint<8>>>(ch_uint<8>(0_d));
            ew_id[i] = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        }

        // 1. 每 master 当拍 AW 解码
        std::array<ch_uint<32>, M> tgt;
        std::array<ch_bool, M> mapped;
        for (unsigned i = 0; i < M; ++i) {
            tgt[i] = desc.decode(ch_uint<32>(m[i]->awaddr.impl()));
            mapped[i] = (tgt[i] != ch_uint<32>(S));
        }
        // per-slave busy = 有 master 在途且 route 指向该 slave
        std::array<ch_bool, S> busy;
        for (unsigned j = 0; j < S; ++j) {
            ch_bool b = ch_bool(false);
            for (unsigned i = 0; i < M; ++i)
                b = b | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)));
            busy[j] = b;
        }

        // 2. per-slave 仲裁 + 转发（B1：live-until-locked —— 空闲用当拍 live grant、stall 用锁存值）
        std::array<std::array<ch_bool, M>, S> grant;  // grant[j][i]
        for (unsigned j = 0; j < S; ++j) {
            // live 请求：master i 想发到 slave j、未映射则不请求、自己不在途、该 slave 不忙
            ch_uint<M> req_bits = ch_uint<M>(0_d);
            ch_bool notbusy = (busy[j] == ch_bool(false));
            for (unsigned i = 0; i < M; ++i) {
                ch_bool req = ch_bool(m[i]->awvalid.impl()) & mapped[i] &
                              (tgt[i] == ch_uint<32>(j)) & (ch_bool((*act[i])) == ch_bool(false)) & notbusy;
                req_bits = select(req, req_bits | ch_uint<M>(uint64_t(1) << i), req_bits);
            }
            ch_uint<M> ptr_oh = idx_to_onehot(ch_uint<8>((*ptr[j])), ch_bool(true));
            auto rr = chlib::round_robin_selector<M>(req_bits, ptr_oh);
            ch_uint<32> live_gidx = chlib::onehot_to_binary<M>(rr.grant);
            // 已锁 ⇒ 保持锁存选择/载荷；未锁 ⇒ 用当拍 live grant（0 拍路径不变）
            ch_bool locked_j = ch_bool((*aw_locked[j]));
            ch_uint<32> glat_j = (*aw_glat[j]);
            ch_uint<32> sel_gidx = select(locked_j, glat_j, live_gidx);
            // 被锁 master 的 live awvalid（撤销 ⇒ 释放；未锁 ⇒ 用 live grant 的 rr.valid）
            ch_bool held_valid = ch_bool(false);
            for (unsigned i = 0; i < M; ++i)
                held_valid = select(glat_j == ch_uint<32>(i), ch_bool(m[i]->awvalid.impl()), held_valid);
            ch_bool aw_valid_out = select(locked_j, held_valid, rr.valid);
            ch_bool awrdy = ch_bool(s[j]->awready.impl());
            for (unsigned i = 0; i < M; ++i)
                grant[j][i] = aw_valid_out & (sel_gidx == ch_uint<32>(i));

            auto &sp = *s[j];
            sp.awvalid = aw_valid_out;
            // 选中 master 的字段（按 sel_gidx 选）
            ch_uint<AW> a_addr = ch_uint<AW>(m[0]->awaddr.impl());
            ch_uint<IDW> a_id = ch_uint<IDW>(m[0]->awid.impl());
            ch_uint<4> a_len = ch_uint<4>(m[0]->awlen.impl());
            ch_uint<3> a_size = ch_uint<3>(m[0]->awsize.impl());
            ch_uint<2> a_burst = ch_uint<2>(m[0]->awburst.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool sel = (sel_gidx == ch_uint<32>(i));
                a_addr = select(sel, ch_uint<AW>(m[i]->awaddr.impl()), a_addr);
                a_id = select(sel, ch_uint<IDW>(m[i]->awid.impl()), a_id);
                a_len = select(sel, ch_uint<4>(m[i]->awlen.impl()), a_len);
                a_size = select(sel, ch_uint<3>(m[i]->awsize.impl()), a_size);
                a_burst = select(sel, ch_uint<2>(m[i]->awburst.impl()), a_burst);
            }
            if constexpr (requires { sp.awprot; m[0]->awprot; }) {
                ch_uint<3> a_prot = ch_uint<3>(m[0]->awprot.impl());
                for (unsigned i = 1; i < M; ++i)
                    a_prot = select(sel_gidx == ch_uint<32>(i), ch_uint<3>(m[i]->awprot.impl()), a_prot);
                sp.awprot = a_prot;
            }
            sp.awaddr = a_addr; sp.awid = a_id; sp.awlen = a_len; sp.awsize = a_size; sp.awburst = a_burst;
            // 锁更新：presenting-and-not-accepted ⇒ 锁住（持有 live_gidx）；fire 或被锁 master 撤销 ⇒ 解锁
            ch_bool present_na = aw_valid_out & (awrdy == ch_bool(false));
            setn(aw_locked[j], ch_bool(false), present_na, rs);
            setn(aw_glat[j], ch_uint<32>(0_d), select(locked_j, glat_j, select(present_na, live_gidx, glat_j)), rs);
        }

        // 3. AW 握手 + act/route + awready 反查
        for (unsigned i = 0; i < M; ++i) {
            ch_bool aw_fire = ch_bool(false);
            ch_uint<32> fired_j = ch_uint<32>(0_d);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool f = grant[j][i] & ch_bool(s[j]->awready.impl());
                aw_fire = aw_fire | f;
                fired_j = select(f, ch_uint<32>(j), fired_j);
            }
            // ERR（未映射）per-master：接受 AW（awready=1）+ W 计数 + B 应答（DECERR）。
            ch_bool err_aw = ch_bool(m[i]->awvalid.impl()) & (mapped[i] == ch_bool(false)) &
                             (ch_bool((*act[i])) == ch_bool(false)) & (ch_bool((*ew_act[i])) == ch_bool(false));
            m[i]->awready = aw_fire | err_aw;
            ch_bool ew_wr = ch_bool((*ew_act[i])) & (ch_bool((*ew_bpend[i])) == ch_bool(false));
            ch_bool ew_fire = ew_wr & ch_bool(m[i]->wvalid.impl());
            ch_uint<8> rem = (*ew_rem[i]);
            ch_bool ew_last = (rem == ch_uint<8>(0_d));
            ch_bool ew_bdone = ch_bool((*ew_bpend[i])) & ch_bool(m[i]->bready.impl());
            setn(ew_act[i], ch_bool(false), select(err_aw, ch_bool(true), select(ew_bdone, ch_bool(false), ch_bool((*ew_act[i])))), rs);
            setn(ew_bpend[i], ch_bool(false), select(err_aw, ch_bool(false),
                                   select(ew_fire & ew_last, ch_bool(true),
                                   select(ew_bdone, ch_bool(false), ch_bool((*ew_bpend[i]))))), rs);
            setn(ew_rem[i], ch_uint<8>(0_d), select(err_aw, ch_uint<8>(m[i]->awlen.impl()),
                                 select(ew_fire & (ew_last == ch_bool(false)), rem - ch_uint<8>(1_d), rem)), rs);
            setn(ew_id[i], ch_uint<IDW>(0_d), select(err_aw, ch_uint<IDW>(m[i]->awid.impl()), (*ew_id[i])), rs);
            // B 握手清 act（下面 B 反查后回填；此处先用 v 标记）
            // 为避免环，b_fire 只依赖 route/act + slave 的 bvalid（slave 输出，非本引擎驱动）
            ch_uint<32> rt = (*route[i]);
            ch_bool bv = ch_bool(false), br = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                bv = select(rt == ch_uint<32>(j), ch_bool(s[j]->bvalid.impl()), bv);
            }
            ch_bool b_fire = ch_bool((*act[i])) & bv & ch_bool(m[i]->bready.impl());
            setn(act[i], ch_bool(false), select(aw_fire, ch_bool(true), select(b_fire, ch_bool(false), ch_bool((*act[i])))), rs);
            setn(route[i], ch_uint<32>(0_d), select(aw_fire, fired_j, (*route[i])), rs);
        }

        // 4. W 平面：按锁存 route 反查（每 slave 只接在途到它的 master）
        for (unsigned j = 0; j < S; ++j) {
            auto &sp = *s[j];
            ch_uint<32> widx = ch_uint<32>(0_d);
            ch_bool wv = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                ch_bool sel = ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)) & ch_bool(m[i]->wvalid.impl());
                wv = wv | sel;
                widx = select(sel, ch_uint<32>(i), widx);
            }
            sp.wvalid = wv;
            ch_uint<DW> w_data = ch_uint<DW>(m[0]->wdata.impl());
            ch_uint<IDW> w_id = ch_uint<IDW>(m[0]->wid.impl());
            ch_uint<NB> w_strb = ch_uint<NB>(m[0]->wstrb.impl());
            ch_bool w_last = ch_bool(m[0]->wlast.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool sel = (widx == ch_uint<32>(i));
                w_data = select(sel, ch_uint<DW>(m[i]->wdata.impl()), w_data);
                w_id = select(sel, ch_uint<IDW>(m[i]->wid.impl()), w_id);
                w_strb = select(sel, ch_uint<NB>(m[i]->wstrb.impl()), w_strb);
                w_last = select(sel, ch_bool(m[i]->wlast.impl()), w_last);
            }
            sp.wdata = w_data; sp.wid = w_id; sp.wstrb = w_strb; sp.wlast = w_last;
        }
        for (unsigned i = 0; i < M; ++i) {
            ch_uint<32> rt = (*route[i]);
            ch_bool rdy = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) rdy = select(rt == ch_uint<32>(j), ch_bool(s[j]->wready.impl()), rdy);
            ch_bool ew_wr = ch_bool((*ew_act[i])) & (ch_bool((*ew_bpend[i])) == ch_bool(false));
            m[i]->wready = select(ch_bool((*act[i])), rdy, ew_wr);
        }

        // 5. B 平面：反查 + slave bready
        for (unsigned i = 0; i < M; ++i) {
            ch_uint<32> rt = (*route[i]);
            ch_uint<IDW> bid = ch_uint<IDW>(0_d); ch_uint<2> br = ch_uint<2>(0_d); ch_bool bv = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool sel = (rt == ch_uint<32>(j));
                bid = select(sel, ch_uint<IDW>(s[j]->bid.impl()), bid);
                br = select(sel, ch_uint<2>(s[j]->bresp.impl()), br);
                bv = select(sel, ch_bool(s[j]->bvalid.impl()), bv);
            }
            ch_bool act_i = ch_bool((*act[i]));
            ch_bool bp = ch_bool((*ew_bpend[i]));
            m[i]->bid = select(act_i, bid, select(bp, ch_uint<IDW>((*ew_id[i])), ch_uint<IDW>(0_d)));
            m[i]->bresp = select(act_i, br, select(bp, ch_uint<2>(3_d), ch_uint<2>(0_d)));
            m[i]->bvalid = select(act_i, bv, bp);
        }
        for (unsigned j = 0; j < S; ++j) {
            ch_bool br = ch_bool(false);
            for (unsigned i = 0; i < M; ++i)
                br = br | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)) & ch_bool(m[i]->bready.impl()));
            s[j]->bready = br;
        }

        // 6. per-slave 指针：写事务完成（B 握手 on slave j）时转到完成该事务的 master
        for (unsigned j = 0; j < S; ++j) {
            for (unsigned i = 0; i < M; ++i) {
                ch_bool done = ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)) &
                               ch_bool(s[j]->bvalid.impl()) & ch_bool(m[i]->bready.impl());
                setn(ptr[j], ch_uint<32>(0_d), select(done, ch_uint<32>(i), (*ptr[j])), rs);
            }
        }
    }

    // 读侧同型（AR/R，R 完成 = 末拍 rlast）
    template <typename MPtrArr, typename SPtrArr>
    static void build_read(MPtrArr &m, SPtrArr &s, const Desc &desc, ch_bool rst_n) {
        ch_bool rs = !rst_n;
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> act(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> route(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ptr(S);
        for (unsigned i = 0; i < M; ++i) {
            act[i] = std::make_unique<ch_reg<ch_bool>>(0_b);
            route[i] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }
        for (unsigned j = 0; j < S; ++j) ptr[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        // B1 命令面 live-until-locked（读侧）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> ar_locked(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ar_glat(S);
        for (unsigned j = 0; j < S; ++j) {
            ar_locked[j] = std::make_unique<ch_reg<ch_bool>>(0_b);
            ar_glat[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }
        // ERR 读（per-master · 未映射自应答 DECERR · 读 len+1 拍、末拍 rlast=1、rdata=0）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> er_act(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<8>>> > er_rem(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<IDW>>> > er_id(M);
        for (unsigned i = 0; i < M; ++i) {
            er_act[i] = std::make_unique<ch_reg<ch_bool>>(0_b);
            er_rem[i] = std::make_unique<ch_reg<ch_uint<8>>>(ch_uint<8>(0_d));
            er_id[i] = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        }

        std::array<ch_uint<32>, M> tgt;
        std::array<ch_bool, M> mapped;
        for (unsigned i = 0; i < M; ++i) {
            tgt[i] = desc.decode(ch_uint<32>(m[i]->araddr.impl()));
            mapped[i] = (tgt[i] != ch_uint<32>(S));
        }
        std::array<ch_bool, S> busy;
        for (unsigned j = 0; j < S; ++j) {
            ch_bool b = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) b = b | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)));
            busy[j] = b;
        }
        std::array<std::array<ch_bool, M>, S> grant;
        for (unsigned j = 0; j < S; ++j) {
            ch_uint<M> req_bits = ch_uint<M>(0_d);
            ch_bool notbusy = (busy[j] == ch_bool(false));
            for (unsigned i = 0; i < M; ++i) {
                ch_bool req = ch_bool(m[i]->arvalid.impl()) & mapped[i] &
                              (tgt[i] == ch_uint<32>(j)) & (ch_bool((*act[i])) == ch_bool(false)) & notbusy;
                req_bits = select(req, req_bits | ch_uint<M>(uint64_t(1) << i), req_bits);
            }
            ch_uint<M> ptr_oh = idx_to_onehot(ch_uint<8>((*ptr[j])), ch_bool(true));
            auto rr = chlib::round_robin_selector<M>(req_bits, ptr_oh);
            ch_uint<32> live_gidx = chlib::onehot_to_binary<M>(rr.grant);
            ch_bool locked_j = ch_bool((*ar_locked[j]));
            ch_uint<32> glat_j = (*ar_glat[j]);
            ch_uint<32> sel_gidx = select(locked_j, glat_j, live_gidx);
            ch_bool held_valid = ch_bool(false);
            for (unsigned i = 0; i < M; ++i)
                held_valid = select(glat_j == ch_uint<32>(i), ch_bool(m[i]->arvalid.impl()), held_valid);
            ch_bool ar_valid_out = select(locked_j, held_valid, rr.valid);
            ch_bool arrdy = ch_bool(s[j]->arready.impl());
            for (unsigned i = 0; i < M; ++i)
                grant[j][i] = ar_valid_out & (sel_gidx == ch_uint<32>(i));
            auto &sp = *s[j];
            sp.arvalid = ar_valid_out;
            ch_uint<AW> a_addr = ch_uint<AW>(m[0]->araddr.impl());
            ch_uint<IDW> a_id = ch_uint<IDW>(m[0]->arid.impl());
            ch_uint<4> a_len = ch_uint<4>(m[0]->arlen.impl());
            ch_uint<3> a_size = ch_uint<3>(m[0]->arsize.impl());
            ch_uint<2> a_burst = ch_uint<2>(m[0]->arburst.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool sel = (sel_gidx == ch_uint<32>(i));
                a_addr = select(sel, ch_uint<AW>(m[i]->araddr.impl()), a_addr);
                a_id = select(sel, ch_uint<IDW>(m[i]->arid.impl()), a_id);
                a_len = select(sel, ch_uint<4>(m[i]->arlen.impl()), a_len);
                a_size = select(sel, ch_uint<3>(m[i]->arsize.impl()), a_size);
                a_burst = select(sel, ch_uint<2>(m[i]->arburst.impl()), a_burst);
            }
            if constexpr (requires { sp.arprot; m[0]->arprot; }) {
                ch_uint<3> a_prot = ch_uint<3>(m[0]->arprot.impl());
                for (unsigned i = 1; i < M; ++i)
                    a_prot = select(sel_gidx == ch_uint<32>(i), ch_uint<3>(m[i]->arprot.impl()), a_prot);
                sp.arprot = a_prot;
            }
            sp.araddr = a_addr; sp.arid = a_id; sp.arlen = a_len; sp.arsize = a_size; sp.arburst = a_burst;
            ch_bool present_na = ar_valid_out & (arrdy == ch_bool(false));
            setn(ar_locked[j], ch_bool(false), present_na, rs);
            setn(ar_glat[j], ch_uint<32>(0_d), select(locked_j, glat_j, select(present_na, live_gidx, glat_j)), rs);
        }
        for (unsigned i = 0; i < M; ++i) {
            ch_bool ar_fire = ch_bool(false);
            ch_uint<32> fired_j = ch_uint<32>(0_d);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool f = grant[j][i] & ch_bool(s[j]->arready.impl());
                ar_fire = ar_fire | f;
                fired_j = select(f, ch_uint<32>(j), fired_j);
            }
            // ERR（未映射）per-master：接受 AR（arready=1）+ 读 len+1 拍 DECERR 流
            ch_bool er_ar = ch_bool(m[i]->arvalid.impl()) & (mapped[i] == ch_bool(false)) &
                            (ch_bool((*act[i])) == ch_bool(false)) & (ch_bool((*er_act[i])) == ch_bool(false));
            m[i]->arready = ar_fire | er_ar;
            ch_bool er_rv = ch_bool((*er_act[i]));
            ch_bool er_fire = er_rv & ch_bool(m[i]->rready.impl());
            ch_uint<8> errem = (*er_rem[i]);
            ch_bool er_last = (errem == ch_uint<8>(0_d));
            setn(er_act[i], ch_bool(false), select(er_ar, ch_bool(true), select(er_fire & er_last, ch_bool(false), ch_bool((*er_act[i])))), rs);
            setn(er_rem[i], ch_uint<8>(0_d), select(er_ar, ch_uint<8>(m[i]->arlen.impl()),
                                 select(er_fire & (er_last == ch_bool(false)), errem - ch_uint<8>(1_d), errem)), rs);
            setn(er_id[i], ch_uint<IDW>(0_d), select(er_ar, ch_uint<IDW>(m[i]->arid.impl()), (*er_id[i])), rs);
            ch_uint<32> rt = (*route[i]);
            ch_bool rv = ch_bool(false), rl = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool sel = (rt == ch_uint<32>(j));
                rv = select(sel, ch_bool(s[j]->rvalid.impl()), rv);
                rl = select(sel, ch_bool(s[j]->rlast.impl()), rl);
            }
            ch_bool r_fire = ch_bool((*act[i])) & rv & ch_bool(m[i]->rready.impl());
            ch_bool r_done = r_fire & rl;  // 末拍完成
            setn(act[i], ch_bool(false), select(ar_fire, ch_bool(true), select(r_done, ch_bool(false), ch_bool((*act[i])))), rs);
            setn(route[i], ch_uint<32>(0_d), select(ar_fire, fired_j, (*route[i])), rs);
        }
        for (unsigned j = 0; j < S; ++j) {
            for (unsigned i = 0; i < M; ++i) {
                ch_bool done = ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)) &
                               ch_bool(s[j]->rvalid.impl()) & ch_bool(m[i]->rready.impl()) & ch_bool(s[j]->rlast.impl());
                setn(ptr[j], ch_uint<32>(0_d), select(done, ch_uint<32>(i), (*ptr[j])), rs);
            }
        }
        // R 响应反查
        for (unsigned i = 0; i < M; ++i) {
            ch_uint<32> rt = (*route[i]);
            ch_uint<DW> rdata = ch_uint<DW>(0_d); ch_uint<IDW> rid = ch_uint<IDW>(0_d);
            ch_uint<2> rresp = ch_uint<2>(0_d); ch_bool rlast = ch_bool(false), rvalid = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool sel = (rt == ch_uint<32>(j));
                rdata = select(sel, ch_uint<DW>(s[j]->rdata.impl()), rdata);
                rid = select(sel, ch_uint<IDW>(s[j]->rid.impl()), rid);
                rresp = select(sel, ch_uint<2>(s[j]->rresp.impl()), rresp);
                rlast = select(sel, ch_bool(s[j]->rlast.impl()), rlast);
                rvalid = select(sel, ch_bool(s[j]->rvalid.impl()), rvalid);
            }
            ch_bool act_i = ch_bool((*act[i]));
            ch_bool ea = ch_bool((*er_act[i]));
            ch_bool er_last = ((*er_rem[i]) == ch_uint<8>(0_d));
            m[i]->rdata = select(act_i, rdata, ch_uint<DW>(0_d));
            m[i]->rid = select(act_i, rid, select(ea, ch_uint<IDW>((*er_id[i])), ch_uint<IDW>(0_d)));
            m[i]->rresp = select(act_i, rresp, select(ea, ch_uint<2>(3_d), ch_uint<2>(0_d)));
            m[i]->rlast = select(act_i, rlast, select(ea, er_last, ch_bool(false)));
            m[i]->rvalid = select(act_i, rvalid, ea);
        }
        for (unsigned j = 0; j < S; ++j) {
            ch_bool rr = ch_bool(false);
            for (unsigned i = 0; i < M; ++i)
                rr = rr | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(j)) & ch_bool(m[i]->rready.impl()));
            s[j]->rready = rr;
        }
    }
};

}  // namespace axi4

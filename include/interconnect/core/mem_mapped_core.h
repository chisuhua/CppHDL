#pragma once
// ────────────────────────────────────────────────────────────────
// core/mem_mapped_core.h —— L1 协议无关 MemMapped Fabric Core
//
// ADR-092 D1/D3：类模板 helper（非 Component）；静态译码 + per-slave 双向
// 串行门控 + 命令面 live-until-locked + 多拍 framing 锁 + 错误应答。
// 只消费规范 profile（canonical）信号；MUST NOT 出现协议专属字段名/协议分支。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace ch::interconnect {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW,
          unsigned SW, typename Map,
          uint64_t OPCODE_MASK = canonical::kDefaultOpcodeMask>
struct MemMappedCore {
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;
    using Win = WindowTable<Map, S, AW>;

    static constexpr unsigned kM = M;
    static constexpr unsigned kS = S;

    template <typename MArr, typename SArr>
    static void build(MArr &m, SArr &s, const Map &map) {
        build(m, s, map, ch_bool(true));
    }

    template <typename MArr, typename SArr>
    static void build(MArr &m, SArr &s, const Map &map, ch_bool rst_n) {
        build_read(m, s, map, rst_n);
        build_write(m, s, map, rst_n);
    }

    // 复位优先：next = rst_n ? expr : init（rst_n 低有效）
    template <typename R, typename I, typename E>
    static void setn(R &reg, I init, E expr, ch_bool rs) {
        (*reg)->next = select(rs, init, expr);
    }

    // round-robin 选择：从 ptr 开始扫描，返回 sel 与 valid。
    static void rr_pick(const std::array<ch_bool, M> &req, ch_uint<32> ptr,
                        ch_uint<32> &sel, ch_bool &valid) {
        ch_bool found = ch_bool(false);
        ch_uint<32> chosen = ch_uint<32>(0_d);
        for (unsigned k = 0; k < M; ++k) {
            ch_uint<32> cand = ptr + ch_uint<32>(static_cast<uint64_t>(k));
            ch_uint<32> idx = select(cand >= ch_uint<32>(static_cast<uint64_t>(M)),
                                     cand - ch_uint<32>(static_cast<uint64_t>(M)),
                                     cand);
            for (unsigned i = 0; i < M; ++i) {
                ch_bool hit = (idx == ch_uint<32>(static_cast<uint64_t>(i))) & req[i];
                ch_bool take = !found & hit;
                chosen = select(take, ch_uint<32>(static_cast<uint64_t>(i)), chosen);
                found = found | take;
            }
        }
        sel = chosen;
        valid = found;
    }

private:
    template <typename MArr, typename SArr>
    static void build_read(MArr &m, SArr &s, const Map &map, ch_bool rst_n) {
        (void)map;
        ch_bool rs = !rst_n;
        Win win;

        std::vector<std::unique_ptr<ch_reg<ch_bool>>> act(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> route(M);
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> locked(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> glat(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ptr(S);
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> eact(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<8>>>> erem(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<IDW>>>> eid(M);

        for (unsigned i = 0; i < M; ++i) {
            act[i] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            route[i] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
            eact[i] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            erem[i] = std::make_unique<ch_reg<ch_uint<8>>>(ch_uint<8>(0_d));
            eid[i] = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        }
        for (unsigned j = 0; j < S; ++j) {
            locked[j] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            glat[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
            ptr[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }

        // 1. 每 master 当拍解码 + opcode 合法性
        std::array<ch_uint<32>, M> tgt;
        std::array<ch_bool, M> mapped, op_ok;
        for (unsigned i = 0; i < M; ++i) {
            tgt[i] = win.decode(ch_uint<AW>(m[i]->rd_req_addr.impl()));
            mapped[i] = (tgt[i] != ch_uint<32>(static_cast<uint64_t>(S)));
            op_ok[i] = canonical::opcode_supported<OPCODE_MASK>(
                ch_uint<canonical::kOpcodeWidth>(m[i]->rd_req_opcode.impl()));
        }

        // per-slave busy（该 slave 有在途读）
        std::array<ch_bool, S> busy;
        for (unsigned j = 0; j < S; ++j) {
            ch_bool b = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                b = b | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j))));
            }
            busy[j] = b;
        }

        // 2. per-slave 命令面仲裁（live-until-locked）
        std::array<std::array<ch_bool, M>, S> grant;
        for (unsigned j = 0; j < S; ++j) {
            std::array<ch_bool, M> req;
            for (unsigned i = 0; i < M; ++i) {
                req[i] = ch_bool(m[i]->rd_req_valid.impl()) & mapped[i] & op_ok[i] &
                         (tgt[i] == ch_uint<32>(static_cast<uint64_t>(j))) &
                         !ch_bool((*act[i])) & !ch_bool((*eact[i])) & !busy[j];
            }
            ch_uint<32> live_sel;
            ch_bool live_valid;
            rr_pick(req, ch_uint<32>((*ptr[j])), live_sel, live_valid);
            ch_bool locked_j = ch_bool((*locked[j]));
            ch_uint<32> glat_j = ch_uint<32>((*glat[j]));
            ch_uint<32> sel = select(locked_j, glat_j, live_sel);
            ch_bool held_valid = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                held_valid = select(glat_j == ch_uint<32>(static_cast<uint64_t>(i)), req[i], held_valid);
            }
            ch_bool valid_out = select(locked_j, held_valid, live_valid);

            // 字段按 sel 选
            ch_uint<AW> f_addr = ch_uint<AW>(m[0]->rd_req_addr.impl());
            ch_uint<canonical::kOpcodeWidth> f_op = ch_uint<canonical::kOpcodeWidth>(m[0]->rd_req_opcode.impl());
            ch_uint<canonical::kSizeWidth> f_size = ch_uint<canonical::kSizeWidth>(m[0]->rd_req_size.impl());
            ch_uint<canonical::kLenWidth> f_len = ch_uint<canonical::kLenWidth>(m[0]->rd_req_len.impl());
            ch_uint<canonical::kBurstWidth> f_burst = ch_uint<canonical::kBurstWidth>(m[0]->rd_req_burst.impl());
            ch_uint<IDW> f_id = ch_uint<IDW>(m[0]->rd_req_id.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool si = (sel == ch_uint<32>(static_cast<uint64_t>(i)));
                f_addr = select(si, ch_uint<AW>(m[i]->rd_req_addr.impl()), f_addr);
                f_op = select(si, ch_uint<canonical::kOpcodeWidth>(m[i]->rd_req_opcode.impl()), f_op);
                f_size = select(si, ch_uint<canonical::kSizeWidth>(m[i]->rd_req_size.impl()), f_size);
                f_len = select(si, ch_uint<canonical::kLenWidth>(m[i]->rd_req_len.impl()), f_len);
                f_burst = select(si, ch_uint<canonical::kBurstWidth>(m[i]->rd_req_burst.impl()), f_burst);
                f_id = select(si, ch_uint<IDW>(m[i]->rd_req_id.impl()), f_id);
            }
            s[j]->rd_req_addr = f_addr;
            s[j]->rd_req_opcode = f_op;
            s[j]->rd_req_size = f_size;
            s[j]->rd_req_len = f_len;
            s[j]->rd_req_burst = f_burst;
            s[j]->rd_req_id = f_id;
            s[j]->rd_req_valid = valid_out;

            ch_bool s_rdy = ch_bool(s[j]->rd_req_ready.impl());
            ch_bool present_na = valid_out & !s_rdy;
            setn(locked[j], ch_bool(false), present_na, rs);
            setn(glat[j], ch_uint<32>(0_d),
                 select(locked_j, glat_j, select(present_na, live_sel, glat_j)), rs);

            for (unsigned i = 0; i < M; ++i) {
                grant[j][i] = valid_out & (sel == ch_uint<32>(static_cast<uint64_t>(i)));
            }
        }

        // 3. 每 master 的命令握手/错误接收
        std::array<ch_bool, M> norm_req_fire, err_accept;
        std::array<ch_uint<32>, M> fired_j;
        for (unsigned i = 0; i < M; ++i) {
            ch_bool fire = ch_bool(false);
            ch_uint<32> fj = ch_uint<32>(0_d);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool f = grant[j][i] & ch_bool(s[j]->rd_req_ready.impl());
                fire = fire | f;
                fj = select(f, ch_uint<32>(static_cast<uint64_t>(j)), fj);
            }
            norm_req_fire[i] = fire;
            fired_j[i] = fj;
            ch_bool err_req = ch_bool(m[i]->rd_req_valid.impl()) &
                              (!mapped[i] | !op_ok[i]) &
                              !ch_bool((*act[i])) & !ch_bool((*eact[i]));
            err_accept[i] = err_req;
            m[i]->rd_req_ready = fire | err_req;
        }

        // 4. 响应回程（正常 slave 响应 + DECERR 自应答）
        std::array<ch_bool, M> norm_done, err_fire, err_last, err_done;
        for (unsigned i = 0; i < M; ++i) {
            ch_bool act_i = ch_bool((*act[i]));
            ch_uint<32> rt = (*route[i]);
            ch_bool s_rv = ch_bool(false);
            ch_uint<DW> s_data = ch_uint<DW>(0_d);
            ch_uint<canonical::kRespWidth> s_resp = ch_uint<canonical::kRespWidth>(0_d);
            ch_bool s_corr = ch_bool(false);
            ch_uint<IDW> s_id = ch_uint<IDW>(0_d);
            ch_bool s_last = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool sj = (rt == ch_uint<32>(static_cast<uint64_t>(j)));
                s_rv = select(sj, ch_bool(s[j]->rd_beat_valid.impl()), s_rv);
                s_data = select(sj, ch_uint<DW>(s[j]->rd_beat_data.impl()), s_data);
                s_resp = select(sj, ch_uint<canonical::kRespWidth>(s[j]->rd_beat_resp.impl()), s_resp);
                s_corr = select(sj, ch_bool(s[j]->rd_beat_corrupt.impl()), s_corr);
                s_id = select(sj, ch_uint<IDW>(s[j]->rd_beat_id.impl()), s_id);
                s_last = select(sj, ch_bool(s[j]->rd_beat_last.impl()), s_last);
            }
            ch_bool r_ready = ch_bool(m[i]->rd_beat_ready.impl());
            ch_bool norm_valid = act_i & s_rv;
            ch_bool norm_fire = norm_valid & r_ready;
            norm_done[i] = norm_fire & s_last;

            ch_bool ea = ch_bool((*eact[i]));
            ch_uint<8> er = (*erem[i]);
            ch_bool el = (er == ch_uint<8>(0_d));
            ch_bool ef = ea & r_ready;
            err_fire[i] = ef;
            err_last[i] = el;
            err_done[i] = ef & el;

            ch_bool ev = ea | norm_valid;
            m[i]->rd_beat_valid = ev;
            m[i]->rd_beat_data = select(ea, ch_uint<DW>(0_d),
                                        select(norm_valid, s_data, ch_uint<DW>(0_d)));
            m[i]->rd_beat_resp = select(ea, ch_uint<canonical::kRespWidth>(canonical::kRespDecErr),
                                        select(norm_valid, s_resp, ch_uint<canonical::kRespWidth>(0_d)));
            m[i]->rd_beat_corrupt = select(ea, ch_bool(false),
                                           select(norm_valid, s_corr, ch_bool(false)));
            m[i]->rd_beat_id = select(ea, ch_uint<IDW>((*eid[i])),
                                      select(norm_valid, s_id, ch_uint<IDW>(0_d)));
            m[i]->rd_beat_last = select(ea, el,
                                        select(norm_valid, s_last, ch_bool(false)));
        }

        // 5. slave 侧 rd_beat_ready 回送
        for (unsigned j = 0; j < S; ++j) {
            ch_bool rdy = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                ch_bool owner = ch_bool((*act[i])) &
                                ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j)));
                rdy = rdy | (owner & ch_bool(m[i]->rd_beat_ready.impl()));
            }
            s[j]->rd_beat_ready = rdy;
        }

        // 6. 状态更新
        for (unsigned i = 0; i < M; ++i) {
            ch_bool act_i = ch_bool((*act[i]));
            setn(act[i], ch_bool(false),
                 select(norm_req_fire[i], ch_bool(true),
                        select(norm_done[i], ch_bool(false), act_i)), rs);
            setn(route[i], ch_uint<32>(0_d),
                 select(norm_req_fire[i], fired_j[i], (*route[i])), rs);
            setn(eact[i], ch_bool(false),
                 select(err_accept[i], ch_bool(true),
                        select(err_done[i], ch_bool(false), ch_bool((*eact[i])))), rs);
            setn(erem[i], ch_uint<8>(0_d),
                 select(err_accept[i], ch_uint<8>(m[i]->rd_req_len.impl()),
                        select(err_fire[i] & !err_last[i], (*erem[i]) - ch_uint<8>(1_d),
                               (*erem[i]))), rs);
            setn(eid[i], ch_uint<IDW>(0_d),
                 select(err_accept[i], ch_uint<IDW>(m[i]->rd_req_id.impl()), (*eid[i])), rs);
        }
        for (unsigned j = 0; j < S; ++j) {
            for (unsigned i = 0; i < M; ++i) {
                ch_bool done = norm_done[i] & ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j)));
                const unsigned nxt = (i + 1) % M;
                setn(ptr[j], ch_uint<32>(0_d),
                     select(done, ch_uint<32>(static_cast<uint64_t>(nxt)), (*ptr[j])), rs);
            }
        }
    }

    template <typename MArr, typename SArr>
    static void build_write(MArr &m, SArr &s, const Map &map, ch_bool rst_n) {
        (void)map;
        ch_bool rs = !rst_n;
        Win win;

        std::vector<std::unique_ptr<ch_reg<ch_bool>>> act(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> route(M);
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> locked(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> glat(S);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ptr(S);
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> ew_act(M);
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> ew_bpend(M);
        std::vector<std::unique_ptr<ch_reg<ch_uint<IDW>>>> ew_id(M);

        for (unsigned i = 0; i < M; ++i) {
            act[i] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            route[i] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
            ew_act[i] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            ew_bpend[i] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            ew_id[i] = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        }
        for (unsigned j = 0; j < S; ++j) {
            locked[j] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            glat[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
            ptr[j] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }

        // 1. 解码 + opcode 合法性
        std::array<ch_uint<32>, M> tgt;
        std::array<ch_bool, M> mapped, op_ok;
        for (unsigned i = 0; i < M; ++i) {
            tgt[i] = win.decode(ch_uint<AW>(m[i]->wr_addr_addr.impl()));
            mapped[i] = (tgt[i] != ch_uint<32>(static_cast<uint64_t>(S)));
            op_ok[i] = canonical::opcode_supported<OPCODE_MASK>(
                ch_uint<canonical::kOpcodeWidth>(m[i]->wr_addr_opcode.impl()));
        }

        std::array<ch_bool, S> busy;
        for (unsigned j = 0; j < S; ++j) {
            ch_bool b = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                b = b | (ch_bool((*act[i])) & ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j))));
            }
            busy[j] = b;
        }

        // 2. per-slave wr_addr 仲裁（live-until-locked）
        std::array<std::array<ch_bool, M>, S> grant;
        for (unsigned j = 0; j < S; ++j) {
            std::array<ch_bool, M> req;
            for (unsigned i = 0; i < M; ++i) {
                req[i] = ch_bool(m[i]->wr_addr_valid.impl()) & mapped[i] & op_ok[i] &
                         (tgt[i] == ch_uint<32>(static_cast<uint64_t>(j))) &
                         !ch_bool((*act[i])) & !ch_bool((*ew_act[i])) & !ch_bool((*ew_bpend[i])) &
                         !busy[j];
            }
            ch_uint<32> live_sel;
            ch_bool live_valid;
            rr_pick(req, ch_uint<32>((*ptr[j])), live_sel, live_valid);
            ch_bool locked_j = ch_bool((*locked[j]));
            ch_uint<32> glat_j = ch_uint<32>((*glat[j]));
            ch_uint<32> sel = select(locked_j, glat_j, live_sel);
            ch_bool held_valid = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                held_valid = select(glat_j == ch_uint<32>(static_cast<uint64_t>(i)), req[i], held_valid);
            }
            ch_bool valid_out = select(locked_j, held_valid, live_valid);

            ch_uint<AW> f_addr = ch_uint<AW>(m[0]->wr_addr_addr.impl());
            ch_uint<canonical::kOpcodeWidth> f_op = ch_uint<canonical::kOpcodeWidth>(m[0]->wr_addr_opcode.impl());
            ch_uint<canonical::kSizeWidth> f_size = ch_uint<canonical::kSizeWidth>(m[0]->wr_addr_size.impl());
            ch_uint<canonical::kLenWidth> f_len = ch_uint<canonical::kLenWidth>(m[0]->wr_addr_len.impl());
            ch_uint<canonical::kBurstWidth> f_burst = ch_uint<canonical::kBurstWidth>(m[0]->wr_addr_burst.impl());
            ch_uint<IDW> f_id = ch_uint<IDW>(m[0]->wr_addr_id.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool si = (sel == ch_uint<32>(static_cast<uint64_t>(i)));
                f_addr = select(si, ch_uint<AW>(m[i]->wr_addr_addr.impl()), f_addr);
                f_op = select(si, ch_uint<canonical::kOpcodeWidth>(m[i]->wr_addr_opcode.impl()), f_op);
                f_size = select(si, ch_uint<canonical::kSizeWidth>(m[i]->wr_addr_size.impl()), f_size);
                f_len = select(si, ch_uint<canonical::kLenWidth>(m[i]->wr_addr_len.impl()), f_len);
                f_burst = select(si, ch_uint<canonical::kBurstWidth>(m[i]->wr_addr_burst.impl()), f_burst);
                f_id = select(si, ch_uint<IDW>(m[i]->wr_addr_id.impl()), f_id);
            }
            s[j]->wr_addr_addr = f_addr;
            s[j]->wr_addr_opcode = f_op;
            s[j]->wr_addr_size = f_size;
            s[j]->wr_addr_len = f_len;
            s[j]->wr_addr_burst = f_burst;
            s[j]->wr_addr_id = f_id;
            s[j]->wr_addr_valid = valid_out;

            ch_bool s_rdy = ch_bool(s[j]->wr_addr_ready.impl());
            ch_bool present_na = valid_out & !s_rdy;
            setn(locked[j], ch_bool(false), present_na, rs);
            setn(glat[j], ch_uint<32>(0_d),
                 select(locked_j, glat_j, select(present_na, live_sel, glat_j)), rs);

            for (unsigned i = 0; i < M; ++i) {
                grant[j][i] = valid_out & (sel == ch_uint<32>(static_cast<uint64_t>(i)));
            }
        }

        // 3. master 命令握手 / 错误接收
        std::array<ch_bool, M> norm_req_fire, err_accept;
        std::array<ch_uint<32>, M> fired_j;
        for (unsigned i = 0; i < M; ++i) {
            ch_bool fire = ch_bool(false);
            ch_uint<32> fj = ch_uint<32>(0_d);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool f = grant[j][i] & ch_bool(s[j]->wr_addr_ready.impl());
                fire = fire | f;
                fj = select(f, ch_uint<32>(static_cast<uint64_t>(j)), fj);
            }
            norm_req_fire[i] = fire;
            fired_j[i] = fj;
            ch_bool err_req = ch_bool(m[i]->wr_addr_valid.impl()) &
                              (!mapped[i] | !op_ok[i]) &
                              !ch_bool((*act[i])) & !ch_bool((*ew_act[i])) &
                              !ch_bool((*ew_bpend[i]));
            err_accept[i] = err_req;
            m[i]->wr_addr_ready = fire | err_req;
        }

        // 4. W 数据平面：按 route 反查（每 slave 串行）
        for (unsigned j = 0; j < S; ++j) {
            ch_bool wv = ch_bool(false);
            ch_uint<32> widx = ch_uint<32>(0_d);
            for (unsigned i = 0; i < M; ++i) {
                ch_bool sel = ch_bool((*act[i])) &
                              ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j))) &
                              ch_bool(m[i]->wr_beat_valid.impl());
                wv = wv | sel;
                widx = select(sel, ch_uint<32>(static_cast<uint64_t>(i)), widx);
            }
            ch_uint<DW> w_data = ch_uint<DW>(m[0]->wr_beat_data.impl());
            ch_uint<SW> w_strb = ch_uint<SW>(m[0]->wr_beat_wstrb.impl());
            ch_bool w_last = ch_bool(m[0]->wr_beat_last.impl());
            for (unsigned i = 1; i < M; ++i) {
                ch_bool si = (widx == ch_uint<32>(static_cast<uint64_t>(i)));
                w_data = select(si, ch_uint<DW>(m[i]->wr_beat_data.impl()), w_data);
                w_strb = select(si, ch_uint<SW>(m[i]->wr_beat_wstrb.impl()), w_strb);
                w_last = select(si, ch_bool(m[i]->wr_beat_last.impl()), w_last);
            }
            s[j]->wr_beat_valid = wv;
            s[j]->wr_beat_data = select(wv, w_data, ch_uint<DW>(0_d));
            s[j]->wr_beat_wstrb = select(wv, w_strb, ch_uint<SW>(0_d));
            s[j]->wr_beat_last = select(wv, w_last, ch_bool(false));
        }

        // master wr_beat_ready + 错误写 W 收集
        std::array<ch_bool, M> ew_wlast_fire, err_resp_fire, norm_done;
        for (unsigned i = 0; i < M; ++i) {
            ch_uint<32> rt = (*route[i]);
            ch_bool rdy_from_route = ch_bool(false);
            for (unsigned j = 0; j < S; ++j) {
                rdy_from_route = select(rt == ch_uint<32>(static_cast<uint64_t>(j)),
                                        ch_bool(s[j]->wr_beat_ready.impl()), rdy_from_route);
            }
            ch_bool ew = ch_bool((*ew_act[i]));
            ch_bool w_ready = select(ew, ch_bool(true),
                                     select(ch_bool((*act[i])), rdy_from_route, ch_bool(false)));
            m[i]->wr_beat_ready = w_ready;
            ch_bool w_fire = ch_bool(m[i]->wr_beat_valid.impl()) & w_ready;
            ew_wlast_fire[i] = ew & w_fire & ch_bool(m[i]->wr_beat_last.impl());

            // wr_resp 回程（正常 + 错误保持型）
            ch_bool s_rv = ch_bool(false);
            ch_uint<canonical::kRespWidth> s_resp = ch_uint<canonical::kRespWidth>(0_d);
            ch_bool s_corr = ch_bool(false);
            ch_uint<IDW> s_id = ch_uint<IDW>(0_d);
            for (unsigned j = 0; j < S; ++j) {
                ch_bool sj = (rt == ch_uint<32>(static_cast<uint64_t>(j)));
                s_rv = select(sj, ch_bool(s[j]->wr_resp_valid.impl()), s_rv);
                s_resp = select(sj, ch_uint<canonical::kRespWidth>(s[j]->wr_resp_resp.impl()), s_resp);
                s_corr = select(sj, ch_bool(s[j]->wr_resp_corrupt.impl()), s_corr);
                s_id = select(sj, ch_uint<IDW>(s[j]->wr_resp_id.impl()), s_id);
            }
            ch_bool resp_ready = ch_bool(m[i]->wr_resp_ready.impl());
            ch_bool norm_valid = ch_bool((*act[i])) & s_rv;
            ch_bool norm_fire = norm_valid & resp_ready;
            norm_done[i] = norm_fire;
            ch_bool eb = ch_bool((*ew_bpend[i]));
            ch_bool err_fire = eb & resp_ready;
            err_resp_fire[i] = err_fire;

            ch_bool ev = eb | norm_valid;
            m[i]->wr_resp_valid = ev;
            m[i]->wr_resp_resp = select(eb, ch_uint<canonical::kRespWidth>(canonical::kRespDecErr),
                                        select(norm_valid, s_resp, ch_uint<canonical::kRespWidth>(0_d)));
            m[i]->wr_resp_corrupt = select(eb, ch_bool(false),
                                           select(norm_valid, s_corr, ch_bool(false)));
            m[i]->wr_resp_id = select(eb, ch_uint<IDW>((*ew_id[i])),
                                      select(norm_valid, s_id, ch_uint<IDW>(0_d)));
        }

        // 5. slave wr_resp_ready 回送
        for (unsigned j = 0; j < S; ++j) {
            ch_bool rdy = ch_bool(false);
            for (unsigned i = 0; i < M; ++i) {
                ch_bool owner = ch_bool((*act[i])) &
                                ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j)));
                rdy = rdy | (owner & ch_bool(m[i]->wr_resp_ready.impl()));
            }
            s[j]->wr_resp_ready = rdy;
        }

        // 6. 状态更新
        for (unsigned i = 0; i < M; ++i) {
            ch_bool act_i = ch_bool((*act[i]));
            setn(act[i], ch_bool(false),
                 select(norm_req_fire[i], ch_bool(true),
                        select(norm_done[i], ch_bool(false), act_i)), rs);
            setn(route[i], ch_uint<32>(0_d),
                 select(norm_req_fire[i], fired_j[i], (*route[i])), rs);
            setn(ew_act[i], ch_bool(false),
                 select(err_accept[i], ch_bool(true),
                        select(ew_wlast_fire[i], ch_bool(false), ch_bool((*ew_act[i])))), rs);
            setn(ew_bpend[i], ch_bool(false),
                 select(ew_wlast_fire[i], ch_bool(true),
                        select(err_resp_fire[i], ch_bool(false), ch_bool((*ew_bpend[i])))), rs);
            setn(ew_id[i], ch_uint<IDW>(0_d),
                 select(err_accept[i], ch_uint<IDW>(m[i]->wr_addr_id.impl()), (*ew_id[i])), rs);
        }
        for (unsigned j = 0; j < S; ++j) {
            for (unsigned i = 0; i < M; ++i) {
                ch_bool done = norm_done[i] & ((*route[i]) == ch_uint<32>(static_cast<uint64_t>(j)));
                const unsigned nxt = (i + 1) % M;
                setn(ptr[j], ch_uint<32>(0_d),
                     select(done, ch_uint<32>(static_cast<uint64_t>(nxt)), (*ptr[j])), rs);
            }
        }
    }
};

} // namespace ch::interconnect

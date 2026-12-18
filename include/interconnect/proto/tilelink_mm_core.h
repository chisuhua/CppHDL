#pragma once
// ────────────────────────────────────────────────────────────────
// proto/tilelink_mm_core.h —— TileLink TL-UL / TL-UH ↔ MemMapped 共享实现（L2）
//
// ADR-094 D2 / D2b / §6.1 / §6.3 / §6.4：
//   · 显式 opcode 映射表：A 4(Get)→canonical Get(0)；A 0(PutFull)→PutFull(1)；
//     A 1(PutPartial)→PutPartial(2)；其余 A opcode ⇒ 闭集拒收（Denied）；
//     D：读 AccessAckData(1)，写 AccessAck(0)；
//   · `a_mask` 分象限：master_in Put 方向 `a_mask ↔ wstrb` 转接；Get 方向丢弃
//     （canonical 无 mask）；slave_out Get 方向由 `addr+size` 生成 `a_mask`；
//     Put 方向由 `wstrb` 转接；
//   · `a_size ↔ size+len` 换算：canonical `size=log2(DW/8)`；先判 `a_size<size`
//     子字分支（禁负移位）⇒ len=0；`a_size>size` ⇒ len=(1<<(a_size-size))-1
//     （仅 MULTI_BEAT=true 即 TL-UH；TL-UL 单拍收到 a_size>size ⇒ Denied）；
//     非对齐 / 超 kMaxBeats ⇒ Denied；
//   · `d_denied` → canonical `Denied`；`d_corrupt` → canonical `corrupt`；
//   含状态 ⇒ 实参 `rst_n` 同步清空。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include <memory>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <typename MP_, typename SP_, unsigned AW, unsigned IDW, unsigned DW,
          unsigned SW, bool MULTI_BEAT>
struct TileLinkMmCore {
    using MP = MP_;
    using SP = SP_;
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    static constexpr unsigned kLog2SW = [] {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }();

    // 状态编码（ch_uint<4>）
    static constexpr unsigned IDLE = 0;
    static constexpr unsigned REQ_RD = 1;
    static constexpr unsigned WAIT_RD = 2;
    static constexpr unsigned WR_ADDR = 3;
    static constexpr unsigned WR_BEATS = 4;
    static constexpr unsigned WR_WAIT = 5;
    static constexpr unsigned D_BAD = 6;
    static constexpr unsigned SL_IDLE = 7;
    static constexpr unsigned SL_REQ_A = 8;
    static constexpr unsigned SL_WAIT_D = 9;
    static constexpr unsigned SL_RET_RD = 10;
    static constexpr unsigned SL_RET_WR = 11;

    static constexpr unsigned TL_OP_GET = 4;
    static constexpr unsigned TL_OP_PUTFULL = 0;
    static constexpr unsigned TL_OP_PUTPARTIAL = 1;
    static constexpr unsigned TL_D_ACCESSACK = 0;
    static constexpr unsigned TL_D_ACCESSACKDATA = 1;

    // 由 a_size 推 canonical len（MULTI=false ⇒ 总为 0）
    static ch_uint<canonical::kLenWidth> size_to_len(ch_uint<3> a_size) {
        ch_uint<3> sz = a_size;
        ch_uint<3> shift = sz - ch_uint<3>(static_cast<uint64_t>(kLog2SW));
        ch_uint<8> pow8 = ch_uint<8>(ch_uint<8>(1_d) << shift);
        ch_uint<8> multi = pow8 - ch_uint<8>(1_d);
        ch_bool sub_or_eq = sz <= ch_uint<3>(static_cast<uint64_t>(kLog2SW));
        if constexpr (!MULTI_BEAT) {
            (void)multi;
            (void)sub_or_eq;
            return ch_uint<canonical::kLenWidth>(0_d);
        } else {
            return select(sub_or_eq, ch_uint<8>(0_d), multi);
        }
    }

    // 由 canonical len 推 a_size（仅 MULTI=true 的 slave 侧用）
    static ch_uint<3> len_to_size(ch_uint<canonical::kLenWidth> len) {
        ch_uint<8> l = ch_uint<8>(len);
        // a_size 为 3-bit（0..7）⇒ 多拍上限 2^(7-log2) beats；只枚举可表示 len
        ch_uint<3> extra = ch_uint<3>(0_d);
        extra = select(l == ch_uint<8>(1_d), ch_uint<3>(1_d), extra);
        extra = select(l == ch_uint<8>(3_d), ch_uint<3>(2_d), extra);
        extra = select(l == ch_uint<8>(7_d), ch_uint<3>(3_d), extra);
        extra = select(l == ch_uint<8>(15_d), ch_uint<3>(4_d), extra);
        extra = select(l == ch_uint<8>(31_d), ch_uint<3>(5_d), extra);
        return ch_uint<3>(static_cast<uint64_t>(kLog2SW)) + extra;
    }

    static ch_bool len_is_representable(ch_uint<canonical::kLenWidth> len) {
        ch_uint<8> l = ch_uint<8>(len);
        ch_bool ok = (l == ch_uint<8>(0_d));
        ok = ok | (l == ch_uint<8>(1_d));
        ok = ok | (l == ch_uint<8>(3_d));
        ok = ok | (l == ch_uint<8>(7_d));
        ok = ok | (l == ch_uint<8>(15_d));
        ok = ok | (l == ch_uint<8>(31_d));
        return ok;
    }

    template <unsigned M>
    static ch_uint<M> all_ones_for(ch_uint<3> sz) {
        ch_uint<M> out = ch_uint<M>(0_d);
        for (unsigned s = 0; s < 8; ++s) {
            unsigned bytes = 1u << s;
            uint64_t m = (bytes >= 64) ? ~uint64_t(0) : ((uint64_t(1) << bytes) - 1);
            out = select(ch_uint<3>(sz.impl()) == ch_uint<3>(static_cast<uint64_t>(s)),
                         ch_uint<M>(m), out);
        }
        return out;
    }

    static ch_bool alignment_ok(ch_uint<AW> addr, ch_uint<3> a_size) {
        ch_uint<32> one = ch_uint<32>(1_d);
        ch_uint<32> mask = ch_uint<32>(ch_uint<32>(one << a_size) - ch_uint<32>(1_d));
        ch_uint<AW> lowmask = ch_uint<AW>(mask);
        return (addr & lowmask) == ch_uint<AW>(0_d);
    }

    struct MasterSide {
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_uint<3>>> opc_reg;
        std::unique_ptr<ch_reg<ch_uint<3>>> size_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> src_reg;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> mask_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> data_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kLenWidth>>> len_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kLenWidth>>> w_rem;
        std::unique_ptr<ch_reg<ch_bool>> is_get_reg;
        std::unique_ptr<ch_reg<ch_bool>> bad_reg;
        std::unique_ptr<ch_reg<ch_bool>> wa_done;
        std::unique_ptr<ch_reg<ch_bool>> wb_done;
        ch_bool rst_n_;

        explicit MasterSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(IDLE));
            opc_reg = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(0_d));
            size_reg = std::make_unique<ch_reg<ch_uint<3>>>(
                ch_uint<3>(static_cast<uint64_t>(kLog2SW)));
            src_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            mask_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            data_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            len_reg = std::make_unique<ch_reg<ch_uint<canonical::kLenWidth>>>(
                ch_uint<canonical::kLenWidth>(0_d));
            w_rem = std::make_unique<ch_reg<ch_uint<canonical::kLenWidth>>>(
                ch_uint<canonical::kLenWidth>(0_d));
            is_get_reg = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            bad_reg = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wa_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wb_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        }

        void drive_core_in(MSig &s, MP &p) const {
            ch_bool is_rd_req = ((*st) == ch_uint<4>(REQ_RD));
            ch_bool is_wr_addr = ((*st) == ch_uint<4>(WR_ADDR));
            ch_bool is_wr_beats = ((*st) == ch_uint<4>(WR_BEATS));
            ch_bool is_wait_rd = ((*st) == ch_uint<4>(WAIT_RD));
            ch_bool is_wr_wait = ((*st) == ch_uint<4>(WR_WAIT));
            ch_uint<3> opc = ch_uint<3>((*opc_reg));
            ch_bool put_partial = opc == ch_uint<3>(static_cast<uint64_t>(TL_OP_PUTPARTIAL));

            s.rd_req_valid = is_rd_req;
            s.rd_req_addr = ch_uint<AW>((*addr_reg));
            s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
            s.rd_req_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.rd_req_len = ch_uint<canonical::kLenWidth>((*len_reg));
            s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.rd_req_id = ch_uint<IDW>((*src_reg));
            s.rd_beat_ready = is_wait_rd & ch_bool(p.d_ready.impl());
            s.wr_addr_valid = is_wr_addr;
            s.wr_addr_addr = ch_uint<AW>((*addr_reg));
            s.wr_addr_opcode = select(put_partial,
                ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutPartial),
                ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull));
            s.wr_addr_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.wr_addr_len = ch_uint<canonical::kLenWidth>((*len_reg));
            s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.wr_addr_id = ch_uint<IDW>((*src_reg));
            s.wr_beat_valid = is_wr_addr | (is_wr_beats & ch_bool(p.a_valid.impl()));
            s.wr_beat_data = select(is_wr_addr, ch_uint<DW>((*data_reg)),
                                    ch_uint<DW>(p.a_data.impl()));
            s.wr_beat_wstrb = select(is_wr_addr, ch_uint<SW>((*mask_reg)),
                                     ch_uint<SW>(p.a_mask.impl()));
            s.wr_beat_last = select(
                is_wr_addr, ch_uint<canonical::kLenWidth>((*len_reg)) == ch_uint<canonical::kLenWidth>(0_d),
                ch_uint<canonical::kLenWidth>((*w_rem)) == ch_uint<canonical::kLenWidth>(1_d));
            s.wr_resp_ready = is_wr_wait & ch_bool(p.d_ready.impl());
        }

        void drive_out(MP &p, const MSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<4>(IDLE));
            ch_bool is_wr_addr = ((*st) == ch_uint<4>(WR_ADDR));
            ch_bool is_wr_beats = ((*st) == ch_uint<4>(WR_BEATS));
            ch_bool is_wr_wait = ((*st) == ch_uint<4>(WR_WAIT));
            ch_bool is_wait_rd = ((*st) == ch_uint<4>(WAIT_RD));
            ch_bool is_d_bad = ((*st) == ch_uint<4>(D_BAD));

            // A 通道握手（仅 IDLE 接收首拍 / WR_BEATS 接收后续拍）
            ch_bool a_valid = ch_bool(p.a_valid.impl());
            ch_bool a_ready = is_idle |
                              (is_wr_beats & ch_bool(core.wr_beat_ready.impl()));
            ch_bool a_fire = a_valid & a_ready;

            ch_uint<3> opc = ch_uint<3>(p.a_opcode.impl());
            ch_uint<3> a_size = ch_uint<3>(p.a_size.impl());
            ch_bool is_put = (opc == ch_uint<3>(static_cast<uint64_t>(TL_OP_PUTFULL))) |
                             (opc == ch_uint<3>(static_cast<uint64_t>(TL_OP_PUTPARTIAL)));
            ch_bool is_get = opc == ch_uint<3>(static_cast<uint64_t>(TL_OP_GET));
            ch_bool opc_ok = is_put | is_get;
            ch_uint<canonical::kLenWidth> dec_len = size_to_len(a_size);
            ch_bool size_bad;
            ch_uint<4> a_size_w = ch_uint<4>(p.a_size.impl());
            if constexpr (!MULTI_BEAT) {
                size_bad = a_size_w > ch_uint<4>(static_cast<uint64_t>(kLog2SW));
            } else {
                size_bad = a_size_w > ch_uint<4>(static_cast<uint64_t>(kLog2SW + 8));
            }
            ch_bool align_bad = !alignment_ok(ch_uint<AW>(p.a_address.impl()), a_size);
            ch_bool bad = !opc_ok | size_bad | align_bad;

            // 首拍锁存
            (*opc_reg)->next = select(rs, ch_uint<3>(0_d),
                                      select(a_fire & is_idle, opc, (*opc_reg)));
            (*size_reg)->next = select(rs, ch_uint<3>(static_cast<uint64_t>(kLog2SW)),
                                       select(a_fire & is_idle, a_size, (*size_reg)));
            (*src_reg)->next = select(rs, ch_uint<IDW>(0_d),
                                      select(a_fire & is_idle, ch_uint<IDW>(p.a_source.impl()),
                                             (*src_reg)));
            (*addr_reg)->next = select(rs, ch_uint<AW>(0_d),
                                       select(a_fire & is_idle, ch_uint<AW>(p.a_address.impl()),
                                              (*addr_reg)));
            (*mask_reg)->next = select(rs, ch_uint<SW>(0_d),
                                       select(a_fire & is_idle, ch_uint<SW>(p.a_mask.impl()),
                                              (*mask_reg)));
            (*data_reg)->next = select(rs, ch_uint<DW>(0_d),
                                       select(a_fire & is_idle, ch_uint<DW>(p.a_data.impl()),
                                              (*data_reg)));
            (*len_reg)->next = select(rs, ch_uint<canonical::kLenWidth>(0_d),
                                      select(a_fire & is_idle, dec_len, (*len_reg)));
            (*w_rem)->next = select(rs, ch_uint<canonical::kLenWidth>(0_d),
                                    select(a_fire & is_idle, dec_len,
                                           select(a_fire & is_wr_beats,
                                                  ch_uint<canonical::kLenWidth>((*w_rem)) - ch_uint<canonical::kLenWidth>(1_d),
                                                  (*w_rem))));
            (*is_get_reg)->next = select(rs, ch_bool(false),
                                         select(a_fire & is_idle, is_get, (*is_get_reg)));
            (*bad_reg)->next = select(rs, ch_bool(false),
                                      select(a_fire & is_idle, bad, (*bad_reg)));

            // 写：wr_addr + 首拍 wr_beat
            ch_bool rd_fire = is_req_rd_expr() & ch_bool(core.rd_req_ready.impl());
            ch_bool wa_fire = is_wr_addr & ch_bool(core.wr_addr_ready.impl());
            ch_bool wb_fire_first = is_wr_addr & ch_bool(core.wr_beat_ready.impl());
            ch_bool wa_ok = (*wa_done) | wa_fire;
            ch_bool wb_ok = (*wb_done) | wb_fire_first;
            ch_bool wr_first_done = is_wr_addr & wa_ok & wb_ok;
            ch_bool wb_fire_beats = is_wr_beats & a_valid &
                                    ch_bool(core.wr_beat_ready.impl());

            (*wa_done)->next = select(rs, ch_bool(false),
                                      select((a_fire & is_idle) | wr_first_done,
                                             ch_bool(false), (*wa_done) | wa_fire));
            (*wb_done)->next = select(rs, ch_bool(false),
                                      select((a_fire & is_idle) | wr_first_done,
                                             ch_bool(false), (*wb_done) | wb_fire_first));

            // 状态推进
            ch_uint<4> nxt = (*st);
            nxt = select(a_fire & is_idle & bad, ch_uint<4>(D_BAD), nxt);
            nxt = select(a_fire & is_idle & !bad & is_get, ch_uint<4>(REQ_RD), nxt);
            nxt = select(a_fire & is_idle & !bad & is_put, ch_uint<4>(WR_ADDR), nxt);
            nxt = select(rd_fire, ch_uint<4>(WAIT_RD), nxt);
            nxt = select(wr_first_done & (ch_uint<canonical::kLenWidth>((*len_reg)) ==
                                          ch_uint<canonical::kLenWidth>(0_d)),
                         ch_uint<4>(WR_WAIT), nxt);
            nxt = select(wr_first_done & (ch_uint<canonical::kLenWidth>((*len_reg)) !=
                                          ch_uint<canonical::kLenWidth>(0_d)),
                         ch_uint<4>(WR_BEATS), nxt);
            nxt = select(wb_fire_beats &
                         (ch_uint<canonical::kLenWidth>((*w_rem)) ==
                          ch_uint<canonical::kLenWidth>(1_d)),
                         ch_uint<4>(WR_WAIT), nxt);
            ch_bool rd_done = is_wait_rd & ch_bool(core.rd_beat_valid.impl()) &
                              ch_bool(p.d_ready.impl()) & ch_bool(core.rd_beat_last.impl());
            ch_bool wr_done = is_wr_wait & ch_bool(core.wr_resp_valid.impl()) &
                              ch_bool(p.d_ready.impl());
            ch_bool bad_done = is_d_bad & ch_bool(p.d_ready.impl());
            nxt = select(rd_done | wr_done | bad_done, ch_uint<4>(IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(IDLE), nxt);

            // 输出
            p.a_ready <<= a_ready;
            ch_bool rd_non_ok = ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()) !=
                                ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
            ch_bool wr_non_ok = ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()) !=
                                ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
            ch_bool d_is_get = select(is_wait_rd, ch_bool(true),
                                      select(is_d_bad, (*is_get_reg), ch_bool(false)));
            p.d_opcode <<= select(d_is_get, ch_uint<3>(static_cast<uint64_t>(TL_D_ACCESSACKDATA)),
                                  ch_uint<3>(static_cast<uint64_t>(TL_D_ACCESSACK)));
            p.d_param <<= ch_uint<3>(0_d);
            p.d_size <<= ch_uint<3>(static_cast<uint64_t>(kLog2SW));
            p.d_source <<= select(is_wait_rd, ch_uint<IDW>(core.rd_beat_id.impl()),
                                  select(is_wr_wait, ch_uint<IDW>(core.wr_resp_id.impl()),
                                         ch_uint<IDW>((*src_reg))));
            p.d_data <<= select(is_wait_rd, ch_uint<DW>(core.rd_beat_data.impl()),
                                ch_uint<DW>(0_d));
            p.d_denied <<= select(is_d_bad, ch_bool(true),
                                  select(is_wait_rd, rd_non_ok,
                                         select(is_wr_wait, wr_non_ok, ch_bool(false))));
            p.d_corrupt <<= select(is_wait_rd, ch_bool(core.rd_beat_corrupt.impl()),
                                   select(is_wr_wait, ch_bool(core.wr_resp_corrupt.impl()),
                                          ch_bool(false)));
            p.d_valid <<= select(is_d_bad, ch_bool(true),
                                 select(is_wait_rd, ch_bool(core.rd_beat_valid.impl()),
                                        select(is_wr_wait, ch_bool(core.wr_resp_valid.impl()),
                                               ch_bool(false))));
        }

        ch_bool is_req_rd_expr() const { return ((*st) == ch_uint<4>(REQ_RD)); }
    };

    struct SlaveSide {
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_bool>> rd_seen;
        std::unique_ptr<ch_reg<ch_bool>> wr_seen;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<3>>> size_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kLenWidth>>> len_reg;
        std::unique_ptr<ch_reg<ch_uint<3>>> opc_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> id_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kLenWidth>>> rem_reg;
        ch_bool rst_n_;

        explicit SlaveSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(SL_IDLE));
            rd_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wr_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            size_reg = std::make_unique<ch_reg<ch_uint<3>>>(
                ch_uint<3>(static_cast<uint64_t>(kLog2SW)));
            len_reg = std::make_unique<ch_reg<ch_uint<canonical::kLenWidth>>>(
                ch_uint<canonical::kLenWidth>(0_d));
            opc_reg = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(0_d));
            id_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            rem_reg = std::make_unique<ch_reg<ch_uint<canonical::kLenWidth>>>(
                ch_uint<canonical::kLenWidth>(0_d));
        }

        void drive_core_in(SSig &s, SP &p) const {
            ch_bool is_idle = ((*st) == ch_uint<4>(SL_IDLE));
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);
            ch_bool is_req_a = ((*st) == ch_uint<4>(SL_REQ_A));
            ch_bool is_wait_d = ((*st) == ch_uint<4>(SL_WAIT_D));
            ch_bool is_ret_rd = ((*st) == ch_uint<4>(SL_RET_RD));
            ch_bool is_ret_wr = ((*st) == ch_uint<4>(SL_RET_WR));
            ch_bool is_wr_v = (*is_wr);

            s.rd_req_ready = rd_acc;
            s.wr_addr_ready = wr_acc;
            s.wr_beat_ready = is_req_a & is_wr_v & ch_bool(p.a_ready.impl());
            s.rd_beat_valid = is_wait_d & !is_wr_v & ch_bool(p.d_valid.impl());
            ch_bool rd_denied = ch_bool(p.d_denied.impl());
            s.rd_beat_data = ch_uint<DW>(p.d_data.impl());
            s.rd_beat_resp = select(rd_denied,
                ch_uint<canonical::kRespWidth>(canonical::kRespDenied),
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
            s.rd_beat_corrupt = ch_bool(p.d_corrupt.impl());
            s.rd_beat_id = ch_uint<IDW>((*id_reg));
            s.rd_beat_last = (ch_uint<canonical::kLenWidth>((*rem_reg)) ==
                              ch_uint<canonical::kLenWidth>(0_d));
            s.wr_resp_valid = is_wait_d & is_wr_v & ch_bool(p.d_valid.impl());
            s.wr_resp_resp = select(rd_denied,
                ch_uint<canonical::kRespWidth>(canonical::kRespDenied),
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
            s.wr_resp_corrupt = ch_bool(p.d_corrupt.impl());
            s.wr_resp_id = ch_uint<IDW>((*id_reg));
            (void)is_ret_rd;
            (void)is_ret_wr;
        }

        void drive_out(SP &p, const SSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<4>(SL_IDLE));
            ch_bool is_req_a = ((*st) == ch_uint<4>(SL_REQ_A));
            ch_bool is_wait_d = ((*st) == ch_uint<4>(SL_WAIT_D));
            ch_bool is_wr_v = (*is_wr);

            ch_bool rd_v = ch_bool(core.rd_req_valid.impl());
            ch_bool wr_v = ch_bool(core.wr_addr_valid.impl());
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);

            (*rd_seen)->next = select(rs, ch_bool(false), rd_v & !rd_acc);
            (*wr_seen)->next = select(rs, ch_bool(false), wr_v & !wr_acc);
            (*addr_reg)->next = select(
                rs, ch_uint<AW>(0_d),
                select(rd_acc, ch_uint<AW>(core.rd_req_addr.impl()),
                       select(wr_acc, ch_uint<AW>(core.wr_addr_addr.impl()), (*addr_reg))));
            (*size_reg)->next = select(
                rs, ch_uint<3>(static_cast<uint64_t>(kLog2SW)),
                select(rd_acc, ch_uint<3>(core.rd_req_size.impl()),
                       select(wr_acc, ch_uint<3>(core.wr_addr_size.impl()), (*size_reg))));
            (*len_reg)->next = select(
                rs, ch_uint<canonical::kLenWidth>(0_d),
                select(rd_acc, ch_uint<canonical::kLenWidth>(core.rd_req_len.impl()),
                       select(wr_acc, ch_uint<canonical::kLenWidth>(core.wr_addr_len.impl()),
                              (*len_reg))));
            (*rem_reg)->next = select(
                rs, ch_uint<canonical::kLenWidth>(0_d),
                select(rd_acc, ch_uint<canonical::kLenWidth>(core.rd_req_len.impl()),
                       select(wr_acc, ch_uint<canonical::kLenWidth>(core.wr_addr_len.impl()),
                              select(is_wait_d & ch_bool(p.d_valid.impl()) &
                                     ch_bool(core.rd_beat_ready.impl()) &
                                     !is_wr_v &
                                     (ch_uint<canonical::kLenWidth>((*rem_reg)) != ch_uint<canonical::kLenWidth>(0_d)),
                                     ch_uint<canonical::kLenWidth>((*rem_reg)) - ch_uint<canonical::kLenWidth>(1_d),
                                     (*rem_reg)))));
            (*opc_reg)->next = select(
                rs, ch_uint<3>(0_d),
                select(rd_acc, ch_uint<3>(static_cast<uint64_t>(TL_OP_GET)),
                       select(wr_acc,
                              select(ch_uint<canonical::kOpcodeWidth>(core.wr_addr_opcode.impl()) ==
                                         ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutPartial),
                                     ch_uint<3>(static_cast<uint64_t>(TL_OP_PUTPARTIAL)),
                                     ch_uint<3>(static_cast<uint64_t>(TL_OP_PUTFULL))),
                              (*opc_reg))));
            (*id_reg)->next = select(
                rs, ch_uint<IDW>(0_d),
                select(rd_acc, ch_uint<IDW>(core.rd_req_id.impl()),
                       select(wr_acc, ch_uint<IDW>(core.wr_addr_id.impl()), (*id_reg))));
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(wr_acc, ch_bool(true),
                                           select(rd_acc, ch_bool(false), (*is_wr))));

            // A 通道握手
            ch_bool a_ready = ch_bool(p.a_ready.impl());
            ch_bool a_fire_wr = is_req_a & is_wr_v & ch_bool(core.wr_beat_valid.impl()) & a_ready;
            ch_bool wr_last_fire = a_fire_wr & ch_bool(core.wr_beat_last.impl());
            ch_bool rd_a_sent = is_req_a & !is_wr_v & a_ready;

            // D 通道握手（响应回 canonical）
            ch_bool d_valid = ch_bool(p.d_valid.impl());
            ch_bool d_core_ready = select(is_wr_v,
                ch_bool(core.wr_resp_ready.impl()), ch_bool(core.rd_beat_ready.impl()));
            ch_bool d_fire = is_wait_d & d_valid & d_core_ready;
            ch_bool rd_d_last = d_fire & !is_wr_v &
                                (ch_uint<canonical::kLenWidth>((*rem_reg)) ==
                                 ch_uint<canonical::kLenWidth>(0_d));
            ch_bool wr_d_done = d_fire & is_wr_v;

            ch_uint<4> nxt = (*st);
            nxt = select(rd_acc | wr_acc, ch_uint<4>(SL_REQ_A), nxt);
            nxt = select(rd_a_sent, ch_uint<4>(SL_WAIT_D), nxt);
            nxt = select(wr_last_fire, ch_uint<4>(SL_WAIT_D), nxt);
            nxt = select(rd_d_last | wr_d_done, ch_uint<4>(SL_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(SL_IDLE), nxt);

            // A 通道输出
            ch_uint<3> a_size = ch_uint<3>(static_cast<uint64_t>(kLog2SW));
            if constexpr (MULTI_BEAT) {
                a_size = len_to_size(ch_uint<canonical::kLenWidth>((*len_reg)));
            }
            ch_uint<SW> all_ones = all_ones_for<SW>(ch_uint<3>((*size_reg)));
            ch_uint<6> addr_low = ch_uint<6>(
                ch_uint<AW>((*addr_reg)) & ch_uint<AW>(static_cast<uint64_t>(SW - 1)));
            ch_uint<SW> gen_mask = ch_uint<SW>(all_ones << addr_low);

            p.a_opcode <<= ch_uint<3>((*opc_reg));
            p.a_param <<= ch_uint<3>(0_d);
            p.a_size <<= a_size;
            p.a_source <<= ch_uint<IDW>((*id_reg));
            p.a_address <<= ch_uint<AW>((*addr_reg));
            p.a_mask <<= select(is_wr_v, ch_uint<SW>(core.wr_beat_wstrb.impl()), gen_mask);
            p.a_data <<= select(is_wr_v, ch_uint<DW>(core.wr_beat_data.impl()), ch_uint<DW>(0_d));
            p.a_corrupt <<= ch_bool(false);
            p.a_valid <<= select(is_req_a & is_wr_v, ch_bool(core.wr_beat_valid.impl()),
                                 is_req_a & !is_wr_v);
            p.d_ready <<= is_wait_d & d_core_ready;
        }
    };

    static ch_bool slave_bad_rd(const SSig &s) {
        ch_bool bad = ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl()) !=
                      ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
        if constexpr (!MULTI_BEAT) {
            bad = bad | (ch_uint<canonical::kLenWidth>(s.rd_req_len.impl()) !=
                         ch_uint<canonical::kLenWidth>(0_d));
        } else {
            bad = bad | !len_is_representable(ch_uint<canonical::kLenWidth>(s.rd_req_len.impl()));
        }
        return bad;
    }
    static ch_bool slave_bad_wr(const SSig &s) {
        ch_bool bad = ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl()) !=
                      ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
        if constexpr (!MULTI_BEAT) {
            bad = bad | (ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl()) !=
                         ch_uint<canonical::kLenWidth>(0_d));
        } else {
            bad = bad | !len_is_representable(ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl()));
        }
        return bad;
    }
};

} // namespace ch::interconnect::proto

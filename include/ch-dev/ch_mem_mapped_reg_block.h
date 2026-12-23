#pragma once
// include/ch-dev/ch_mem_mapped_reg_block.h —— canonical MemMapped 片上寄存器块
//
// ADR-099 D4（片上从端设备库 · namespace `ch::ch_dev` · 协议无关 · SoC 无关）
// + `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/design.md` §5。
//
// `RegSpec` 策略类型提供寄存器表（offset / width / reset / access / 读副作用 /
// 写副作用）；组件本身**不绑定任何外设语义**。首期示例 = `ChDevBasicRegSpec`
// （四个 32-bit 可读写寄存器 · 可观测）。
//
// ── 端口方向 ───────────────────────────────────────────────────────────
//   · `up` = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`（设备作从端）
//   · `rst_n` 根级端口
//   · `rd_se_valid` / `rd_se_addr` / `rd_se_count` 读副作用观测（握手拍脉冲 + 计数）
//   · `wr_se_valid` / `wr_se_addr` / `wr_se_count` 写副作用观测（提交拍脉冲 + 计数）

#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include "ch-dev/ch_dev_common.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace ch::ch_dev {

using ch::core::bit_select;
using ch::core::bits;
using ch::core::bits_update;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

namespace canonical = ch::interconnect::canonical;

/// canonical MemMapped 寄存器块（`RegSpec` 策略驱动 · 合计单 outstanding）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, typename RegSpecT>
class ChMemMappedRegBlock : public ch::Component {
    using Spec = RegSpecT;
    using Entries = typename Spec::entries;
    static constexpr unsigned kNumRegs = std::tuple_size_v<Entries>;
    static constexpr unsigned kSizeCode = detail::ilog2(DW / 8);

    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8 && IDW >= 1,
                  "ch_dev_width_violation: AW MUST be >= 8 and IDW MUST be >= 1");
    static_assert(ch::interconnect::window_is_valid(Spec::window) &&
                      ch::interconnect::window_fits(Spec::window, AW),
                  "ch_dev_window_violation: RegSpec window MUST be valid and fit AW");

    // ── 状态编码（同 RAM slave 形态 · design.md §5.2）──────────────────
    static constexpr unsigned kIdle = 0;
    static constexpr unsigned kRd = 1;
    static constexpr unsigned kRdErr = 2;
    static constexpr unsigned kWrBeat = 3;
    static constexpr unsigned kWrResp = 4;
    static constexpr unsigned kWrErrDrain = 5;
    static constexpr unsigned kWrErrResp = 6;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
        ch_out<ch_bool> rd_se_valid{"rd_se_valid"};
        ch_out<ch_uint<AW>> rd_se_addr{"rd_se_addr"};
        ch_out<ch_uint<32>> rd_se_count{"rd_se_count"};
        ch_out<ch_bool> wr_se_valid{"wr_se_valid"};
        ch_out<ch_uint<AW>> wr_se_addr{"wr_se_addr"};
        ch_out<ch_uint<32>> wr_se_count{"wr_se_count"};
    )

    ChMemMappedRegBlock(ch::Component *parent = nullptr,
                        const std::string &name = "ch_mem_mapped_reg_block")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ══ 寄存器存储（每个 RegEntry 一个 ch_reg<ch_uint<DW>>）═══════════
        std::vector<std::unique_ptr<ch_reg<ch_uint<DW>>>> regs;
        regs.reserve(kNumRegs);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            constexpr uint64_t rv = E::reset & detail::reg_mask(E::width);
            regs.push_back(std::make_unique<ch_reg<ch_uint<DW>>>(
                ch_uint<DW>(rv), "reg" + std::to_string(I)));
        });

        // ══ 状态与锁存 ══════════════════════════════════════════════════
        ch_reg<ch_uint<3>> st{ch_uint<3>(kIdle), "st"};
        ch_reg<ch_uint<IDW>> rd_id_r{ch_uint<IDW>(0_d), "rd_id_r"};
        ch_reg<ch_uint<DW>> rd_data_r{ch_uint<DW>(0_d), "rd_data_r"};
        ch_reg<ch_uint<canonical::kLenWidth>> rd_err_rem{
            ch_uint<canonical::kLenWidth>(0_d), "rd_err_rem"};
        ch_reg<ch_uint<AW>> wr_addr_r{ch_uint<AW>(0_d), "wr_addr_r"};
        ch_reg<ch_uint<IDW>> wr_id_r{ch_uint<IDW>(0_d), "wr_id_r"};
        // 副作用观测（脉冲 + 累计计数）
        ch_reg<ch_bool> rd_se_valid_r{false, "rd_se_valid_r"};
        ch_reg<ch_uint<AW>> rd_se_addr_r{ch_uint<AW>(0_d), "rd_se_addr_r"};
        ch_reg<ch_uint<32>> rd_se_count_r{ch_uint<32>(0_d), "rd_se_count_r"};
        ch_reg<ch_bool> wr_se_valid_r{false, "wr_se_valid_r"};
        ch_reg<ch_uint<AW>> wr_se_addr_r{ch_uint<AW>(0_d), "wr_se_addr_r"};
        ch_reg<ch_uint<32>> wr_se_count_r{ch_uint<32>(0_d), "wr_se_count_r"};

        // ══ 当拍输入 ════════════════════════════════════════════════════
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<canonical::kOpcodeWidth> cur_rd_opcode =
            ch_uint<canonical::kOpcodeWidth>(io().up.rd_req_opcode.impl());
        const ch_uint<canonical::kSizeWidth> cur_rd_size =
            ch_uint<canonical::kSizeWidth>(io().up.rd_req_size.impl());
        const ch_uint<canonical::kLenWidth> cur_rd_len =
            ch_uint<canonical::kLenWidth>(io().up.rd_req_len.impl());
        const ch_uint<canonical::kBurstWidth> cur_rd_burst =
            ch_uint<canonical::kBurstWidth>(io().up.rd_req_burst.impl());
        const ch_uint<IDW> cur_rd_id = ch_uint<IDW>(io().up.rd_req_id.impl());
        const ch_bool cur_rd_valid = ch_bool(io().up.rd_req_valid.impl());

        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<canonical::kOpcodeWidth> cur_wr_opcode =
            ch_uint<canonical::kOpcodeWidth>(io().up.wr_addr_opcode.impl());
        const ch_uint<canonical::kSizeWidth> cur_wr_size =
            ch_uint<canonical::kSizeWidth>(io().up.wr_addr_size.impl());
        const ch_uint<canonical::kLenWidth> cur_wr_len =
            ch_uint<canonical::kLenWidth>(io().up.wr_addr_len.impl());
        const ch_uint<canonical::kBurstWidth> cur_wr_burst =
            ch_uint<canonical::kBurstWidth>(io().up.wr_addr_burst.impl());
        const ch_uint<IDW> cur_wr_id = ch_uint<IDW>(io().up.wr_addr_id.impl());
        const ch_bool cur_wr_valid = ch_bool(io().up.wr_addr_valid.impl());

        const ch_uint<DW> cur_wr_data = ch_uint<DW>(io().up.wr_beat_data.impl());
        const ch_uint<SW> cur_wr_wstrb = ch_uint<SW>(io().up.wr_beat_wstrb.impl());
        const ch_bool cur_wr_beat_last = ch_bool(io().up.wr_beat_last.impl());
        const ch_bool cur_wr_beat_valid = ch_bool(io().up.wr_beat_valid.impl());

        const ch_bool cur_rd_beat_ready = ch_bool(io().up.rd_beat_ready.impl());
        const ch_bool cur_wr_resp_ready = ch_bool(io().up.wr_resp_ready.impl());

        // ══ 窗口 / 对齐 ═════════════════════════════════════════════════
        constexpr uint64_t kWinBase = Spec::window.base;
        constexpr uint64_t kWinSize = Spec::window.size;
        constexpr uint64_t kWinMask = ~static_cast<uint64_t>(kWinSize - 1);
        auto in_window = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(kWinMask)) == ch_uint<AW>(kWinBase);
        };
        auto aligned = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(static_cast<uint64_t>(DW / 8 - 1))) ==
                   ch_uint<AW>(0_d);
        };

        const ch_bool rd_base_ok = in_window(cur_rd_addr) & aligned(cur_rd_addr);
        const ch_bool wr_base_ok = in_window(cur_wr_addr) & aligned(cur_wr_addr);
        const ch_uint<AW> rd_offset = cur_rd_addr - ch_uint<AW>(kWinBase);
        const ch_uint<AW> wr_offset = cur_wr_addr - ch_uint<AW>(kWinBase);

        // ══ 读请求译码（偏移 → 寄存器值 + 副作用标记）═════════════════════
        ch_bool rd_hit = ch_bool(false);
        ch_bool rd_se_match = ch_bool(false);
        ch_uint<DW> rd_mux = ch_uint<DW>(0_d);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            constexpr uint64_t mask = detail::reg_mask(E::width);
            const ch_bool hit_i = rd_base_ok & (rd_offset == ch_uint<AW>(E::offset));
            const ch_uint<DW> val_i =
                ch_uint<DW>(ch_uint<DW>(regs[I]->impl()) & ch_uint<DW>(mask));
            rd_mux = select(hit_i, val_i, rd_mux);
            rd_hit = rd_hit | hit_i;
            if constexpr (E::read_side_effect) {
                rd_se_match = rd_se_match | hit_i;
            }
        });

        // ══ 写地址译码（偏移 → 命中 + 副作用标记 · 复用锁存地址时再算一次）══
        auto wr_decode_hit = [&]() {
            ch_bool hit = ch_bool(false);
            detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
                constexpr std::size_t I = decltype(ic)::value;
                using E = std::tuple_element_t<I, Entries>;
                hit = hit | (wr_base_ok & (wr_offset == ch_uint<AW>(E::offset)));
            });
            return hit;
        };
        const ch_bool wr_hit_cur = wr_decode_hit();

        const ch_uint<AW> wr_lat_offset = wr_addr_r - ch_uint<AW>(kWinBase);
        auto wr_decode_latched = [&](ch_bool &hit, ch_bool &se_match) {
            hit = ch_bool(false);
            se_match = ch_bool(false);
            detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
                constexpr std::size_t I = decltype(ic)::value;
                using E = std::tuple_element_t<I, Entries>;
                const ch_bool hit_i = (wr_lat_offset == ch_uint<AW>(E::offset));
                hit = hit | hit_i;
                if constexpr (E::write_side_effect) {
                    se_match = se_match | hit_i;
                }
            });
        };

        // ══ 请求合法性 ══════════════════════════════════════════════════
        const ch_bool rd_legal =
            rd_base_ok & rd_hit &
            (cur_rd_opcode == ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet)) &
            (cur_rd_size == ch_uint<canonical::kSizeWidth>(kSizeCode)) &
            (cur_rd_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (cur_rd_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));
        const ch_bool wr_op_ok =
            (cur_wr_opcode ==
             ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull)) |
            (cur_wr_opcode ==
             ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutPartial));
        const ch_bool wr_legal_addr =
            wr_base_ok & wr_hit_cur & wr_op_ok &
            (cur_wr_size == ch_uint<canonical::kSizeWidth>(kSizeCode)) &
            (cur_wr_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (cur_wr_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));

        // ══ 状态解码 ════════════════════════════════════════════════════
        const ch_bool st_idle = (st == ch_uint<3>(kIdle));
        const ch_bool st_rd = (st == ch_uint<3>(kRd));
        const ch_bool st_rd_err = (st == ch_uint<3>(kRdErr));
        const ch_bool st_wr_beat = (st == ch_uint<3>(kWrBeat));
        const ch_bool st_wr_resp = (st == ch_uint<3>(kWrResp));
        const ch_bool st_wr_err_drain = (st == ch_uint<3>(kWrErrDrain));
        const ch_bool st_wr_err_resp = (st == ch_uint<3>(kWrErrResp));

        // ══ 请求接受（合计单 outstanding · 读优先）═══════════════════════
        const ch_bool active_idle = rst_n & st_idle;
        io().up.rd_req_ready <<= active_idle;
        io().up.wr_addr_ready <<= active_idle & !cur_rd_valid;
        const ch_bool rd_fire = active_idle & cur_rd_valid;
        const ch_bool wr_addr_fire = active_idle & !cur_rd_valid & cur_wr_valid;

        // ══ 读应答（1 拍 · `rd_data_r` 锁存）═════════════════════════════
        const ch_bool rd_err_last =
            (rd_err_rem == ch_uint<canonical::kLenWidth>(0_d));
        const ch_bool rd_beat_valid_out = rst_n & (st_rd | st_rd_err);
        io().up.rd_beat_valid <<= rd_beat_valid_out;
        io().up.rd_beat_data <<= select(st_rd, rd_data_r, ch_uint<DW>(0_d));
        io().up.rd_beat_resp <<=
            select(st_rd, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        io().up.rd_beat_corrupt <<= ch_bool(false);
        io().up.rd_beat_id <<= rd_id_r;
        io().up.rd_beat_last <<= select(st_rd, ch_bool(true), rd_err_last);
        const ch_bool rd_beat_fire = rd_beat_valid_out & cur_rd_beat_ready;

        // ══ 写数据拍 ════════════════════════════════════════════════════
        const ch_bool wr_beat_ready_out = rst_n & (st_wr_beat | st_wr_err_drain);
        io().up.wr_beat_ready <<= wr_beat_ready_out;
        const ch_bool wr_beat_fire = wr_beat_ready_out & cur_wr_beat_valid;
        const ch_bool wr_commit = wr_beat_fire & st_wr_beat & cur_wr_beat_last;
        const ch_bool wr_bad_last = wr_beat_fire & st_wr_beat & !cur_wr_beat_last;
        const ch_bool wr_err_drain_done =
            wr_beat_fire & st_wr_err_drain & cur_wr_beat_last;

        // 锁存地址的命中 / 副作用标记（提交拍用）
        ch_bool wr_hit_latched = ch_bool(false);
        ch_bool wr_se_latched = ch_bool(false);
        wr_decode_latched(wr_hit_latched, wr_se_latched);

        // ══ 写应答 ══════════════════════════════════════════════════════
        const ch_bool wr_resp_valid_out = rst_n & (st_wr_resp | st_wr_err_resp);
        io().up.wr_resp_valid <<= wr_resp_valid_out;
        io().up.wr_resp_resp <<=
            select(st_wr_resp, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        io().up.wr_resp_corrupt <<= ch_bool(false);
        io().up.wr_resp_id <<= wr_id_r;
        const ch_bool wr_resp_fire = wr_resp_valid_out & cur_wr_resp_ready;

        // ══ 寄存器写更新（提交拍 · 访问属性 / 保留位 / 字节道）═════════════
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            constexpr uint64_t mask = detail::reg_mask(E::width);
            const ch_bool hit_i =
                wr_commit & (wr_lat_offset == ch_uint<AW>(E::offset));
            const ch_uint<DW> cur_val = ch_uint<DW>(regs[I]->impl());
            ch_uint<DW> new_val = cur_val;
            if constexpr (E::access == RegAccess::RW) {
                ch_uint<DW> merged = cur_val;
                detail::for_each_index(std::make_index_sequence<4>{},
                                       [&](auto bc) {
                    constexpr unsigned B = decltype(bc)::value;
                    const ch_bool lane =
                        bit_select(cur_wr_wstrb, B) != ch_uint<1>(0_d);
                    const ch_uint<8> byte = ch_uint<8>(bits<8>(cur_wr_data, B * 8));
                    merged = select(lane,
                                    ch_uint<DW>(bits_update<8>(merged, byte, B * 8)),
                                    merged);
                });
                new_val = ch_uint<DW>(merged & ch_uint<DW>(mask));
            } else if constexpr (E::access == RegAccess::W1C) {
                ch_uint<DW> wmask = ch_uint<DW>(0_d);
                detail::for_each_index(std::make_index_sequence<4>{},
                                       [&](auto bc) {
                    constexpr unsigned B = decltype(bc)::value;
                    const ch_bool lane =
                        bit_select(cur_wr_wstrb, B) != ch_uint<1>(0_d);
                    wmask = select(lane,
                                   ch_uint<DW>(wmask |
                                               ch_uint<DW>(0xFFu << (B * 8))),
                                   wmask);
                });
                const ch_uint<DW> clear =
                    ch_uint<DW>(cur_wr_data & wmask & ch_uint<DW>(mask));
                new_val = select(hit_i, ch_uint<DW>(cur_val & ~clear), cur_val);
            } else { // RO：写不改值
                new_val = cur_val;
            }
            const ch_uint<DW> reset_val =
                ch_uint<DW>(E::reset & detail::reg_mask(E::width));
            (*regs[I])->next = select(!rst_n, reset_val,
                                      select(hit_i, new_val, cur_val));
        });

        // ══ 副作用观测（读 = 握手拍 · 写 = 提交拍 · wstrb==0 的写不触发）═══
        const ch_bool rd_se_fire = rd_fire & rd_legal & rd_se_match;
        const ch_bool wr_se_fire =
            wr_commit & wr_hit_latched & wr_se_latched &
            (cur_wr_wstrb != ch_uint<SW>(0_d));

        rd_se_valid_r->next = select(!rst_n, ch_bool(false), rd_se_fire);
        rd_se_addr_r->next = select(!rst_n, ch_uint<AW>(0_d),
                                    select(rd_se_fire, cur_rd_addr, rd_se_addr_r));
        rd_se_count_r->next =
            select(!rst_n, ch_uint<32>(0_d),
                   select(rd_se_fire, ch_uint<32>(rd_se_count_r + ch_uint<32>(1_d)),
                          rd_se_count_r));
        wr_se_valid_r->next = select(!rst_n, ch_bool(false), wr_se_fire);
        wr_se_addr_r->next =
            select(!rst_n, ch_uint<AW>(0_d),
                   select(wr_se_fire, wr_addr_r, wr_se_addr_r));
        wr_se_count_r->next =
            select(!rst_n, ch_uint<32>(0_d),
                   select(wr_se_fire, ch_uint<32>(wr_se_count_r + ch_uint<1>(1_d)),
                          wr_se_count_r));

        io().rd_se_valid <<= rd_se_valid_r;
        io().rd_se_addr <<= rd_se_addr_r;
        io().rd_se_count <<= rd_se_count_r;
        io().wr_se_valid <<= wr_se_valid_r;
        io().wr_se_addr <<= wr_se_addr_r;
        io().wr_se_count <<= wr_se_count_r;

        // ══ 锁存更新 ════════════════════════════════════════════════════
        rd_id_r->next = select(!rst_n, ch_uint<IDW>(0_d),
                               select(rd_fire, cur_rd_id, rd_id_r));
        rd_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(rd_fire & rd_legal, rd_mux, rd_data_r));
        rd_err_rem->next =
            select(!rst_n, ch_uint<canonical::kLenWidth>(0_d),
                   select(rd_fire, cur_rd_len,
                          select(st_rd_err & rd_beat_fire & !rd_err_last,
                                 ch_uint<canonical::kLenWidth>(
                                     rd_err_rem - ch_uint<1>(1_d)),
                                 rd_err_rem)));
        wr_addr_r->next = select(!rst_n, ch_uint<AW>(0_d),
                                 select(wr_addr_fire, cur_wr_addr, wr_addr_r));
        wr_id_r->next = select(!rst_n, ch_uint<IDW>(0_d),
                               select(wr_addr_fire, cur_wr_id, wr_id_r));

        // ══ 状态推进 ════════════════════════════════════════════════════
        ch_uint<3> st_next = st;
        st_next = select(rd_fire & rd_legal, ch_uint<3>(kRd), st_next);
        st_next = select(rd_fire & !rd_legal, ch_uint<3>(kRdErr), st_next);
        st_next = select(st_rd & rd_beat_fire, ch_uint<3>(kIdle), st_next);
        st_next = select(st_rd_err & rd_beat_fire & rd_err_last,
                         ch_uint<3>(kIdle), st_next);
        st_next = select(wr_addr_fire & wr_legal_addr, ch_uint<3>(kWrBeat), st_next);
        st_next = select(wr_addr_fire & !wr_legal_addr, ch_uint<3>(kWrErrDrain),
                         st_next);
        st_next = select(wr_commit, ch_uint<3>(kWrResp), st_next);
        st_next = select(wr_bad_last, ch_uint<3>(kWrErrDrain), st_next);
        st_next = select(wr_err_drain_done, ch_uint<3>(kWrErrResp), st_next);
        st_next = select(st_wr_resp & wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st_next = select(st_wr_err_resp & wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st->next = select(!rst_n, ch_uint<3>(kIdle), st_next);
    }
};

} // namespace ch::ch_dev

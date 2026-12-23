#pragma once
// include/ch-dev/ch_mem_mapped_ram_slave.h —— canonical MemMapped 片上 RAM 从端
//
// ADR-099 D4（片上从端设备库 · namespace `ch::ch_dev` · 协议无关 · SoC 无关）
// + `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/design.md` §3/§4。
//
// ── 端口方向（canonical 从端侧 = MemMappedMasterPorts）──────────────────
//   · `up`   = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` —— 设备作**从端**
//     （收读/写请求 · 发读/写应答）；`rst_n` 为根级端口（不入 Ports 结构体）。
//   · `direct_we` / `direct_addr` / `direct_data` —— 直接写口（绝对字节地址 ·
//     MUST 4B 对齐 · 单拍脉冲 · 不受 `rst_n` 影响 · 不产生 `wr_obs_*`）。
//   · `wr_obs_valid` / `wr_obs_addr` / `wr_obs_data` —— 总线写提交观测（单拍脉冲 ·
//     绝对字节地址；仅「已接受且已提交」的合法总线写产生）。
//
// ── 依赖方向（ADR-099 D4）──────────────────────────────────────────────
//   只依赖 `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
//   `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
//
// ── 存储模型（design.md §3）────────────────────────────────────────────
//   4 字节银行（4 × `ch_mem<ch_uint<8>, Words>` · bank i = 每字第 i 字节 · 小端）+
//   并行 `sread` ⇒ 读 1 拍；写按 `wstrb[i]` 选银行 ⇒ 无 RMW · 邻字节天然保持。

#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/mem.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include "ch-dev/ch_dev_common.h"

#include <cstdint>
#include <string>

namespace ch::ch_dev {

using ch::core::bit_select;
using ch::core::bits;
using ch::core::bits_update;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_mem;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

namespace canonical = ch::interconnect::canonical;

/// canonical MemMapped 片上 RAM 从端（4 字节银行 · 无 RMW · 合计单 outstanding）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, unsigned Words,
          uint64_t WindowBase, unsigned WindowSize>
class ChMemMappedRamSlave : public ch::Component {
    // ── 编译期守卫（固定 token）────────────────────────────────────────
    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8 && IDW >= 1,
                  "ch_dev_width_violation: AW MUST be >= 8 and IDW MUST be >= 1");
    static_assert(detail::window_ok(WindowBase, WindowSize, AW),
                  "ch_dev_window_violation: WindowBase MUST be aligned to WindowSize, "
                  "WindowSize MUST be a power of two, and WindowBase+WindowSize MUST fit AW");
    static_assert(Words * (DW / 8) == WindowSize,
                  "ch_dev_capacity_violation: Words * (DW/8) MUST equal WindowSize");

    static constexpr unsigned WORD_BITS = (Words > 1) ? detail::ilog2(Words) : 1;
    static constexpr unsigned kSizeCode = detail::ilog2(DW / 8);

    static_assert(ch_mem<ch_uint<8>, Words>::addr_width == WORD_BITS,
                  "ch_dev_capacity_violation: ch_mem address width MUST equal log2(Words)");
    static_assert(WORD_BITS >= 1, "ch_dev_capacity_violation: Words MUST be >= 1");

    // ── 状态编码（3 bit · design.md §4）───────────────────────────────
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
        // canonical 从端侧接口（设备作从端）
        canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
        // 直接写口（绝对字节地址 · 4B 对齐 · 单拍脉冲 · 不受 rst_n 影响）
        ch_in<ch_bool> direct_we{"direct_we"};
        ch_in<ch_uint<AW>> direct_addr{"direct_addr"};
        ch_in<ch_uint<DW>> direct_data{"direct_data"};
        // 写观测口（总线写提交拍脉冲 · 绝对字节地址 · direct 写不产生）
        ch_out<ch_bool> wr_obs_valid{"wr_obs_valid"};
        ch_out<ch_uint<AW>> wr_obs_addr{"wr_obs_addr"};
        ch_out<ch_uint<DW>> wr_obs_data{"wr_obs_data"};
    )

    ChMemMappedRamSlave(ch::Component *parent = nullptr,
                        const std::string &name = "ch_mem_mapped_ram_slave")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ══ 存储模型：4 字节银行（design.md §3）═════════════════════════
        ch_mem<ch_uint<8>, Words> bank0{"bank0"};
        ch_mem<ch_uint<8>, Words> bank1{"bank1"};
        ch_mem<ch_uint<8>, Words> bank2{"bank2"};
        ch_mem<ch_uint<8>, Words> bank3{"bank3"};

        // ══ 状态与锁存 ══════════════════════════════════════════════════
        ch_reg<ch_uint<3>> st{ch_uint<3>(kIdle), "st"};
        ch_reg<ch_uint<IDW>> rd_id_r{ch_uint<IDW>(0_d), "rd_id_r"};
        ch_reg<ch_uint<WORD_BITS>> rd_word_r{ch_uint<WORD_BITS>(0_d), "rd_word_r"};
        ch_reg<ch_uint<canonical::kLenWidth>> rd_err_rem{
            ch_uint<canonical::kLenWidth>(0_d), "rd_err_rem"};
        ch_reg<ch_uint<AW>> wr_addr_r{ch_uint<AW>(0_d), "wr_addr_r"};
        ch_reg<ch_uint<IDW>> wr_id_r{ch_uint<IDW>(0_d), "wr_id_r"};
        ch_reg<ch_uint<WORD_BITS>> wr_word_r{ch_uint<WORD_BITS>(0_d), "wr_word_r"};
        // 写观测寄存脉冲（提交拍沿上置位 · 次拍清零）
        ch_reg<ch_bool> wr_obs_valid_r{false, "wr_obs_valid_r"};
        ch_reg<ch_uint<AW>> wr_obs_addr_r{ch_uint<AW>(0_d), "wr_obs_addr_r"};
        ch_reg<ch_uint<DW>> wr_obs_data_r{ch_uint<DW>(0_d), "wr_obs_data_r"};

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

        const ch_bool direct_we = ch_bool(io().direct_we.impl());
        const ch_uint<AW> direct_addr = ch_uint<AW>(io().direct_addr.impl());
        const ch_uint<DW> direct_data = ch_uint<DW>(io().direct_data.impl());

        // ══ 窗口 / 对齐 / 字索引 ════════════════════════════════════════
        constexpr uint64_t kWinMask = ~static_cast<uint64_t>(WindowSize - 1);
        auto in_window = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(kWinMask)) == ch_uint<AW>(WindowBase);
        };
        auto aligned = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(static_cast<uint64_t>(DW / 8 - 1))) ==
                   ch_uint<AW>(0_d);
        };
        auto word_of = [&](const ch_uint<AW> &a) -> ch_uint<WORD_BITS> {
            if constexpr (Words > 1) {
                return ch_uint<WORD_BITS>(bits<WORD_BITS>(a, 2));
            } else {
                (void)a;
                return ch_uint<WORD_BITS>(0_d);
            }
        };

        const ch_bool rd_in_window = in_window(cur_rd_addr);
        const ch_bool rd_aligned = aligned(cur_rd_addr);
        const ch_bool wr_in_window = in_window(cur_wr_addr);
        const ch_bool wr_aligned = aligned(cur_wr_addr);
        const ch_bool direct_in_window = in_window(direct_addr);
        const ch_bool direct_aligned = aligned(direct_addr);

        // ══ 状态解码 ════════════════════════════════════════════════════
        const ch_bool st_idle = (st == ch_uint<3>(kIdle));
        const ch_bool st_rd = (st == ch_uint<3>(kRd));
        const ch_bool st_rd_err = (st == ch_uint<3>(kRdErr));
        const ch_bool st_wr_beat = (st == ch_uint<3>(kWrBeat));
        const ch_bool st_wr_resp = (st == ch_uint<3>(kWrResp));
        const ch_bool st_wr_err_drain = (st == ch_uint<3>(kWrErrDrain));
        const ch_bool st_wr_err_resp = (st == ch_uint<3>(kWrErrResp));

        // ══ 请求合法性（design.md §4）═══════════════════════════════════
        const ch_bool rd_legal =
            rd_in_window & rd_aligned &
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
            wr_in_window & wr_aligned & wr_op_ok &
            (cur_wr_size == ch_uint<canonical::kSizeWidth>(kSizeCode)) &
            (cur_wr_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (cur_wr_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));

        // ══ 请求接受（合计单 outstanding · 读优先）═══════════════════════
        const ch_bool active_idle = rst_n & st_idle;
        io().up.rd_req_ready <<= active_idle;
        io().up.wr_addr_ready <<= active_idle & !cur_rd_valid;
        const ch_bool rd_fire = active_idle & cur_rd_valid;
        const ch_bool wr_addr_fire = active_idle & !cur_rd_valid & cur_wr_valid;

        // ══ 读路径：4 银行并行 sread（读 1 拍）═══════════════════════════
        // 接受拍用当前请求字索引（state=idle）⇒ 沿上捕获；应答拍用锁存索引。
        const ch_uint<WORD_BITS> rd_lookup_idx =
            select(st_idle, word_of(cur_rd_addr), rd_word_r);
        const ch_uint<8> b0 = ch_uint<8>(bank0.sread(rd_lookup_idx).impl());
        const ch_uint<8> b1 = ch_uint<8>(bank1.sread(rd_lookup_idx).impl());
        const ch_uint<8> b2 = ch_uint<8>(bank2.sread(rd_lookup_idx).impl());
        const ch_uint<8> b3 = ch_uint<8>(bank3.sread(rd_lookup_idx).impl());
        ch_uint<DW> rd_word = ch_uint<DW>(0_d);
        rd_word = ch_uint<DW>(bits_update<8>(rd_word, b0, 0));
        rd_word = ch_uint<DW>(bits_update<8>(rd_word, b1, 8));
        rd_word = ch_uint<DW>(bits_update<8>(rd_word, b2, 16));
        rd_word = ch_uint<DW>(bits_update<8>(rd_word, b3, 24));

        const ch_bool rd_err_last =
            (rd_err_rem == ch_uint<canonical::kLenWidth>(0_d));
        const ch_bool rd_beat_valid_out = rst_n & (st_rd | st_rd_err);
        io().up.rd_beat_valid <<= rd_beat_valid_out;
        io().up.rd_beat_data <<=
            select(st_rd, rd_word, ch_uint<DW>(0_d));
        io().up.rd_beat_resp <<=
            select(st_rd, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        io().up.rd_beat_corrupt <<= ch_bool(false);
        io().up.rd_beat_id <<= rd_id_r;
        io().up.rd_beat_last <<=
            select(st_rd, ch_bool(true), rd_err_last);
        const ch_bool rd_beat_fire = rd_beat_valid_out & cur_rd_beat_ready;

        // ══ 写数据拍：合法提交 / 非法排空 ════════════════════════════════
        const ch_bool wr_beat_ready_out = rst_n & (st_wr_beat | st_wr_err_drain);
        io().up.wr_beat_ready <<= wr_beat_ready_out;
        const ch_bool wr_beat_fire = wr_beat_ready_out & cur_wr_beat_valid;
        const ch_bool wr_commit = wr_beat_fire & st_wr_beat & cur_wr_beat_last;
        const ch_bool wr_bad_last = wr_beat_fire & st_wr_beat & !cur_wr_beat_last;
        const ch_bool wr_err_drain_done =
            wr_beat_fire & st_wr_err_drain & cur_wr_beat_last;

        // ══ 写请求应答（保持型）═════════════════════════════════════════
        const ch_bool wr_resp_valid_out = rst_n & (st_wr_resp | st_wr_err_resp);
        io().up.wr_resp_valid <<= wr_resp_valid_out;
        io().up.wr_resp_resp <<=
            select(st_wr_resp, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        io().up.wr_resp_corrupt <<= ch_bool(false);
        io().up.wr_resp_id <<= wr_id_r;
        const ch_bool wr_resp_fire = wr_resp_valid_out & cur_wr_resp_ready;

        // ══ 直接写口（不受 rst_n 影响 · 不产生 wr_obs）══════════════════
        const ch_bool direct_fire = direct_we & direct_in_window & direct_aligned;
        const ch_uint<WORD_BITS> direct_word = word_of(direct_addr);
        const ch_uint<WORD_BITS> wr_word = wr_word_r;

        // 4 银行写口（direct 写优先；同拍同址并发 = 未定义 · 调用方 MUST NOT 依赖）
        const ch_bool lane0 = bit_select<0>(cur_wr_wstrb) != ch_uint<1>(0_d);
        const ch_bool lane1 = bit_select<1>(cur_wr_wstrb) != ch_uint<1>(0_d);
        const ch_bool lane2 = bit_select<2>(cur_wr_wstrb) != ch_uint<1>(0_d);
        const ch_bool lane3 = bit_select<3>(cur_wr_wstrb) != ch_uint<1>(0_d);

        const ch_uint<WORD_BITS> wr_bank_addr =
            select(direct_fire, direct_word, wr_word);
        const ch_uint<8> bus_b0 = ch_uint<8>(bits<8>(cur_wr_data, 0));
        const ch_uint<8> bus_b1 = ch_uint<8>(bits<8>(cur_wr_data, 8));
        const ch_uint<8> bus_b2 = ch_uint<8>(bits<8>(cur_wr_data, 16));
        const ch_uint<8> bus_b3 = ch_uint<8>(bits<8>(cur_wr_data, 24));
        const ch_uint<8> dir_b0 = ch_uint<8>(bits<8>(direct_data, 0));
        const ch_uint<8> dir_b1 = ch_uint<8>(bits<8>(direct_data, 8));
        const ch_uint<8> dir_b2 = ch_uint<8>(bits<8>(direct_data, 16));
        const ch_uint<8> dir_b3 = ch_uint<8>(bits<8>(direct_data, 24));
        bank0.write(wr_bank_addr, select(direct_fire, dir_b0, bus_b0),
                    (wr_commit & lane0) | direct_fire);
        bank1.write(wr_bank_addr, select(direct_fire, dir_b1, bus_b1),
                    (wr_commit & lane1) | direct_fire);
        bank2.write(wr_bank_addr, select(direct_fire, dir_b2, bus_b2),
                    (wr_commit & lane2) | direct_fire);
        bank3.write(wr_bank_addr, select(direct_fire, dir_b3, bus_b3),
                    (wr_commit & lane3) | direct_fire);

        // ══ 写观测（提交拍寄存单拍脉冲 · 仅合法已提交总线写）═════════════
        wr_obs_valid_r->next = select(!rst_n, ch_bool(false), wr_commit);
        wr_obs_addr_r->next =
            select(!rst_n, ch_uint<AW>(0_d),
                   select(wr_commit, wr_addr_r, wr_obs_addr_r));
        wr_obs_data_r->next =
            select(!rst_n, ch_uint<DW>(0_d),
                   select(wr_commit, cur_wr_data, wr_obs_data_r));
        io().wr_obs_valid <<= wr_obs_valid_r;
        io().wr_obs_addr <<= wr_obs_addr_r;
        io().wr_obs_data <<= wr_obs_data_r;

        // ══ 锁存更新 ════════════════════════════════════════════════════
        rd_id_r->next = select(!rst_n, ch_uint<IDW>(0_d),
                               select(rd_fire, cur_rd_id, rd_id_r));
        rd_word_r->next =
            select(!rst_n, ch_uint<WORD_BITS>(0_d),
                   select(rd_fire, word_of(cur_rd_addr), rd_word_r));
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
        wr_word_r->next =
            select(!rst_n, ch_uint<WORD_BITS>(0_d),
                   select(wr_addr_fire, word_of(cur_wr_addr), wr_word_r));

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

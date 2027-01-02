#pragma once
// include/ch-dev/peripherals/ch_uart.h —— UART 外设 IP（ADR-106 D1/D3）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口；8N1 真实串行收发引擎。
// 端口面（封闭清单）：`up` + 根级 `rst_n` + `uart_tx` / `uart_rx` / `irq`。
// 寄存器语义表见 change design.md S-2。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 TX_DATA  RW 32（低 8 位有效；写触发：wstrb[0] & !tx_busy ⇒ 发合并后低字节）
//   0x04 RX_DATA  RO 32（高 24 恒 0；读清 rx_valid 在 rd_accept 拍）
//   0x08 STATUS   RO 32（bit0 TX_EMPTY · bit1 RX_VALID · bit2 RX_FRAME_ERROR）
//   0x0C CTRL     RW 32（保留，不参与门控）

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
#include "ch-dev/ch_dev_slave_core.h"

#include <string>

namespace ch::ch_dev {

using ch::core::ch_in;
using ch::core::ch_out;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, unsigned UART_BIT_PERIOD = 16>
class ChUart : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    static constexpr unsigned kMaxRegOffset = 0x0C;
    static constexpr unsigned kBitPeriod = (UART_BIT_PERIOD < 2) ? 2 : UART_BIT_PERIOD;
    static constexpr ch::interconnect::WindowDesc window{WindowBase, WindowSize};

    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8 && IDW >= 1,
                  "ch_dev_width_violation: AW MUST be >= 8 and IDW MUST be >= 1");
    static_assert(ch::interconnect::window_is_valid(window) &&
                      ch::interconnect::window_fits(window, AW),
                  "ch_dev_window_violation: window MUST be valid and fit AW");
    static_assert(kMaxRegOffset + 4 <= WindowSize,
                  "ch_dev_reg_window_violation: register table MUST fit WindowSize");

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         ch_out<ch_bool> uart_tx{"uart_tx"};
         ch_in<ch_bool> uart_rx{"uart_rx"};
         ch_out<ch_bool> irq{"irq"};)

    ChUart(ch::Component *parent = nullptr, const std::string &name = "ch_uart")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        // ── 寄存器 ──────────────────────────────────────────────────────────
        ch_reg<ch_uint<DW>> tx_data_r{ch_uint<DW>(0_d), "tx_data"};
        ch_reg<ch_uint<DW>> rx_data_r{ch_uint<DW>(0_d), "rx_data"};
        ch_reg<ch_uint<DW>> status_r{ch_uint<DW>(0_d), "status"};
        ch_reg<ch_uint<DW>> ctrl_r{ch_uint<DW>(0_d), "ctrl"};
        // 串行状态
        ch_reg<ch_bool> rx_valid{ch_bool(false), "rx_valid"};
        ch_reg<ch_bool> rx_frame_err{ch_bool(false), "rx_frame_err"};
        // TX 引擎
        ch_reg<ch_uint<8>> tx_sr{ch_uint<8>(0_d), "tx_sr"};
        ch_reg<ch_uint<4>> tx_phase{ch_uint<4>(0_d), "tx_phase"};
        ch_reg<ch_uint<16>> tx_div{ch_uint<16>(0_d), "tx_div"};
        ch_reg<ch_bool> tx_busy{ch_bool(false), "tx_busy"};
        // RX 引擎
        ch_reg<ch_uint<4>> rx_state{ch_uint<4>(0_d), "rx_state"};
        ch_reg<ch_uint<16>> rx_div{ch_uint<16>(0_d), "rx_div"};
        ch_reg<ch_uint<4>> rx_bits{ch_uint<4>(0_d), "rx_bits"};
        ch_reg<ch_uint<8>> rx_sr{ch_uint<8>(0_d), "rx_sr"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(tx_data_r.impl()), rd_data);
        rd_data = select(rd_sel(0x04), ch_uint<DW>(rx_data_r.impl()), rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(status_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), ch_uint<DW>(ctrl_r.impl()), rd_data);
        const ch_bool rd_hit =
            rd_sel(0x00) | rd_sel(0x04) | rd_sel(0x08) | rd_sel(0x0C);
        const ch_bool wr_hit =
            wr_sel(0x00) | wr_sel(0x04) | wr_sel(0x08) | wr_sel(0x0C);

        typename CoreT::In in = make_core_in<AW, IDW, DW, SW, WindowBase, WindowSize>(
            io().up, rst_n, rd_hit, wr_hit, rd_data);
        const typename CoreT::Out out = core.step(in);
        drive_up_from_core<AW, IDW, DW, SW, WindowBase, WindowSize>(io().up, out);

        const ch_bool wc = out.wr_commit;
        const ch_uint<AW> wo = out.wr_offset_latched;

        // ── TX_DATA / CTRL 写（RW 字节道合并）─────────────────────────────
        const ch_uint<DW> tx_cur = ch_uint<DW>(tx_data_r.impl());
        const ch_uint<DW> tx_nv = merge_bytes<DW>(tx_cur, out.wr_data_raw, out.wr_byte_mask);
        const ch_bool wr_tx = wc & (wo == ch_uint<AW>(0x00));
        tx_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(wr_tx, tx_nv, tx_cur));

        const ch_uint<DW> ctrl_cur = ch_uint<DW>(ctrl_r.impl());
        const ch_uint<DW> ctrl_nv =
            merge_bytes<DW>(ctrl_cur, out.wr_data_raw, out.wr_byte_mask);
        ctrl_r->next = select(!rst_n, ch_uint<DW>(0_d),
                              select(wc & (wo == ch_uint<AW>(0x0C)), ctrl_nv, ctrl_cur));

        // ── TX 引擎（8N1 · bit 周期 = kBitPeriod）────────────────────────
        const ch_bool strb0 = bit_select(out.wr_wstrb, 0) != ch_uint<1>(0_d);
        const ch_bool tx_start = wr_tx & strb0 & !tx_busy;
        const ch_uint<8> tx_data_byte = ch_uint<8>(tx_nv);

        const ch_bool tx_tick = tx_div == ch_uint<16>(kBitPeriod - 1);
        const ch_bool tx_advance = select(tx_busy, tx_tick, ch_bool(false));
        const ch_bool tx_in_data =
            (tx_phase >= ch_uint<4>(1_d)) & (tx_phase <= ch_uint<4>(8_d));
        const ch_bool tx_data_bit = bits<0, 0>(tx_sr) != ch_uint<1>(0_d);
        const ch_bool tx_out_bit =
            select(tx_phase == ch_uint<4>(0_d), ch_bool(false),
                   select(tx_in_data, tx_data_bit, ch_bool(true)));
        io().uart_tx <<= select(tx_busy, tx_out_bit, ch_bool(true));

        tx_sr->next =
            select(!rst_n, ch_uint<8>(0_d),
                   select(tx_start, tx_data_byte,
                          select(select(tx_in_data, tx_tick, ch_bool(false)),
                                 ch_uint<8>(tx_sr >> ch_uint<8>(1_d)), tx_sr)));

        const ch_uint<4> tx_phase_next =
            select(tx_advance, ch_uint<4>(tx_phase + ch_uint<4>(1_d)), tx_phase);
        const ch_bool tx_finish =
            select(tx_advance, tx_phase_next == ch_uint<4>(10_d), ch_bool(false));
        tx_phase->next = select(!rst_n, ch_uint<4>(0_d),
                                select(tx_start, ch_uint<4>(0_d), tx_phase_next));
        tx_div->next = select(!rst_n, ch_uint<16>(0_d),
                              select(tx_start, ch_uint<16>(0_d),
                                     select(tx_busy,
                                            select(tx_tick, ch_uint<16>(0_d),
                                                   ch_uint<16>(tx_div + ch_uint<16>(1_d))),
                                            tx_div)));
        tx_busy->next = select(!rst_n, ch_bool(false),
                               select(tx_start, ch_bool(true),
                                      select(tx_finish, ch_bool(false), tx_busy)));

        const ch_bool tx_empty = select(tx_busy, ch_bool(false), ch_bool(true));

        // ── RX 引擎 ────────────────────────────────────────────────────────
        const ch_bool rx_in = ch_bool(io().uart_rx.impl());
        const ch_bool rx_is_idle = rx_state == ch_uint<4>(0_d);
        const ch_bool rx_is_start = rx_state == ch_uint<4>(1_d);
        const ch_bool rx_is_data = rx_state == ch_uint<4>(2_d);
        const ch_bool rx_is_stop = rx_state == ch_uint<4>(3_d);

        const ch_bool rx_detect = select(rx_is_idle, !rx_in, ch_bool(false));
        const ch_bool rx_start_sample =
            select(rx_is_start,
                   rx_div == ch_uint<16>(kBitPeriod + kBitPeriod / 2),
                   ch_bool(false));
        const ch_bool rx_data_sample =
            select(rx_is_data, rx_div == ch_uint<16>(kBitPeriod - 1), ch_bool(false));
        const ch_bool rx_stop_sample =
            select(rx_is_stop, rx_div == ch_uint<16>(kBitPeriod - 1), ch_bool(false));

        const ch_uint<8> rx_sampled = select(rx_in, ch_uint<8>(128_d), ch_uint<8>(0_d));
        const ch_uint<8> rx_sr_next =
            ch_uint<8>((rx_sr >> ch_uint<8>(1_d)) | rx_sampled);
        const ch_uint<4> rx_bits_next =
            select(rx_data_sample, ch_uint<4>(rx_bits + ch_uint<4>(1_d)), rx_bits);
        const ch_bool rx_data_done =
            select(rx_is_data, rx_bits_next == ch_uint<4>(8_d), ch_bool(false));
        const ch_bool rx_frame_ok =
            select(rx_stop_sample, rx_in, ch_bool(false));
        const ch_bool rx_frame_bad =
            select(rx_stop_sample, !rx_in, ch_bool(false));

        rx_sr->next =
            select(!rst_n, ch_uint<8>(0_d),
                   select(rx_start_sample | rx_data_sample, rx_sr_next, rx_sr));
        rx_bits->next = select(!rst_n, ch_uint<4>(0_d),
                               select(rx_start_sample, ch_uint<4>(1_d), rx_bits_next));

        const ch_uint<4> rx_next_state =
            select(rx_is_idle,
                   select(rx_detect, ch_uint<4>(1_d), ch_uint<4>(0_d)),
                   select(rx_is_start,
                          select(rx_start_sample, ch_uint<4>(2_d), ch_uint<4>(1_d)),
                          select(rx_is_data,
                                 select(rx_data_done, ch_uint<4>(3_d), ch_uint<4>(2_d)),
                                 select(rx_is_stop,
                                        select(rx_stop_sample, ch_uint<4>(0_d),
                                               ch_uint<4>(3_d)),
                                        ch_uint<4>(0_d)))));
        rx_state->next = select(!rst_n, ch_uint<4>(0_d), rx_next_state);
        rx_div->next =
            select(!rst_n, ch_uint<16>(0_d),
                   select(rx_detect, ch_uint<16>(0_d),
                          select(rx_is_idle, rx_div,
                                 select(rx_start_sample | rx_data_sample | rx_stop_sample,
                                        ch_uint<16>(0_d),
                                        ch_uint<16>(rx_div + ch_uint<16>(1_d))))));

        // ── RX_DATA / rx_valid / rx_frame_err ─────────────────────────────
        rx_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(rx_frame_ok, ch_uint<DW>(rx_sr), rx_data_r));
        const ch_bool rx_read = out.rd_accept & (out.rd_accept_offset == ch_uint<AW>(0x04));
        rx_valid->next = select(!rst_n, ch_bool(false),
                                select(rx_frame_ok, ch_bool(true),
                                       select(rx_read, ch_bool(false), rx_valid)));
        rx_frame_err->next = select(!rst_n, ch_bool(false),
                                    select(rx_frame_bad, ch_bool(true), rx_frame_err));

        // ── STATUS（组合位 → 寄存视图 · 与旧行为一致的寄存更新）───────────
        const ch_uint<DW> status_mask = ch_uint<DW>(~static_cast<uint32_t>(7));
        const ch_uint<DW> tx_empty_bit =
            select(tx_empty, ch_uint<DW>(1_d), ch_uint<DW>(0_d));
        const ch_uint<DW> rx_valid_bit =
            select(rx_valid, ch_uint<DW>(2_d), ch_uint<DW>(0_d));
        const ch_uint<DW> rx_err_bit =
            select(rx_frame_err, ch_uint<DW>(4_d), ch_uint<DW>(0_d));
        status_r->next =
            select(!rst_n, ch_uint<DW>(0_d),
                   ch_uint<DW>((ch_uint<DW>(status_r.impl()) & status_mask) |
                               tx_empty_bit | rx_valid_bit | rx_err_bit));

        io().irq <<= rst_n & ch_bool(rx_valid.impl());
    }
};

} // namespace ch::ch_dev

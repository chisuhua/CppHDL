#pragma once
// include/ch-dev/peripherals/ch_spi.h —— SPI 外设 IP（ADR-106 D1/D3 · Mode 0）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口。
// 端口面（封闭清单）：`up` + 根级 `rst_n` + `spi_mosi` / `spi_miso` /
// `spi_sclk` / `spi_cs` / `irq`。寄存器语义表见 change design.md S-6。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 TX_DATA  RW 32（移位装载源 = 本寄存器低 DATA_WIDTH 位）
//   0x04 RX_DATA  RO 32（高 32-DATA_WIDTH 位 0；读不清 rx_valid）
//   0x08 STATUS   RO 32（bit0 BUSY · bit1 TX_EMPTY · bit2 RX_FULL · bit3 RX_OVERRUN）
//   0x0C CTRL     RW 32（ENABLE/INT_EN 存储；START/CLR_RX 写触发事件位读回 0）
//   0x10 BAUD     RW `BAUD_WIDTH`（默认 16）复位 100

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
          uint64_t WindowBase, uint64_t WindowSize, unsigned DATA_WIDTH = 8,
          unsigned BAUD_WIDTH = 16>
class ChSpi : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    static constexpr unsigned kMaxRegOffset = 0x10;
    static constexpr unsigned kCounterWidth = (DATA_WIDTH <= 8) ? 3 : 5;
    static constexpr unsigned kMaxCount = DATA_WIDTH - 1;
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
    static_assert(DATA_WIDTH == 8 || DATA_WIDTH == 32,
                  "ch_dev_spi_width_violation: DATA_WIDTH MUST be 8 or 32");

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         ch_out<ch_bool> spi_mosi{"spi_mosi"};
         ch_in<ch_bool> spi_miso{"spi_miso"};
         ch_out<ch_bool> spi_sclk{"spi_sclk"};
         ch_out<ch_bool> spi_cs{"spi_cs"};
         ch_out<ch_bool> irq{"irq"};)

    ChSpi(ch::Component *parent = nullptr, const std::string &name = "ch_spi")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        ch_reg<ch_uint<DW>> tx_data_r{ch_uint<DW>(0_d), "tx_data"};
        ch_reg<ch_uint<DW>> rx_data_r{ch_uint<DW>(0_d), "rx_data"};
        ch_reg<ch_uint<DW>> status_r{ch_uint<DW>(0_d), "status"};
        ch_reg<ch_uint<DW>> ctrl_r{ch_uint<DW>(0_d), "ctrl"};
        ch_reg<ch_uint<BAUD_WIDTH>> baud_r{ch_uint<BAUD_WIDTH>(100_d), "baud"};

        ch_reg<ch_uint<2>> spi_state{ch_uint<2>(0_d), "spi_state"};
        ch_reg<ch_uint<DATA_WIDTH>> shift_reg{ch_uint<DATA_WIDTH>(0_d), "shift_reg"};
        ch_reg<ch_uint<kCounterWidth>> bit_counter{ch_uint<kCounterWidth>(0_d),
                                                   "bit_counter"};
        ch_reg<ch_uint<BAUD_WIDTH>> baud_divider{ch_uint<BAUD_WIDTH>(0_d),
                                                 "baud_divider"};
        ch_reg<ch_bool> transfer_active{ch_bool(false), "transfer_active"};
        ch_reg<ch_bool> rx_valid{ch_bool(false), "rx_valid"};
        ch_reg<ch_bool> rx_overrun{ch_bool(false), "rx_overrun"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(tx_data_r.impl()), rd_data);
        rd_data = select(rd_sel(0x04), ch_uint<DW>(rx_data_r.impl()), rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(status_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), ch_uint<DW>(ctrl_r.impl()), rd_data);
        rd_data = select(rd_sel(0x10), ch_uint<DW>(baud_r.impl()), rd_data);
        const ch_bool rd_hit = rd_sel(0x00) | rd_sel(0x04) | rd_sel(0x08) |
                               rd_sel(0x0C) | rd_sel(0x10);
        const ch_bool wr_hit = wr_sel(0x00) | wr_sel(0x04) | wr_sel(0x08) |
                               wr_sel(0x0C) | wr_sel(0x10);

        typename CoreT::In in = make_core_in<AW, IDW, DW, SW, WindowBase, WindowSize>(
            io().up, rst_n, rd_hit, wr_hit, rd_data);
        const typename CoreT::Out out = core.step(in);
        drive_up_from_core<AW, IDW, DW, SW, WindowBase, WindowSize>(io().up, out);

        const ch_bool wc = out.wr_commit;
        const ch_uint<AW> wo = out.wr_offset_latched;

        // ── 状态解码 ────────────────────────────────────────────────────────
        const ch_bool is_idle = (spi_state == ch_uint<2>(0_d));
        const ch_bool is_start = (spi_state == ch_uint<2>(1_d));
        const ch_bool is_transfer = (spi_state == ch_uint<2>(2_d));
        const ch_bool is_stop = (spi_state == ch_uint<2>(3_d));

        const ch_bool ctrl_enable = bit_select(ctrl_r, 0) != ch_uint<1>(0_d);
        const ch_bool ctrl_int_en = bit_select(ctrl_r, 2) != ch_uint<1>(0_d);

        // ── CTRL 写（ENABLE/INT_EN 存储；START/CLR_RX 写触发事件位）─────────
        const ch_bool strb0 = bit_select(out.wr_wstrb, 0) != ch_uint<1>(0_d);
        {
            const ch_uint<DW> cur = ch_uint<DW>(ctrl_r.impl());
            // 仅位 0（ENABLE）与位 2（INT_EN）可存储；START(1)/CLR_RX(3) 恒 0
            const ch_uint<DW> store_data =
                ch_uint<DW>(out.wr_data_raw & ch_uint<DW>(0x5u));
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, store_data, out.wr_byte_mask);
            ctrl_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                  select(wc & (wo == ch_uint<AW>(0x0C)), nv, cur));
        }
        const ch_bool wr_ctrl = wc & (wo == ch_uint<AW>(0x0C)) & strb0;
        const ch_bool ctrl_start_w =
            bit_select(out.wr_data_raw, 1) != ch_uint<1>(0_d);
        const ch_bool ctrl_clr_rx_w =
            bit_select(out.wr_data_raw, 3) != ch_uint<1>(0_d);
        // 写入后使能值（CTRL=0x3 单次写即可 ENABLE+START）
        const ch_bool ctrl_enable_w = bit_select(out.wr_data_raw, 0) != ch_uint<1>(0_d);
        const ch_bool start_pulse = wr_ctrl & ctrl_start_w & ctrl_enable_w &
                                    !transfer_active;
        const ch_bool clr_rx_pulse = wr_ctrl & ctrl_clr_rx_w;

        // ── TX_DATA / BAUD 写（RW 字节道合并）──────────────────────────────
        {
            const ch_uint<DW> cur = ch_uint<DW>(tx_data_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            tx_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                     select(wc & (wo == ch_uint<AW>(0x00)), nv, cur));
        }
        {
            const ch_uint<DW> cur32 = ch_uint<DW>(baud_r.impl());
            const ch_uint<DW> nv32 =
                merge_bytes<DW>(cur32, out.wr_data_raw, out.wr_byte_mask);
            baud_r->next =
                select(!rst_n, ch_uint<BAUD_WIDTH>(100_d),
                       select(wc & (wo == ch_uint<AW>(0x10)),
                              ch_uint<BAUD_WIDTH>(nv32),
                              ch_uint<BAUD_WIDTH>(cur32)));
        }

        // ── 时钟发生器（bit 周期 = BAUD）────────────────────────────────────
        const ch_bool baud_tick = baud_divider == ch_uint<BAUD_WIDTH>(0_d);
        const ch_bool bit_inc = select(is_transfer, baud_tick, ch_bool(false));
        const ch_bool load_data = is_start;
        const ch_bool transfer_complete =
            bit_counter == ch_uint<kCounterWidth>(kMaxCount);

        const ch_uint<kCounterWidth> next_bit_counter =
            select(load_data, ch_uint<kCounterWidth>(0_d),
                   select(bit_inc & !transfer_complete,
                          ch_uint<kCounterWidth>(bit_counter +
                                                 ch_uint<kCounterWidth>(1_d)),
                          bit_counter));
        bit_counter->next = select(!rst_n, ch_uint<kCounterWidth>(0_d),
                                   next_bit_counter);

        const ch_uint<BAUD_WIDTH> baud_max = ch_uint<BAUD_WIDTH>(baud_r.impl());
        const ch_uint<BAUD_WIDTH> baud_max_half =
            ch_uint<BAUD_WIDTH>(ch_uint<BAUD_WIDTH>(baud_max >> ch_uint<BAUD_WIDTH>(1_d)) +
                                ch_uint<BAUD_WIDTH>(1_d));
        const ch_bool baud_full_tick = baud_divider == baud_max;
        const ch_uint<BAUD_WIDTH> next_baud =
            select(load_data, ch_uint<BAUD_WIDTH>(0_d),
                   select(is_transfer,
                          select(baud_full_tick, ch_uint<BAUD_WIDTH>(0_d),
                                 ch_uint<BAUD_WIDTH>(baud_divider +
                                                     ch_uint<BAUD_WIDTH>(1_d))),
                          ch_uint<BAUD_WIDTH>(0_d)));
        baud_divider->next = select(!rst_n, ch_uint<BAUD_WIDTH>(0_d), next_baud);

        const ch_bool sclk_high = baud_divider < baud_max_half;
        io().spi_sclk <<= select(is_transfer, sclk_high, ch_bool(false));
        const ch_bool sclk_rising =
            select(is_transfer, baud_divider == ch_uint<BAUD_WIDTH>(0_d),
                   ch_bool(false));
        const ch_bool sclk_falling = select(is_transfer, baud_full_tick, ch_bool(false));
        (void)sclk_rising;

        // ── 传输 FSM ────────────────────────────────────────────────────────
        const ch_bool idle_to_start = start_pulse;
        const ch_uint<2> next_state =
            select(is_idle,
                   select(idle_to_start, ch_uint<2>(1_d), ch_uint<2>(0_d)),
                   select(is_start, ch_uint<2>(2_d),
                          select(is_transfer,
                                 select(transfer_complete, ch_uint<2>(3_d),
                                        ch_uint<2>(2_d)),
                                 ch_uint<2>(0_d))));
        spi_state->next = select(!rst_n, ch_uint<2>(0_d), next_state);
        transfer_active->next =
            select(!rst_n, ch_bool(false),
                   select(idle_to_start, ch_bool(true),
                          select(is_stop, ch_bool(false), transfer_active)));

        // ── 移位 / MOSI / MISO ─────────────────────────────────────────────
        const ch_bool shift_msb =
            bit_select(shift_reg, DATA_WIDTH - 1) != ch_uint<1>(0_d);
        io().spi_mosi <<= select(shift_msb, ch_bool(true), ch_bool(false));
        const ch_bool miso_bit = ch_bool(io().spi_miso.impl());
        const ch_uint<DATA_WIDTH> shifted_data = ch_uint<DATA_WIDTH>(
            ch_uint<DATA_WIDTH>(shift_reg << ch_uint<DATA_WIDTH>(1_d)) |
            ch_uint<DATA_WIDTH>(select(miso_bit, ch_uint<DATA_WIDTH>(1_d),
                                       ch_uint<DATA_WIDTH>(0_d))));
        // 移位数据源 = TX_DATA 寄存器（不再采活 wdata）
        const ch_uint<DATA_WIDTH> tx_low =
            ch_uint<DATA_WIDTH>(ch_uint<DW>(tx_data_r.impl()));
        shift_reg->next = select(!rst_n, ch_uint<DATA_WIDTH>(0_d),
                                 select(load_data, tx_low,
                                        select(sclk_falling, shifted_data, shift_reg)));

        const ch_bool capture_rx =
            select(is_transfer, select(transfer_complete, sclk_falling, ch_bool(false)),
                   ch_bool(false));
        rx_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(capture_rx, ch_uint<DW>(shift_reg), rx_data_r));

        rx_valid->next = select(!rst_n, ch_bool(false),
                                select(capture_rx, ch_bool(true),
                                       select(clr_rx_pulse, ch_bool(false), rx_valid)));
        rx_overrun->next =
            select(!rst_n, ch_bool(false),
                   select(capture_rx & rx_valid, ch_bool(true),
                          select(clr_rx_pulse, ch_bool(false), rx_overrun)));

        io().spi_cs <<= select(is_idle, ch_bool(true), ch_bool(false));

        // ── STATUS（组合位 → 寄存视图 · 与旧行为一致）───────────────────────
        const ch_bool status_busy = transfer_active;
        const ch_bool status_tx_empty = !transfer_active & is_idle;
        const ch_uint<DW> status_val = ch_uint<DW>(
            (select(status_busy, ch_uint<DW>(1_d), ch_uint<DW>(0_d))) |
            (select(status_tx_empty, ch_uint<DW>(2_d), ch_uint<DW>(0_d))) |
            (select(rx_valid, ch_uint<DW>(4_d), ch_uint<DW>(0_d))) |
            (select(rx_overrun, ch_uint<DW>(8_d), ch_uint<DW>(0_d))));
        status_r->next = select(!rst_n, ch_uint<DW>(0_d), status_val);

        // ── IRQ：capture_rx / rx_overrun 经 INT_EN 门控 ────────────────────
        io().irq <<= select(ctrl_int_en, capture_rx | rx_overrun, ch_bool(false));
    }
};

} // namespace ch::ch_dev

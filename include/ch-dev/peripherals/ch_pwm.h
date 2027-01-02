#pragma once
// include/ch-dev/peripherals/ch_pwm.h —— PWM 外设 IP（ADR-106 D1/D3）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口 · 4 通道 PWM。
// 端口面（封闭清单）：`up` + 根级 `rst_n` + `pwm_out_0..3` + `irq`。
// 寄存器语义表见 change design.md S-4。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 PERIOD       RW 32 复位 255
//   0x10 DUTY_CYCLE0  RW 32 复位 128
//   0x14 DUTY_CYCLE1  RW 32 复位 128
//   0x18 DUTY_CYCLE2  RW 32 复位 128
//   0x1C DUTY_CYCLE3  RW 32 复位 128
//   0x20 ENABLE       RW 32 复位 0（bit0..3 通道使能）
//   0x24 INTERRUPT    RW 32 复位 0（溢出且 ENABLE!=0 置 bit0；写覆盖优先于溢出；irq = rst_n & bit0）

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
          uint64_t WindowBase, uint64_t WindowSize, unsigned COUNTER_WIDTH = 16,
          unsigned NUM_CHANNELS = 4>
class ChPwm : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    static constexpr unsigned kMaxRegOffset = 0x24;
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
    static_assert(NUM_CHANNELS == 4,
                  "ch_dev_pwm_channel_violation: NUM_CHANNELS MUST be 4");

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         ch_out<ch_bool> pwm_out_0{"pwm_out_0"};
         ch_out<ch_bool> pwm_out_1{"pwm_out_1"};
         ch_out<ch_bool> pwm_out_2{"pwm_out_2"};
         ch_out<ch_bool> pwm_out_3{"pwm_out_3"};
         ch_out<ch_bool> irq{"irq"};)

    ChPwm(ch::Component *parent = nullptr, const std::string &name = "ch_pwm")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        ch_reg<ch_uint<DW>> period_r{ch_uint<DW>(255_d), "period"};
        ch_reg<ch_uint<DW>> duty0_r{ch_uint<DW>(128_d), "duty0"};
        ch_reg<ch_uint<DW>> duty1_r{ch_uint<DW>(128_d), "duty1"};
        ch_reg<ch_uint<DW>> duty2_r{ch_uint<DW>(128_d), "duty2"};
        ch_reg<ch_uint<DW>> duty3_r{ch_uint<DW>(128_d), "duty3"};
        ch_reg<ch_uint<DW>> enable_r{ch_uint<DW>(0_d), "enable"};
        ch_reg<ch_uint<DW>> interrupt_r{ch_uint<DW>(0_d), "interrupt"};
        ch_reg<ch_uint<COUNTER_WIDTH>> counter{ch_uint<COUNTER_WIDTH>(0_d), "counter"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(period_r.impl()), rd_data);
        rd_data = select(rd_sel(0x10), ch_uint<DW>(duty0_r.impl()), rd_data);
        rd_data = select(rd_sel(0x14), ch_uint<DW>(duty1_r.impl()), rd_data);
        rd_data = select(rd_sel(0x18), ch_uint<DW>(duty2_r.impl()), rd_data);
        rd_data = select(rd_sel(0x1C), ch_uint<DW>(duty3_r.impl()), rd_data);
        rd_data = select(rd_sel(0x20), ch_uint<DW>(enable_r.impl()), rd_data);
        rd_data = select(rd_sel(0x24), ch_uint<DW>(interrupt_r.impl()), rd_data);
        const ch_bool rd_hit = rd_sel(0x00) | rd_sel(0x10) | rd_sel(0x14) |
                               rd_sel(0x18) | rd_sel(0x1C) | rd_sel(0x20) |
                               rd_sel(0x24);
        const ch_bool wr_hit = wr_sel(0x00) | wr_sel(0x10) | wr_sel(0x14) |
                               wr_sel(0x18) | wr_sel(0x1C) | wr_sel(0x20) |
                               wr_sel(0x24);

        typename CoreT::In in = make_core_in<AW, IDW, DW, SW, WindowBase, WindowSize>(
            io().up, rst_n, rd_hit, wr_hit, rd_data);
        const typename CoreT::Out out = core.step(in);
        drive_up_from_core<AW, IDW, DW, SW, WindowBase, WindowSize>(io().up, out);

        const ch_bool wc = out.wr_commit;
        const ch_uint<AW> wo = out.wr_offset_latched;

        // ── 计数器与比较（先算 overflow，供 INTERRUPT 写更新引用）───────────
        const ch_uint<COUNTER_WIDTH> period_sw =
            ch_uint<COUNTER_WIDTH>(ch_uint<DW>(period_r.impl()));
        const ch_uint<COUNTER_WIDTH> counter_cur =
            ch_uint<COUNTER_WIDTH>(counter.impl());
        const ch_bool counter_max = counter_cur >= period_sw;
        // overflow 受 ENABLE 门控（任一通道使能才置中断；否则复位后自由运行会空打 irq）
        const ch_bool enable_any =
            ch_uint<DW>(enable_r.impl()) != ch_uint<DW>(0_d);
        const ch_bool overflow = counter_max & enable_any;
        counter->next =
            select(!rst_n, ch_uint<COUNTER_WIDTH>(0_d),
                   select(counter_max, ch_uint<COUNTER_WIDTH>(0_d),
                          ch_uint<COUNTER_WIDTH>(counter_cur +
                                                 ch_uint<COUNTER_WIDTH>(1_d))));

        // ── 写更新（RW 字节道合并）────────────────────────────────────────
        auto rw = [&](ch_reg<ch_uint<DW>> &r, uint64_t off, uint64_t reset_v) {
            const ch_uint<DW> cur = ch_uint<DW>(r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            return select(!rst_n, ch_uint<DW>(reset_v),
                          select(wc & (wo == ch_uint<AW>(off)), nv, cur));
        };
        period_r->next = rw(period_r, 0x00, 255);
        duty0_r->next = rw(duty0_r, 0x10, 128);
        duty1_r->next = rw(duty1_r, 0x14, 128);
        duty2_r->next = rw(duty2_r, 0x18, 128);
        duty3_r->next = rw(duty3_r, 0x1C, 128);
        enable_r->next = rw(enable_r, 0x20, 0);
        // INTERRUPT：写覆盖（优先于溢出）· 溢出置 bit0
        {
            const ch_uint<DW> cur = ch_uint<DW>(interrupt_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            const ch_bool wr_int = wc & (wo == ch_uint<AW>(0x24));
            interrupt_r->next =
                select(!rst_n, ch_uint<DW>(0_d),
                       select(wr_int, nv,
                              select(overflow, ch_uint<DW>(cur | ch_uint<DW>(1_d)),
                                     cur)));
        }

        const ch_bool en_bit0 = bit_select(enable_r, 0) != ch_uint<1>(0_d);
        const ch_bool en_bit1 = bit_select(enable_r, 1) != ch_uint<1>(0_d);
        const ch_bool en_bit2 = bit_select(enable_r, 2) != ch_uint<1>(0_d);
        const ch_bool en_bit3 = bit_select(enable_r, 3) != ch_uint<1>(0_d);
        const ch_bool cmp0 =
            counter_cur < ch_uint<COUNTER_WIDTH>(ch_uint<DW>(duty0_r.impl()));
        const ch_bool cmp1 =
            counter_cur < ch_uint<COUNTER_WIDTH>(ch_uint<DW>(duty1_r.impl()));
        const ch_bool cmp2 =
            counter_cur < ch_uint<COUNTER_WIDTH>(ch_uint<DW>(duty2_r.impl()));
        const ch_bool cmp3 =
            counter_cur < ch_uint<COUNTER_WIDTH>(ch_uint<DW>(duty3_r.impl()));
        io().pwm_out_0 <<= select(en_bit0, cmp0, ch_bool(false));
        io().pwm_out_1 <<= select(en_bit1, cmp1, ch_bool(false));
        io().pwm_out_2 <<= select(en_bit2, cmp2, ch_bool(false));
        io().pwm_out_3 <<= select(en_bit3, cmp3, ch_bool(false));

        const ch_bool irq_bit = bit_select(interrupt_r, 0) != ch_uint<1>(0_d);
        io().irq <<= rst_n & irq_bit;
    }
};

} // namespace ch::ch_dev

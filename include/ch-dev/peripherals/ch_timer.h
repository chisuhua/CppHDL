#pragma once
// include/ch-dev/peripherals/ch_timer.h —— Timer 外设 IP（ADR-106 D1/D3）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口。
// 端口面（封闭清单）：`up` + 根级 `rst_n` + `irq`。
// 寄存器语义表见 change design.md S-3（`enable` 门控 timeout；`STATUS.TIMEOUT` W1C）。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 LOAD   RW 32 复位 0（写 LOAD 不立即装载 COUNT）
//   0x04 COUNT  RO 32 复位 0（enable 时每拍 count==0 ? LOAD : count-1）
//   0x08 CTRL   RW 32 复位 0（bit0 enable；AUTO_RELOAD 保持不生效）
//   0x0C STATUS W1C 32 复位 0（bit0 TIMEOUT；irq = rst_n & TIMEOUT）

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
          uint64_t WindowBase, uint64_t WindowSize, unsigned COUNTER_WIDTH = 32>
class ChTimer : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    static constexpr unsigned kMaxRegOffset = 0x0C;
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
    static_assert(COUNTER_WIDTH == 32,
                  "ch_dev_timer_width_violation: COUNTER_WIDTH MUST be 32");

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         ch_out<ch_bool> irq{"irq"};)

    ChTimer(ch::Component *parent = nullptr, const std::string &name = "ch_timer")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        ch_reg<ch_uint<DW>> load_r{ch_uint<DW>(0_d), "load"};
        ch_reg<ch_uint<DW>> count_r{ch_uint<DW>(0_d), "count"};
        ch_reg<ch_uint<DW>> ctrl_r{ch_uint<DW>(0_d), "ctrl"};
        ch_reg<ch_bool> timeout_r{ch_bool(false), "timeout"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        const ch_uint<DW> status_val =
            select(timeout_r, ch_uint<DW>(1_d), ch_uint<DW>(0_d));
        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(load_r.impl()), rd_data);
        rd_data = select(rd_sel(0x04), ch_uint<DW>(count_r.impl()), rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(ctrl_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), status_val, rd_data);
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

        // ── LOAD / CTRL（RW 字节道合并）───────────────────────────────────
        {
            const ch_uint<DW> cur = ch_uint<DW>(load_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            load_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                  select(wc & (wo == ch_uint<AW>(0x00)), nv, cur));
        }
        {
            const ch_uint<DW> cur = ch_uint<DW>(ctrl_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            ctrl_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                  select(wc & (wo == ch_uint<AW>(0x08)), nv, cur));
        }

        // ── 计数 / 超时 ───────────────────────────────────────────────────
        const ch_bool enable = bit_select(ctrl_r, 0) != ch_uint<1>(0_d);
        const ch_uint<DW> count_cur = ch_uint<DW>(count_r.impl());
        const ch_bool timeout = enable & (count_cur == ch_uint<DW>(0_d));
        count_r->next =
            select(!rst_n, ch_uint<DW>(0_d),
                   select(enable,
                          select(timeout, ch_uint<DW>(load_r.impl()),
                                 ch_uint<DW>(count_cur - ch_uint<DW>(1_d))),
                          count_cur));

        // STATUS.TIMEOUT：W1C（写 1 清）· 硬件置位优先（set-over-clear）
        const ch_bool strb0 = bit_select(out.wr_wstrb, 0) != ch_uint<1>(0_d);
        const ch_bool w1c_clear =
            wc & (wo == ch_uint<AW>(0x0C)) & strb0 &
            (bit_select(out.wr_data_raw, 0) != ch_uint<1>(0_d));
        timeout_r->next = select(!rst_n, ch_bool(false),
                                 select(timeout, ch_bool(true),
                                        select(w1c_clear, ch_bool(false), timeout_r)));

        io().irq <<= rst_n & ch_bool(timeout_r.impl());
    }
};

} // namespace ch::ch_dev

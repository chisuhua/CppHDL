#pragma once
// include/ch-dev/peripherals/ch_gpio.h —— GPIO 外设 IP（ADR-106 D1/D3）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口；寄存器与功能逻辑同属本组件。
// 端口面（封闭清单）：`up`（canonical 从端）+ 根级 `rst_n` + `gpio_out` /
// `gpio_in` / `gpio_dir` / `irq`。寄存器语义表见 change design.md S-1。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 DATA_OUT  RW 32 复位 0
//   0x04 DATA_IN   RO（组合输入 gpio_in）
//   0x08 DIRECTION RW 32 复位 0
//   0x0C INTERRUPT RW 32 复位 0（irq = rst_n & INTERRUPT != 0）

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
          uint64_t WindowBase, uint64_t WindowSize, unsigned NUM_GPIOS = 8>
class ChGpio : public ch::Component {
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
    static_assert(NUM_GPIOS >= 1 && NUM_GPIOS <= DW,
                  "ch_dev_width_violation: NUM_GPIOS MUST be within 1..DW");

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         ch_out<ch_uint<NUM_GPIOS>> gpio_out{"gpio_out"};
         ch_in<ch_uint<NUM_GPIOS>> gpio_in{"gpio_in"};
         ch_out<ch_uint<NUM_GPIOS>> gpio_dir{"gpio_dir"};
         ch_out<ch_bool> irq{"irq"};)

    ChGpio(ch::Component *parent = nullptr, const std::string &name = "ch_gpio")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        ch_reg<ch_uint<DW>> data_out_r{ch_uint<DW>(0_d), "data_out"};
        ch_reg<ch_uint<DW>> direction_r{ch_uint<DW>(0_d), "direction"};
        ch_reg<ch_uint<DW>> interrupt_r{ch_uint<DW>(0_d), "interrupt"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };
        const ch_uint<DW> data_in_val =
            ch_uint<DW>(ch_uint<NUM_GPIOS>(io().gpio_in.impl()));

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(data_out_r.impl()), rd_data);
        rd_data = select(rd_sel(0x04), data_in_val, rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(direction_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), ch_uint<DW>(interrupt_r.impl()), rd_data);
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
        {
            const ch_uint<DW> cur = ch_uint<DW>(data_out_r.impl());
            const ch_uint<DW> nv = merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            data_out_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                      select(wc & (wo == ch_uint<AW>(0x00)), nv, cur));
        }
        {
            const ch_uint<DW> cur = ch_uint<DW>(direction_r.impl());
            const ch_uint<DW> nv = merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            direction_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                       select(wc & (wo == ch_uint<AW>(0x08)), nv, cur));
        }
        {
            const ch_uint<DW> cur = ch_uint<DW>(interrupt_r.impl());
            const ch_uint<DW> nv = merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            interrupt_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                       select(wc & (wo == ch_uint<AW>(0x0C)), nv, cur));
        }

        io().gpio_out <<= ch_uint<NUM_GPIOS>(ch_uint<DW>(data_out_r.impl()));
        io().gpio_dir <<= ch_uint<NUM_GPIOS>(ch_uint<DW>(direction_r.impl()));
        io().irq <<= rst_n & (ch_uint<DW>(interrupt_r.impl()) != ch_uint<DW>(0_d));
    }
};

} // namespace ch::ch_dev

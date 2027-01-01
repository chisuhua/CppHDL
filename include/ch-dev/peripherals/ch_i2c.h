#pragma once
// include/ch-dev/peripherals/ch_i2c.h —— I2C 外设 IP（ADR-106 D1/D3 · 路线 A）
//
// 一个 IP = 一个组件 = 一个 MMIO 窗口。
// 端口面（封闭清单）：`up` + 根级 `rst_n` + `i2c_sda` / `i2c_scl` / `irq`
//（**已删**旧头声明但从未读取的 `i2c_sda_in` / `i2c_scl_in`）。
// 寄存器语义表见 change design.md S-5（路线 A：MMIO 对齐旧实际行为）。
//
// ⚠ 已知缺口：I2C 串行引擎未工作（旧代码实际行为；不构成旧 I2C 完整功能继任）。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 CTRL     RW 32 复位 0（写掩码 `wdata & ~0x6` ⇒ START/STOP 恒 0）
//   0x04 STATUS   RO 32（稳态读 0x08：bit3 TX_EMPTY）
//   0x08 TX_DATA  RW 32（仅低 8 位存储）
//   0x0C RX_DATA  RO 8（恒 0）
//   0x10 PRESCALE RW `PRESCALE_WIDTH`（默认 16）复位 100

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
          uint64_t WindowBase, uint64_t WindowSize, unsigned PRESCALE_WIDTH = 16>
class ChI2c : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    static constexpr unsigned kMaxRegOffset = 0x10;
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
         ch_out<ch_bool> i2c_sda{"i2c_sda"};
         ch_out<ch_bool> i2c_scl{"i2c_scl"};
         ch_out<ch_bool> irq{"irq"};)

    ChI2c(ch::Component *parent = nullptr, const std::string &name = "ch_i2c")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);

        ch_reg<ch_uint<DW>> ctrl_r{ch_uint<DW>(0_d), "ctrl"};
        ch_reg<ch_uint<DW>> status_r{ch_uint<DW>(0_d), "status"};
        ch_reg<ch_uint<8>> tx_data_r{ch_uint<8>(0_d), "tx_data"};
        ch_reg<ch_uint<PRESCALE_WIDTH>> prescale_r{ch_uint<PRESCALE_WIDTH>(100_d),
                                                   "prescale"};

        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(ctrl_r.impl()), rd_data);
        rd_data = select(rd_sel(0x04), ch_uint<DW>(status_r.impl()), rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(tx_data_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), ch_uint<DW>(0_d), rd_data); // RX_DATA 恒 0
        rd_data = select(rd_sel(0x10), ch_uint<DW>(prescale_r.impl()), rd_data);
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

        // ── CTRL：写掩码 `wdata & ~0x6`（START/STOP 恒 0）─────────────────
        {
            const ch_uint<DW> cur = ch_uint<DW>(ctrl_r.impl());
            const ch_uint<DW> masked_data =
                ch_uint<DW>(out.wr_data_raw & ch_uint<DW>(~static_cast<uint32_t>(6)));
            const ch_uint<DW> nv = merge_bytes<DW>(cur, masked_data, out.wr_byte_mask);
            ctrl_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                  select(wc & (wo == ch_uint<AW>(0x00)), nv, cur));
        }
        // ── TX_DATA：8 bit 存储（仅 byte0 有效道）─────────────────────────
        {
            const ch_uint<DW> cur32 = ch_uint<DW>(tx_data_r.impl());
            const ch_uint<DW> nv32 =
                merge_bytes<DW>(cur32, out.wr_data_raw, out.wr_byte_mask);
            tx_data_r->next =
                select(!rst_n, ch_uint<8>(0_d),
                       select(wc & (wo == ch_uint<AW>(0x08)), ch_uint<8>(nv32),
                              ch_uint<8>(cur32)));
        }
        // ── PRESCALE：PRESCALE_WIDTH bit ──────────────────────────────────
        {
            const ch_uint<DW> cur32 = ch_uint<DW>(prescale_r.impl());
            const ch_uint<DW> nv32 =
                merge_bytes<DW>(cur32, out.wr_data_raw, out.wr_byte_mask);
            prescale_r->next =
                select(!rst_n, ch_uint<PRESCALE_WIDTH>(100_d),
                       select(wc & (wo == ch_uint<AW>(0x10)),
                              ch_uint<PRESCALE_WIDTH>(nv32),
                              ch_uint<PRESCALE_WIDTH>(cur32)));
        }

        // ── STATUS（旧实际行为：FSM 恒 IDLE ⇒ bit3 TX_EMPTY = 1）──────────
        status_r->next = select(!rst_n, ch_uint<DW>(0_d), ch_uint<DW>(8_d));

        // ── 功能引脚（旧实际行为：复位值保持 · 串行引擎未工作）─────────────
        io().i2c_sda <<= ch_bool(true);
        io().i2c_scl <<= ch_bool(true);
        io().irq <<= ch_bool(false);
    }
};

} // namespace ch::ch_dev

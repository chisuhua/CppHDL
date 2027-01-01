#pragma once
// include/ch-dev/ch_mem_mapped_reg_block.h —— canonical MemMapped 片上寄存器块
//
// ADR-099 D4（片上从端设备库 · namespace `ch::ch_dev` · 协议无关 · SoC 无关）
// + ADR-106 D4（**内部委托**共享 canonical 从端骨架 `ch_dev_slave_core.h`；
//   公开模板签名 / `up` / `rd_se_*` / `wr_se_*` 端口 / 寄存器语义 / 观测行为全部不变）。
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
#include "ch-dev/ch_dev_slave_core.h"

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
    static constexpr uint64_t kWinBase = Spec::window.base;
    static constexpr uint64_t kWinSize = Spec::window.size;

    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8 && IDW >= 1,
                  "ch_dev_width_violation: AW MUST be >= 8 and IDW MUST be >= 1");
    static_assert(ch::interconnect::window_is_valid(Spec::window) &&
                      ch::interconnect::window_fits(Spec::window, AW),
                  "ch_dev_window_violation: RegSpec window MUST be valid and fit AW");

    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, kWinBase, kWinSize>;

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

        // ══ 共享协议骨架（ADR-106 D4 收敛 · 公开行为不变）═════════════════
        CoreT core{"core"};

        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_offset = cur_rd_addr - ch_uint<AW>(kWinBase);
        const ch_uint<AW> wr_offset = cur_wr_addr - ch_uint<AW>(kWinBase);

        // 地址相静态译码（值通道 IP→骨架）：`hit` 只判偏移命中（窗口/对齐由 core 判）
        ch_bool rd_hit = ch_bool(false);
        ch_uint<DW> rd_mux = ch_uint<DW>(0_d);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            constexpr uint64_t mask = detail::reg_mask(E::width);
            const ch_bool hit_i = (rd_offset == ch_uint<AW>(E::offset));
            const ch_uint<DW> val_i =
                ch_uint<DW>(ch_uint<DW>(regs[I]->impl()) & ch_uint<DW>(mask));
            rd_mux = select(hit_i, val_i, rd_mux);
            rd_hit = rd_hit | hit_i;
        });
        ch_bool wr_hit = ch_bool(false);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            wr_hit = wr_hit | (wr_offset == ch_uint<AW>(E::offset));
        });

        typename CoreT::In in;
        in.rd_addr = cur_rd_addr;
        in.rd_opcode = ch_uint<canonical::kOpcodeWidth>(io().up.rd_req_opcode.impl());
        in.rd_size = ch_uint<canonical::kSizeWidth>(io().up.rd_req_size.impl());
        in.rd_len = ch_uint<canonical::kLenWidth>(io().up.rd_req_len.impl());
        in.rd_burst = ch_uint<canonical::kBurstWidth>(io().up.rd_req_burst.impl());
        in.rd_id = ch_uint<IDW>(io().up.rd_req_id.impl());
        in.rd_valid = ch_bool(io().up.rd_req_valid.impl());
        in.wr_addr = cur_wr_addr;
        in.wr_opcode = ch_uint<canonical::kOpcodeWidth>(io().up.wr_addr_opcode.impl());
        in.wr_size = ch_uint<canonical::kSizeWidth>(io().up.wr_addr_size.impl());
        in.wr_len = ch_uint<canonical::kLenWidth>(io().up.wr_addr_len.impl());
        in.wr_burst = ch_uint<canonical::kBurstWidth>(io().up.wr_addr_burst.impl());
        in.wr_id = ch_uint<IDW>(io().up.wr_addr_id.impl());
        in.wr_valid = ch_bool(io().up.wr_addr_valid.impl());
        in.wr_beat_data = ch_uint<DW>(io().up.wr_beat_data.impl());
        in.wr_beat_wstrb = ch_uint<SW>(io().up.wr_beat_wstrb.impl());
        in.wr_beat_last = ch_bool(io().up.wr_beat_last.impl());
        in.wr_beat_valid = ch_bool(io().up.wr_beat_valid.impl());
        in.rd_beat_ready = ch_bool(io().up.rd_beat_ready.impl());
        in.wr_resp_ready = ch_bool(io().up.wr_resp_ready.impl());
        in.rst_n = rst_n;
        in.rd_hit = rd_hit;
        in.wr_hit = wr_hit;
        in.rd_data_in = rd_mux;

        const typename CoreT::Out out = core.step(in);

        // ══ 应答面驱动 ════════════════════════════════════════════════════
        io().up.rd_req_ready <<= out.rd_req_ready;
        io().up.wr_addr_ready <<= out.wr_addr_ready;
        io().up.rd_beat_valid <<= out.rd_beat_valid;
        io().up.rd_beat_data <<= out.rd_beat_data;
        io().up.rd_beat_resp <<= out.rd_beat_resp;
        io().up.rd_beat_corrupt <<= out.rd_beat_corrupt;
        io().up.rd_beat_id <<= out.rd_beat_id;
        io().up.rd_beat_last <<= out.rd_beat_last;
        io().up.wr_beat_ready <<= out.wr_beat_ready;
        io().up.wr_resp_valid <<= out.wr_resp_valid;
        io().up.wr_resp_resp <<= out.wr_resp_resp;
        io().up.wr_resp_corrupt <<= out.wr_resp_corrupt;
        io().up.wr_resp_id <<= out.wr_resp_id;

        // ══ 寄存器写更新（提交拍 · 访问属性 / 保留位 / 字节道）═════════════
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            constexpr uint64_t mask = detail::reg_mask(E::width);
            const ch_bool hit_i =
                out.wr_commit & (out.wr_offset_latched == ch_uint<AW>(E::offset));
            const ch_uint<DW> cur_val = ch_uint<DW>(regs[I]->impl());
            ch_uint<DW> new_val = cur_val;
            if constexpr (E::access == RegAccess::RW) {
                const ch_uint<DW> merged =
                    merge_bytes<DW>(cur_val, out.wr_data_raw, out.wr_byte_mask);
                new_val = ch_uint<DW>(merged & ch_uint<DW>(mask));
            } else if constexpr (E::access == RegAccess::W1C) {
                const ch_uint<DW> clear = ch_uint<DW>(
                    out.wr_data_raw & out.wr_byte_mask & ch_uint<DW>(mask));
                new_val = select(hit_i, ch_uint<DW>(cur_val & ~clear), cur_val);
            } else { // RO：写不改值
                new_val = cur_val;
            }
            const ch_uint<DW> reset_val =
                ch_uint<DW>(E::reset & detail::reg_mask(E::width));
            (*regs[I])->next = select(!rst_n, reset_val,
                                      select(hit_i, new_val, cur_val));
        });

        // ══ 副作用观测（读 = rd_accept 拍 · 写 = wr_commit 拍 · wstrb==0 不触发）══
        ch_bool rd_se_match = ch_bool(false);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            if constexpr (E::read_side_effect) {
                rd_se_match =
                    rd_se_match |
                    (out.rd_accept_offset == ch_uint<AW>(E::offset));
            }
        });
        const ch_bool rd_se_fire = out.rd_accept & rd_se_match;

        ch_bool wr_se_match = ch_bool(false);
        detail::for_each_index(std::make_index_sequence<kNumRegs>{}, [&](auto ic) {
            constexpr std::size_t I = decltype(ic)::value;
            using E = std::tuple_element_t<I, Entries>;
            if constexpr (E::write_side_effect) {
                wr_se_match =
                    wr_se_match |
                    (out.wr_offset_latched == ch_uint<AW>(E::offset));
            }
        });
        const ch_bool wr_se_fire =
            out.wr_commit & wr_se_match & (out.wr_wstrb != ch_uint<SW>(0_d));

        // 副作用观测（脉冲 + 累计计数）
        ch_reg<ch_bool> rd_se_valid_r{false, "rd_se_valid_r"};
        ch_reg<ch_uint<AW>> rd_se_addr_r{ch_uint<AW>(0_d), "rd_se_addr_r"};
        ch_reg<ch_uint<32>> rd_se_count_r{ch_uint<32>(0_d), "rd_se_count_r"};
        ch_reg<ch_bool> wr_se_valid_r{false, "wr_se_valid_r"};
        ch_reg<ch_uint<AW>> wr_se_addr_r{ch_uint<AW>(0_d), "wr_se_addr_r"};
        ch_reg<ch_uint<32>> wr_se_count_r{ch_uint<32>(0_d), "wr_se_count_r"};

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
                   select(wr_se_fire,
                          ch_uint<AW>(out.wr_offset_latched + ch_uint<AW>(kWinBase)),
                          wr_se_addr_r));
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
    }
};

} // namespace ch::ch_dev

#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_core.h
//
// **全仓唯一一份**共享 SoC core（ADR-099 D2 · ADR-098 D3）。
// ⚠ 边界：不含任何 L2 adapter 类型名 · 不 include include/ch-cache/**（mini 档无 cache）。
#include "ch_riscv_soc_compat.h"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "ch-cpu/core/pipeline_core.h"
#include "ch-cpu/riscv/rv32i_mem_map.h"
#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"
#include "interconnect/core/mem_mapped_core.h"
#include "ch_riscv_soc_ip_block.h"
#include "ch_riscv_soc_port_wiring.h"
#include "ch_riscv_soc_win_map.h"

#include <array>
#include <cstdint>
#include <string>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <typename ILegSeam, typename DLegSeam>
class ChRiscvSocCore : public ch::Component {
public:
    static constexpr unsigned kAW = 32;
    static constexpr unsigned kIDW = 1;
    static constexpr unsigned kDW = 32;
    static constexpr unsigned kSW = 4;

    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> prog_we{"prog_we"};
        ch_in<ch_uint<32>> prog_addr{"prog_addr"};
        ch_in<ch_uint<32>> prog_data{"prog_data"};
        ch::interconnect::canonical::MemMappedSlavePorts<32, 1, 32, 4> s2{"s2_"};
        ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
        ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
        ch_out<ch_bool> obs_data_err{"obs_data_err"};
        ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
        ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
        ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
        ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
    )

    ChRiscvSocCore(ch::Component *parent = nullptr,
                   const std::string &name = "ch_riscv_soc_core")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using MSig = ch::interconnect::canonical::MemMappedMasterSignals<kAW, kIDW, kDW, kSW>;
        using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<kAW, kIDW, kDW, kSW>;

        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // ── 核 + 两桥（ip_block）──
        ch::ch_module<ChRiscvSocIpBlock<kAW, kIDW, kDW, kSW>> ip{"ip"};
        ip.io().rst_n <<= rst_n;

        // ── cache 接缝（每腿一个组件实例）──
        ch::ch_module<ILegSeam> seam_i{"seam_i"};
        ch::ch_module<DLegSeam> seam_d{"seam_d"};
        seam_i.io().rst_n <<= rst_n;
        seam_d.io().rst_n <<= rst_n;

        // 桥 fabric ↔ 接缝 up（请求出 / 应答入）
        detail::wire_slave_ports_to_master_ports(ip.io().i_fabric, seam_i.io().up);
        detail::wire_slave_ports_to_master_ports(ip.io().d_fabric, seam_d.io().up);

        // ── 片上从端设备（s0 RAM / s1 MMIO regblock）──
        using RamT = ch::ch_dev::ChMemMappedRamSlave<
            kAW, kIDW, kDW, kSW, 32768, 0x8000'0000ull, 0x0002'0000ull>;
        using RegSpecT = ch::ch_dev::ChDevBasicRegSpec<0x1000'0000ull, 0x0000'1000ull>;
        using RegT = ch::ch_dev::ChMemMappedRegBlock<kAW, kIDW, kDW, kSW, RegSpecT>;
        ch::ch_module<RamT> ram{"ram"};
        ch::ch_module<RegT> reg{"reg"};
        ram.io().rst_n <<= rst_n;
        reg.io().rst_n <<= rst_n;

        // 装载门控：仅 rst_n==0 有效（rst_n==1 时 prog_we 无效果）
        ram.io().direct_we <<= ch_bool(io().prog_we.impl()) & !rst_n;
        ram.io().direct_addr <<= ch_uint<kAW>(io().prog_addr.impl());
        ram.io().direct_data <<= ch_uint<kDW>(io().prog_data.impl());

        // ── fabric 信号面（M=2 · S=3）──
        std::array<MSig, 2> ms;
        detail::read_master_inputs_from_slave_ports(ms[0], seam_i.io().down);
        detail::read_master_inputs_from_slave_ports(ms[1], seam_d.io().down);

        std::array<SSig, 3> ss;
        detail::read_slave_inputs_from_master_ports(ss[0], ram.io().up);
        detail::read_slave_inputs_from_master_ports(ss[1], reg.io().up);
        // s2 = 对外扩展窗口的 canonical 主端侧接口（SoC 作主端）
        ss[2].rd_req_ready = ch_bool(io().s2.rd_req_ready.impl());
        ss[2].rd_beat_data = ch_uint<kDW>(io().s2.rd_beat_data.impl());
        ss[2].rd_beat_resp = ch_uint<ch::interconnect::canonical::kRespWidth>(io().s2.rd_beat_resp.impl());
        ss[2].rd_beat_corrupt = ch_bool(io().s2.rd_beat_corrupt.impl());
        ss[2].rd_beat_id = ch_uint<kIDW>(io().s2.rd_beat_id.impl());
        ss[2].rd_beat_last = ch_bool(io().s2.rd_beat_last.impl());
        ss[2].rd_beat_valid = ch_bool(io().s2.rd_beat_valid.impl());
        ss[2].wr_addr_ready = ch_bool(io().s2.wr_addr_ready.impl());
        ss[2].wr_beat_ready = ch_bool(io().s2.wr_beat_ready.impl());
        ss[2].wr_resp_resp = ch_uint<ch::interconnect::canonical::kRespWidth>(io().s2.wr_resp_resp.impl());
        ss[2].wr_resp_corrupt = ch_bool(io().s2.wr_resp_corrupt.impl());
        ss[2].wr_resp_id = ch_uint<kIDW>(io().s2.wr_resp_id.impl());
        ss[2].wr_resp_valid = ch_bool(io().s2.wr_resp_valid.impl());

        std::array<MSig *, 2> ma = {&ms[0], &ms[1]};
        std::array<SSig *, 3> sa = {&ss[0], &ss[1], &ss[2]};
        ch::interconnect::MemMappedCore<2, 3, kAW, kIDW, kDW, kSW,
                                        ChRiscvSocWinMap>::build(
            ma, sa, ChRiscvSocWinMap{}, rst_n);

        // core 产出 → 接缝 / 设备 / s2 端口
        detail::drive_slave_ports_from_master_outputs(ms[0], seam_i.io().down);
        detail::drive_slave_ports_from_master_outputs(ms[1], seam_d.io().down);
        detail::drive_master_ports_from_slave_outputs(ss[0], ram.io().up);
        detail::drive_master_ports_from_slave_outputs(ss[1], reg.io().up);
        detail::drive_slave_ports_from_slave_outputs(ss[2], io().s2);

        // ── tohost 判定（装配层 · s0 RAM 的 wr_obs_* · 写且地址命中）──
        const ch_bool obs_v = ch_bool(ram.io().wr_obs_valid.impl());
        const ch_uint<kAW> obs_addr = ch_uint<kAW>(ram.io().wr_obs_addr.impl());
        const ch_uint<kDW> obs_data = ch_uint<kDW>(ram.io().wr_obs_data.impl());
        const ch_bool tohost_hit =
            obs_v & (obs_addr == ch_uint<kAW>(ch::ch_cpu::kToHostAddr));
        io().obs_tohost_valid <<= tohost_hit;
        io().obs_tohost_addr <<= select(tohost_hit, obs_addr, ch_uint<kAW>(0_d));
        io().obs_tohost_data <<= select(tohost_hit, obs_data, ch_uint<kDW>(0_d));

        // ── 退休计数：核 obs_instret 的拍间差分累计（单调不减）──
        ch_reg<ch_uint<32>> prev_instret{ch_uint<32>(0_d), "prev_instret"};
        ch_reg<ch_uint<32>> retire_count{ch_uint<32>(0_d), "retire_count"};
        const ch_uint<32> cur_instret = ch_uint<32>(ip.io().obs_instret.impl());
        const ch_uint<32> delta = cur_instret - prev_instret;
        retire_count->next = select(!rst_n, ch_uint<32>(0_d), retire_count + delta);
        prev_instret->next = select(!rst_n, ch_uint<32>(0_d), cur_instret);
        io().obs_retire_count <<= ch_uint<32>(retire_count.impl());

        // ── 粘滞错误态（置位 = 源本拍报错 · 清除仅 rst_n）──
        ch_reg<ch_bool> fetch_err_r{false, "fetch_err_r"};
        ch_reg<ch_bool> data_err_r{false, "data_err_r"};
        ch_reg<ch_bool> opcode_err_r{false, "opcode_err_r"};
        fetch_err_r->next = select(!rst_n, ch_bool(false),
                                   fetch_err_r | ch_bool(ip.io().fetch_err.impl()));
        data_err_r->next = select(!rst_n, ch_bool(false),
                                  data_err_r | ch_bool(ip.io().data_err.impl()));
        opcode_err_r->next = select(!rst_n, ch_bool(false),
                                    opcode_err_r | ch_bool(ip.io().opcode_err.impl()));
        io().obs_fetch_err <<= fetch_err_r;
        io().obs_data_err <<= data_err_r;
        io().obs_opcode_err <<= opcode_err_r;
    }
};

} // namespace ch::ch_riscv_soc

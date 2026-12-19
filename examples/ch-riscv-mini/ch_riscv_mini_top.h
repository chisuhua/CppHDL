#pragma once
// examples/ch-riscv-mini/ch_riscv_mini_top.h
// ch-riscv-mini 顶层封装（ADR-096 D3 / D7 R1）：
//   · Core + 每腿 ChCpuAdapter（对外平铺标量 I/D 两腿 + rst_n + 观测口）
//   · 平坦 RAM slave 由示例 TB 装配（不在本文件内）
//   · 设计头无 main（TB: tb_ch_riscv_mini.cpp）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/ch_cpu_core.h"
#include "ch-cpu/ch_cpu_ports.h"
#include "ch-cpu/ch_cpu_adapter.h"
#include "ch-cpu/ch_cpu_pack.h"
#include <string>

namespace ch_cpu_example {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::select;
using ch::ch_cpu::ch_cpu_pack;
using ch::ch_cpu::ch_cpu_unpack;
using ch::core::get_bundle_width;
using ch::ch_cpu::ChCpuCore;
using ch::ch_cpu::ChCpuMasterPorts;
using ch::ch_cpu::ChCpuAdapter;
using ch::ch_cpu::ChCpuAddrPayload;
using ch::ch_cpu::ChCpuDataPayload;
using ch::ch_cpu::ChCpuRspPayload;
using ch::ch_cpu::StreamOutPorts;
using ch::ch_cpu::StreamInPorts;

class ChRiscvMiniTop : public ch::Component {
public:
    using PA = ChCpuAddrPayload<32, 4, 4>;
    using PDW = ChCpuDataPayload<32, 4, 4>;
    using PR = ChCpuRspPayload<32, 4, 4>;
    using MP = ChCpuMasterPorts<32, 4, 32, 4>;
    static constexpr unsigned kWA = get_bundle_width<PA>();
    static constexpr unsigned kWDW = get_bundle_width<PDW>();
    static constexpr unsigned kWR = get_bundle_width<PR>();

    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        MP i_m{"i_"};
        MP d_m{"d_"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> data_err{"data_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
        ch_out<ch_uint<32>> obs_pc{"obs_pc"};
        ch_out<ch_uint<32>> obs_instret{"obs_instret"};
    )

    ChRiscvMiniTop(ch::Component *parent = nullptr, const std::string &name = "ch_riscv_mini_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ChCpuCore> core{"core"};
        core.io().rst_n <<= ch_bool(io().rst_n.impl());

        // ── I 腿：Core stream → ChCpuAdapter → 顶层平铺标量输出 ──
        {
            ch_stream<PA> ia;
            ia.ready <<= ch_bool(io().i_m.a_ready.impl());
            ia.payload = ch_cpu_unpack<PA>(ch_uint<kWA>(core.io().i_a.payload.impl()));
            ia.valid = ch_bool(core.io().i_a.valid.impl());
            core.io().i_a.ready <<= ch_bool(ia.ready.impl());
            // 空 DW 流（I 腿无写）
            PDW z;
            z.fields.data = ch_uint<32>(0_d);
            z.fields.mask = ch_uint<4>(0_d);
            z.fields.tag = ch_uint<4>(0_d);
            z.dst = ch_uint<ch::ch_cpu::kChCpuDstWidth>(0_d);
            z.opcode = ch_uint<4>(0_d);
            z.last = ch_bool(false);
            ch_stream<PDW> zdw;
            zdw.payload = z;
            zdw.valid = ch_bool(false);
            zdw.ready <<= ch_bool(false);
            ChCpuAdapter<32, 4, 32, 4>::master_stream_out(io().i_m, ia, zdw);

            ch_stream<PR> ir;
            ir.ready <<= ch_bool(core.io().i_r.ready.impl());
            ChCpuAdapter<32, 4, 32, 4>::master_stream_in(io().i_m, ir);
            core.io().i_r.payload <<= ch_cpu_pack(ir.payload);
            core.io().i_r.valid <<= ch_bool(ir.valid.impl());
        }

        // ── D 腿：Core stream → ChCpuAdapter → 顶层平铺标量输出 ──
        {
            ch_stream<PA> da;
            da.ready <<= ch_bool(io().d_m.a_ready.impl());
            da.payload = ch_cpu_unpack<PA>(ch_uint<kWA>(core.io().d_a.payload.impl()));
            da.valid = ch_bool(core.io().d_a.valid.impl());
            core.io().d_a.ready <<= ch_bool(da.ready.impl());

            ch_stream<PDW> ddw;
            ddw.ready <<= ch_bool(io().d_m.dw_ready.impl());
            ddw.payload = ch_cpu_unpack<PDW>(ch_uint<kWDW>(core.io().d_dw.payload.impl()));
            ddw.valid = ch_bool(core.io().d_dw.valid.impl());
            core.io().d_dw.ready <<= ch_bool(ddw.ready.impl());
            ChCpuAdapter<32, 4, 32, 4>::master_stream_out(io().d_m, da, ddw);

            ch_stream<PR> dr;
            dr.ready <<= ch_bool(core.io().d_r.ready.impl());
            ChCpuAdapter<32, 4, 32, 4>::master_stream_in(io().d_m, dr);
            core.io().d_r.payload <<= ch_cpu_pack(dr.payload);
            core.io().d_r.valid <<= ch_bool(dr.valid.impl());
        }

        // ── 观测口 / opcode_err（不得悬空）────────────────────
        io().i_m.opcode_err <<= ch_bool(false);
        io().d_m.opcode_err <<= ch_bool(false);
        io().opcode_err <<= ch_bool(core.io().opcode_err.impl());
        io().fetch_err <<= core.io().fetch_err;
        io().data_err <<= core.io().data_err;
        io().obs_pc <<= ch_uint<32>(core.io().obs_pc.impl());
        io().obs_instret <<= ch_uint<32>(core.io().obs_instret.impl());
    }
};

} // namespace ch_cpu_example

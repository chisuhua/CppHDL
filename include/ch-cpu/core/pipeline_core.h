#pragma once
// include/ch-cpu/core/pipeline_core.h —— ISA-independent 5-stage core top
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/core/isa_contract.h"
#include "ch-cpu/core/stream_ports.h"
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/core/stages.h"
#include "ch-cpu/core/fetch_unit.h"
#include "ch-cpu/core/data_unit.h"
#include "ch-cpu/core/regfile.h"
#include "ch-cpu/core/pc_reg.h"
#include "ch-cpu/core/hazard_unit.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_bool;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::ch_reg;
using ch::core::ch_uint;

template <typename Isa, unsigned AW = 32, unsigned IDW = 4, unsigned DW = 32,
          unsigned SW = 4>
class ChCpuCoreT : public ch::Component {
    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PDW = ChCpuDataPayload<DW, SW, IDW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // 外部 I 腿（canonical ch_stream 语义，扁平端口）
        StreamOutPorts<PA> i_a{"i_a_"};
        StreamInPorts<PR> i_r{"i_r_"};
        // 外部 D 腿
        StreamOutPorts<PA> d_a{"d_a_"};
        StreamOutPorts<PDW> d_dw{"d_dw_"};
        StreamInPorts<PR> d_r{"d_r_"};
        // 观测
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> data_err{"data_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
        ch_out<ch_uint<Isa::kPcW>> obs_pc{"obs_pc"};
        ch_out<ch_uint<32>> obs_instret{"obs_instret"};
    )

    ChCpuCoreT(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_core")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        ch::ch_module<ChPcRegT<Isa>> pc{"pc"};
        ch::ch_module<ChFetchUnitT<Isa, AW, IDW, DW, SW>> fetch{"fetch"};
        ch::ch_module<ChIfStageT<Isa>> if_stage{"if_stage"};
        ch::ch_module<ChIdStageT<Isa>> id_stage{"id_stage"};
        ch::ch_module<ChExStageT<Isa>> ex_stage{"ex_stage"};
        ch::ch_module<ChMemStageT<Isa, AW, DW, SW>> mem_stage{"mem_stage"};
        ch::ch_module<ChWbStageT<Isa>> wb_stage{"wb_stage"};
        ch::ch_module<ChRegfileT<Isa>> rf{"rf"};
        using SysT = typename Isa::SystemState;
        ch::ch_module<SysT> sys{"sys"};
        ch::ch_module<ChDataUnitT<Isa, AW, IDW, DW, SW>> du{"du"};
        ch::ch_module<ChHazardT<Isa>> hazard{"hazard"};

        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // ── 外部 I 腿：core 端口 ↔ fetch 单元 ────────────────
        fetch.io().rst_n <<= rst_n;
        if_stage.io().rst_n <<= rst_n;
        id_stage.io().rst_n <<= rst_n;
        ex_stage.io().rst_n <<= rst_n;
        mem_stage.io().rst_n <<= rst_n;
        wb_stage.io().rst_n <<= rst_n;
        io().i_a.payload <<= fetch.io().a_out.payload;
        io().i_a.valid <<= fetch.io().a_out.valid;
        fetch.io().a_out.ready <<= io().i_a.ready;
        fetch.io().r_in.payload <<= ch_uint<StreamInPorts<PR>::W>(io().i_r.payload.impl());
        fetch.io().r_in.valid <<= ch_bool(io().i_r.valid.impl());
        io().i_r.ready <<= fetch.io().r_in.ready;

        // ── 外部 D 腿：core 端口 ↔ data unit ────────────────
        du.io().rst_n <<= rst_n;
        io().d_a.payload <<= du.io().a_out.payload;
        io().d_a.valid <<= du.io().a_out.valid;
        du.io().a_out.ready <<= io().d_a.ready;
        io().d_dw.payload <<= du.io().dw_out.payload;
        io().d_dw.valid <<= du.io().dw_out.valid;
        du.io().dw_out.ready <<= io().d_dw.ready;
        du.io().r_in.payload <<= ch_uint<StreamInPorts<PR>::W>(io().d_r.payload.impl());
        du.io().r_in.valid <<= ch_bool(io().d_r.valid.impl());
        io().d_r.ready <<= du.io().r_in.ready;

        // ── 级间流（ch_stream<StagePayload> 语义：valid/ready/payload 直连）──
        wire_stream(fetch.io().out, if_stage.io().in);
        wire_stream(if_stage.io().out, id_stage.io().in);
        wire_stream(id_stage.io().out, ex_stage.io().in);
        wire_stream(ex_stage.io().out, mem_stage.io().in);
        wire_stream(mem_stage.io().out, wb_stage.io().in);

        // ── regfile（显式共享状态口）─────────────────────────
        rf.io().rs1 <<= ch_uint<Isa::kRegIdxW>(id_stage.io().rf_rs1.impl());
        rf.io().rs2 <<= ch_uint<Isa::kRegIdxW>(id_stage.io().rf_rs2.impl());
        id_stage.io().rf_rs1_data <<= rf.io().rs1_data;
        id_stage.io().rf_rs2_data <<= rf.io().rs2_data;
        rf.io().wb_we <<= ch_bool(wb_stage.io().rf_we.impl());
        rf.io().wb_rd <<= ch_uint<Isa::kRegIdxW>(wb_stage.io().rf_rd.impl());
        rf.io().wb_data <<= ch_uint<Isa::kXlen>(wb_stage.io().rf_wdata.impl());

        // ── SystemState（显式共享状态口 + trap 写序列）─────────
        sys.io().rst_n <<= rst_n;
        sys.io().raddr <<= ch_uint<Isa::kSysAddrW>(id_stage.io().sys_raddr.impl());
        id_stage.io().sys_rdata <<= sys.io().rdata;
        sys.io().we <<= ch_bool(wb_stage.io().sys_we.impl());
        sys.io().waddr <<= ch_uint<Isa::kSysAddrW>(wb_stage.io().sys_waddr.impl());
        sys.io().wdata <<= ch_uint<Isa::kSysDataW>(wb_stage.io().sys_wdata.impl());
        sys.io().tr_we <<= ch_bool(wb_stage.io().sys_tr_we.impl());
        sys.io().tr_waddr <<= ch_uint<Isa::kSysAddrW>(wb_stage.io().sys_tr_waddr.impl());
        sys.io().tr_wdata <<= ch_uint<Isa::kSysDataW>(wb_stage.io().sys_tr_wdata.impl());
        sys.io().commit <<= ch_bool(wb_stage.io().commit.impl());
        wb_stage.io().sys_trap_target <<= ch_uint<Isa::kPcW>(sys.io().trap_target.impl());

        // ── MEM ↔ DataUnit 请求/响应 ─────────────────────────
        du.io().req_valid <<= ch_bool(mem_stage.io().mem_req_valid.impl());
        du.io().req_write <<= ch_bool(mem_stage.io().mem_req_write.impl());
        du.io().req_addr <<= ch_uint<AW>(mem_stage.io().mem_req_addr.impl());
        du.io().req_wdata <<= ch_uint<DW>(mem_stage.io().mem_req_wdata.impl());
        du.io().req_mask <<= ch_uint<SW>(mem_stage.io().mem_req_mask.impl());
        mem_stage.io().mem_req_ready <<= du.io().req_ready;
        mem_stage.io().mem_rsp_valid <<= du.io().rsp_valid;
        mem_stage.io().mem_rsp_rdata <<= du.io().rsp_rdata;
        mem_stage.io().mem_rsp_err <<= du.io().rsp_err;

        // ── 控制面：trap > branch_flush > stall ──────────────
        const ch_bool trap_flush = ch_bool(wb_stage.io().trap_redirect.impl());
        const ch_uint<Isa::kPcW> trap_target =
            ch_uint<Isa::kPcW>(wb_stage.io().trap_target.impl());
        const ch_bool branch_flush = ch_bool(ex_stage.io().taken.impl()) & !trap_flush;
        const ch_uint<Isa::kPcW> branch_target =
            ch_uint<Isa::kPcW>(ex_stage.io().target.impl());
        const ch_bool flush_young = branch_flush | trap_flush;

        fetch.io().redirect <<= flush_young;
        if_stage.io().flush <<= flush_young;
        id_stage.io().flush <<= flush_young;
        ex_stage.io().flush <<= trap_flush;
        mem_stage.io().flush <<= trap_flush;

        pc.io().rst_n <<= rst_n;
        pc.io().trap_redirect <<= trap_flush;
        pc.io().trap_target <<= trap_target;
        pc.io().branch_redirect <<= branch_flush;
        pc.io().branch_target <<= branch_target;
        fetch.io().pc_in <<= ch_uint<Isa::kPcW>(pc.io().pc.impl());

        // IF→ID 真正握手成功时 PC 前进（推进一指令）
        const ch_bool if_id_fire =
            ch_bool(if_stage.io().out.valid.impl()) &
            ch_bool(id_stage.io().in.ready.impl());
        pc.io().seq_advance <<= if_id_fire & !flush_young;

        // ── hazard（纯 stall；针对 ID 输入 token）────────────
        hazard.io().in_valid <<= ch_bool(if_stage.io().out.valid.impl());
        hazard.io().rs1 <<= ch_uint<Isa::kRegIdxW>(id_stage.io().cur_rs1.impl());
        hazard.io().rs2 <<= ch_uint<Isa::kRegIdxW>(id_stage.io().cur_rs2.impl());
        hazard.io().in_key_valid <<= ch_bool(id_stage.io().cur_key_valid.impl());
        hazard.io().in_key <<= ch_uint<Isa::kHazardKeyW>(id_stage.io().cur_key.impl());
        hazard.io().id_valid <<= ch_bool(id_stage.io().out.valid.impl());
        hazard.io().id_we <<= ch_bool(id_stage.io().tok_dest_we.impl());
        hazard.io().id_rd <<= ch_uint<Isa::kRegIdxW>(id_stage.io().tok_dest_idx.impl());
        hazard.io().id_key_valid <<= ch_bool(id_stage.io().tok_key_valid.impl());
        hazard.io().id_key <<= ch_uint<Isa::kHazardKeyW>(id_stage.io().tok_key.impl());
        hazard.io().ex_valid <<= ch_bool(ex_stage.io().out.valid.impl());
        hazard.io().ex_we <<= ch_bool(ex_stage.io().tok_dest_we.impl());
        hazard.io().ex_rd <<= ch_uint<Isa::kRegIdxW>(ex_stage.io().tok_dest_idx.impl());
        hazard.io().ex_key_valid <<= ch_bool(ex_stage.io().tok_key_valid.impl());
        hazard.io().ex_key <<= ch_uint<Isa::kHazardKeyW>(ex_stage.io().tok_key.impl());
        hazard.io().mem_pending <<= ch_bool(mem_stage.io().haz_token_pending.impl());
        hazard.io().mem_we <<= ch_bool(mem_stage.io().haz_token_we.impl());
        hazard.io().mem_rd <<= ch_uint<Isa::kRegIdxW>(mem_stage.io().haz_token_rd.impl());
        hazard.io().mem_key_valid <<=
            ch_bool(mem_stage.io().haz_token_valid.impl()) &
            ch_bool(mem_stage.io().haz_token_key_valid.impl());
        hazard.io().mem_key <<=
            ch_uint<Isa::kHazardKeyW>(mem_stage.io().haz_token_key.impl());
        id_stage.io().stall <<= hazard.io().stall;

        // ── 观测口 / instret ────────────────────────────────
        ch_reg<ch_uint<32>> instret(ch_uint<32>(0_d), "instret");
        instret->next = select(!rst_n, ch_uint<32>(0_d),
                               select(ch_bool(wb_stage.io().commit.impl()),
                                      instret + ch_uint<32>(1_d), instret));
        io().obs_pc <<= ch_uint<Isa::kPcW>(pc.io().pc.impl());
        io().obs_instret <<= instret;
        io().fetch_err <<= fetch.io().fetch_err;
        io().data_err <<= du.io().data_err;
        io().opcode_err <<= fetch.io().opcode_err | du.io().opcode_err;
    }
};

} // namespace ch::ch_cpu

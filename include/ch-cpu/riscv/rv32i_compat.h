#pragma once
// include/ch-cpu/riscv/rv32i_compat.h —— RV32I aliases + legacy port facades
// ADR-097 D3/D5：旧 ChCpu* 类名/端口面/常量/默认实例名保持兼容。
#include "ch.hpp"
#include "component.h"
#include "module.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/core/stream_ports.h"
#include "ch-cpu/core/payload_codec.h"
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/core/channel_adapter.h"
#include "ch-cpu/core/isa_contract.h"
#include "ch-cpu/core/pc_reg.h"
#include "ch-cpu/core/regfile.h"
#include "ch-cpu/core/fetch_unit.h"
#include "ch-cpu/core/data_unit.h"
#include "ch-cpu/core/hazard_unit.h"
#include "ch-cpu/core/stages.h"
#include "ch-cpu/core/pipeline_core.h"
#include "ch-cpu/riscv/rv32i_isa.h"
#include "ch-cpu/riscv/rv32i_payloads.h"
#include "ch-cpu/riscv/rv32i_mem_map.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_bool;
using ch::core::ch_uint;

// ── aliases ─────────────────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
using ChFetchUnit = ChFetchUnitT<Rv32iIsa, AW, IDW, DW, SW>;
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
using ChDataUnit = ChDataUnitT<Rv32iIsa, AW, IDW, DW, SW>;
using ChCpuPc = ChPcRegT<Rv32iIsa>;
using ChCpuRegfile = ChRegfileT<Rv32iIsa>;
using ChIfStage = ChIfStageT<Rv32iIsa>;
using ChCpuCore = ChCpuCoreT<Rv32iIsa>;

// Contract conformance: concrete stateful module types used by the generic core
static_assert(sizeof(ch::ch_module<Rv32iSystemState>) > 0,
              "Rv32iSystemState module type MUST be complete");
static_assert(sizeof(ch::ch_module<Rv32iExceptionUnit>) > 0,
              "Rv32iExceptionUnit module type MUST be complete");

// ── legacy ChIdStage facade (old port surface) ─────────────────
class ChIdStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> stall{"stall"};
        StreamInPorts<IfIdPayload> in{"in_"};
        StreamOutPorts<IdExPayload> out{"out_"};
        ch_out<ch_uint<5>> rf_rs1{"rf_rs1"};
        ch_out<ch_uint<5>> rf_rs2{"rf_rs2"};
        ch_in<ch_uint<32>> rf_rs1_data{"rf_rs1_data"};
        ch_in<ch_uint<32>> rf_rs2_data{"rf_rs2_data"};
        ch_out<ch_uint<12>> csr_raddr{"csr_raddr"};
        ch_in<ch_uint<32>> csr_rdata{"csr_rdata"};
        ch_out<ch_uint<5>> cur_rs1{"cur_rs1"};
        ch_out<ch_uint<5>> cur_rs2{"cur_rs2"};
        ch_out<ch_bool> cur_is_csr{"cur_is_csr"};
        ch_out<ch_bool> tok_rd_we{"tok_rd_we"};
        ch_out<ch_uint<5>> tok_rd{"tok_rd"};
        ch_out<ch_bool> tok_is_csr{"tok_is_csr"};
        ch_out<ch_uint<12>> tok_csr_addr{"tok_csr_addr"};
    )
    ChIdStage(ch::Component *parent = nullptr, const std::string &name = "ch_id_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChIdStageT<Rv32iIsa>> g{"g"};
        g.io().rst_n <<= ch_bool(io().rst_n.impl());
        g.io().flush <<= ch_bool(io().flush.impl());
        g.io().stall <<= ch_bool(io().stall.impl());
        g.io().in.payload <<= ch_uint<StreamInPorts<IfIdPayload>::W>(io().in.payload.impl());
        g.io().in.valid <<= ch_bool(io().in.valid.impl());
        io().in.ready <<= ch_bool(g.io().in.ready.impl());
        io().out.payload <<= ch_uint<StreamOutPorts<IdExPayload>::W>(g.io().out.payload.impl());
        io().out.valid <<= ch_bool(g.io().out.valid.impl());
        g.io().out.ready <<= ch_bool(io().out.ready.impl());

        io().rf_rs1 <<= ch_uint<5>(g.io().rf_rs1.impl());
        io().rf_rs2 <<= ch_uint<5>(g.io().rf_rs2.impl());
        g.io().rf_rs1_data <<= ch_uint<32>(io().rf_rs1_data.impl());
        g.io().rf_rs2_data <<= ch_uint<32>(io().rf_rs2_data.impl());
        io().csr_raddr <<= ch_uint<12>(g.io().sys_raddr.impl());
        g.io().sys_rdata <<= ch_uint<32>(io().csr_rdata.impl());
        io().cur_rs1 <<= ch_uint<5>(g.io().cur_rs1.impl());
        io().cur_rs2 <<= ch_uint<5>(g.io().cur_rs2.impl());
        io().cur_is_csr <<= ch_bool(g.io().cur_key_valid.impl());
        io().tok_rd_we <<= ch_bool(g.io().tok_dest_we.impl());
        io().tok_rd <<= ch_uint<5>(g.io().tok_dest_idx.impl());
        io().tok_is_csr <<= ch_bool(g.io().tok_key_valid.impl());
        io().tok_csr_addr <<= ch_uint<12>(g.io().tok_key.impl());
    }
};

// ── legacy ChExStage facade ────────────────────────────────────
class ChExStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<IdExPayload> in{"in_"};
        StreamOutPorts<ExMemPayload> out{"out_"};
        ch_out<ch_bool> taken{"taken"};
        ch_out<ch_uint<32>> target{"target"};
        ch_out<ch_bool> tok_rd_we{"tok_rd_we"};
        ch_out<ch_uint<5>> tok_rd{"tok_rd"};
        ch_out<ch_bool> tok_is_csr{"tok_is_csr"};
        ch_out<ch_uint<12>> tok_csr_addr{"tok_csr_addr"};
    )
    ChExStage(ch::Component *parent = nullptr, const std::string &name = "ch_ex_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChExStageT<Rv32iIsa>> g{"g"};
        g.io().rst_n <<= ch_bool(io().rst_n.impl());
        g.io().flush <<= ch_bool(io().flush.impl());
        g.io().in.payload <<= ch_uint<StreamInPorts<IdExPayload>::W>(io().in.payload.impl());
        g.io().in.valid <<= ch_bool(io().in.valid.impl());
        io().in.ready <<= ch_bool(g.io().in.ready.impl());
        io().out.payload <<= ch_uint<StreamOutPorts<ExMemPayload>::W>(g.io().out.payload.impl());
        io().out.valid <<= ch_bool(g.io().out.valid.impl());
        g.io().out.ready <<= ch_bool(io().out.ready.impl());
        io().taken <<= ch_bool(g.io().taken.impl());
        io().target <<= ch_uint<32>(g.io().target.impl());
        io().tok_rd_we <<= ch_bool(g.io().tok_dest_we.impl());
        io().tok_rd <<= ch_uint<5>(g.io().tok_dest_idx.impl());
        io().tok_is_csr <<= ch_bool(g.io().tok_key_valid.impl());
        io().tok_csr_addr <<= ch_uint<12>(g.io().tok_key.impl());
    }
};

// ── legacy ChMemStage facade ───────────────────────────────────
class ChMemStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<ExMemPayload> in{"in_"};
        StreamOutPorts<MemWbPayload> out{"out_"};
        ch_out<ch_bool> mem_req_valid{"mem_req_valid"};
        ch_in<ch_bool> mem_req_ready{"mem_req_ready"};
        ch_out<ch_bool> mem_req_write{"mem_req_write"};
        ch_out<ch_uint<32>> mem_req_addr{"mem_req_addr"};
        ch_out<ch_uint<32>> mem_req_wdata{"mem_req_wdata"};
        ch_out<ch_uint<4>> mem_req_mask{"mem_req_mask"};
        ch_in<ch_bool> mem_rsp_valid{"mem_rsp_valid"};
        ch_in<ch_uint<32>> mem_rsp_rdata{"mem_rsp_rdata"};
        ch_in<ch_bool> mem_rsp_err{"mem_rsp_err"};
        ch_out<ch_bool> haz_token_valid{"haz_token_valid"};
        ch_out<ch_bool> haz_token_pending{"haz_token_pending"};
        ch_out<ch_bool> haz_token_we{"haz_token_we"};
        ch_out<ch_uint<5>> haz_token_rd{"haz_token_rd"};
        ch_out<ch_bool> haz_token_is_csr{"haz_token_is_csr"};
        ch_out<ch_uint<12>> haz_token_csr_addr{"haz_token_csr_addr"};
    )
    ChMemStage(ch::Component *parent = nullptr, const std::string &name = "ch_mem_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChMemStageT<Rv32iIsa, 32, 32, 4>> g{"g"};
        g.io().rst_n <<= ch_bool(io().rst_n.impl());
        g.io().flush <<= ch_bool(io().flush.impl());
        g.io().in.payload <<= ch_uint<StreamInPorts<ExMemPayload>::W>(io().in.payload.impl());
        g.io().in.valid <<= ch_bool(io().in.valid.impl());
        io().in.ready <<= ch_bool(g.io().in.ready.impl());
        io().out.payload <<= ch_uint<StreamOutPorts<MemWbPayload>::W>(g.io().out.payload.impl());
        io().out.valid <<= ch_bool(g.io().out.valid.impl());
        g.io().out.ready <<= ch_bool(io().out.ready.impl());
        io().mem_req_valid <<= ch_bool(g.io().mem_req_valid.impl());
        g.io().mem_req_ready <<= ch_bool(io().mem_req_ready.impl());
        io().mem_req_write <<= ch_bool(g.io().mem_req_write.impl());
        io().mem_req_addr <<= ch_uint<32>(g.io().mem_req_addr.impl());
        io().mem_req_wdata <<= ch_uint<32>(g.io().mem_req_wdata.impl());
        io().mem_req_mask <<= ch_uint<4>(g.io().mem_req_mask.impl());
        g.io().mem_rsp_valid <<= ch_bool(io().mem_rsp_valid.impl());
        g.io().mem_rsp_rdata <<= ch_uint<32>(io().mem_rsp_rdata.impl());
        g.io().mem_rsp_err <<= ch_bool(io().mem_rsp_err.impl());
        io().haz_token_valid <<= ch_bool(g.io().haz_token_valid.impl());
        io().haz_token_pending <<= ch_bool(g.io().haz_token_pending.impl());
        io().haz_token_we <<= ch_bool(g.io().haz_token_we.impl());
        io().haz_token_rd <<= ch_uint<5>(g.io().haz_token_rd.impl());
        io().haz_token_is_csr <<= ch_bool(g.io().haz_token_key_valid.impl());
        io().haz_token_csr_addr <<= ch_uint<12>(g.io().haz_token_key.impl());
    }
};

// ── legacy ChWbStage facade ────────────────────────────────────
class ChWbStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        StreamInPorts<MemWbPayload> in{"in_"};
        ch_out<ch_bool> rf_we{"rf_we"};
        ch_out<ch_uint<5>> rf_rd{"rf_rd"};
        ch_out<ch_uint<32>> rf_wdata{"rf_wdata"};
        ch_out<ch_bool> csr_we{"csr_we"};
        ch_out<ch_uint<12>> csr_waddr{"csr_waddr"};
        ch_out<ch_uint<32>> csr_wdata{"csr_wdata"};
        ch_out<ch_bool> tr_mepc_we{"tr_mepc_we"};
        ch_out<ch_uint<32>> tr_mepc_val{"tr_mepc_val"};
        ch_out<ch_bool> tr_mcause_we{"tr_mcause_we"};
        ch_out<ch_uint<32>> tr_mcause_val{"tr_mcause_val"};
        ch_in<ch_uint<32>> csr_mtvec{"csr_mtvec"};
        ch_out<ch_bool> commit{"commit"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )
    ChWbStage(ch::Component *parent = nullptr, const std::string &name = "ch_wb_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChWbStageT<Rv32iIsa>> g{"g"};
        g.io().rst_n <<= ch_bool(io().rst_n.impl());
        g.io().in.payload <<= ch_uint<StreamInPorts<MemWbPayload>::W>(io().in.payload.impl());
        g.io().in.valid <<= ch_bool(io().in.valid.impl());
        io().in.ready <<= ch_bool(g.io().in.ready.impl());
        io().rf_we <<= ch_bool(g.io().rf_we.impl());
        io().rf_rd <<= ch_uint<5>(g.io().rf_rd.impl());
        io().rf_wdata <<= ch_uint<32>(g.io().rf_wdata.impl());
        io().csr_we <<= ch_bool(g.io().sys_we.impl());
        io().csr_waddr <<= ch_uint<12>(g.io().sys_waddr.impl());
        io().csr_wdata <<= ch_uint<32>(g.io().sys_wdata.impl());
        const ch_bool tr_we = ch_bool(g.io().sys_tr_we.impl());
        const ch_uint<12> tr_waddr = ch_uint<12>(g.io().sys_tr_waddr.impl());
        const ch_uint<32> tr_wdata = ch_uint<32>(g.io().sys_tr_wdata.impl());
        io().tr_mepc_we <<= tr_we & (tr_waddr == ch_uint<12>(kCsrMepc));
        io().tr_mepc_val <<= tr_wdata;
        io().tr_mcause_we <<= tr_we & (tr_waddr == ch_uint<12>(kCsrMcause));
        io().tr_mcause_val <<= tr_wdata;
        g.io().sys_trap_target <<= ch_uint<32>(io().csr_mtvec.impl());
        io().commit <<= ch_bool(g.io().commit.impl());
        io().trap_redirect <<= ch_bool(g.io().trap_redirect.impl());
        io().trap_target <<= ch_uint<32>(g.io().trap_target.impl());
    }
};

// ── legacy ChCpuHazard facade ──────────────────────────────────
class ChCpuHazard : public ch::Component {
public:
    __io(
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_in<ch_uint<5>> rs1{"rs1"};
        ch_in<ch_uint<5>> rs2{"rs2"};
        ch_in<ch_bool> id_valid{"id_valid"};
        ch_in<ch_bool> id_we{"id_we"};
        ch_in<ch_uint<5>> id_rd{"id_rd"};
        ch_in<ch_bool> ex_valid{"ex_valid"};
        ch_in<ch_bool> ex_we{"ex_we"};
        ch_in<ch_uint<5>> ex_rd{"ex_rd"};
        ch_in<ch_bool> mem_pending{"mem_pending"};
        ch_in<ch_bool> mem_we{"mem_we"};
        ch_in<ch_uint<5>> mem_rd{"mem_rd"};
        ch_in<ch_bool> in_is_csr{"in_is_csr"};
        ch_in<ch_uint<12>> in_csr_addr{"in_csr_addr"};
        ch_in<ch_bool> id_csr{"id_csr"};
        ch_in<ch_uint<12>> id_csr_addr{"id_csr_addr"};
        ch_in<ch_bool> ex_csr{"ex_csr"};
        ch_in<ch_uint<12>> ex_csr_addr{"ex_csr_addr"};
        ch_in<ch_bool> mem_csr{"mem_csr"};
        ch_in<ch_uint<12>> mem_csr_addr{"mem_csr_addr"};
        ch_out<ch_bool> stall{"stall"};
    )
    ChCpuHazard(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_hazard")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChHazardT<Rv32iIsa>> h{"hazard"};
        h.io().in_valid <<= ch_bool(io().in_valid.impl());
        h.io().rs1 <<= ch_uint<5>(io().rs1.impl());
        h.io().rs2 <<= ch_uint<5>(io().rs2.impl());
        h.io().in_key_valid <<= ch_bool(io().in_is_csr.impl());
        h.io().in_key <<= ch_uint<12>(io().in_csr_addr.impl());
        h.io().id_valid <<= ch_bool(io().id_valid.impl());
        h.io().id_we <<= ch_bool(io().id_we.impl());
        h.io().id_rd <<= ch_uint<5>(io().id_rd.impl());
        h.io().id_key_valid <<= ch_bool(io().id_csr.impl());
        h.io().id_key <<= ch_uint<12>(io().id_csr_addr.impl());
        h.io().ex_valid <<= ch_bool(io().ex_valid.impl());
        h.io().ex_we <<= ch_bool(io().ex_we.impl());
        h.io().ex_rd <<= ch_uint<5>(io().ex_rd.impl());
        h.io().ex_key_valid <<= ch_bool(io().ex_csr.impl());
        h.io().ex_key <<= ch_uint<12>(io().ex_csr_addr.impl());
        h.io().mem_pending <<= ch_bool(io().mem_pending.impl());
        h.io().mem_we <<= ch_bool(io().mem_we.impl());
        h.io().mem_rd <<= ch_uint<5>(io().mem_rd.impl());
        h.io().mem_key_valid <<= ch_bool(io().mem_csr.impl());
        h.io().mem_key <<= ch_uint<12>(io().mem_csr_addr.impl());
        io().stall <<= ch_bool(h.io().stall.impl());
    }
};

} // namespace ch::ch_cpu

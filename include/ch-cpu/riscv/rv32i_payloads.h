#pragma once
// include/ch-cpu/riscv/rv32i_payloads.h —— RV32I 级间 StagePayload bundles
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_uint;

// ── ID/EX ────────────────────────────────────────────────────────
struct IdExPayload : public bundle_base<IdExPayload> {
    using Self = IdExPayload;
    ch_uint<32> pc;
    ch_uint<32> rs1_val;
    ch_uint<32> rs2_val;
    ch_uint<5> rd;
    ch_uint<32> imm;
    ch_uint<4> alu_op;
    ch_uint<2> a_sel;
    ch_uint<2> b_sel;
    ch_bool rd_we;
    ch_uint<3> funct3;
    ch_bool is_load;
    ch_bool is_store;
    ch_bool is_branch;
    ch_uint<3> branch_f3;
    ch_bool is_jal;
    ch_bool is_jalr;
    ch_bool is_csr;
    ch_uint<2> csr_op;
    ch_uint<12> csr_addr;
    ch_bool csr_imm;
    ch_uint<5> csr_zimm;
    ch_uint<32> csr_old;
    ch_uint<2> illegal_reason;
    ch_uint<2> sys_trap_kind;
    CH_BUNDLE_FIELDS_T(pc, rs1_val, rs2_val, rd, imm, alu_op, a_sel, b_sel, funct3, rd_we,
                       is_load, is_store, is_branch, branch_f3, is_jal, is_jalr,
                       is_csr, csr_op, csr_addr, csr_imm, csr_zimm, csr_old,
                       illegal_reason, sys_trap_kind)
};

// ── EX/MEM ───────────────────────────────────────────────────────
struct ExMemPayload : public bundle_base<ExMemPayload> {
    using Self = ExMemPayload;
    ch_uint<32> pc;
    ch_uint<32> result;
    ch_uint<32> store_data;
    ch_uint<5> rd;
    ch_bool rd_we;
    ch_bool is_load;
    ch_bool is_store;
    ch_uint<3> funct3;
    ch_bool is_csr;
    ch_uint<2> csr_op;
    ch_uint<12> csr_addr;
    ch_uint<32> csr_src;
    ch_uint<32> csr_old;
    ch_uint<2> illegal_reason;
    ch_uint<2> sys_trap_kind;
    CH_BUNDLE_FIELDS_T(pc, result, store_data, rd, rd_we, is_load, is_store, funct3,
                       is_csr, csr_op, csr_addr, csr_src, csr_old, illegal_reason,
                       sys_trap_kind)
};

// ── MEM/WB ───────────────────────────────────────────────────────
struct MemWbPayload : public bundle_base<MemWbPayload> {
    using Self = MemWbPayload;
    ch_uint<32> pc;
    ch_uint<32> result;
    ch_uint<5> rd;
    ch_bool rd_we;
    ch_bool is_csr;
    ch_uint<2> csr_op;
    ch_uint<12> csr_addr;
    ch_uint<32> csr_src;
    ch_uint<32> csr_old;
    ch_uint<2> illegal_reason;
    ch_uint<2> sys_trap_kind;
    CH_BUNDLE_FIELDS_T(pc, result, rd, rd_we, is_csr, csr_op, csr_addr, csr_src,
                       csr_old, illegal_reason, sys_trap_kind)
};

} // namespace ch::ch_cpu

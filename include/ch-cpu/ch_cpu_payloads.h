#pragma once
// include/ch-cpu/ch_cpu_payloads.h —— 级间 StagePayload bundles + 流端口扁平包装
// ADR-096 D4 / D7 R1：
//   · 级间数据面 = ch_stream<StagePayload> 语义（组件端口 = 扁平 bits/valid/ready，
//     父层以 ch_stream<Payload> 接线）
//   · payload = bundle_base + CH_BUNDLE_FIELDS_T（ADR-091 D3.1）；禁止 ch_reg<Bundle>
//     （寄存用 serialize/deserialize 为 ch_uint<W>）
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::get_bundle_width;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

// ── 流端口扁平包装（组件 IO 用）──────────────────────────────────
template <typename P> struct StreamOutPorts {
    static constexpr unsigned W = get_bundle_width<P>();
    ch_out<ch_uint<W>> payload{"payload"};
    ch_out<ch_bool> valid{"valid"};
    ch_in<ch_bool> ready{"ready"};
    explicit StreamOutPorts(const std::string &p = "")
        : payload{p + "payload"}, valid{p + "valid"}, ready{p + "ready"} {}
};
template <typename P> struct StreamInPorts {
    static constexpr unsigned W = get_bundle_width<P>();
    ch_in<ch_uint<W>> payload{"payload"};
    ch_in<ch_bool> valid{"valid"};
    ch_out<ch_bool> ready{"ready"};
    explicit StreamInPorts(const std::string &p = "")
        : payload{p + "payload"}, valid{p + "valid"}, ready{p + "ready"} {}
};

// ── IF/ID：取回的一条指令 ────────────────────────────────────────
struct IfIdPayload : public bundle_base<IfIdPayload> {
    using Self = IfIdPayload;
    ch_uint<32> pc;
    ch_uint<32> instr;
    CH_BUNDLE_FIELDS_T(pc, instr)
};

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
    ch_uint<5> rs1_idx;
    ch_uint<5> rs2_idx;
    CH_BUNDLE_FIELDS_T(pc, rs1_val, rs2_val, rd, imm, alu_op, a_sel, b_sel, funct3, rd_we,
                       is_load, is_store, is_branch, branch_f3, is_jal, is_jalr,
                       is_csr, csr_op, csr_addr, csr_imm, csr_zimm, csr_old,
                       illegal_reason, sys_trap_kind, rs1_idx, rs2_idx)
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

// 取指单元输出与 IF 输入同形（IfIdPayload）

} // namespace ch::ch_cpu

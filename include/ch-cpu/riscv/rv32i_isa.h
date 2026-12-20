#pragma once
// include/ch-cpu/riscv/rv32i_isa.h —— RV32I ISA adapter (traits + hooks)
// ADR-097 D2：Isa contract implementation; single-source with decoder/ALU/CSR components.
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/core/isa_contract.h"
#include "ch-cpu/riscv/rv32i_mem_map.h"
#include "ch-cpu/riscv/rv32i_payloads.h"
#include "ch-cpu/riscv/rv32i_alu.h"
#include "ch-cpu/riscv/rv32i_decoder.h"
#include "ch-cpu/riscv/rv32i_csr.h"
#include "ch-cpu/riscv/rv32i_exception.h"
#include <cstdint>

namespace ch::ch_cpu {

using ch::core::bits;
using ch::core::ch_bool;
using ch::core::shl;
using ch::core::select;
using ch::core::sext;
using ch::core::zext;
using ch::core::ch_uint;

struct Rv32iSrcIndices {
    ch_uint<5> rs1, rs2;
};
struct Rv32iSysReadReq {
    ch_bool en;
    ch_uint<12> addr;
};
struct Rv32iDepKey {
    ch_bool valid;
    ch_uint<12> key;
};
struct Rv32iHazardDst {
    ch_bool we;
    ch_uint<5> rd;
};
struct Rv32iExResult {
    ExMemPayload em;
    ch_bool taken;
    ch_uint<32> target;
};
struct Rv32iWbAction {
    ch_bool is_freeze, is_trap, reg_we, commit;
    ch_uint<5> reg_rd;
    ch_uint<32> reg_wdata;
    ch_bool sys_we;
    ch_uint<12> sys_waddr;
    ch_uint<32> sys_wdata;
    ch_uint<32> trap_pc;
    ch_uint<32> trap_cause;
};

struct Rv32iIsa {
    // ── traits ──────────────────────────────────────────────────
    static constexpr unsigned kXlen = 32;
    static constexpr unsigned kRegIdxW = 5;
    static constexpr unsigned kNumRegs = 32;
    static constexpr bool kHasZeroReg = true;
    static constexpr unsigned kZeroRegIdx = 0;
    static constexpr unsigned kInstrW = 32;
    static constexpr unsigned kPcW = 32;
    static constexpr unsigned kPcStep = 4;
    static constexpr uint32_t kPcReset = 0x80000000u;
    static constexpr unsigned kDataBytes = 4;
    static constexpr unsigned kSysAddrW = 12;
    static constexpr unsigned kSysDataW = 32;
    static constexpr unsigned kHazardKeyW = 12;
    static constexpr unsigned kCauseW = 32;

    // ── payload / stateful component types ──────────────────────
    using Decoded = Rv32iDecoded;
    using IdExPayload = ::ch::ch_cpu::IdExPayload;
    using ExMemPayload = ::ch::ch_cpu::ExMemPayload;
    using MemWbPayload = ::ch::ch_cpu::MemWbPayload;
    using SystemState = Rv32iSystemState;
    using ExceptionUnit = Rv32iExceptionUnit;

    // ── hooks ───────────────────────────────────────────────────
    static Decoded decode(const ch_uint<32> &instr) { return rv32i_decode(instr); }

    static Rv32iSrcIndices dec_src(const Decoded &d) {
        return Rv32iSrcIndices{ch_uint<5>(d.rs1.impl()), ch_uint<5>(d.rs2.impl())};
    }
    static Rv32iSysReadReq dec_sys_read(const Decoded &d) {
        return Rv32iSysReadReq{ch_bool(d.is_csr.impl()), ch_uint<12>(d.csr_addr.impl())};
    }
    static Rv32iDepKey dec_key(const Decoded &d) {
        return Rv32iDepKey{ch_bool(d.is_csr.impl()), ch_uint<12>(d.csr_addr.impl())};
    }

    static IdExPayload make_idex(const Decoded &d, ch_uint<32> pc,
                                 ch_uint<32> rs1_val, ch_uint<32> rs2_val,
                                 ch_uint<32> sys_rdata) {
        IdExPayload p;
        p.pc = pc;
        p.rs1_val = rs1_val;
        p.rs2_val = rs2_val;
        p.rd = ch_uint<5>(d.rd.impl());
        p.imm = ch_uint<32>(d.imm.impl());
        p.alu_op = ch_uint<4>(d.alu_op.impl());
        p.a_sel = ch_uint<2>(d.a_sel.impl());
        p.b_sel = ch_uint<2>(d.b_sel.impl());
        p.funct3 = ch_uint<3>(d.funct3.impl());
        p.rd_we = ch_bool(d.rd_we.impl());
        p.is_load = ch_bool(d.is_load.impl());
        p.is_store = ch_bool(d.is_store.impl());
        p.is_branch = ch_bool(d.is_branch.impl());
        p.branch_f3 = ch_uint<3>(d.branch_f3.impl());
        p.is_jal = ch_bool(d.is_jal.impl());
        p.is_jalr = ch_bool(d.is_jalr.impl());
        p.is_csr = ch_bool(d.is_csr.impl());
        p.csr_op = ch_uint<2>(d.csr_op.impl());
        p.csr_addr = ch_uint<12>(d.csr_addr.impl());
        p.csr_imm = ch_bool(d.csr_imm.impl());
        p.csr_zimm = ch_uint<5>(d.csr_zimm.impl());
        p.csr_old = ch_uint<32>(sys_rdata.impl());
        p.illegal_reason = ch_uint<2>(d.illegal_reason.impl());
        p.sys_trap_kind = ch_uint<2>(d.sys_trap_kind.impl());
        return p;
    }

    static Rv32iHazardDst dest_idex(const IdExPayload &p) {
        return Rv32iHazardDst{ch_bool(p.rd_we.impl()), ch_uint<5>(p.rd.impl())};
    }
    static Rv32iDepKey key_idex(const IdExPayload &p) {
        return Rv32iDepKey{ch_bool(p.is_csr.impl()), ch_uint<12>(p.csr_addr.impl())};
    }
    static Rv32iHazardDst dest_exmem(const ExMemPayload &p) {
        return Rv32iHazardDst{ch_bool(p.rd_we.impl()), ch_uint<5>(p.rd.impl())};
    }
    static Rv32iDepKey key_exmem(const ExMemPayload &p) {
        return Rv32iDepKey{ch_bool(p.is_csr.impl()), ch_uint<12>(p.csr_addr.impl())};
    }
    static Rv32iHazardDst dest_memwb(const MemWbPayload &p) {
        return Rv32iHazardDst{ch_bool(p.rd_we.impl()), ch_uint<5>(p.rd.impl())};
    }
    static Rv32iDepKey key_memwb(const MemWbPayload &p) {
        return Rv32iDepKey{ch_bool(p.is_csr.impl()), ch_uint<12>(p.csr_addr.impl())};
    }

    static Rv32iExResult execute(const IdExPayload &p) {
        const ch_uint<32> a_val = select(
            p.a_sel == ch_uint<2>(0_d), p.rs1_val,
            select(p.a_sel == ch_uint<2>(1_d), p.pc, ch_uint<32>(0_d)));
        const ch_uint<32> b_val = select(
            p.b_sel == ch_uint<2>(0_d), p.rs2_val,
            select(p.b_sel == ch_uint<2>(1_d), p.imm, ch_uint<32>(0_d)));
        const Rv32iAluResult alu =
            rv32i_alu_comb(ch_uint<4>(p.alu_op.impl()), a_val, b_val);
        const ch_uint<32> y = alu.y;
        const ch_bool eq = alu.eq;
        const ch_bool lt = alu.lt;
        const ch_bool lt_u = alu.lt_u;

        const ch_bool bf0 = p.branch_f3 == ch_uint<3>(0_d);
        const ch_bool bf1 = p.branch_f3 == ch_uint<3>(1_d);
        const ch_bool bf4 = p.branch_f3 == ch_uint<3>(4_d);
        const ch_bool bf5 = p.branch_f3 == ch_uint<3>(5_d);
        const ch_bool bf6 = p.branch_f3 == ch_uint<3>(6_d);
        const ch_bool bf7 = p.branch_f3 == ch_uint<3>(7_d);
        ch_bool br_cond(false);
        br_cond = select(bf0, eq, br_cond);
        br_cond = select(bf1, !eq, br_cond);
        br_cond = select(bf4, lt, br_cond);
        br_cond = select(bf5, !lt, br_cond);
        br_cond = select(bf6, lt_u, br_cond);
        br_cond = select(bf7, !lt_u, br_cond);

        const ch_uint<32> pc4 = p.pc + ch_uint<32>(4_d);
        const ch_uint<32> branch_target = p.pc + p.imm;
        const ch_uint<32> jalr_sum = p.rs1_val + p.imm;
        const ch_uint<32> jalr_target = jalr_sum & ch_uint<32>(0xFFFFFFFE_h);
        const ch_uint<32> tgt = select(p.is_jalr, jalr_target, branch_target);
        const ch_bool is_taken = (p.is_branch & br_cond) | p.is_jal | p.is_jalr;

        const ch_uint<32> csr_src = select(p.csr_imm, zext<32>(p.csr_zimm), p.rs1_val);
        const ch_uint<32> result = select(
            p.is_jal | p.is_jalr, pc4,
            select(p.is_csr, ch_uint<32>(p.csr_old.impl()), y));

        ExMemPayload em;
        em.pc = p.pc;
        em.result = result;
        em.store_data = p.rs2_val;
        em.rd = p.rd;
        em.rd_we = p.rd_we;
        em.is_load = p.is_load;
        em.is_store = p.is_store;
        em.funct3 = p.funct3;
        em.is_csr = p.is_csr;
        em.csr_op = p.csr_op;
        em.csr_addr = p.csr_addr;
        em.csr_src = csr_src;
        em.csr_old = p.csr_old;
        em.illegal_reason = p.illegal_reason;
        em.sys_trap_kind = p.sys_trap_kind;

        Rv32iExResult res;
        res.em = em;
        res.taken = is_taken;
        res.target = tgt;
        return res;
    }

    template <unsigned AW, unsigned DW, unsigned SW>
    static MemReq<AW, DW, SW> mem_req(const ExMemPayload &p) {
        const ch_bool is_mem = ch_bool(p.is_load.impl()) | ch_bool(p.is_store.impl());
        const ch_uint<2> off = bits<1, 0>(p.result);
        const ch_bool is_sb = p.funct3 == ch_uint<3>(0_d);
        const ch_bool is_sh = p.funct3 == ch_uint<3>(1_d);
        ch_uint<4> smask(0_d);
        smask = select(is_sb, ch_uint<4>(1_d) << off, smask);
        smask = select(is_sh,
                       select(bits<1, 1>(p.result) == ch_uint<1>(1_d),
                              ch_uint<4>(12_d), ch_uint<4>(3_d)),
                       smask);
        smask = select(p.funct3 == ch_uint<3>(2_d), ch_uint<4>(15_d), smask);
        const ch_uint<5> shamt = zext<5>(off) << ch_uint<5>(3_d);
        const ch_uint<32> sdata =
            select(is_sb | is_sh, shl<32>(p.store_data, shamt), p.store_data);

        MemReq<AW, DW, SW> r;
        r.is_mem = is_mem;
        r.write = ch_bool(p.is_store.impl());
        r.is_load = ch_bool(p.is_load.impl());
        r.addr = ch_uint<AW>(p.result.impl());
        r.wdata = ch_uint<DW>(sdata.impl());
        r.mask = ch_uint<SW>(smask.impl());
        return r;
    }

    static MemWbPayload mem_capture(const ExMemPayload &p) {
        const ch_bool is_mem = ch_bool(p.is_load.impl()) | ch_bool(p.is_store.impl());
        MemWbPayload wb;
        wb.pc = p.pc;
        wb.result = select(is_mem, ch_uint<32>(0_d), p.result);
        wb.rd = p.rd;
        wb.rd_we = p.rd_we;
        wb.is_csr = p.is_csr;
        wb.csr_op = p.csr_op;
        // For mem tokens (is_csr=0) csr_addr/csr_old carry funct3/address for
        // the response-side load lane/extension transform (not observable as CSR).
        wb.csr_addr = select(is_mem, zext<12>(p.funct3), p.csr_addr);
        wb.csr_src = p.csr_src;
        wb.csr_old = select(is_mem, p.result, p.csr_old);
        wb.illegal_reason = p.illegal_reason;
        wb.sys_trap_kind = p.sys_trap_kind;
        return wb;
    }

    static MemWbPayload mem_rsp_update(const MemWbPayload &cur, ch_uint<32> rdata,
                                       ch_bool err, ch_bool is_load) {
        MemWbPayload upd = cur;
        const ch_uint<32> raw = ch_uint<32>(rdata.impl());
        const ch_uint<32> addr = ch_uint<32>(cur.csr_old.impl());
        const ch_uint<3> f3 = bits<2, 0>(ch_uint<12>(cur.csr_addr.impl()));
        const ch_uint<2> a_lo = bits<1, 0>(addr);
        const ch_uint<8> byte_sel = select(
            a_lo == ch_uint<2>(0_d), bits<7, 0>(raw),
            select(a_lo == ch_uint<2>(1_d), bits<15, 8>(raw),
                   select(a_lo == ch_uint<2>(2_d), bits<23, 16>(raw),
                          bits<31, 24>(raw))));
        const ch_uint<16> half_sel = select(
            (a_lo == ch_uint<2>(2_d)) | (a_lo == ch_uint<2>(3_d)),
            bits<31, 16>(raw), bits<15, 0>(raw));
        ch_uint<32> load_val = raw;
        load_val = select(f3 == ch_uint<3>(0_d), sext<32>(byte_sel), load_val);
        load_val = select(f3 == ch_uint<3>(4_d), zext<32>(byte_sel), load_val);
        load_val = select(f3 == ch_uint<3>(1_d), sext<32>(half_sel), load_val);
        load_val = select(f3 == ch_uint<3>(5_d), zext<32>(half_sel), load_val);

        const ch_bool isl = ch_bool(is_load.impl());
        upd.result = select(isl & !err, load_val, ch_uint<32>(cur.result.impl()));
        upd.rd_we = select(isl & err, ch_bool(false), ch_bool(cur.rd_we.impl()));
        return upd;
    }

    static Rv32iWbAction wb_decode(const MemWbPayload &p) {
        const ch_bool is_freeze = p.illegal_reason == ch_uint<2>(1_d);
        const ch_bool is_trap = (p.illegal_reason == ch_uint<2>(2_d)) |
                                (p.illegal_reason == ch_uint<2>(3_d)) |
                                (p.sys_trap_kind != ch_uint<2>(0_d));
        const ch_bool ecall = p.sys_trap_kind == ch_uint<2>(1_d);
        const ch_bool ebreak = p.sys_trap_kind == ch_uint<2>(2_d);
        const ch_uint<32> cause = select(ecall, ch_uint<32>(11_d),
                                          select(ebreak, ch_uint<32>(3_d),
                                                 ch_uint<32>(2_d)));

        const ch_bool src_nz = p.csr_src != ch_uint<32>(0_d);
        const ch_uint<32> csr_new = select(
            p.csr_op == ch_uint<2>(1_d), p.csr_src,
            select(p.csr_op == ch_uint<2>(2_d), p.csr_old | p.csr_src,
                   p.csr_old & ~p.csr_src));
        const ch_bool csr_write_ok =
            (p.csr_op == ch_uint<2>(1_d)) |
            (((p.csr_op == ch_uint<2>(2_d)) | (p.csr_op == ch_uint<2>(3_d))) & src_nz);

        Rv32iWbAction a;
        a.is_freeze = is_freeze;
        a.is_trap = is_trap;
        a.reg_we = ch_bool(p.rd_we.impl());
        a.reg_rd = ch_uint<5>(p.rd.impl());
        a.reg_wdata = ch_uint<32>(p.result.impl());
        a.commit = ch_bool(true);
        a.sys_we = ch_bool(p.is_csr.impl()) & csr_write_ok;
        a.sys_waddr = ch_uint<12>(p.csr_addr.impl());
        a.sys_wdata = ch_uint<32>(csr_new.impl());
        a.trap_pc = ch_uint<32>(p.pc.impl());
        a.trap_cause = ch_uint<32>(cause.impl());
        return a;
    }

    static IfIdPayloadT<Rv32iIsa> make_if_id(ch_uint<32> pc, ch_uint<32> rdata);
};

inline IfIdPayloadT<Rv32iIsa> Rv32iIsa::make_if_id(ch_uint<32> pc,
                                                   ch_uint<32> rdata) {
    IfIdPayloadT<Rv32iIsa> p;
    p.pc = pc;
    p.instr = ch_uint<32>(rdata.impl());
    return p;
}

using IfIdPayload = IfIdPayloadT<Rv32iIsa>;

} // namespace ch::ch_cpu

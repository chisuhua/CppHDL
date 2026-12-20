#pragma once
// include/ch-cpu/core/isa_contract.h —— ISA contract definitions + compile-time checks
//
// The `Isa` template parameter contract (ADR-097 D2):
//   · compile-time traits (kXlen, kRegIdxW, kNumRegs, kHasZeroReg, kZeroRegIdx,
//     kInstrW, kPcW, kPcStep, kPcReset, kDataBytes, kSysAddrW, kSysDataW,
//     kHazardKeyW, kCauseW)
//   · payload types (Isa::IdExPayload / ExMemPayload / MemWbPayload, opaque bundles)
//   · combinational hooks (decode / dec_* / make_idex / dest_* / key_* /
//     execute / mem_* / wb_decode / make_if_id)
//   · stateful component types Isa::SystemState / Isa::ExceptionUnit
//   · lower bounds and generic IF/ID payload
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include <cstdint>
#include <string>

namespace ch::ch_cpu {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_uint;

// ── generic IF/ID payload ────────────────────────────────────────
template <typename Isa>
struct IfIdPayloadT : public bundle_base<IfIdPayloadT<Isa>> {
    using Self = IfIdPayloadT<Isa>;
    ch_uint<Isa::kPcW> pc;
    ch_uint<Isa::kInstrW> instr;
    CH_BUNDLE_FIELDS_T(pc, instr)
};

// ── contract structs (all HDL signal values) ─────────────────────
template <typename Isa> struct SrcIndices {
    ch_uint<Isa::kRegIdxW> rs1, rs2;
};
template <typename Isa> struct SysReadReq {
    ch_bool en;
    ch_uint<Isa::kSysAddrW> addr;
};
template <typename Isa> struct DepKey {
    ch_bool valid;
    ch_uint<Isa::kHazardKeyW> key;
};
template <typename Isa> struct HazardDst {
    ch_bool we;
    ch_uint<Isa::kRegIdxW> rd;
};
template <typename Isa> struct ExResult {
    typename Isa::ExMemPayload em;
    ch_bool taken;
    ch_uint<Isa::kPcW> target;
};
template <unsigned AW, unsigned DW, unsigned SW> struct MemReq {
    ch_bool is_mem, write, is_load;
    ch_uint<AW> addr;
    ch_uint<DW> wdata;
    ch_uint<SW> mask;
};
template <typename Isa> struct WbAction {
    ch_bool is_freeze, is_trap, reg_we, commit;
    ch_uint<Isa::kRegIdxW> reg_rd;
    ch_uint<Isa::kXlen> reg_wdata;
    ch_bool sys_we;
    ch_uint<Isa::kSysAddrW> sys_waddr;
    ch_uint<Isa::kSysDataW> sys_wdata;
    ch_uint<Isa::kPcW> trap_pc;
    ch_uint<Isa::kCauseW> trap_cause;
};

// ── compile-time contract checks (lower bounds) ──────────────────
template <typename Isa> struct IsaContractCheck {
    static_assert(Isa::kXlen >= 1, "Isa::kXlen MUST be >= 1");
    static_assert(Isa::kRegIdxW >= 1, "Isa::kRegIdxW MUST be >= 1");
    static_assert(Isa::kNumRegs >= 1, "Isa::kNumRegs MUST be >= 1");
    static_assert(Isa::kInstrW >= 1, "Isa::kInstrW MUST be >= 1");
    static_assert(Isa::kPcW >= 1, "Isa::kPcW MUST be >= 1");
    static_assert(Isa::kPcStep >= 1, "Isa::kPcStep MUST be >= 1");
    static_assert(Isa::kDataBytes >= 1, "Isa::kDataBytes MUST be >= 1");
    static_assert(Isa::kSysAddrW >= 1, "Isa::kSysAddrW MUST be >= 1");
    static_assert(Isa::kSysDataW >= 1, "Isa::kSysDataW MUST be >= 1");
    static_assert(Isa::kHazardKeyW >= 1, "Isa::kHazardKeyW MUST be >= 1");
    static_assert(Isa::kCauseW >= 1, "Isa::kCauseW MUST be >= 1");
    static_assert(static_cast<uint64_t>(Isa::kPcReset) >= 0, "Isa::kPcReset MUST exist");
    static constexpr bool ok = true;
};

} // namespace ch::ch_cpu

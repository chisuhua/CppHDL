#pragma once
// include/ch-cpu/core/pc_reg.h —— generic PC register + next-PC mux (ISA-independent)
// Priority: trap_redirect > branch_redirect > seq_advance > hold
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/core/isa_contract.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::ch_reg;
using ch::core::ch_uint;

template <typename Isa> class ChPcRegT : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> trap_redirect{"trap_redirect"};
        ch_in<ch_uint<Isa::kPcW>> trap_target{"trap_target"};
        ch_in<ch_bool> branch_redirect{"branch_redirect"};
        ch_in<ch_uint<Isa::kPcW>> branch_target{"branch_target"};
        ch_in<ch_bool> seq_advance{"seq_advance"};
        ch_out<ch_uint<Isa::kPcW>> pc{"pc"};
    )

    ChPcRegT(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_pc")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        ch_reg<ch_uint<Isa::kPcW>> pc_r(ch_uint<Isa::kPcW>(Isa::kPcReset), "pc_r");
        const ch_uint<Isa::kPcW> pc_next = select(
            io().trap_redirect, io().trap_target,
            select(io().branch_redirect, io().branch_target,
                   select(io().seq_advance, pc_r + ch_uint<Isa::kPcW>(Isa::kPcStep), pc_r)));
        pc_r->next = select(!io().rst_n, ch_uint<Isa::kPcW>(Isa::kPcReset), pc_next);
        io().pc <<= pc_r;
    }
};

} // namespace ch::ch_cpu

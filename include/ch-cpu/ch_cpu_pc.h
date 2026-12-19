#pragma once
// include/ch-cpu/ch_cpu_pc.h —— PC 寄存器 + next-PC mux
// 优先级：trap_redirect > branch_redirect（EX 解析）> seq_advance（IF→ID 握手）> hold
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/ch_cpu_mem_map.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::ch_reg;
using ch::core::ch_uint;

class ChCpuPc : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> trap_redirect{"trap_redirect"};
        ch_in<ch_uint<32>> trap_target{"trap_target"};
        ch_in<ch_bool> branch_redirect{"branch_redirect"};
        ch_in<ch_uint<32>> branch_target{"branch_target"};
        ch_in<ch_bool> seq_advance{"seq_advance"};
        ch_out<ch_uint<32>> pc{"pc"};
        ch_out<ch_uint<32>> pc_plus4{"pc_plus4"};
    )

    ChCpuPc(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_pc")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_reg<ch_uint<32>> pc_r(ch_uint<32>(kPcReset), "pc_r");
        const ch_uint<32> pc_next = select(
            io().trap_redirect, io().trap_target,
            select(io().branch_redirect, io().branch_target,
                   select(io().seq_advance, pc_r + ch_uint<32>(4_d), pc_r)));
        pc_r->next = select(!io().rst_n, ch_uint<32>(kPcReset), pc_next);
        io().pc <<= pc_r;
        io().pc_plus4 <<= pc_r + ch_uint<32>(4_d);
    }
};

} // namespace ch::ch_cpu

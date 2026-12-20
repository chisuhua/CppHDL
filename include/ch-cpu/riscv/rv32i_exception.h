#pragma once
// include/ch-cpu/riscv/rv32i_exception.h —— RV32I trap entry unit (from WB state machine)
// ADR-097 D2.4 逐拍方程：
//   busy = in_trap_wr_mcause (pure register, no combinational dependence on trap_start)
//   trap_redirect = trap_start (0-cycle combinational)
//   trap_target = trap_vec
//   tr_we = trap_start | in_trap_wr_mcause
//   tr_waddr = select(trap_start, kCsrMepc, kCsrMcause)
//   tr_wdata = select(trap_start, trap_pc, trap_cause_r)
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/riscv/rv32i_mem_map.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::ch_reg;
using ch::core::ch_uint;

class Rv32iExceptionUnit : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> trap_start{"trap_start"};
        ch_in<ch_uint<32>> trap_pc{"trap_pc"};
        ch_in<ch_uint<32>> trap_cause{"trap_cause"};
        ch_in<ch_uint<32>> trap_vec{"trap_vec"};
        ch_out<ch_bool> busy{"busy"};
        ch_out<ch_bool> tr_we{"tr_we"};
        ch_out<ch_uint<12>> tr_waddr{"tr_waddr"};
        ch_out<ch_uint<32>> tr_wdata{"tr_wdata"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )

    Rv32iExceptionUnit(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_exc")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_bool trap_start = ch_bool(io().trap_start.impl());
        ch_reg<ch_bool> in_trap_wr_mcause(false, "in_trap_wr_mcause");
        ch_reg<ch_uint<32>> trap_cause_r(ch_uint<32>(0_d), "trap_cause_r");

        io().busy <<= in_trap_wr_mcause;
        io().trap_redirect <<= trap_start;
        io().trap_target <<= ch_uint<32>(io().trap_vec.impl());
        io().tr_we <<= trap_start | in_trap_wr_mcause;
        io().tr_waddr <<= select(trap_start, ch_uint<12>(kCsrMepc),
                                 ch_uint<12>(kCsrMcause));
        io().tr_wdata <<= select(trap_start, ch_uint<32>(io().trap_pc.impl()),
                                 trap_cause_r);

        in_trap_wr_mcause->next =
            select(!rst_n, ch_bool(false),
                   select(trap_start, ch_bool(true),
                          select(in_trap_wr_mcause, ch_bool(false), in_trap_wr_mcause)));
        trap_cause_r->next =
            select(!rst_n, ch_uint<32>(0_d),
                   select(trap_start, ch_uint<32>(io().trap_cause.impl()), trap_cause_r));
    }
};

} // namespace ch::ch_cpu

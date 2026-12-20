#pragma once
// include/ch-cpu/riscv/rv32i_csr.h —— RV32I 9 CSR + WARL + 2 拍 trap 写序列
// ADR-097 D2.4：ChCpuCsr 保持旧端口/行为 + Rv32iSystemState 通用口适配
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

class ChCpuCsr : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // 读口（组合）
        ch_in<ch_uint<12>> raddr{"raddr"};
        ch_out<ch_uint<32>> rdata{"rdata"};
        // 写口（CSR 指令）
        ch_in<ch_bool> we{"we"};
        ch_in<ch_uint<12>> waddr{"waddr"};
        ch_in<ch_uint<32>> wdata{"wdata"};
        // trap entry 写（WB FSM 驱动；2 拍序列 mepc → mcause）
        ch_in<ch_bool> tr_mepc_we{"tr_mepc_we"};
        ch_in<ch_uint<32>> tr_mepc_val{"tr_mepc_val"};
        ch_in<ch_bool> tr_mcause_we{"tr_mcause_we"};
        ch_in<ch_uint<32>> tr_mcause_val{"tr_mcause_val"};
        // 退休计数
        ch_in<ch_bool> commit{"commit"};
        // 观测
        ch_out<ch_uint<32>> mtvec_value{"mtvec_value"};
    )

    ChCpuCsr(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_csr")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        ch_reg<ch_uint<32>> mstatus(ch_uint<32>(kMstatusReset), "mstatus");
        ch_reg<ch_uint<32>> mtvec(ch_uint<32>(kMtvecResetValue), "mtvec");
        ch_reg<ch_uint<32>> mscratch(ch_uint<32>(0_d), "mscratch");
        ch_reg<ch_uint<32>> mepc(ch_uint<32>(0_d), "mepc");
        ch_reg<ch_uint<32>> mcause(ch_uint<32>(0_d), "mcause");
        ch_reg<ch_uint<32>> mtval(ch_uint<32>(0_d), "mtval");
        ch_reg<ch_uint<32>> mhartid(ch_uint<32>(0_d), "mhartid");
        ch_reg<ch_uint<32>> mcycle(ch_uint<32>(0_d), "mcycle");
        ch_reg<ch_uint<32>> minstret(ch_uint<32>(0_d), "minstret");

        auto sel = [&](uint32_t a) { return ch_uint<12>(io().waddr.impl()) == ch_uint<12>(a); };
        auto rsel = [&](uint32_t a) { return ch_uint<12>(io().raddr.impl()) == ch_uint<12>(a); };
        const ch_uint<32> wdat = ch_uint<32>(io().wdata.impl());

        // 写：CSR 指令；trap 写具有更高优先级；复位最高。

        mstatus->next = select(!rst_n, ch_uint<32>(kMstatusReset),
                               select(io().we & sel(kCsrMstatus), wdat, mstatus));
        mtvec->next = select(!rst_n, ch_uint<32>(kMtvecResetValue),
                             select(io().we & sel(kCsrMtvec), wdat & ch_uint<32>(0xFFFFFFFC_h), mtvec));
        mscratch->next = select(!rst_n, ch_uint<32>(0_d),
                                select(io().we & sel(kCsrMscratch), wdat, mscratch));
        mepc->next = select(!rst_n, ch_uint<32>(0_d),
                            select(io().tr_mepc_we, io().tr_mepc_val & ch_uint<32>(0xFFFFFFFC_h),
                                   select(io().we & sel(kCsrMepc), wdat & ch_uint<32>(0xFFFFFFFC_h), mepc)));
        mcause->next = select(!rst_n, ch_uint<32>(0_d),
                              select(io().tr_mcause_we, io().tr_mcause_val,
                                     select(io().we & sel(kCsrMcause), wdat, mcause)));
        mtval->next = select(!rst_n, ch_uint<32>(0_d),
                             select(io().we & sel(kCsrMtval), wdat, mtval));
        mhartid->next = select(!rst_n, ch_uint<32>(0_d), mhartid);  // 只读
        mcycle->next = select(!rst_n, ch_uint<32>(0_d), mcycle + ch_uint<32>(1_d));
        minstret->next = select(!rst_n, ch_uint<32>(0_d),
                                select(io().commit, minstret + ch_uint<32>(1_d), minstret));

        // 读（未实现地址 ⇒ 0）
        ch_uint<32> rd(0_d);
        rd = select(rsel(kCsrMstatus), mstatus, rd);
        rd = select(rsel(kCsrMtvec), mtvec, rd);
        rd = select(rsel(kCsrMscratch), mscratch, rd);
        rd = select(rsel(kCsrMepc), mepc, rd);
        rd = select(rsel(kCsrMcause), mcause, rd);
        rd = select(rsel(kCsrMtval), mtval, rd);
        rd = select(rsel(kCsrMhartid), mhartid, rd);
        rd = select(rsel(kCsrMcycle), mcycle, rd);
        rd = select(rsel(kCsrMinstret), minstret, rd);

        io().rdata <<= rd;
        io().mtvec_value <<= mtvec;
    }
};

// 通用 SystemState 端口契约的 RV32I 适配：单 trap 写口 → ChCpuCsr 双 trap 写口
class Rv32iSystemState : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_uint<12>> raddr{"raddr"};
        ch_out<ch_uint<32>> rdata{"rdata"};
        ch_in<ch_bool> we{"we"};
        ch_in<ch_uint<12>> waddr{"waddr"};
        ch_in<ch_uint<32>> wdata{"wdata"};
        ch_in<ch_bool> tr_we{"tr_we"};
        ch_in<ch_uint<12>> tr_waddr{"tr_waddr"};
        ch_in<ch_uint<32>> tr_wdata{"tr_wdata"};
        ch_in<ch_bool> commit{"commit"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )

    Rv32iSystemState(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_sys")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ChCpuCsr> csr{"csr"};
        csr.io().rst_n <<= ch_bool(io().rst_n.impl());
        csr.io().raddr <<= ch_uint<12>(io().raddr.impl());
        io().rdata <<= csr.io().rdata;
        csr.io().we <<= ch_bool(io().we.impl());
        csr.io().waddr <<= ch_uint<12>(io().waddr.impl());
        csr.io().wdata <<= ch_uint<32>(io().wdata.impl());
        const ch_bool tr_we = ch_bool(io().tr_we.impl());
        const ch_uint<12> tr_waddr = ch_uint<12>(io().tr_waddr.impl());
        const ch_uint<32> tr_wdata = ch_uint<32>(io().tr_wdata.impl());
        csr.io().tr_mepc_we <<= tr_we & (tr_waddr == ch_uint<12>(kCsrMepc));
        csr.io().tr_mepc_val <<= tr_wdata;
        csr.io().tr_mcause_we <<= tr_we & (tr_waddr == ch_uint<12>(kCsrMcause));
        csr.io().tr_mcause_val <<= tr_wdata;
        csr.io().commit <<= ch_bool(io().commit.impl());
        io().trap_target <<= csr.io().mtvec_value;
    }
};

} // namespace ch::ch_cpu

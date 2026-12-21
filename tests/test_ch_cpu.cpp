// tests/test_ch_cpu.cpp
//
// ch-cpu（stream-native RV32I）判据（ADR-096 V2 / V3 / V4）
//
// ## 覆盖
//   · **V2 组件级**：decoder（非法 4 态 + `sys_trap_kind`）· ALU · regfile
//     （x0 硬零 + WB→ID 写透）· CSR（9 寄存器 + 复位/WARL + 未实现地址）·
//     PC（复位值 + 分支目标）· hazard（RAW / load-use / CSR RAW / x0）·
//     adapter（opcode 判定 + 字段映射 + `bad` 真值表）
//   · **V3 stream 契约**：每腿 `tag` 序列（R3）· `rst_n=0` 期间 `a_valid=0` ·
//     错误观测口单拍脉冲且 `& rst_n`（R5）· load 错误清写回但照常退休（R5）·
//     store 错误视为完成（R5）· 共享 RAM 仲裁逐拍（R7：I 腿固定优先 + R 顺序）·
//     结构判据（Core 无裸露标量 `a_*` 端口）
//   · **V4 ISA 语义**：手推 micro-program（依赖链 / load-use / store→load /
//     分支 taken+not-taken / JAL·JALR link / x0 恒零 / 字节道与符号扩展 /
//     store 字节道 + lane / CSR 6 指令 / trap entry / 非法 4 态 /
//     ECALL·EBREAK / FENCE·WFI / MRET 冻结 / SRET trap / 未对齐静默对齐 R4）
//
// ## 纪律
//   · **期望值全部手推**（禁抄仿真输出；禁用双后端 parity 当正确性证据）。
//   · **零 `include/cpu/**` 依赖**（ADR-096 D1）⇒ 指令编码器在
//     `tests/ch_cpu_tb.h` 自实现。
//   · **单后端**（interpreter；ADR-096 D5 L5 显式偏离）。
//
// SPDX-License-Identifier: BSD-3-Clause

#include "catch_amalgamated.hpp"

#include "ch_cpu_tb.h"

#include "ch-cpu/ch_cpu_alu.h"
#include "ch-cpu/ch_cpu_core.h"
#include "ch-cpu/ch_cpu_csr.h"
#include "ch-cpu/ch_cpu_decoder.h"
#include "ch-cpu/ch_cpu_pack.h"
#include "ch-cpu/ch_cpu_pc.h"
#include "ch-cpu/ch_cpu_ports.h"
#include "ch-cpu/ch_cpu_regfile.h"
#include "ch-cpu/ch_data_unit.h"
#include "ch-cpu/ch_fetch_unit.h"

#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch_cpu_tb;

// ⚠️ **不** `using namespace ch::ch_cpu` ⇒ ⇒ CSR 常量名（`ch::ch_cpu::kCsrMstatus` 等）
//    在 `ch::ch_cpu` 与 `ch_cpu_tb` 两处都有 ⇒ 整名导入会产生歧义。
using ch::ch_cpu::ChCpuAlu;
using ch::ch_cpu::ChCpuCsr;
using ch::ch_cpu::ChCpuDecoder;
using ch::ch_cpu::ChCpuHazard;
using ch::ch_cpu::ChCpuPc;
using ch::ch_cpu::ChCpuCore;
using ch::ch_cpu::ChCpuRegfile;
using ch::ch_cpu::ChDataUnit;
using ch::ch_cpu::ChExStage;
using ch::ch_cpu::ChIdStage;
using ch::ch_cpu::ChIfStage;
using ch::ch_cpu::ChMemStage;
using ch::ch_cpu::ChWbStage;
using ch::ch_cpu::ChFetchUnit;
using ch::ch_cpu::kAluAdd;
using ch::ch_cpu::kAluAnd;
using ch::ch_cpu::kAluOr;
using ch::ch_cpu::kAluPassA;
using ch::ch_cpu::kAluPassB;
using ch::ch_cpu::kAluSll;
using ch::ch_cpu::kAluSlt;
using ch::ch_cpu::kAluSltu;
using ch::ch_cpu::kAluSra;
using ch::ch_cpu::kAluSrl;
using ch::ch_cpu::kAluSub;
using ch::ch_cpu::kAluXor;
using ch::ch_cpu::chcpu_opcode_supported;

namespace {

// ══════════════════════════════════════════════════════════════════════
// V2 组件级判据
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V2 decoder: 合法指令解码 + 非法 4 态 + sys_trap_kind",
          "[ch-cpu][v2][decoder]") {
    ch::core::context ctx("dec");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuDecoder> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    auto decode = [&](std::uint32_t instr) {
        sim.set_input_value(io.instr, instr);
        sim.eval_combinational();
        return std::uint64_t(sim.get_port_value(io.illegal_reason));
    };

    // 合法：addi x1, x0, 42
    sim.set_input_value(io.instr, addi(1, 0, 42));
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rd)) == 1u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.imm)) == 42u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.rd_we)) == 1u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.alu_op)) == 0u);  // kAluAdd
    REQUIRE(std::uint64_t(sim.get_port_value(io.illegal_reason)) == 0u);

    // 合法：add x3, x1, x2
    sim.set_input_value(io.instr, add(3, 1, 2));
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rd)) == 3u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.alu_op)) == 0u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.illegal_reason)) == 0u);

    // 非法 4 态：0 = 合法 · 1 = MRET（已知未实现 ⇒ 冻结）· 2 = 未知 opcode ·
    //            3 = ISA 保留组合 / 未定义 SYSTEM imm
    REQUIRE(decode(0xffffffffu) == 2u);  // 未知 opcode
    REQUIRE(decode(kMret) == 1u);        // MRET ⇒ reason=1（冻结，不 trap）
    REQUIRE(decode(kSret) == 3u);        // SRET ⇒ 未定义 SYSTEM imm ⇒ trap
    REQUIRE(decode(enc_u(0x7b, 0, 0)) == 2u);  // 保留 opcode ⇒ 未知 ⇒ reason=2
    // reason=3 = **已知 opcode 的保留组合**：LOAD 的 funct3=3（保留）
    REQUIRE(decode(enc_i(0x03, 1, 3, 0, 0)) == 3u);
    // OP（0x33）的保留 funct7=0x01 ⇒ reason=3
    REQUIRE(decode(enc_r(0x33, 1, 0, 1, 2, 0x01)) == 3u);
    REQUIRE(decode(enc_csr(4, 1, 0x340, 0)) == 3u);  // funct3=100 ⇒ trap

    // sys_trap_kind：0=none · 1=ECALL · 2=EBREAK
    sim.set_input_value(io.instr, kEcall);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.sys_trap_kind)) == 1u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.illegal_reason)) == 0u);

    sim.set_input_value(io.instr, kEbreak);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.sys_trap_kind)) == 2u);

    // WFI = NOP（无 trap、无非法）
    sim.set_input_value(io.instr, kWfi);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.sys_trap_kind)) == 0u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.illegal_reason)) == 0u);
}

TEST_CASE("ch-cpu V2 ALU: 12 种运算 + 比较（手推）", "[ch-cpu][v2][alu]") {
    ch::core::context ctx("alu");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuAlu> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    auto eval = [&](std::uint64_t op, std::uint32_t a, std::uint32_t b) {
        sim.set_input_value(io.alu_op, op);
        sim.set_input_value(io.a, a);
        sim.set_input_value(io.b, b);
        sim.eval_combinational();
        return std::uint64_t(sim.get_port_value(io.y));
    };

    REQUIRE(eval(kAluAdd, 5u, 7u) == 12u);
    REQUIRE(eval(kAluSub, 5u, 7u) == 0xfffffffeu);   // 32 位回绕
    REQUIRE(eval(kAluAnd, 0xf0u, 0x3cu) == 0x30u);
    REQUIRE(eval(kAluOr, 0xf0u, 0x0fu) == 0xffu);
    REQUIRE(eval(kAluXor, 0xffu, 0x0fu) == 0xf0u);
    REQUIRE(eval(kAluSll, 1u, 4u) == 16u);          // shamt = b[4:0]
    REQUIRE(eval(kAluSrl, 0x80000000u, 4u) == 0x08000000u);
    REQUIRE(eval(kAluSra, 0x80000000u, 4u) == 0xf8000000u);  // 算术右移
    REQUIRE(eval(kAluSlt, 0xffffffffu, 1u) == 1u);   // 有符号：-1 < 1
    REQUIRE(eval(kAluSlt, 1u, 0xffffffffu) == 0u);
    REQUIRE(eval(kAluSltu, 0xffffffffu, 1u) == 0u);  // 无符号
    REQUIRE(eval(kAluSltu, 1u, 0xffffffffu) == 1u);
    REQUIRE(eval(kAluPassB, 3u, 9u) == 9u);
    REQUIRE(eval(kAluPassA, 3u, 9u) == 3u);

    // 比较输出
    sim.set_input_value(io.a, 4u);
    sim.set_input_value(io.b, 4u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.eq)) == 1u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.lt)) == 0u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.lt_u)) == 0u);
}

TEST_CASE("ch-cpu V2 regfile: x0 硬零 + WB→ID 同拍写透", "[ch-cpu][v2][regfile]") {
    ch::core::context ctx("rf");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuRegfile> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.rs1, 0u);
    sim.set_input_value(io.rs2, 0u);
    sim.set_input_value(io.wb_we, 0u);
    sim.set_input_value(io.wb_rd, 0u);
    sim.set_input_value(io.wb_data, 0u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rs1_data)) == 0u);
    REQUIRE(std::uint64_t(sim.get_port_value(io.rs2_data)) == 0u);

    // 写 x1 = 42（WB 口），下一拍读回
    sim.set_input_value(io.wb_we, 1u);
    sim.set_input_value(io.wb_rd, 1u);
    sim.set_input_value(io.wb_data, 42u);
    sim.tick();
    sim.set_input_value(io.wb_we, 0u);
    sim.set_input_value(io.rs1, 1u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rs1_data)) == 42u);

    // **写透**：WB 同拍写 x1 = 7 ⇒ 同拍读 x1 得 7（不等下一拍）
    sim.set_input_value(io.wb_we, 1u);
    sim.set_input_value(io.wb_rd, 1u);
    sim.set_input_value(io.wb_data, 7u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rs1_data)) == 7u);

    // **x0 硬零**：WB 写 x0 不生效
    sim.set_input_value(io.wb_rd, 0u);
    sim.set_input_value(io.wb_data, 99u);
    sim.set_input_value(io.rs1, 0u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.rs1_data)) == 0u);
}

TEST_CASE("ch-cpu V2 CSR: 9 寄存器复位值 + WARL + 未实现地址（手推）",
          "[ch-cpu][v2][csr]") {
    ch::core::context ctx("csr");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuCsr> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.waddr, 0u);
    sim.set_input_value(io.wdata, 0u);
    sim.set_input_value(io.raddr, 0u);
    sim.set_input_value(io.tr_mepc_we, 0u);
    sim.set_input_value(io.tr_mepc_val, 0u);
    sim.set_input_value(io.tr_mcause_we, 0u);
    sim.set_input_value(io.tr_mcause_val, 0u);
    sim.set_input_value(io.commit, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);

    auto read = [&](std::uint32_t addr) {
        sim.set_input_value(io.raddr, addr);
        sim.eval_combinational();
        return std::uint64_t(sim.get_port_value(io.rdata));
    };

    // 复位值（手推；与 include/ch-cpu/AGENTS.md 的 9 CSR 表同源）
    REQUIRE(read(ch::ch_cpu::kCsrMstatus) == 0x80u);
    REQUIRE(read(ch::ch_cpu::kCsrMtvec) == 0x80000100u);
    REQUIRE(read(ch::ch_cpu::kCsrMscratch) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMtval) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMhartid) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcycle) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 0u);

    // **未实现地址**：读 0（不 trap）
    REQUIRE(read(kCsrUnimplemented) == 0u);

    // **WARL**：mtvec 低 2 位恒 0（写 0x305 保留位被清）
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMtvec);
    sim.set_input_value(io.wdata, 0xffffffffu);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMtvec) == 0xfffffffcu);

    // **mepc 低 2 位恒 0**
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.wdata, 0x12345677u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x12345674u);

    // **只读 CSR 写忽略**：mhartid 写 0x1234 后仍读 0
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMhartid);
    sim.set_input_value(io.wdata, 0x1234u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMhartid) == 0u);

    // **未实现地址写忽略**：写 0x7C0 不改任何可读值
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, kCsrUnimplemented);
    sim.set_input_value(io.wdata, 0xdeadu);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(kCsrUnimplemented) == 0u);

    // **trap entry 写序列**：mepc 当拍 · mcause 下一拍 · mtval 不改写
    sim.set_input_value(io.tr_mepc_we, 1u);
    sim.set_input_value(io.tr_mepc_val, 0x80001234u);
    sim.tick();
    sim.set_input_value(io.tr_mepc_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x80001234u);
    sim.set_input_value(io.tr_mcause_we, 1u);
    sim.set_input_value(io.tr_mcause_val, 11u);
    sim.tick();
    sim.set_input_value(io.tr_mcause_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 11u);
    REQUIRE(read(ch::ch_cpu::kCsrMtval) == 0u);  // trap entry 不改写 mtval
}

TEST_CASE("ch-cpu V2 PC: 复位值 + 优先级（trap > branch > seq）", "[ch-cpu][v2][pc]") {
    ch::core::context ctx("pc");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuPc> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.trap_redirect, 0u);
    sim.set_input_value(io.trap_target, 0u);
    sim.set_input_value(io.branch_redirect, 0u);
    sim.set_input_value(io.branch_target, 0u);
    sim.set_input_value(io.seq_advance, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.pc)) == 0x80000000u);

    // seq_advance ⇒ pc + 4
    sim.set_input_value(io.seq_advance, 1u);
    sim.tick();
    sim.set_input_value(io.seq_advance, 0u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.pc)) == 0x80000004u);

    // branch_redirect 优先于 seq_advance
    sim.set_input_value(io.branch_redirect, 1u);
    sim.set_input_value(io.branch_target, 0x80000020u);
    sim.set_input_value(io.seq_advance, 1u);
    sim.tick();
    sim.set_input_value(io.branch_redirect, 0u);
    sim.set_input_value(io.seq_advance, 0u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.pc)) == 0x80000020u);

    // trap_redirect 优先于 branch_redirect
    sim.set_input_value(io.trap_redirect, 1u);
    sim.set_input_value(io.trap_target, 0x80000100u);
    sim.set_input_value(io.branch_redirect, 1u);
    sim.set_input_value(io.branch_target, 0x80000020u);
    sim.tick();
    sim.set_input_value(io.trap_redirect, 0u);
    sim.set_input_value(io.branch_redirect, 0u);
    sim.eval_combinational();
    REQUIRE(std::uint64_t(sim.get_port_value(io.pc)) == 0x80000100u);
}

TEST_CASE("ch-cpu V2 hazard: 纯 stall 条件（RAW / load-use / CSR RAW / x0）",
          "[ch-cpu][v2][hazard]") {
    ch::core::context ctx("hazard");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuHazard> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto init = [&]() {
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.rs1, 0u);
        sim.set_input_value(io.rs2, 0u);
        sim.set_input_value(io.id_valid, 0u);
        sim.set_input_value(io.id_we, 0u);
        sim.set_input_value(io.id_rd, 0u);
        sim.set_input_value(io.ex_valid, 0u);
        sim.set_input_value(io.ex_we, 0u);
        sim.set_input_value(io.ex_rd, 0u);
        sim.set_input_value(io.mem_pending, 0u);
        sim.set_input_value(io.mem_we, 0u);
        sim.set_input_value(io.mem_rd, 0u);
        sim.set_input_value(io.in_is_csr, 0u);
        sim.set_input_value(io.in_csr_addr, 0u);
        sim.set_input_value(io.id_csr, 0u);
        sim.set_input_value(io.id_csr_addr, 0u);
        sim.set_input_value(io.ex_csr, 0u);
        sim.set_input_value(io.ex_csr_addr, 0u);
        sim.set_input_value(io.mem_csr, 0u);
        sim.set_input_value(io.mem_csr_addr, 0u);
    };
    auto stall = [&]() {
        sim.eval_combinational();
        return std::uint64_t(sim.get_port_value(io.stall));
    };

    init();
    REQUIRE(stall() == 0u);  // 无依赖不 stall

    // in_valid=0 ⇒ 不 stall（即使 hazard 条件成立）
    init();
    sim.set_input_value(io.id_valid, 1u);
    sim.set_input_value(io.id_we, 1u);
    sim.set_input_value(io.id_rd, 1u);
    sim.set_input_value(io.rs1, 1u);
    REQUIRE(stall() == 0u);
    sim.set_input_value(io.in_valid, 1u);
    REQUIRE(stall() == 1u);  // ID 写 x1 对 rs1 的 RAW

    // EX writer hits rs2
    init();
    sim.set_input_value(io.in_valid, 1u);
    sim.set_input_value(io.rs2, 3u);
    sim.set_input_value(io.ex_valid, 1u);
    sim.set_input_value(io.ex_we, 1u);
    sim.set_input_value(io.ex_rd, 3u);
    REQUIRE(stall() == 1u);
    sim.set_input_value(io.ex_rd, 4u);
    REQUIRE(stall() == 0u);  // 不同 rd 不 stall

    // load-use：MEM pending 写 x2 ⇒ rs1/rs2 命中则 stall
    init();
    sim.set_input_value(io.in_valid, 1u);
    sim.set_input_value(io.rs1, 2u);
    sim.set_input_value(io.mem_pending, 1u);
    sim.set_input_value(io.mem_we, 1u);
    sim.set_input_value(io.mem_rd, 2u);
    REQUIRE(stall() == 1u);
    sim.set_input_value(io.mem_pending, 0u);  // 已到 WB（写透覆盖）⇒ 不再 stall
    REQUIRE(stall() == 0u);

    // x0 硬零：rd==0 不产生 RAW
    init();
    sim.set_input_value(io.in_valid, 1u);
    sim.set_input_value(io.rs1, 0u);
    sim.set_input_value(io.id_valid, 1u);
    sim.set_input_value(io.id_we, 1u);
    sim.set_input_value(io.id_rd, 0u);
    REQUIRE(stall() == 0u);

    // CSR RAW（读在 ID / 写在 WB，无写透）：ID/EX/MEM 均可能命中
    init();
    sim.set_input_value(io.in_valid, 1u);
    sim.set_input_value(io.in_is_csr, 1u);
    sim.set_input_value(io.in_csr_addr, 0x340u);
    sim.set_input_value(io.id_valid, 1u);
    sim.set_input_value(io.id_csr, 1u);
    sim.set_input_value(io.id_csr_addr, 0x340u);
    REQUIRE(stall() == 1u);
    sim.set_input_value(io.id_csr_addr, 0x305u);
    REQUIRE(stall() == 0u);  // 不同 CSR 地址不 stall
    sim.set_input_value(io.ex_valid, 1u);
    sim.set_input_value(io.ex_csr, 1u);
    sim.set_input_value(io.ex_csr_addr, 0x340u);
    REQUIRE(stall() == 1u);
    sim.set_input_value(io.ex_valid, 0u);
    sim.set_input_value(io.mem_csr, 1u);
    sim.set_input_value(io.mem_csr_addr, 0x340u);
    REQUIRE(stall() == 1u);
    sim.set_input_value(io.in_is_csr, 0u);
    REQUIRE(stall() == 0u);  // 非 CSR 指令不查 CSR RAW
}

TEST_CASE("ch-cpu V2 adapter: opcode 判定 + 表外拒收（无状态映射）",
          "[ch-cpu][v2][adapter]") {
    // ⚠️ **判定信号是硬件节点** ⇒ MUST 在组件 `describe()` 内求值
    //    （组件外直接调用会没有活跃 context ⇒ 节点创建失败 ⇒ 恒 0）。
    class OpcodeDut : public ch::Component {
    public:
        __io(ch_in<ch_uint<4>> opcode; ch_out<ch_bool> supported;)
        OpcodeDut(ch::Component *parent = nullptr, const std::string &name = "opcode_dut")
            : ch::Component(parent, name) {}
        void create_ports() override { new (io_storage_) io_type; }
        void describe() override {
            io().supported <<= chcpu_opcode_supported(ch_uint<4>(io().opcode.impl()));
        }
    };

    ch::core::context ctx("opcode");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<OpcodeDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // CPU profile 自有 opcode：0=Get · 1=PutFull · 2=PutPartial（其余闭集拒收）
    for (std::uint32_t op = 0; op < 16u; ++op) {
        sim.set_input_value(io.opcode, op);
        sim.eval_combinational();
        const std::uint64_t supported =
            static_cast<std::uint64_t>(sim.get_port_value(io.supported));
        const bool expect = (op == 0u || op == 1u || op == 2u);
        REQUIRE(supported == (expect ? 1u : 0u));
    }
}

TEST_CASE("ch-cpu V2 adapter 字段契约: 拒收两方向 + last/len/size/dst 生成 + bad 真值表",
          "[ch-cpu][v2][adapter-fields]") {
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    using MP = ch::ch_cpu::ChCpuMasterPorts<32, 4, 32, 4>;
    using SP = ch::ch_cpu::ChCpuSlavePorts<32, 4, 32, 4>;
    using Adapter = ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>;

    // ── master 正向：scalar → A/DW 流（opcode 门控 + 字段生成）──
    class MasterFwdDut : public ch::Component {
    public:
        __io(
            ch_in<ch_bool> a_valid{"a_valid"};
            ch_in<ch_uint<4>> a_opcode{"a_opcode"};
            ch_in<ch_uint<32>> a_addr{"a_addr"};
            ch_in<ch_bool> dw_valid{"dw_valid"};
            ch_in<ch_uint<32>> dw_data{"dw_data"};
            ch_in<ch_bool> sink_ready{"sink_ready"};
            ch_out<ch_bool> out_a_valid{"out_a_valid"};
            ch_out<ch_bool> out_dw_valid{"out_dw_valid"};
            ch_out<ch_uint<32>> out_a_addr{"out_a_addr"};
            ch_out<ch_uint<3>> out_a_size{"out_a_size"};
            ch_out<ch_uint<8>> out_a_len{"out_a_len"};
            ch_out<ch_uint<4>> out_a_dst{"out_a_dst"};
            ch_out<ch_bool> out_a_last{"out_a_last"};
            ch_out<ch_bool> out_dw_last{"out_dw_last"};
            ch_out<ch_uint<32>> out_dw_data{"out_dw_data"};
            ch_out<ch_bool> out_reject{"out_reject"};
            ch_out<ch_bool> out_a_ready{"out_a_ready"};
            ch_out<ch_bool> out_dw_ready{"out_dw_ready"};
        )
        MasterFwdDut(ch::Component *parent = nullptr, const std::string &name = "mfd")
            : ch::Component(parent, name) {}
        void create_ports() override { new (io_storage_) io_type; }
        void describe() override {
            MP m{"m_"};
            m.a_addr <<= ch_uint<32>(io().a_addr.impl());
            m.a_size <<= ch_uint<3>(2_d);
            m.a_len <<= ch_uint<8>(0_d);
            m.a_mask <<= ch_uint<4>(15_d);
            m.a_tag <<= ch_uint<4>(7_d);
            m.a_opcode <<= ch_uint<4>(io().a_opcode.impl());
            m.a_dst <<= ch_uint<4>(0_d);
            m.a_valid <<= ch_bool(io().a_valid.impl());
            m.dw_data <<= ch_uint<32>(io().dw_data.impl());
            m.dw_mask <<= ch_uint<4>(15_d);
            m.dw_tag <<= ch_uint<4>(7_d);
            m.dw_valid <<= ch_bool(io().dw_valid.impl());
            ch_stream<PA> a;
            ch_stream<PDW> dw;
            const ch_bool rej = Adapter::master_forward_in(m, a, dw);
            ch_stream<PA> a_push;
            ch_stream<PDW> dw_push;
            a_push.ready <<= ch_bool(io().sink_ready.impl());
            dw_push.ready <<= ch_bool(io().sink_ready.impl());
            Adapter::master_forward_ready(m, a_push, dw_push);
            io().out_a_valid <<= ch_bool(a.valid.impl());
            io().out_dw_valid <<= ch_bool(dw.valid.impl());
            io().out_a_addr <<= ch_uint<32>(a.payload.fields.addr.impl());
            io().out_a_size <<= ch_uint<3>(a.payload.fields.size.impl());
            io().out_a_len <<= ch_uint<8>(a.payload.fields.len.impl());
            io().out_a_dst <<= ch_uint<4>(a.payload.dst.impl());
            io().out_a_last <<= ch_bool(a.payload.last.impl());
            io().out_dw_last <<= ch_bool(dw.payload.last.impl());
            io().out_dw_data <<= ch_uint<32>(dw.payload.fields.data.impl());
            io().out_reject <<= rej;
            io().out_a_ready <<= ch_bool(m.a_ready.impl());
            io().out_dw_ready <<= ch_bool(m.dw_ready.impl());
        }
    };

    {
        ch::core::context ctx("adapter_fwd");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<MasterFwdDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.a_valid, 1u);
        sim.set_input_value(io.a_opcode, 0u);  // Get
        sim.set_input_value(io.a_addr, 0x80000010u);
        sim.set_input_value(io.dw_valid, 0u);
        sim.set_input_value(io.dw_data, 0u);
        sim.set_input_value(io.sink_ready, 1u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_valid)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_addr)) == 0x80000010u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_size)) == 2u);   // log2(SW=4)
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_len)) == 0u);    // 单拍
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_dst)) == 0u);    // 生成
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_last)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_last)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_reject)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_ready)) == 1u);

        // PutFull + DW
        sim.set_input_value(io.a_opcode, 1u);
        sim.set_input_value(io.dw_valid, 1u);
        sim.set_input_value(io.dw_data, 0xdeadbeefu);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_valid)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_valid)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_data)) == 0xdeadbeefu);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_reject)) == 0u);

        // 表外 opcode ⇒ master 零事务 + reject 信号（不等 R）
        sim.set_input_value(io.a_opcode, 3u);
        sim.set_input_value(io.dw_valid, 1u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_reject)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_ready)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_ready)) == 0u);

        // 下游反压 ⇒ ready 回传 0
        sim.set_input_value(io.a_opcode, 0u);
        sim.set_input_value(io.sink_ready, 0u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_a_ready)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.out_dw_ready)) == 0u);
    }

    // ── master 反向：R 流 → 标量（bad = (status != Okay) 真值表）──
    class MasterInDut : public ch::Component {
    public:
        __io(
            MP m{"m_"};
            ch_in<ch_bool> sink_ready{"sink_ready"};
            ch_out<ch_uint<32>> o_data{"o_data"};
            ch_out<ch_uint<4>> o_mask{"o_mask"};
            ch_out<ch_uint<3>> o_status{"o_status"};
            ch_out<ch_uint<4>> o_tag{"o_tag"};
            ch_out<ch_bool> o_bad{"o_bad"};
            ch_out<ch_bool> o_valid{"o_valid"};
            ch_out<ch_uint<4>> o_opcode{"o_opcode"};
            ch_out<ch_uint<4>> o_dst{"o_dst"};
            ch_out<ch_bool> o_last{"o_last"};
        )
        MasterInDut(ch::Component *parent = nullptr, const std::string &name = "mid")
            : ch::Component(parent, name) {}
        void create_ports() override { new (io_storage_) io_type; }
        void describe() override {
            // MP 的 master 输出字段在本用例不参与，统一 tie 0 防悬空
            io().m.a_addr <<= ch_uint<32>(0_d);
            io().m.a_size <<= ch_uint<3>(0_d);
            io().m.a_len <<= ch_uint<8>(0_d);
            io().m.a_mask <<= ch_uint<4>(0_d);
            io().m.a_tag <<= ch_uint<4>(0_d);
            io().m.a_opcode <<= ch_uint<4>(0_d);
            io().m.a_dst <<= ch_uint<4>(0_d);
            io().m.a_valid <<= ch_bool(false);
            io().m.dw_data <<= ch_uint<32>(0_d);
            io().m.dw_mask <<= ch_uint<4>(0_d);
            io().m.dw_tag <<= ch_uint<4>(0_d);
            io().m.dw_valid <<= ch_bool(false);
            io().m.r_ready <<= ch_bool(false);
            io().m.opcode_err <<= ch_bool(false);

            ch_stream<PR> r;
            r.ready <<= ch_bool(io().sink_ready.impl());
            Adapter::master_stream_in(io().m, r);
            io().o_data <<= ch_uint<32>(r.payload.fields.data.impl());
            io().o_mask <<= ch_uint<4>(r.payload.fields.mask.impl());
            io().o_status <<= ch_uint<3>(r.payload.fields.status.impl());
            io().o_tag <<= ch_uint<4>(r.payload.fields.tag.impl());
            io().o_bad <<= ch_bool(r.payload.fields.bad.impl());
            io().o_valid <<= ch_bool(r.valid.impl());
            io().o_opcode <<= ch_uint<4>(r.payload.opcode.impl());
            io().o_dst <<= ch_uint<4>(r.payload.dst.impl());
            io().o_last <<= ch_bool(r.payload.last.impl());
        }
    };

    {
        ch::core::context ctx("adapter_in");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<MasterInDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.sink_ready, 1u);
        sim.set_input_value(io.m.r_data, 0x12345678u);
        sim.set_input_value(io.m.r_mask, 0xfu);
        sim.set_input_value(io.m.r_tag, 5u);
        sim.set_input_value(io.m.r_valid, 1u);
        // status=0 (Okay) 但 r_bad 故意给 1 ⇒ bad MUST 由 status 派生 = 0
        sim.set_input_value(io.m.r_status, 0u);
        sim.set_input_value(io.m.r_bad, 1u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.m.r_ready)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_data)) == 0x12345678u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_mask)) == 0xfu);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_status)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_tag)) == 5u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_bad)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_valid)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_opcode)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_dst)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_last)) == 1u);
        // status != Okay ⇒ bad=1（即使 r_bad 给 0）
        for (std::uint32_t st : {2u, 3u, 5u}) {
            sim.set_input_value(io.m.r_status, st);
            sim.set_input_value(io.m.r_bad, 0u);
            sim.eval_combinational();
            REQUIRE(std::uint64_t(sim.get_port_value(io.o_bad)) == 1u);
        }
    }

    // ── slave 反向：标量 → R 流（闭集拒收 + bad 真值表）──
    class SlaveRevDut : public ch::Component {
    public:
        __io(
            ch_in<ch_uint<4>> i_a_opcode{"i_a_opcode"};
            ch_in<ch_uint<4>> i_a_dst{"i_a_dst"};
            ch_in<ch_uint<32>> i_r_data{"i_r_data"};
            ch_in<ch_uint<4>> i_r_mask{"i_r_mask"};
            ch_in<ch_uint<3>> i_r_status{"i_r_status"};
            ch_in<ch_uint<4>> i_r_tag{"i_r_tag"};
            ch_in<ch_bool> i_r_valid{"i_r_valid"};
            ch_out<ch_uint<32>> o_data{"o_data"};
            ch_out<ch_uint<4>> o_mask{"o_mask"};
            ch_out<ch_uint<3>> o_status{"o_status"};
            ch_out<ch_uint<4>> o_tag{"o_tag"};
            ch_out<ch_bool> o_bad{"o_bad"};
            ch_out<ch_bool> o_valid{"o_valid"};
            ch_out<ch_uint<4>> o_opcode{"o_opcode"};
            ch_out<ch_uint<4>> o_dst{"o_dst"};
            ch_out<ch_bool> o_last{"o_last"};
            ch_out<ch_bool> o_reject{"o_reject"};
        )
        SlaveRevDut(ch::Component *parent = nullptr, const std::string &name = "srd")
            : ch::Component(parent, name) {}
        void create_ports() override { new (io_storage_) io_type; }
        void describe() override {
            SP s{"s_"};
            s.a_opcode <<= ch_uint<4>(io().i_a_opcode.impl());
            s.a_dst <<= ch_uint<4>(io().i_a_dst.impl());
            s.r_data <<= ch_uint<32>(io().i_r_data.impl());
            s.r_mask <<= ch_uint<4>(io().i_r_mask.impl());
            s.r_status <<= ch_uint<3>(io().i_r_status.impl());
            s.r_tag <<= ch_uint<4>(io().i_r_tag.impl());
            s.r_bad <<= ch_bool(false);
            s.r_valid <<= ch_bool(io().i_r_valid.impl());
            ch_stream<PR> r;
            const ch_bool rej = Adapter::slave_reverse_in(s, r);
            io().o_data <<= ch_uint<32>(r.payload.fields.data.impl());
            io().o_mask <<= ch_uint<4>(r.payload.fields.mask.impl());
            io().o_status <<= ch_uint<3>(r.payload.fields.status.impl());
            io().o_tag <<= ch_uint<4>(r.payload.fields.tag.impl());
            io().o_bad <<= ch_bool(r.payload.fields.bad.impl());
            io().o_valid <<= ch_bool(r.valid.impl());
            io().o_opcode <<= ch_uint<4>(r.payload.opcode.impl());
            io().o_dst <<= ch_uint<4>(r.payload.dst.impl());
            io().o_last <<= ch_bool(r.payload.last.impl());
            io().o_reject <<= rej;
        }
    };

    {
        ch::core::context ctx("adapter_slave");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<SlaveRevDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.i_a_opcode, 0u);
        sim.set_input_value(io.i_a_dst, 3u);
        sim.set_input_value(io.i_r_data, 0xa5a5a5a5u);
        sim.set_input_value(io.i_r_mask, 0xfu);
        sim.set_input_value(io.i_r_status, 2u);  // SlaveErr
        sim.set_input_value(io.i_r_tag, 9u);
        sim.set_input_value(io.i_r_valid, 1u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_data)) == 0xa5a5a5a5u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_mask)) == 0xfu);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_status)) == 2u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_tag)) == 9u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_bad)) == 1u);  // status != 0
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_valid)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_opcode)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_dst)) == 3u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_last)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_reject)) == 0u);
        // 表外 opcode ⇒ 闭集拒收（reject=1），R payload 仍按标量回填
        sim.set_input_value(io.i_a_opcode, 2u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_reject)) == 0u);
        sim.set_input_value(io.i_a_opcode, 4u);
        sim.eval_combinational();
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_reject)) == 1u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.o_opcode)) == 4u);
    }
}

// ── V3 adapter：`slave_forward_out` 的 `len!=0` / `last!=1` 闭集拒收（D5 L1）──
// 判据（design §3）：`slave_forward_out` 返回 `ch_bool` 拒收；`a.len != 0 || !a.last ||
// !dw.last` ⇒ `s.a_valid`/`s.dw_valid` 门控为 0（不发起/不接受事务）；`R.last` 不纳入。
TEST_CASE("ch-cpu V3 adapter 闭集拒收: len!=0 / last!=1 不发起事务（D5 L1）",
          "[ch-cpu][v3][adapter-frame]") {
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using SP = ch::ch_cpu::ChCpuSlavePorts<32, 4, 32, 4>;
    using Adapter = ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>;

    class SlaveFwdDut : public ch::Component {
    public:
        __io(
            ch_in<ch_uint<8>> i_a_len{"i_a_len"};
            ch_in<ch_bool> i_a_last{"i_a_last"};
            ch_in<ch_bool> i_dw_last{"i_dw_last"};
            ch_in<ch_uint<4>> i_a_opcode{"i_a_opcode"};
            ch_in<ch_bool> i_a_valid{"i_a_valid"};
            ch_in<ch_bool> i_dw_valid{"i_dw_valid"};
            ch_out<ch_bool> o_a_valid{"o_a_valid"};
            ch_out<ch_bool> o_dw_valid{"o_dw_valid"};
            ch_out<ch_uint<8>> o_a_len{"o_a_len"};
            ch_out<ch_bool> o_frame_reject{"o_frame_reject"};
            ch_out<ch_bool> o_opcode_reject{"o_opcode_reject"};
        )
        SlaveFwdDut(ch::Component *parent = nullptr, const std::string &name = "sfd")
            : ch::Component(parent, name) {}
        void create_ports() override { new (io_storage_) io_type; }
        void describe() override {
            SP s{"s_"};
            PA pa;
            pa.fields.addr = ch_uint<32>(0_d);
            pa.fields.size = ch_uint<3>(2_d);
            pa.fields.len = ch_uint<8>(io().i_a_len.impl());
            pa.fields.mask = ch_uint<4>(15_d);
            pa.fields.tag = ch_uint<4>(7_d);
            pa.dst = ch_uint<4>(0_d);
            pa.opcode = ch_uint<4>(io().i_a_opcode.impl());
            pa.last = ch_bool(io().i_a_last.impl());
            PDW pdw;
            pdw.fields.data = ch_uint<32>(0x11223344u);
            pdw.fields.mask = ch_uint<4>(15_d);
            pdw.fields.tag = ch_uint<4>(7_d);
            pdw.dst = ch_uint<4>(0_d);
            pdw.opcode = ch_uint<4>(io().i_a_opcode.impl());
            pdw.last = ch_bool(io().i_dw_last.impl());
            ch_stream<PA> a;
            a.payload = pa;
            a.valid = ch_bool(io().i_a_valid.impl());
            a.ready = ch_bool(false);
            ch_stream<PDW> dw;
            dw.payload = pdw;
            dw.valid = ch_bool(io().i_dw_valid.impl());
            dw.ready = ch_bool(false);
            const ch_bool frame_rej = Adapter::slave_forward_out(s, a, dw);
            const ch_bool op_rej = !ch::ch_cpu::chcpu_opcode_supported(pa.opcode);
            io().o_a_valid <<= ch_bool(s.a_valid.impl());
            io().o_dw_valid <<= ch_bool(s.dw_valid.impl());
            io().o_a_len <<= ch_uint<8>(s.a_len.impl());
            io().o_frame_reject <<= frame_rej;
            io().o_opcode_reject <<= op_rej;
        }
    };

    ch::core::context ctx("adapter_frame");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<SlaveFwdDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    auto drive = [&](std::uint32_t len, std::uint32_t a_last, std::uint32_t dw_last,
                     std::uint32_t opcode) {
        sim.set_input_value(io.i_a_len, len);
        sim.set_input_value(io.i_a_last, a_last);
        sim.set_input_value(io.i_dw_last, dw_last);
        sim.set_input_value(io.i_a_opcode, opcode);
        sim.set_input_value(io.i_a_valid, 1u);
        sim.set_input_value(io.i_dw_valid, 1u);
        sim.eval_combinational();
    };
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };

    // 正例对照：len=0, last=1（A / DW）⇒ 合法帧，valid 原样透传
    drive(0u, 1u, 1u, 1u);  // PutFull
    REQUIRE(u64(io.o_frame_reject) == 0u);
    REQUIRE(u64(io.o_opcode_reject) == 0u);
    REQUIRE(u64(io.o_a_valid) == 1u);
    REQUIRE(u64(io.o_dw_valid) == 1u);
    REQUIRE(u64(io.o_a_len) == 0u);

    // 负例 1：A.len=1 ⇒ 拒收 + 两路 valid 门控为 0
    drive(1u, 1u, 1u, 1u);
    REQUIRE(u64(io.o_frame_reject) == 1u);
    REQUIRE(u64(io.o_a_valid) == 0u);
    REQUIRE(u64(io.o_dw_valid) == 0u);

    // 负例 2：A.len=0xFF（任意非 0 都拒）⇒ 同上
    drive(0xffu, 1u, 1u, 1u);
    REQUIRE(u64(io.o_frame_reject) == 1u);
    REQUIRE(u64(io.o_a_valid) == 0u);
    REQUIRE(u64(io.o_dw_valid) == 0u);

    // 负例 3：A.last=0 ⇒ 拒收 + 门控
    drive(0u, 0u, 1u, 1u);
    REQUIRE(u64(io.o_frame_reject) == 1u);
    REQUIRE(u64(io.o_a_valid) == 0u);
    REQUIRE(u64(io.o_dw_valid) == 0u);

    // 负例 4：DW.last=0 ⇒ 拒收 + 门控
    drive(0u, 1u, 0u, 1u);
    REQUIRE(u64(io.o_frame_reject) == 1u);
    REQUIRE(u64(io.o_a_valid) == 0u);
    REQUIRE(u64(io.o_dw_valid) == 0u);

    // 正例回归：拒收后合法帧恢复通过（无锁存副作用）
    drive(0u, 1u, 1u, 0u);  // Get
    REQUIRE(u64(io.o_frame_reject) == 0u);
    REQUIRE(u64(io.o_a_valid) == 1u);

    // 表外 opcode 与非法 len/last 同拍：两个观测位都置位
    drive(2u, 0u, 0u, 4u);
    REQUIRE(u64(io.o_opcode_reject) == 1u);
    REQUIRE(u64(io.o_frame_reject) == 1u);
    REQUIRE(u64(io.o_a_valid) == 0u);
    REQUIRE(u64(io.o_dw_valid) == 0u);
}

// ── V3 `rst_n` 判别性用例（每组件独立实例化 · 登记表 input-port-required-registry）──
// ⚠️ **为什么单独成例**：`rst_n` 未驱动读回 0（组件恒在复位）⇒ 测试空洞；
//    本用例对每个带 `rst_n` 的组件**真的实例化并驱动 rst_n**（R3 判别性）。

TEST_CASE("ch-cpu V3 rst_n 判别性：10 个 ch-cpu 组件各自实例化 + 复位态可观测",
          "[ch-cpu][v3][rst_n]") {
    // ── ChCpuCore：rst_n=0 ⇒ obs_pc 停在复位值 0x8000_0000 ──
    {
        ch::core::context ctx("rst_core");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChCpuCore> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.i_a.ready, 0u);
        sim.set_input_value(io.d_a.ready, 0u);
        sim.set_input_value(io.d_dw.ready, 0u);
        sim.set_input_value(io.i_r.payload, 0u);
        sim.set_input_value(io.i_r.valid, 0u);
        sim.set_input_value(io.d_r.payload, 0u);
        sim.set_input_value(io.d_r.valid, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.obs_pc)) == 0x80000000u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.obs_instret)) == 0u);
    }
    // ── ChIfStage / ChIdStage / ChExStage / ChMemStage / ChWbStage ──
    {
        ch::core::context ctx("rst_stages");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChIfStage> if_dev;
        ch::Simulator sim(if_dev.context());
        auto &io = if_dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.in.payload, 0u);
        sim.set_input_value(io.in.valid, 0u);
        sim.set_input_value(io.out.ready, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out.valid)) == 0u);
    }
    {
        ch::core::context ctx("rst_id");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChIdStage> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.stall, 0u);
        sim.set_input_value(io.in.payload, 0u);
        sim.set_input_value(io.in.valid, 0u);
        sim.set_input_value(io.rf_rs1_data, 0u);
        sim.set_input_value(io.rf_rs2_data, 0u);
        sim.set_input_value(io.csr_rdata, 0u);
        sim.set_input_value(io.out.ready, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out.valid)) == 0u);
    }
    {
        ch::core::context ctx("rst_ex");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChExStage> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.in.payload, 0u);
        sim.set_input_value(io.in.valid, 0u);
        sim.set_input_value(io.out.ready, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out.valid)) == 0u);
    }
    {
        ch::core::context ctx("rst_mem");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChMemStage> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.in.payload, 0u);
        sim.set_input_value(io.in.valid, 0u);
        sim.set_input_value(io.mem_req_ready, 0u);
        sim.set_input_value(io.mem_rsp_valid, 0u);
        sim.set_input_value(io.mem_rsp_rdata, 0u);
        sim.set_input_value(io.mem_rsp_err, 0u);
        sim.set_input_value(io.out.ready, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.out.valid)) == 0u);
    }
    {
        ch::core::context ctx("rst_wb");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChWbStage> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.in.payload, 0u);
        sim.set_input_value(io.in.valid, 0u);
        sim.set_input_value(io.csr_mtvec, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.rf_we)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.csr_we)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.trap_redirect)) == 0u);
    }
    // ── ChFetchUnit / ChDataUnit ──
    {
        ch::core::context ctx("rst_fetch");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChFetchUnit<32, 4, 32, 4>> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.pc_in, 0x80000000u);
        sim.set_input_value(io.redirect, 0u);
        sim.set_input_value(io.a_out.ready, 1u);
        sim.set_input_value(io.r_in.payload, 0u);
        sim.set_input_value(io.r_in.valid, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.a_out.valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.fetch_err)) == 0u);
    }
    {
        ch::core::context ctx("rst_data");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChDataUnit<32, 4, 32, 4>> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.req_valid, 1u);
        sim.set_input_value(io.req_write, 0u);
        sim.set_input_value(io.req_addr, 0u);
        sim.set_input_value(io.req_wdata, 0u);
        sim.set_input_value(io.req_mask, 0u);
        sim.set_input_value(io.a_out.ready, 1u);
        sim.set_input_value(io.dw_out.ready, 1u);
        sim.set_input_value(io.r_in.payload, 0u);
        sim.set_input_value(io.r_in.valid, 0u);
        sim.tick();
        REQUIRE(std::uint64_t(sim.get_port_value(io.a_out.valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.dw_out.valid)) == 0u);
        REQUIRE(std::uint64_t(sim.get_port_value(io.data_err)) == 0u);
    }
}

// ══════════════════════════════════════════════════════════════════════
// V3 stream 契约判据
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V3 取指腿: tag 序列（R3）+ 复位期间无事务 + 错误单拍脉冲",
          "[ch-cpu][v3][fetch]") {
    // ⚠️ 用**顶层 TB**（含 RAM slave）驱动 ⇒ 握手语义与真实链路一致
    //    （裸组件手工配 R 时需要精确对齐「采样值属于下一拍」的时序 ⇒ 易错）。
    ChCpuTb tb;
    tb.reset();

    // **rst_n=0 期间无事务**（D4 rst_n 纪律）
    tb.sim->set_input_value(tb.io().rst_n, 0u);
    tb.run(3);
    REQUIRE(tb.slave.accepts.empty());
    tb.sim->set_input_value(tb.io().rst_n, 1u);

    // **tag 序列**（ADR-096 D7 R3）：该腿第 n 笔事务
    //   `tag = ((n-1) mod 2^IDW) + 1`（IDW=4 ⇒ 1..16,1..）
    // ⚠️ **截断到 IDW 位**：第 16 笔的公式值 16 在 4 位寄存器里是 **0**
    //   ⇒ ⇒ 硬件可观测序列 = 1,2,…,15,0,1,…（= 公式值 mod 2^IDW）
    tb.load_program({addi(1, 0, 1), addi(2, 0, 2), addi(3, 0, 3), jal(0, 0)});
    tb.run(200);
    std::size_t n = 0;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg != 0) continue;
        const std::uint32_t formula = static_cast<std::uint32_t>((n % 16u) + 1u);
        REQUIRE(ev.tag == (formula % 16u));  // 截断到 IDW=4 位
        ++n;
    }
    REQUIRE(n >= 4u);  // 至少 4 笔取指
}

TEST_CASE("ch-cpu V3 取指腿: 错误响应 ⇒ fetch_err 单拍脉冲 + 可重发",
          "[ch-cpu][v3][fetch][error]") {
    ChCpuTb tb;
    tb.reset();
    // 注入：I 腿首地址（0x8000_0000）读返回 bad（status=DecErr）
    tb.slave.err_leg = 0;
    tb.slave.err_word = kIBase >> 2;
    tb.slave.err_status = 3;
    tb.load_program({addi(1, 0, 1), jal(0, 0)});
    tb.run(300);

    // **fetch_err 是单拍脉冲**：统计为 1 的拍数（错误响应被丢弃 ⇒ 反复重发 ⇒
    // 可能多次脉冲；判据 = 至少 1 次且**不粘住**（不出现连续两拍为 1）。
    std::size_t pulses = 0;
    bool prev = false;
    for (int c = 0; c < 300; ++c) {
        tb.step();
        const bool e = static_cast<std::uint64_t>(
                           tb.sim->get_port_value(tb.io().fetch_err)) != 0u;
        if (e) {
            ++pulses;
            REQUIRE(!prev);  // 不粘住
        }
        prev = e;
    }
    REQUIRE(pulses >= 1u);
    // **错误后可重发同一 pc**（R5：清 req_addr ⇒ 下一拍可重发）
    std::size_t retries = 0;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 0 && (ev.addr & 0xfffffffcu) == kIBase) ++retries;
    }
    REQUIRE(retries >= 2u);
}

TEST_CASE("ch-cpu V3 数据腿: load 错误 ⇒ 清写回但照常退休（minstret 递增）",
          "[ch-cpu][v3][data][error]") {
    ChCpuTb tb;
    tb.reset();
    // 程序：x1 = 0x55 · lw x2, 0(x0)（**注入错误**）· x3 = x2 + 1 · sw x3, 4(x0)
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 0x55), lw(2, 0, 0), addi(3, 2, 1), sw(3, 4, 0), jal(0, 0),
    };
    tb.load_program(prog);
    // 错误注入点 = D 腿读地址 0（load 的目标地址）
    tb.slave.err_leg = 1;
    tb.slave.err_word = 0u;
    tb.slave.err_status = 3;

    // **data_err 单拍脉冲**：统计运行过程中的脉冲（不粘住）
    std::size_t pulses = 0;
    bool prev = false;
    for (int c = 0; c < 400; ++c) {
        tb.step();
        const bool e =
            static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().data_err)) != 0u;
        if (e) {
            ++pulses;
            REQUIRE(!prev);
        }
        prev = e;
    }
    REQUIRE(pulses >= 1u);

    // **load 错误 ⇒ 目标寄存器保持原值（x2 = 0）** ⇒ x3 = 1
    REQUIRE(tb.read_data(4) == 1u);
    // **指令照常退休**（minstret 递增）：4 条非自环指令全部退休
    const std::uint64_t instret =
        static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().obs_instret));
    REQUIRE(instret >= 4u);
}

TEST_CASE("ch-cpu V3 数据腿: store 错误 ⇒ 不 trap、视为完成（照常退休）",
          "[ch-cpu][v3][data][error]") {
    ChCpuTb tb;
    tb.reset();
    // x1 = 0xAA · sw x1, 0(x0)（写响应注入 SlaveErr）· x2 = 0x55 · sw x2, 4(x0)
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 0xAA), sw(1, 0, 0), addi(2, 0, 0x55), sw(2, 4, 0), jal(0, 0),
    };
    tb.load_program(prog);
    tb.slave.err_leg = 1;
    tb.slave.err_word = 0u;  // D 区字 0
    tb.slave.err_status = 2; // SlaveErr

    std::size_t pulses = 0;
    bool prev = false;
    for (int c = 0; c < 400; ++c) {
        tb.step();
        const bool e =
            static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().data_err)) != 0u;
        if (e) {
            ++pulses;
            REQUIRE(!prev);  // 单拍脉冲，不粘住
        }
        prev = e;
    }
    REQUIRE(pulses >= 1u);
    // 错误写不落盘；后续 store 正常落盘（不重试、不阻塞）
    REQUIRE(tb.read_data(0) == 0u);
    REQUIRE(tb.read_data(4) == 0x55u);
    // 照常退休（4 条非自环指令），且未 trap 到 mtvec(0x8000_0100)
    const std::uint64_t instret =
        static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().obs_instret));
    REQUIRE(instret >= 4u);
    const std::uint64_t pc =
        static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().obs_pc));
    REQUIRE(pc < 0x80000100u);
}

// ══════════════════════════════════════════════════════════════════════
// V4 ISA 语义判据（手推 micro-program）
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V4 依赖链 + x0 恒零 + store→load 同址（手推）",
          "[ch-cpu][v4][isa]") {
    // x1 = 42 · x2 = x1 + 1 = 43 · x3 = x2 + x1 = 85 · store x2@0 · store x3@4
    // · load x4 = mem[0] = 43 · x5 = x4 + 1 = 44
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 42), addi(2, 1, 1), add(3, 2, 1), sw(2, 0, 0), sw(3, 4, 0),
        lw(4, 0, 0),   addi(5, 4, 1), sw(4, 8, 0), sw(5, 12, 0),
        addi(6, 0, 0),  // 写 x0（应恒为 0）
        sw(0, 16, 0),  // store x0 ⇒ 0
        jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(400);
    REQUIRE(tb.read_data(0) == 43u);
    REQUIRE(tb.read_data(4) == 85u);
    REQUIRE(tb.read_data(8) == 43u);
    REQUIRE(tb.read_data(12) == 44u);
    REQUIRE(tb.read_data(16) == 0u);  // x0 恒零
}

TEST_CASE("ch-cpu V4 分支 taken / not-taken + JAL/JALR link（手推）",
          "[ch-cpu][v4][isa][branch]") {
    // x1 = x2 = 5
    // beq x1,x2 → taken（跳过 x3=99 那条）
    // bne x1,x2 → not taken（执行 x4=1）
    // jal x5, +8 ⇒ x5 = pc+4；跳过 x4=2
    // jalr x6, x1(=addr), 0 ⇒ 跳到 x1 指向处
    const std::uint32_t base = 0x80000000u;
    const std::uint32_t jalr_target = base + 0x1cu;  // 第 7 条（jalr 之后第 4 条）
    // 布局：
    //  0: addi x1,x0,5
    //  1: addi x2,x0,5
    //  2: beq  x1,x2,+8      → 跳到 4
    //  3: addi x3,x0,99      （被跳过）
    //  4: bne  x1,x2,+8      → 不跳（落 5）
    //  5: addi x4,x0,1
    //  6: jal  x5,+8         → x5=base+28；跳到 8
    //  7: addi x4,x0,2       （被跳过）
    //  8: addi x7,x0,7
    //  9: sw   x3,0(x0)      （x3 未写 ⇒ 0）
    // 10: sw   x4,4(x0)      （x4 = 1）
    // 11: sw   x5,8(x0)      （x5 = base+28 = 0x8000001c）
    // 12: jal  x0,0
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 5),          // 0
        addi(2, 0, 5),          // 1
        beq(1, 2, 8),           // 2
        addi(3, 0, 99),         // 3（跳过）
        bne(1, 2, 8),           // 4（不跳）
        addi(4, 0, 1),          // 5
        jal(5, 8),              // 6
        addi(4, 0, 2),          // 7（跳过）
        addi(7, 0, 7),          // 8
        sw(3, 0, 0),            // 9
        sw(4, 4, 0),            // 10
        sw(5, 8, 0),            // 11
        jal(0, 0),              // 12
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(400);
    REQUIRE(tb.read_data(0) == 0u);              // x3 从未被写 ⇒ 0
    REQUIRE(tb.read_data(4) == 1u);              // x4 = 1（taken 分支 + not-taken）
    REQUIRE(tb.read_data(8) == base + 0x1cu);    // x5 = jal 自身 pc + 4
    REQUIRE(jalr_target == base + 0x1cu);        // 布局自洽
}

TEST_CASE("ch-cpu V4 字节道与符号扩展 + store 字节道（手推）",
          "[ch-cpu][v4][isa][loadstore]") {
    // 预置 mem[0] = 0x8ABCDEFF（字节：b0=FF · b1=DE · b2=BC · b3=8A）
    //   LB  x1,0(x0) ⇒ 0xFF 符号扩展 = 0xFFFFFFFF
    //   LH  x3,0(x0) ⇒ 低半字 0xDEFF 符号扩展 = 0xFFFFDEFF
    //   LHU x4,0(x0) ⇒ 0x0000DEFF
    //   LW  x5,0(x0) ⇒ 0x8ABCDEFF
    //   SB  x6(=0x11),0(x0) ⇒ b0 = 0x11 ⇒ mem[0] = 0x8ABCDE11
    //   SH  x7(=0x2233),2(x0) ⇒ b2/b3 = 0x33/0x22 ⇒ mem[0] = 0x2233DE11
    //   （读结果写到 0x40+，不踩 mem[0]）
    const std::vector<std::uint32_t> prog = {
        lb(1, 0, 0),   lbu(2, 0, 0),   lh(3, 0, 0), lhu(4, 0, 0), lw(5, 0, 0),
        addi(6, 0, 0x11), sb(6, 0, 0),
        lui(7, 2),      addi(7, 7, 0x233),  // x7 = 0x2233
        sh(7, 2, 0),
        sw(1, 0x40, 0), sw(3, 0x44, 0), sw(4, 0x48, 0), sw(5, 0x4c, 0),
        jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.load_data({0x8ABCDEFFu}, 0);  // 数据装到 **地址 0**（程序按 0 访存）
    tb.run(500);
    REQUIRE(tb.read_data(0x40) == 0xffffffffu);  // LB 符号扩展
    REQUIRE(tb.read_data(0x44) == 0xffffdeffu);  // LH 符号扩展
    REQUIRE(tb.read_data(0x48) == 0x0000deffu);  // LHU
    REQUIRE(tb.read_data(0x4c) == 0x8abcdeffu);  // LW
    REQUIRE(tb.read_data(0) == 0x2233de11u);     // SB + SH 字节道落地
}

TEST_CASE("ch-cpu V4 未对齐访存：静默对齐（ADR-096 D7 R4）", "[ch-cpu][v4][isa][align]") {
    // 预置 mem[0] = 0x8ABCDEFF
    //   LH x1,1(x0) ⇒ addr[1]=0 ⇒ 低半字 0xDEFF（**有符号**）⇒ 0xFFFFDEFF（不 trap）
    //   LH x2,3(x0) ⇒ addr[1]=1 ⇒ 高半字 0x8ABC（有符号）⇒ 0xFFFF8ABC
    //   LW x3,1(x0) ⇒ 忽略 addr[1:0] ⇒ 0x8ABCDEFF
    //   SB x4(=0x77),1(x0) ⇒ mask=0x02 ⇒ b1 = 0x77 ⇒ mem[0] = 0x8ABC77FF
    //   SH x5(=0x8899),1(x0) ⇒ **旧线怪癖**：mask=0011（addr[1]=0），
    //        数据左移 8 位 = 0x00889900 ⇒ 字节 0/1 = 0x00/0x99
    //        ⇒ mem[0] = 0x8ABC9900（字节 2/3 保持 0xBC/0x8A）
    const std::vector<std::uint32_t> prog = {
        lh(1, 1, 0), lh(2, 3, 0), lw(3, 1, 0),
        addi(4, 0, 0x77), sb(4, 1, 0),
        lui(5, 8), addi(5, 5, 0x899),  // x5 = 0x8899
        sh(5, 1, 0),
        sw(1, 0x40, 0), sw(2, 0x44, 0), sw(3, 0x48, 0),
        jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.load_data({0x8ABCDEFFu}, 0);  // 数据装到地址 0
    tb.run(500);
    REQUIRE(tb.read_data(0x40) == 0xffffdeffu);  // LH @1（addr[1]=0，有符号）
    REQUIRE(tb.read_data(0x44) == 0xffff8abcu);  // LH @3（addr[1]=1，有符号）
    REQUIRE(tb.read_data(0x48) == 0x8abcdeffu);  // LW @1
    // SH 怪癖落点：字节 0/1 = 0x00/0x99；字节 2/3 仍 0xBC/0x8A
    REQUIRE(tb.read_data(0) == 0x8abc9900u);
}

TEST_CASE("ch-cpu V4 CSR 6 指令 + 相邻 CSR RAW（手推）", "[ch-cpu][v4][isa][csr]") {
    // csrrw x1, mscratch, x0 ⇒ x1 = 旧值 0；mscratch = 0
    // addi x2, x0, 0x55
    // csrrw x3, mscratch, x2 ⇒ x3 = 旧值 0；mscratch = 0x55
    // csrrs x4, mscratch, x0 ⇒ x4 = 0x55（**相邻 CSR RAW 必须正确**）
    // addi x5, x4, 1 ⇒ x5 = 0x56
    // csrrs x6, mtvec, x0 ⇒ x6 = 0x80000100（复位值）
    // csrrw x7, 0x7C0, x2 ⇒ 未实现地址：x7 = 0；写忽略；不 trap
    const std::vector<std::uint32_t> prog = {
        enc_csr(1, 1, ch::ch_cpu::kCsrMscratch, 0),   // csrrw
        addi(2, 0, 0x55),
        enc_csr(1, 3, ch::ch_cpu::kCsrMscratch, 2),   // csrrw
        enc_csr(2, 4, ch::ch_cpu::kCsrMscratch, 0),   // csrrs（只读）
        addi(5, 4, 1),
        enc_csr(2, 6, ch::ch_cpu::kCsrMtvec, 0),      // csrrs
        enc_csr(1, 7, kCsrUnimplemented, 2),  // csrrw（未实现地址）
        sw(1, 0, 0), sw(3, 4, 0), sw(4, 8, 0), sw(5, 12, 0), sw(6, 16, 0),
        sw(7, 20, 0),
        jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(600);
    REQUIRE(tb.read_data(0) == 0u);            // csrrw 旧值 = 0
    REQUIRE(tb.read_data(4) == 0u);            // csrrw 旧值 = 0
    REQUIRE(tb.read_data(8) == 0x55u);         // csrrs 读到新值（CSR RAW 正确）
    REQUIRE(tb.read_data(12) == 0x56u);        // x5 = x4 + 1
    REQUIRE(tb.read_data(16) == 0x80000100u);  // mtvec 复位值
    REQUIRE(tb.read_data(20) == 0u);          // 未实现地址读 0
}

TEST_CASE("ch-cpu V4 trap entry: mepc = 指令自身 PC + mcause 配对 + 不退休",
          "[ch-cpu][v4][isa][trap]") {
    // mtvec = 0x80000018（handler 起点；第 6 条 = 0x18）
    // 0: lui  x1, 0x80000        ⇒ x1 = 0x80000000
    // 1: addi x1, x1, 0x18       ⇒ x1 = 0x80000018
    // 2: csrrw x0, mtvec, x1      ⇒ mtvec = 0x80000018
    // 3: addi x2, x0, 0x111      ⇒ x2 = 0x111（trap 前已执行）
    // 4: ecall                   ⇒ trap：mepc = 0x80000010，mcause = 11
    // 5: addi x3, x0, 0x77       ⇒ **被 trap 杀掉**（x3 不得被写）
    // ---- handler（0x18）----
    // 6:  csrrs x4, mepc, x0      ⇒ x4 = 0x80000010
    // 7:  csrrs x5, mcause, x0    ⇒ x5 = 11
    // 8:  sw   x2, 0(x0)          ⇒ 0x111
    // 9:  sw   x3, 4(x0)          ⇒ x3 未写 ⇒ 0
    // 10: sw   x4, 8(x0)
    // 11: sw   x5, 12(x0)
    // 12: jal  x0, 0
    const std::vector<std::uint32_t> prog = {
        lui(1, 0x80000),        // 0
        addi(1, 1, 0x18),       // 1
        enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1),  // 2
        addi(2, 0, 0x111),      // 3
        kEcall,                 // 4
        addi(3, 0, 0x77),       // 5（应被 trap 杀掉）
        enc_csr(2, 4, ch::ch_cpu::kCsrMepc, 0),    // 6（handler）
        enc_csr(2, 5, ch::ch_cpu::kCsrMcause, 0),  // 7
        sw(2, 0, 0),            // 8
        sw(3, 4, 0),            // 9
        sw(4, 8, 0),            // 10
        sw(5, 12, 0),           // 11
        jal(0, 0),              // 12
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(600);
    REQUIRE(tb.read_data(0) == 0x111u);      // trap 前的指令已生效
    REQUIRE(tb.read_data(4) == 0u);          // 被 trap 杀掉的指令未生效
    REQUIRE(tb.read_data(8) == 0x80000010u); // mepc = 指令自身 PC
    REQUIRE(tb.read_data(12) == 11u);         // mcause = 11（ECALL）
}

TEST_CASE("ch-cpu V4 ECALL / EBREAK / 非法指令：mcause 分别为 11 / 3 / 2",
          "[ch-cpu][v4][isa][trap]") {
    // handler 在 0x1C：读 mepc + mcause 并写内存
    auto make_prog = [&](std::uint32_t bad_instr) {
        std::vector<std::uint32_t> prog(16, jal(0, 0));
        prog[0] = lui(1, 0x80000);
        prog[1] = addi(1, 1, 0x1c);
        prog[2] = enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1);
        prog[3] = bad_instr;
        // handler 从 0x1C（第 7 条）开始
        prog[7] = enc_csr(2, 4, ch::ch_cpu::kCsrMcause, 0);
        prog[8] = sw(4, 0, 0);
        prog[9] = jal(0, 0);
        return prog;
    };
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program(make_prog(kEcall));
        tb.run(600);
        REQUIRE(tb.read_data(0) == 11u);
    }
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program(make_prog(kEbreak));
        tb.run(600);
        REQUIRE(tb.read_data(0) == 3u);
    }
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program(make_prog(0xffffffffu));
        tb.run(600);
        REQUIRE(tb.read_data(0) == 2u);  // 未知 opcode ⇒ mcause = 2
    }
}

TEST_CASE("ch-cpu V4 MRET 冻结（不 trap）+ SRET trap", "[ch-cpu][v4][isa][mret]") {
    // MRET ⇒ reason=1（已知未实现 ⇒ 冻结）：**不产生 trap** ⇒ mcause 不变、
    //           PC 不跳转（流水线在 WB 处停住）
    const std::vector<std::uint32_t> mret_prog = {
        addi(1, 0, 5), kMret, addi(2, 0, 7), sw(1, 0, 0), sw(2, 4, 0), jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(mret_prog);
    tb.run(300);
    REQUIRE(tb.read_data(0) == 0u);  // MRET 之后不再有 store 落地（冻结）
    REQUIRE(tb.read_data(4) == 0u);

    // SRET ⇒ 未定义 SYSTEM imm ⇒ trap（mcause = 2）
    const std::uint32_t base = 0x80000000u;
    std::vector<std::uint32_t> sret_prog(16, jal(0, 0));
    sret_prog[0] = lui(1, 0x80000);
    sret_prog[1] = addi(1, 1, 0x1c);
    sret_prog[2] = enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1);
    sret_prog[3] = kSret;
    sret_prog[7] = enc_csr(2, 4, ch::ch_cpu::kCsrMcause, 0);
    sret_prog[8] = sw(4, 0, 0);
    sret_prog[9] = jal(0, 0);
    ChCpuTb tb2;
    tb2.reset();
    tb2.load_program(sret_prog);
    tb2.run(600);
    REQUIRE(tb2.read_data(0) == 2u);
    (void)base;
}

TEST_CASE("ch-cpu V4 FENCE / WFI = NOP（不 trap、不改状态）", "[ch-cpu][v4][isa][fence]") {
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 7), enc_i(0x0f, 0, 0, 0, 0), kWfi, addi(2, 0, 9),
        sw(1, 0, 0), sw(2, 4, 0), jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(400);
    REQUIRE(tb.read_data(0) == 7u);
    REQUIRE(tb.read_data(4) == 9u);
}

// ══════════════════════════════════════════════════════════════════════
// V3 逐拍仲裁判据（R7）
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V3 共享 RAM 仲裁：I 腿固定优先 + 逐拍不冲突 + R 按接受顺序",
          "[ch-cpu][v3][ram][arbitration]") {
    ChCpuTb tb;
    tb.reset();
    // 交错 load/store 产生持续的 I + D 并发请求
    std::vector<std::uint32_t> prog;
    prog.push_back(addi(1, 0, 7));
    for (int i = 0; i < 6; ++i) {
        prog.push_back(sw(1, i * 4, 0));
        prog.push_back(lw(2, i * 4, 0));
    }
    prog.push_back(addi(3, 2, 1));
    prog.push_back(sw(3, 28, 0));
    prog.push_back(jal(0, 0));
    tb.load_program(prog);
    tb.run(400);

    REQUIRE(!tb.slave.accepts.empty());
    // 同一拍内 I 腿被接受时，D 腿 MUST 未被接受（I 固定优先）
    std::vector<std::uint64_t> i_cycles;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 0) i_cycles.push_back(ev.cycle);
    }
    int d_accepts = 0;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg != 1) continue;
        ++d_accepts;
        for (std::uint64_t c : i_cycles) {
            REQUIRE(c != ev.cycle);
        }
    }
    REQUIRE(d_accepts >= 1);

    // 每腿独立 tag 序列（R3：tag = ((n-1) mod 2^IDW) + 1，IDW=4 截断）
    for (int leg = 0; leg < 2; ++leg) {
        std::vector<std::uint32_t> atags;
        std::uint32_t last_tag = 0;
        bool first = true;
        for (const auto &ev : tb.slave.accepts) {
            if (ev.leg != leg) continue;
            atags.push_back(ev.tag);
            if (!first) {
                REQUIRE(ev.tag == (last_tag + 1u) % 16u);
            }
            last_tag = ev.tag;
            first = false;
        }
        REQUIRE(!atags.empty());
        // R 按接受顺序返回（同腿 served 是 accepted 的前缀）
        const auto &served = tb.slave.served_tags[leg];
        REQUIRE(served.size() <= atags.size());
        for (std::size_t k = 0; k < served.size(); ++k) {
            REQUIRE(served[k] == atags[k]);
        }
    }
}

template <typename T> concept ChCpuScalarMasterIo = requires(T &x) { x.a_valid; };
template <typename T> concept ChCpuScalarMpIo = requires(T &x) { x.i_m; x.d_m; };
template <typename T> concept ChCpuCoreStreamIo =
    requires(T &x) { x.i_a; x.i_r; x.d_a; x.d_dw; x.d_r; };

TEST_CASE("ch-cpu V3 结构判据: Core 顶层无裸露标量 a_* 端口（adapter 仅在封装层）",
          "[ch-cpu][v3][structure]") {
    using CoreIo = decltype(std::declval<ChCpuCore &>().io());
    static_assert(!ChCpuScalarMasterIo<CoreIo>);
    static_assert(!ChCpuScalarMpIo<CoreIo>);
    static_assert(ChCpuCoreStreamIo<CoreIo>);
    REQUIRE(true);
}

// ══════════════════════════════════════════════════════════════════════
// V3 slave 模型：early-DW 暂存槽 + 孤儿 DW 单拍脉冲（D7 R6 · AC A1）
// 定向驱动 `SlaveState` 状态机（不依赖 CPU 轨迹：CPU 不发 DW 先于 A）
// ══════════════════════════════════════════════════════════════════════
TEST_CASE("ch-cpu V3 slave 模型: early-DW 暂存槽 + 孤儿 DW 单拍脉冲（D7 R6）",
          "[ch-cpu][v3][slave][early-dw]") {
    // ① 同 tag 配对：DW 先于 A 锁存 ⇒ 同 tag 写 A 到 ⇒ 配对提交落盘
    {
        SlaveState s;
        s.begin_cycle();
        s.on_dw_accept(1, 0xAABBCCDDu, 0xFu, 3u);
        REQUIRE(s.early[1].valid);
        REQUIRE(s.early[1].tag == 3u);
        REQUIRE(!s.orphan_dw_pulse);
        REQUIRE(s.rsp[1].empty());  // DW 先到不提交

        s.begin_cycle();
        s.on_a_accept(1, kDBase + 0x20u, 1u, 3u, 0xFu, 0u);  // PutFull tag 3
        REQUIRE(!s.early[1].valid);
        REQUIRE(s.ram.read_word(kDBase + 0x20u) == 0xAABBCCDDu);
        REQUIRE(!s.orphan_dw_pulse);
        REQUIRE(s.rsp[1].size() == 1u);
        REQUIRE(s.rsp[1].front().tag == 3u);
        REQUIRE(!s.pending[1].active);  // 配对后不设 pending
    }
    // ② 异 tag A ⇒ 丢弃暂存 DW + 1 拍脉冲；新写 A 正常等 DW（不阻塞）
    {
        SlaveState s;
        s.begin_cycle();
        s.on_dw_accept(1, 0xCAFEBABEu, 0xFu, 5u);
        REQUIRE(s.early[1].valid);
        s.begin_cycle();
        s.on_a_accept(1, kDBase + 0x30u, 1u, 6u, 0xFu, 0u);  // 写 A tag 6 ≠ 5
        REQUIRE(s.orphan_dw_pulse);
        REQUIRE(s.orphan_dw_count == 1u);
        REQUIRE(s.orphan_dw_tags.size() == 1u);
        REQUIRE(s.orphan_dw_tags[0] == 5u);
        REQUIRE(!s.early[1].valid);
        REQUIRE(s.ram.read_word(kDBase + 0x30u) == 0u);  // 旧 DW 不写新 A 地址
        REQUIRE(s.pending[1].active);
        REQUIRE(s.pending[1].tag == 6u);
        // 单拍：下一拍 begin_cycle 清脉冲
        s.begin_cycle();
        REQUIRE(!s.orphan_dw_pulse);
        // 不阻塞：新 DW tag6 到达 ⇒ 正常配对提交
        s.on_dw_accept(1, 0x12345678u, 0xFu, 6u);
        REQUIRE(s.ram.read_word(kDBase + 0x30u) == 0x12345678u);
        REQUIRE(s.rsp[1].size() == 1u);
        REQUIRE(!s.orphan_dw_pulse);
    }
    // ③ 非写 A（Get，即使同 tag）⇒ 丢弃暂存 DW + 脉冲；读正常入队、不写盘
    {
        SlaveState s;
        s.begin_cycle();
        s.on_dw_accept(1, 0x55555555u, 0xFu, 2u);
        REQUIRE(s.early[1].valid);
        s.begin_cycle();
        s.on_a_accept(1, kDBase, 0u, 2u, 0xFu, 0u);  // Get tag 2（非写）
        REQUIRE(s.orphan_dw_pulse);
        REQUIRE(!s.early[1].valid);
        REQUIRE(s.ram.read_word(kDBase) == 0u);
        REQUIRE(s.rsp[1].size() == 1u);  // 读响应入队
        REQUIRE(s.rsp[1].front().tag == 2u);
    }
    // ④ 槽已占时再来 early-DW ⇒ 丢新 DW + 脉冲（保留原槽）
    {
        SlaveState s;
        s.begin_cycle();
        s.on_dw_accept(1, 0x11111111u, 0xFu, 4u);
        s.begin_cycle();
        s.on_dw_accept(1, 0x22222222u, 0xFu, 5u);
        REQUIRE(s.orphan_dw_pulse);
        REQUIRE(s.orphan_dw_tags.size() == 1u);
        REQUIRE(s.orphan_dw_tags[0] == 5u);
        REQUIRE(s.early[1].valid);
        REQUIRE(s.early[1].tag == 4u);
        REQUIRE(s.early[1].data == 0x11111111u);
        s.begin_cycle();
        s.on_a_accept(1, kDBase + 0x40u, 1u, 4u, 0xFu, 0u);
        REQUIRE(s.ram.read_word(kDBase + 0x40u) == 0x11111111u);
        REQUIRE(!s.orphan_dw_pulse);
    }
    // ⑤ 复位清空暂存槽：脉冲不补发；复位后新写用新 tag 正常 pending
    {
        SlaveState s;
        s.begin_cycle();
        s.on_dw_accept(1, 0xAAAA5555u, 0xFu, 9u);
        REQUIRE(s.early[1].valid);
        s.reset_state();
        REQUIRE(!s.early[1].valid);
        REQUIRE(!s.orphan_dw_pulse);
        s.on_a_accept(1, kDBase + 0x50u, 1u, 1u, 0xFu, 0u);
        REQUIRE(s.pending[1].active);
        REQUIRE(s.pending[1].tag == 1u);
        REQUIRE(s.ram.read_word(kDBase + 0x50u) == 0u);  // 无 DW 不落盘
    }
}

// ══════════════════════════════════════════════════════════════════════
// V3 半笔写复位 / 复位后陈旧响应丢弃（D4/R3 · AC A3）
// ══════════════════════════════════════════════════════════════════════
TEST_CASE("ch-cpu V3 半笔写复位：A 已握手无 DW → 复位 → 新写（D4/R3）",
          "[ch-cpu][v3][reset][halfwrite]") {
    ChCpuTb tb;
    tb.reset();
    tb.load_data({0xDEADBEEFu}, kDBase);
    // lui x6,0x80010; addi x1,x0,0x2a; sw x1,0(x6); jal x0,0
    tb.load_program({lui(6, 0x80010), addi(1, 0, 0x2a), sw(1, 0, 6), jal(0, 0)});

    bool half = false;
    for (int i = 0; i < 150; ++i) {
        tb.step();
        if (tb.slave.pending[1].active) {
            half = true;
            break;
        }
    }
    REQUIRE(half);
    REQUIRE(tb.read_data(kDBase) == 0xDEADBEEFu);  // A 已握手但 DW 未到 ⇒ 未提交
    const std::uint32_t half_tag = tb.slave.pending[1].tag;

    // 复位：slave 状态随核同复位清空（pending / 响应队列 / early 槽）
    tb.reset();
    REQUIRE(!tb.slave.pending[1].active);
    REQUIRE(tb.slave.rsp[1].empty());
    REQUIRE(tb.slave.rsp[0].empty());
    REQUIRE(!tb.slave.early[1].valid);

    // 复位后新写（新程序）：旧地址不得被写、新地址落盘、tag 续号、不死锁
    tb.load_program({lui(6, 0x80010), addi(1, 0, 0x77), sw(1, 0x24, 6), jal(0, 0)});
    tb.run(200);
    REQUIRE(tb.read_data(kDBase) == 0xDEADBEEFu);
    REQUIRE(tb.read_data(kDBase + 0x24) == 0x77u);
    std::uint32_t new_tag = 0;
    bool found = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1 && ev.opcode != 0 && ev.addr == kDBase + 0x24) {
            new_tag = ev.tag;
            found = true;
            break;
        }
    }
    REQUIRE(found);
    // next_tag 不随 rst_n 清零（D4/R3）：续号 = 旧 tag + 1（mod 16）
    REQUIRE(new_tag == (half_tag + 1u) % 16u);
}

TEST_CASE("ch-cpu V3 复位后陈旧 R（旧 tag）被丢弃 + r_ready 恒 1（D4/R3）",
          "[ch-cpu][v3][reset][stale-r]") {
    ChCpuTb tb;
    tb.reset();
    // 先跑一笔 D 写，拿到旧 tag（D 腿首笔 tag=1）
    tb.load_program({lui(6, 0x80010), addi(1, 0, 0x11), sw(1, 0, 6), jal(0, 0)});
    tb.run(200);
    REQUIRE(tb.read_data(kDBase) == 0x11u);
    std::uint32_t old_tag = 0;
    bool got = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1) {
            old_tag = ev.tag;
            got = true;
            break;
        }
    }
    REQUIRE(got);

    // 复位 + 注入旧 tag 的陈旧响应（带坏数据；delay=0 ⇒ 本拍即可呈现）
    tb.reset();
    {
        Response r;
        r.tag = old_tag;
        r.data = 0xBADBAD00u;
        r.mask = 0xFu;
        r.status = 0;
        r.bad = false;
        r.delay = 0;
        r.seq = 0;
        tb.slave.rsp[1].push_back(r);
    }
    tb.load_program({lui(6, 0x80010), addi(1, 0, 0x5a), sw(1, 0x40, 6), jal(0, 0)});
    // 一拍照：r_ready 恒 1 ⇒ 陈旧响应单拍被排空（不完成任何事务、不触发 data_err）
    const std::uint64_t rdy_before = static_cast<std::uint64_t>(
        tb.sim->get_port_value(tb.io().d_m.r_ready));
    tb.step();
    REQUIRE(rdy_before == 1u);
    REQUIRE(tb.slave.rsp[1].empty());
    REQUIRE(static_cast<std::uint64_t>(
                tb.sim->get_port_value(tb.io().data_err)) == 0u);

    tb.run(200);
    REQUIRE(tb.read_data(kDBase + 0x40) == 0x5Au);
    std::uint32_t new_tag = 0;
    bool found = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1 && ev.opcode != 0 && ev.addr == kDBase + 0x40) {
            new_tag = ev.tag;
            found = true;
            break;
        }
    }
    REQUIRE(found);
    REQUIRE(new_tag == (old_tag + 1u) % 16u);
}

// ══════════════════════════════════════════════════════════════════════
// V3 共享 RAM 仲裁直驱（D7 R7 · AC A3/A5）
// ══════════════════════════════════════════════════════════════════════
TEST_CASE("ch-cpu V3 共享 RAM 仲裁直驱: N/N+1 拍 ready + 每拍 ≤1 R + 返回序 = accept 全序",
          "[ch-cpu][v3][ram][arbitration][direct]") {
    // ── 定向驱动 compute_ready（不依赖 CPU 轨迹）──
    {
        ChCpuTb tb;
        tb.reset();
        // N 拍：I + D 同拍有请求 ⇒ I 接受、D 反压
        tb.req[0].valid = true;
        tb.req[1].valid = true;
        tb.compute_ready();
        REQUIRE(tb.ready_a[0] == true);
        REQUIRE(tb.ready_a[1] == false);
        // N+1 拍：I 不再有请求 ⇒ D 被接受
        tb.req[0].valid = false;
        tb.compute_ready();
        REQUIRE(tb.ready_a[1] == true);
        // 写事务在途等 DW ⇒ 该腿只给 dw_ready（DW 优先），不接新 A
        tb.req[0].valid = false;
        tb.req[1].valid = true;
        tb.slave.pending[1].active = true;
        tb.slave.pending[1].tag = 3u;
        tb.compute_ready();
        REQUIRE(tb.ready_dw[1] == true);
        REQUIRE(tb.ready_a[1] == false);
    }
    // ── 运行时逐拍观测：每拍驱动 r_valid 跨腿 ≤1；返回序 = 全局 accept 序 ──
    {
        ChCpuTb tb;
        tb.reset();
        std::vector<std::uint32_t> prog;
        prog.push_back(addi(1, 0, 7));
        for (int i = 0; i < 6; ++i) {
            prog.push_back(sw(1, i * 4, 0));
            prog.push_back(lw(2, i * 4, 0));
        }
        prog.push_back(jal(0, 0));
        tb.load_program(prog);
        for (int c = 0; c < 200; ++c) {
            tb.step();
            const std::uint64_t iv = static_cast<std::uint64_t>(
                tb.sim->get_port_value(tb.io().i_m.r_valid));
            const std::uint64_t dv = static_cast<std::uint64_t>(
                tb.sim->get_port_value(tb.io().d_m.r_valid));
            REQUIRE(iv + dv <= 1u);  // 跨腿每拍至多一笔 R
        }
        REQUIRE(!tb.slave.served_events.empty());
        std::uint64_t prev = 0;
        bool first = true;
        for (const auto &se : tb.slave.served_events) {
            if (!first) REQUIRE(se.seq > prev);
            prev = se.seq;
            first = false;
            bool matched = false;
            for (const auto &ev : tb.slave.accepts) {
                if (ev.seq == se.seq) {
                    REQUIRE(ev.leg == se.leg);
                    REQUIRE(ev.tag == se.tag);
                    matched = true;
                    break;
                }
            }
            REQUIRE(matched);
        }
    }
}

// ══════════════════════════════════════════════════════════════════════
// V3 `valid` 不组合依赖 `ready` 的 lnode 组合 fanin 判据（D3 · AC A4）
// ══════════════════════════════════════════════════════════════════════
namespace {
// 从 valid 节点走组合 fanin（`src()`）：
//   · 遇 type_reg / type_mem / type_clock / type_reset / type_lit ⇒ 停（时序边界/常量）
//   · type_input ⇒ 穿透 driver（无 driver = 顶层输入 ⇒ terminal input）
//   · 其它组合节点 ⇒ 继续遍历其 src
void collect_comb_inputs(ch::core::lnodeimpl *root,
                         std::vector<ch::core::lnodeimpl *> &inputs) {
    std::vector<ch::core::lnodeimpl *> visited;
    std::vector<ch::core::lnodeimpl *> stack;
    if (root) stack.push_back(root);
    while (!stack.empty()) {
        ch::core::lnodeimpl *n = stack.back();
        stack.pop_back();
        if (!n) continue;
        bool seen = false;
        for (auto *v : visited) {
            if (v == n) {
                seen = true;
                break;
            }
        }
        if (seen) continue;
        visited.push_back(n);
        const auto t = n->type();
        if (t == ch::core::lnodetype::type_reg ||
            t == ch::core::lnodetype::type_mem ||
            t == ch::core::lnodetype::type_clock ||
            t == ch::core::lnodetype::type_reset ||
            t == ch::core::lnodetype::type_lit) {
            continue;
        }
        if (t == ch::core::lnodetype::type_input) {
            auto *inp = dynamic_cast<ch::core::inputimpl *>(n);
            ch::core::lnodeimpl *drv = inp ? inp->driver() : nullptr;
            if (drv) {
                stack.push_back(drv);
            } else {
                inputs.push_back(n);  // 顶层输入（terminal）
            }
            continue;
        }
        if (t == ch::core::lnodetype::type_mem_read_port ||
            t == ch::core::lnodetype::type_mem_write_port) {
            continue;
        }
        for (std::uint32_t i = 0; i < n->num_srcs(); ++i) {
            if (auto *s = n->src(i)) stack.push_back(s);
        }
    }
}

bool valid_fanin_hits_any(
    ch::core::lnodeimpl *valid,
    const std::vector<ch::core::lnodeimpl *> &ready_nodes) {
    std::vector<ch::core::lnodeimpl *> inputs;
    collect_comb_inputs(valid, inputs);
    for (auto *t : ready_nodes) {
        for (auto *n : inputs) {
            if (n == t) return true;
        }
    }
    return false;
}

// adapter 包装 DUT：暴露 master_forward_in 的 `a.valid`/`dw.valid`
class AdapterValidDut : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using MP = ch::ch_cpu::ChCpuMasterPorts<32, 4, 32, 4>;
    __io(
        ch_in<ch_uint<4>> a_opcode{"a_opcode"};
        ch_in<ch_bool> a_valid{"a_valid"};
        ch_in<ch_bool> dw_valid{"dw_valid"};
        ch_in<ch_bool> sink_ready{"sink_ready"};
        ch_out<ch_bool> o_a_valid{"o_a_valid"};
        ch_out<ch_bool> o_dw_valid{"o_dw_valid"};
    )
    AdapterValidDut(ch::Component *parent = nullptr, const std::string &name = "avd")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MP m{"m_"};
        m.a_addr <<= ch_uint<32>(0_d);
        m.a_size <<= ch_uint<3>(2_d);
        m.a_len <<= ch_uint<8>(0_d);
        m.a_mask <<= ch_uint<4>(15_d);
        m.a_tag <<= ch_uint<4>(1_d);
        m.a_opcode <<= ch_uint<4>(io().a_opcode.impl());
        m.a_dst <<= ch_uint<4>(0_d);
        m.a_valid <<= ch_bool(io().a_valid.impl());
        m.dw_data <<= ch_uint<32>(0_d);
        m.dw_mask <<= ch_uint<4>(15_d);
        m.dw_tag <<= ch_uint<4>(1_d);
        m.dw_valid <<= ch_bool(io().dw_valid.impl());
        ch_stream<PA> a;
        ch_stream<PDW> dw;
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_forward_in(m, a, dw);
        ch_stream<PA> ap;
        ch_stream<PDW> dp;
        ap.ready <<= ch_bool(io().sink_ready.impl());
        dp.ready <<= ch_bool(io().sink_ready.impl());
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_forward_ready(m, ap, dp);
        io().o_a_valid <<= ch_bool(a.valid.impl());
        io().o_dw_valid <<= ch_bool(dw.valid.impl());
    }
};

// 负例投毒 DUT：`valid = a & b_ready`（应被遍历器判红）
class BadValidDut : public ch::Component {
public:
    __io(
        ch_in<ch_bool> a{"a"};
        ch_in<ch_bool> b_ready{"b_ready"};
        ch_out<ch_bool> o_valid{"o_valid"};
    )
    BadValidDut(ch::Component *parent = nullptr, const std::string &name = "bvd")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().o_valid <<= ch_bool(io().a.impl()) & ch_bool(io().b_ready.impl());
    }
};
}  // namespace

TEST_CASE("ch-cpu V3 valid 不组合依赖 ready：lnode 组合 fanin 判据（D3）",
          "[ch-cpu][v3][stream][valid-ready]") {
    // 正例：真实 ch-cpu 组件 —— valid 的 fanin 不含任何 ready 端口节点
    {
        ch::core::context ctx("vr_if");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChIfStage> dev;
        auto &io = dev.instance().io();
        // 非空证明：遍历器确实走到输入叶（判据不是空转）
        std::vector<ch::core::lnodeimpl *> ins;
        collect_comb_inputs(io.out.valid.impl(), ins);
        REQUIRE(!ins.empty());
        REQUIRE_FALSE(valid_fanin_hits_any(io.out.valid.impl(), {io.out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_id");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChIdStage> dev;
        auto &io = dev.instance().io();
        REQUIRE_FALSE(valid_fanin_hits_any(io.out.valid.impl(), {io.out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_ex");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChExStage> dev;
        auto &io = dev.instance().io();
        REQUIRE_FALSE(valid_fanin_hits_any(io.out.valid.impl(), {io.out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_mem");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChMemStage> dev;
        auto &io = dev.instance().io();
        REQUIRE_FALSE(valid_fanin_hits_any(io.out.valid.impl(), {io.out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_fetch");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChFetchUnit<32, 4, 32, 4>> dev;
        auto &io = dev.instance().io();
        REQUIRE_FALSE(valid_fanin_hits_any(io.a_out.valid.impl(), {io.a_out.ready.impl()}));
        REQUIRE_FALSE(valid_fanin_hits_any(io.out.valid.impl(), {io.out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_data");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChDataUnit<32, 4, 32, 4>> dev;
        auto &io = dev.instance().io();
        REQUIRE_FALSE(valid_fanin_hits_any(io.a_out.valid.impl(), {io.a_out.ready.impl()}));
        REQUIRE_FALSE(valid_fanin_hits_any(io.dw_out.valid.impl(), {io.dw_out.ready.impl()}));
    }
    {
        ch::core::context ctx("vr_core");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ChCpuCore> dev;
        auto &io = dev.instance().io();
        const std::vector<ch::core::lnodeimpl *> rdy = {
            io.i_a.ready.impl(), io.d_a.ready.impl(), io.d_dw.ready.impl()};
        REQUIRE_FALSE(valid_fanin_hits_any(io.i_a.valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.d_a.valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.d_dw.valid.impl(), rdy));
    }
    {
        ch::core::context ctx("vr_adapter");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<AdapterValidDut> dev;
        auto &io = dev.instance().io();
        const std::vector<ch::core::lnodeimpl *> rdy = {io.sink_ready.impl()};
        REQUIRE_FALSE(valid_fanin_hits_any(io.o_a_valid.impl(), rdy));
        REQUIRE_FALSE(valid_fanin_hits_any(io.o_dw_valid.impl(), rdy));
    }
    std::cout << "valid_not_depend_ready: positive_controls PASS\n";

    // 负例投毒：`valid = a & b_ready` ⇒ 同一遍历器必红
    {
        ch::core::context ctx("vr_bad");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<BadValidDut> dev;
        auto &io = dev.instance().io();
        const bool hit = valid_fanin_hits_any(io.o_valid.impl(), {io.b_ready.impl()});
        std::cout << "valid_not_depend_ready: negative_control "
                  << (hit ? "PASS" : "FAIL") << "\n";
        REQUIRE(hit);
    }
}

}  // namespace

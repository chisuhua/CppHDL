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
    // pc = 0x80000000 + 4*index；覆盖 branch taken/not-taken + JAL/JALR（真执行 jalr）：
    //  0: addi x1,x0,5
    //  1: addi x2,x0,5
    //  2: beq  x1,x2,+8        → idx4
    //  3: addi x3,x0,99        （被跳过）
    //  4: bne  x1,x2,+8        → 不跳（落 idx5）
    //  5: addi x4,x0,1
    //  6: jal  x5,+8           → x5=0x80000018+4=0x1c；跳 idx8
    //  7: addi x4,x0,2         （被跳过）
    //  8: addi x7,x0,7
    //  9: lui  x8,0x80000      → x8=0x80000000
    // 10: addi x8,x8,0x39      → x8=0x80000039（奇地址）
    // 11: jalr x6,x8,0         → (0x80000039+0)&~1=0x80000038；x6=0x2c+4=0x30；跳 idx14
    // 12: addi x9,x0,0x55      （被跳过）
    // 13: addi x10,x0,0x66     （被跳过）
    // 14: addi x11,x0,0x77     （jalr #1 落点）
    // 15: jalr x13,x8,7        → (0x80000039+7)&~1=0x80000040；x13=0x3c+4=0x40；跳 idx16
    // 16: addi x16,x8,0x17     → x16=0x80000050（jalr #2 落点）
    // 17: jalr x17,x16,-8      → (0x80000050-8)&~1=0x80000048；x17=0x44+4=0x48；跳 idx18
    // 18: addi x18,x0,0x99     （jalr #3 落点）
    // 19..: sw 结果到内存（0:x3, 4:x4, 8:x5, 12:x6, 16:x9, 20:x10, 24:x11,
    //                       28:x13, 32:x16, 36:x17, 40:x18）
    const std::uint32_t base = 0x80000000u;
    const std::vector<std::uint32_t> prog = {
        addi(1, 0, 5),      // 0
        addi(2, 0, 5),      // 1
        beq(1, 2, 8),       // 2
        addi(3, 0, 99),     // 3（跳过）
        bne(1, 2, 8),       // 4（不跳）
        addi(4, 0, 1),      // 5
        jal(5, 8),          // 6
        addi(4, 0, 2),      // 7（跳过）
        addi(7, 0, 7),      // 8
        lui(8, 0x80000),    // 9
        addi(8, 8, 0x39),   // 10
        jalr(6, 8, 0),      // 11
        addi(9, 0, 0x55),   // 12（跳过）
        addi(10, 0, 0x66),  // 13（跳过）
        addi(11, 0, 0x77),  // 14
        jalr(13, 8, 7),     // 15
        addi(16, 8, 0x17),  // 16
        jalr(17, 16, -8),   // 17
        addi(18, 0, 0x99),  // 18
        sw(3, 0, 0),        // 19
        sw(4, 4, 0),        // 20
        sw(5, 8, 0),        // 21
        sw(6, 12, 0),       // 22
        sw(9, 16, 0),       // 23
        sw(10, 20, 0),      // 24
        sw(11, 24, 0),      // 25
        sw(13, 28, 0),      // 26
        sw(16, 32, 0),      // 27
        sw(17, 36, 0),      // 28
        sw(18, 40, 0),      // 29
        jal(0, 0),          // 30
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(800);
    REQUIRE(tb.read_data(0) == 0u);               // x3 从未被写 ⇒ 0
    REQUIRE(tb.read_data(4) == 1u);               // x4 = 1（taken + not-taken）
    REQUIRE(tb.read_data(8) == base + 0x1cu);     // x5 = jal 自身 pc + 4（0x18+4）
    REQUIRE(tb.read_data(12) == base + 0x30u);    // x6 = jalr #1 自身 pc + 4（0x2c+4）
    REQUIRE(tb.read_data(16) == 0u);              // x9 被跳过
    REQUIRE(tb.read_data(20) == 0u);              // x10 被跳过
    REQUIRE(tb.read_data(24) == 0x77u);           // x11 = jalr #1 落点
    REQUIRE(tb.read_data(28) == base + 0x40u);    // x13 = jalr #2 自身 pc + 4（0x3c+4）
    REQUIRE(tb.read_data(32) == base + 0x50u);    // x16 = 0x80000039 + 0x17
    REQUIRE(tb.read_data(36) == base + 0x48u);    // x17 = jalr #3 link（0x44+4）且目标 = 0x80000048
    REQUIRE(tb.read_data(40) == 0x99u);           // x18 = jalr #3 落点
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
    // 覆盖 CSR 6 指令（f3=1/2/3/5/6/7）+ 相邻 CSR RAW + 旧值返回 + rd=x0 + zimm + 未实现地址：
    //  0: csrrw x1, mscratch, x0      → x1=0；mscratch=0
    //  1: addi x2, x0, 0x55
    //  2: csrrw x3, mscratch, x2      → x3=0；mscratch=0x55
    //  3: csrrs x4, mscratch, x0      → x4=0x55（相邻 CSR RAW）
    //  4: addi x5, x4, 1              → x5=0x56
    //  5: csrrs x6, mtvec, x0         → x6=0x80000100
    //  6: csrrw x7, 0x7C0, x2         → x7=0；写忽略
    //  7: addi x8, x0, 0x0f
    //  8: csrrw x0, mscratch, x8      → mscratch=0x0f；rd=x0 不回写
    //  9: csrrc x9, mscratch, x4      → x9=0x0f；mscratch=0x0f & ~0x55 = 0x0a
    // 10: csrrwi x10, mscratch, 0x15  → x10=0x0a；mscratch=0x15
    // 11: csrrsi x11, mscratch, 0x08  → x11=0x15；mscratch=0x1d
    // 12: csrrci x12, mscratch, 0x05  → x12=0x1d；mscratch=0x18
    // 13: csrrsi x13, mscratch, 0     → x13=0x18（zimm=0 无写）
    // 14: csrrs x15, mscratch, x0     → x15=0x18
    const std::vector<std::uint32_t> prog = {
        enc_csr(1, 1, ch::ch_cpu::kCsrMscratch, 0),   // csrrw
        addi(2, 0, 0x55),
        enc_csr(1, 3, ch::ch_cpu::kCsrMscratch, 2),   // csrrw
        enc_csr(2, 4, ch::ch_cpu::kCsrMscratch, 0),   // csrrs（只读）
        addi(5, 4, 1),
        enc_csr(2, 6, ch::ch_cpu::kCsrMtvec, 0),      // csrrs
        enc_csr(1, 7, kCsrUnimplemented, 2),          // csrrw（未实现地址）
        addi(8, 0, 0x0f),
        enc_csr(1, 0, ch::ch_cpu::kCsrMscratch, 8),   // csrrw rd=x0
        enc_csr(3, 9, ch::ch_cpu::kCsrMscratch, 4),   // csrrc
        enc_csr(5, 10, ch::ch_cpu::kCsrMscratch, 0x15),  // csrrwi
        enc_csr(6, 11, ch::ch_cpu::kCsrMscratch, 0x08),  // csrrsi
        enc_csr(7, 12, ch::ch_cpu::kCsrMscratch, 0x05),  // csrrci
        enc_csr(6, 13, ch::ch_cpu::kCsrMscratch, 0),     // csrrsi zimm=0
        enc_csr(2, 15, ch::ch_cpu::kCsrMscratch, 0),     // csrrs
        sw(1, 0, 0), sw(3, 4, 0), sw(4, 8, 0), sw(5, 12, 0), sw(6, 16, 0),
        sw(7, 20, 0), sw(9, 24, 0), sw(10, 28, 0), sw(11, 32, 0),
        sw(12, 36, 0), sw(13, 40, 0), sw(15, 44, 0), sw(0, 48, 0),
        jal(0, 0),
    };
    ChCpuTb tb;
    tb.reset();
    tb.load_program(prog);
    tb.run(1200);
    REQUIRE(tb.read_data(0) == 0u);             // x1 = 旧值 0
    REQUIRE(tb.read_data(4) == 0u);             // x3 = 旧值 0
    REQUIRE(tb.read_data(8) == 0x55u);          // x4 = 0x55（相邻 CSR RAW）
    REQUIRE(tb.read_data(12) == 0x56u);         // x5 = x4 + 1
    REQUIRE(tb.read_data(16) == 0x80000100u);   // x6 = mtvec 复位值
    REQUIRE(tb.read_data(20) == 0u);            // x7 = 未实现地址读 0
    REQUIRE(tb.read_data(24) == 0x0fu);         // x9 = csrrc 旧值
    REQUIRE(tb.read_data(28) == 0x0au);         // x10 = csrrwi 旧值 0x0a
    REQUIRE(tb.read_data(32) == 0x15u);         // x11 = csrrsi 旧值 0x15
    REQUIRE(tb.read_data(36) == 0x1du);         // x12 = csrrci 旧值 0x1d
    REQUIRE(tb.read_data(40) == 0x18u);         // x13 = csrrsi zimm=0 旧值 0x18
    REQUIRE(tb.read_data(44) == 0x18u);         // x15 = 最终 mscratch = 0x18
    REQUIRE(tb.read_data(48) == 0u);            // x0 恒零（csrrw rd=x0 不写回）

    // 更老 CSR 写跨 trap 不丢：csrrw mscratch 在 ecall 之前提交；handler 读回 0x77
    {
        const std::vector<std::uint32_t> trap_prog = {
            lui(1, 0x80000),                      // 0
            addi(1, 1, 0x1c),                     // 1
            enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1),  // 2: mtvec = 0x8000001c (idx7)
            addi(2, 0, 0x77),                     // 3
            enc_csr(1, 0, ch::ch_cpu::kCsrMscratch, 2),  // 4: 更老 CSR 写
            kEcall,                               // 5: trap
            addi(3, 0, 0x55),                     // 6: 被 trap 杀掉
            enc_csr(2, 4, ch::ch_cpu::kCsrMscratch, 0),  // 7: handler 读回
            sw(4, 0, 0),                          // 8
            sw(3, 4, 0),                          // 9
            jal(0, 0),                            // 10
        };
        ChCpuTb tb2;
        tb2.reset();
        tb2.load_program(trap_prog);
        tb2.run(800);
        REQUIRE(tb2.read_data(0) == 0x77u);  // 更老 CSR 写未丢
        REQUIRE(tb2.read_data(4) == 0u);     // 被 trap 杀的指令未生效
    }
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

// ══════════════════════════════════════════════════════════════════════
// P1-1 反压与握手保持（I/D A + D DW + 响应延迟）
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V3 反压: I/D A 通道 valid/payload 保持 + 恢复后单次握手",
          "[ch-cpu][v3][backpressure]") {
    // ── I 腿 A 反压：valid + 全部标量字段跨拍稳定，零 accept；解除后恰一次 ──
    {
        ChCpuTb tb;
        tb.reset();
        tb.slave.stall_a[0] = true;
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
        };
        int guard = 0;
        while (u64(tb.io().i_m.a_valid) == 0 && guard++ < 20) tb.step();
        REQUIRE(u64(tb.io().i_m.a_valid) == 1u);
        REQUIRE(u64(tb.io().i_m.a_addr) == kIBase);
        const auto size = u64(tb.io().i_m.a_size);
        const auto len = u64(tb.io().i_m.a_len);
        const auto mask = u64(tb.io().i_m.a_mask);
        const auto tag = u64(tb.io().i_m.a_tag);
        const auto opcode = u64(tb.io().i_m.a_opcode);
        const auto dst = u64(tb.io().i_m.a_dst);
        const std::size_t accepts_before = tb.slave.accepts.size();
        for (int i = 0; i < 3; ++i) {
            tb.step();
            REQUIRE(u64(tb.io().i_m.a_valid) == 1u);
            REQUIRE(u64(tb.io().i_m.a_addr) == kIBase);
            REQUIRE(u64(tb.io().i_m.a_size) == size);
            REQUIRE(u64(tb.io().i_m.a_len) == len);
            REQUIRE(u64(tb.io().i_m.a_mask) == mask);
            REQUIRE(u64(tb.io().i_m.a_tag) == tag);
            REQUIRE(u64(tb.io().i_m.a_opcode) == opcode);
            REQUIRE(u64(tb.io().i_m.a_dst) == dst);
        }
        REQUIRE(tb.slave.accepts.size() == accepts_before);
        tb.slave.stall_a[0] = false;
        tb.step();
        REQUIRE(tb.slave.accepts.size() == accepts_before + 1u);
        REQUIRE(tb.slave.accepts.back().leg == 0);
        REQUIRE(tb.slave.accepts.back().addr == kIBase);
        // 解除后下一拍不得重复接受同一事务
        tb.step();
        REQUIRE(tb.slave.accepts.size() == accepts_before + 1u);
    }

    // ── D 腿 A 反压（写事务）：字段稳定、零 D accept；解除后恰一次 D accept ──
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program({addi(1, 0, 0x2a), sw(1, 0, 0), jal(0, 0)});
        tb.slave.stall_a[1] = true;
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
        };
        auto d_accepts = [&]() {
            std::size_t n = 0;
            for (const auto &e : tb.slave.accepts) n += (e.leg == 1) ? 1u : 0u;
            return n;
        };
        int guard = 0;
        while (u64(tb.io().d_m.a_valid) == 0 && guard++ < 300) tb.step();
        REQUIRE(u64(tb.io().d_m.a_valid) == 1u);
        REQUIRE(u64(tb.io().d_m.a_addr) == 0u);
        REQUIRE(u64(tb.io().d_m.a_opcode) == 1u);  // PutFull（整字写）
        const auto size = u64(tb.io().d_m.a_size);
        const auto len = u64(tb.io().d_m.a_len);
        const auto mask = u64(tb.io().d_m.a_mask);
        const auto tag = u64(tb.io().d_m.a_tag);
        const auto dst = u64(tb.io().d_m.a_dst);
        REQUIRE(mask == 0xfu);
        const std::size_t d_before = d_accepts();
        for (int i = 0; i < 3; ++i) {
            tb.step();
            REQUIRE(u64(tb.io().d_m.a_valid) == 1u);
            REQUIRE(u64(tb.io().d_m.a_addr) == 0u);
            REQUIRE(u64(tb.io().d_m.a_opcode) == 1u);
            REQUIRE(u64(tb.io().d_m.a_size) == size);
            REQUIRE(u64(tb.io().d_m.a_len) == len);
            REQUIRE(u64(tb.io().d_m.a_mask) == mask);
            REQUIRE(u64(tb.io().d_m.a_tag) == tag);
            REQUIRE(u64(tb.io().d_m.a_dst) == dst);
        }
        REQUIRE(d_accepts() == d_before);
        tb.slave.stall_a[1] = false;
        for (int i = 0; i < 100 && d_accepts() == d_before; ++i) tb.step();
        REQUIRE(d_accepts() == d_before + 1u);
        bool found_d = false;
        for (const auto &ev : tb.slave.accepts) {
            if (ev.leg == 1 && ev.addr == 0u) {
                REQUIRE(ev.opcode == 1u);
                REQUIRE(ev.mask == 0xfu);
                REQUIRE(ev.tag == tag);
                found_d = true;
            }
        }
        REQUIRE(found_d);
        tb.run(50);
        REQUIRE(d_accepts() == d_before + 1u);
        tb.run(300);
        REQUIRE(tb.read_data(0) == 0x2au);
    }

    // ── R 响应延迟变化（0 / 8）：无重复、无丢失、无虚假错误脉冲 ──
    for (int delay : {0, 8}) {
        ChCpuTb tb;
        tb.reset();
        tb.slave.rsp_delay[0] = delay;
        tb.slave.rsp_delay[1] = delay;
        tb.load_program({addi(1, 0, 7), sw(1, 0, 0), lw(2, 0, 0), addi(3, 2, 1),
                         sw(3, 4, 0), jal(0, 0)});
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
        };
        std::size_t ferr = 0, derr = 0;
        for (int c = 0; c < 400; ++c) {
            tb.step();
            if (u64(tb.io().fetch_err) != 0u) ++ferr;
            if (u64(tb.io().data_err) != 0u) ++derr;
        }
        REQUIRE(ferr == 0u);
        REQUIRE(derr == 0u);
        REQUIRE(tb.read_data(0) == 7u);  // 手推：sw 7
        REQUIRE(tb.read_data(4) == 8u);  // 手推：lw 7 + 1 = 8
    }
}

TEST_CASE("ch-cpu V3 反压: D 写 DW 通道 valid/payload 保持 + 单次提交",
          "[ch-cpu][v3][backpressure]") {
    ChCpuTb tb;
    tb.reset();
    tb.load_program({addi(1, 0, 0x55), sw(1, 8, 0), jal(0, 0)});
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
    };
    // 等到写 A 已被接受（pending.active）
    int guard = 0;
    while (!tb.slave.pending[1].active && guard++ < 400) tb.step();
    REQUIRE(tb.slave.pending[1].active);
    const std::uint32_t a_tag = tb.slave.pending[1].tag;
    // 下一拍 DW 呈现：先设 stall_dw 再推进
    tb.slave.stall_dw[1] = true;
    guard = 0;
    while (u64(tb.io().d_m.dw_valid) == 0 && guard++ < 50) tb.step();
    REQUIRE(u64(tb.io().d_m.dw_valid) == 1u);
    REQUIRE(u64(tb.io().d_m.dw_data) == 0x55u);
    REQUIRE(u64(tb.io().d_m.dw_mask) == 0xfu);
    REQUIRE(u64(tb.io().d_m.dw_tag) == a_tag);
    const std::uint32_t before = tb.read_data(8);
    REQUIRE(before == 0u);
    for (int i = 0; i < 3; ++i) {
        tb.step();
        REQUIRE(u64(tb.io().d_m.dw_valid) == 1u);
        REQUIRE(u64(tb.io().d_m.dw_data) == 0x55u);
        REQUIRE(u64(tb.io().d_m.dw_mask) == 0xfu);
        REQUIRE(u64(tb.io().d_m.dw_tag) == a_tag);
        REQUIRE(tb.read_data(8) == before);  // 未提交、无重复写
    }
    tb.slave.stall_dw[1] = false;
    tb.step();
    REQUIRE(tb.read_data(8) == 0x55u);  // 恰好一次提交
    tb.step();
    REQUIRE(tb.read_data(8) == 0x55u);
}

// ══════════════════════════════════════════════════════════════════════
// P1-3 / P1-4 ExceptionUnit / SystemState / CSR 直测
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V2 Rv32iExceptionUnit: busy 纯寄存器 + 2 拍写序列（逐拍）",
          "[ch-cpu][v2][exception]") {
    ch::core::context ctx("exc_unit");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ch::ch_cpu::Rv32iExceptionUnit> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.trap_start, 0u);
    sim.set_input_value(io.trap_pc, 0u);
    sim.set_input_value(io.trap_cause, 0u);
    sim.set_input_value(io.trap_vec, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 0u);
    REQUIRE(u64(io.trap_redirect) == 0u);
    REQUIRE(u64(io.tr_we) == 0u);

    // T 拍：trap_start=1（单拍脉冲）⇒ redirect/tr_we/mepc 写；busy 仍 0（纯寄存器）
    const std::uint32_t P = 0x80000010u;
    const std::uint32_t C = 11u;
    const std::uint32_t V = 0x80000100u;
    sim.set_input_value(io.trap_start, 1u);
    sim.set_input_value(io.trap_pc, P);
    sim.set_input_value(io.trap_cause, C);
    sim.set_input_value(io.trap_vec, V);
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 0u);          // 不组合依赖 trap_start
    REQUIRE(u64(io.trap_redirect) == 1u); // 0 拍组合
    REQUIRE(u64(io.trap_target) == V);
    REQUIRE(u64(io.tr_we) == 1u);
    REQUIRE(u64(io.tr_waddr) == ch::ch_cpu::kCsrMepc);
    REQUIRE(u64(io.tr_wdata) == P);
    sim.tick();

    // T+1：trap_start=0；busy=1；tr 写 mcause，写值 = 已捕获 cause（live 改动不影响）
    sim.set_input_value(io.trap_start, 0u);
    sim.set_input_value(io.trap_cause, 99u);
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 1u);
    REQUIRE(u64(io.trap_redirect) == 0u);
    REQUIRE(u64(io.trap_target) == V);
    REQUIRE(u64(io.tr_we) == 1u);
    REQUIRE(u64(io.tr_waddr) == ch::ch_cpu::kCsrMcause);
    REQUIRE(u64(io.tr_wdata) == C);       // 捕获的 cause，不是 live 99
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 0u);
    REQUIRE(u64(io.tr_we) == 0u);
    REQUIRE(u64(io.trap_redirect) == 0u);

    // 复位清 busy/trap_cause_r：再来一次（不同 cause）验证不沿用旧值
    sim.set_input_value(io.rst_n, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.trap_start, 1u);
    sim.set_input_value(io.trap_pc, 0x80000020u);
    sim.set_input_value(io.trap_cause, 3u);
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 0u);
    REQUIRE(u64(io.tr_wdata) == 0x80000020u);
    sim.tick();
    sim.set_input_value(io.trap_start, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 1u);
    REQUIRE(u64(io.tr_waddr) == ch::ch_cpu::kCsrMcause);
    REQUIRE(u64(io.tr_wdata) == 3u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.busy) == 0u);
}

TEST_CASE("ch-cpu V2 Rv32iSystemState: tr 写口路由 + trap_target + 优先级",
          "[ch-cpu][v2][sysstate]") {
    ch::core::context ctx("sys_state");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ch::ch_cpu::Rv32iSystemState> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.raddr, 0u);
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.waddr, 0u);
    sim.set_input_value(io.wdata, 0u);
    sim.set_input_value(io.tr_we, 0u);
    sim.set_input_value(io.tr_waddr, 0u);
    sim.set_input_value(io.tr_wdata, 0u);
    sim.set_input_value(io.commit, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    auto read = [&](std::uint32_t addr) {
        sim.set_input_value(io.raddr, addr);
        sim.eval_combinational();
        return u64(io.rdata);
    };
    REQUIRE(u64(io.trap_target) == 0x80000100u);  // mtvec 复位值

    // tr_waddr = mepc（写掩低 2 位清 0）
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.tr_wdata, 0x80000013u);
    sim.tick();
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x80000010u);

    // tr_waddr = mcause
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, ch::ch_cpu::kCsrMcause);
    sim.set_input_value(io.tr_wdata, 7u);
    sim.tick();
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 7u);

    // tr_waddr 非 mepc/mcause ⇒ 两个 trap 写口都不触发
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, kCsrUnimplemented);
    sim.set_input_value(io.tr_wdata, 0xdeadbeefu);
    sim.tick();
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x80000010u);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 7u);
    REQUIRE(read(kCsrUnimplemented) == 0u);

    // trap_target 跟随 mtvec 写（WARL 低 2 位清 0）
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMtvec);
    sim.set_input_value(io.wdata, 0x80000203u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.trap_target) == 0x80000200u);
    REQUIRE(read(ch::ch_cpu::kCsrMtvec) == 0x80000200u);

    // 同地址同拍 we 与 tr_* ⇒ trap 写优先
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.wdata, 0x11111110u);
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.tr_wdata, 0x22222220u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x22222220u);

    // 不同地址同拍：we 写 mscratch 与 tr 写 mcause 各自生效
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMscratch);
    sim.set_input_value(io.wdata, 0xabcu);
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, ch::ch_cpu::kCsrMcause);
    sim.set_input_value(io.tr_wdata, 9u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMscratch) == 0xabcu);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 9u);

    // trap entry 不改写 mtval
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMtval);
    sim.set_input_value(io.wdata, 0x55u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_we, 1u);
    sim.set_input_value(io.tr_waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.tr_wdata, 0x80000030u);
    sim.tick();
    sim.set_input_value(io.tr_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMtval) == 0x55u);
}

TEST_CASE("ch-cpu V2 CSR: mcycle/minstret 递增与只读 + 全部可写寄存器",
          "[ch-cpu][v2][csr]") {
    ch::core::context ctx("csr_more");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuCsr> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.raddr, 0u);
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.waddr, 0u);
    sim.set_input_value(io.wdata, 0u);
    sim.set_input_value(io.tr_mepc_we, 0u);
    sim.set_input_value(io.tr_mepc_val, 0u);
    sim.set_input_value(io.tr_mcause_we, 0u);
    sim.set_input_value(io.tr_mcause_val, 0u);
    sim.set_input_value(io.commit, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    auto read = [&](std::uint32_t addr) {
        sim.set_input_value(io.raddr, addr);
        sim.eval_combinational();
        return u64(io.rdata);
    };
    REQUIRE(read(ch::ch_cpu::kCsrMcycle) == 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 0u);

    // mcycle 每 tick 递增（rst_n=1）
    sim.tick();
    REQUIRE(read(ch::ch_cpu::kCsrMcycle) == 1u);
    sim.tick();
    REQUIRE(read(ch::ch_cpu::kCsrMcycle) == 2u);
    // mcycle 写忽略（该 tick 仍递增 → 3）
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMcycle);
    sim.set_input_value(io.wdata, 0x5555u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcycle) == 3u);

    // minstret 仅 commit==1 递增
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 0u);
    sim.set_input_value(io.commit, 1u);
    sim.tick();
    sim.set_input_value(io.commit, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 1u);
    sim.tick();
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 1u);
    // minstret 写忽略
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMinstret);
    sim.set_input_value(io.wdata, 0x7777u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMinstret) == 1u);

    // 可写 CSR 读回
    auto wr = [&](std::uint32_t addr, std::uint32_t val) {
        sim.set_input_value(io.we, 1u);
        sim.set_input_value(io.waddr, addr);
        sim.set_input_value(io.wdata, val);
        sim.tick();
        sim.set_input_value(io.we, 0u);
        sim.eval_combinational();
    };
    wr(ch::ch_cpu::kCsrMstatus, 0x12345678u);
    REQUIRE(read(ch::ch_cpu::kCsrMstatus) == 0x12345678u);
    wr(ch::ch_cpu::kCsrMcause, 0xdeadbeefu);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 0xdeadbeefu);
    wr(ch::ch_cpu::kCsrMtval, 0x55aau);
    REQUIRE(read(ch::ch_cpu::kCsrMtval) == 0x55aau);
    wr(ch::ch_cpu::kCsrMscratch, 0x77u);
    REQUIRE(read(ch::ch_cpu::kCsrMscratch) == 0x77u);
    wr(ch::ch_cpu::kCsrMhartid, 0x1234u);
    REQUIRE(read(ch::ch_cpu::kCsrMhartid) == 0u);  // 只读写忽略

    // 同地址同拍 we 与 trap 写 ⇒ trap 写优先（mepc / mcause）
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMepc);
    sim.set_input_value(io.wdata, 0x11111110u);
    sim.set_input_value(io.tr_mepc_we, 1u);
    sim.set_input_value(io.tr_mepc_val, 0x22222220u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_mepc_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x22222220u);

    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMcause);
    sim.set_input_value(io.wdata, 0x11u);
    sim.set_input_value(io.tr_mcause_we, 1u);
    sim.set_input_value(io.tr_mcause_val, 0x22u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_mcause_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMcause) == 0x22u);

    // 不同地址同拍：we 写 mscratch、tr_mepc_we 写 mepc 各自生效
    sim.set_input_value(io.we, 1u);
    sim.set_input_value(io.waddr, ch::ch_cpu::kCsrMscratch);
    sim.set_input_value(io.wdata, 0x9au);
    sim.set_input_value(io.tr_mepc_we, 1u);
    sim.set_input_value(io.tr_mepc_val, 0x80000040u);
    sim.tick();
    sim.set_input_value(io.we, 0u);
    sim.set_input_value(io.tr_mepc_we, 0u);
    REQUIRE(read(ch::ch_cpu::kCsrMscratch) == 0x9au);
    REQUIRE(read(ch::ch_cpu::kCsrMepc) == 0x80000040u);
}

// ══════════════════════════════════════════════════════════════════════
// P1-2 控制面 kill 域 + trap 不退休 + 同拍 trap/branch 优先级
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V3 控制面: branch 杀年轻 store/CSR 写", "[ch-cpu][v3][control]") {
    // 两条慢 D load 把流水线上游堵住：lw1(MEM) · lw2(EX) · branch(ID)；
    // 排队期间 fetch 把 store 放进 IF、csrrw 放进 fetch OUT_HOLD；
    // 释放后 branch 进 EX（taken）⇒ flush 杀 ID/IF 的 store 与 csrrw。
    // 手推：x1=0x5a, x2=0x5a (beq x1,x2 taken)；目标 idx8 PC = 0x14+12 = 0x20。
    ChCpuTb tb;
    tb.reset();
    tb.slave.rsp_delay[1] = 40;
    tb.load_data({0x5au}, 0);
    const std::vector<std::uint32_t> prog = {
        addi(8, 0, 0x11),                     // 0
        enc_csr(1, 0, ch::ch_cpu::kCsrMscratch, 8),  // 1: mscratch = 0x11
        addi(9, 0, 0x22),                     // 2
        lw(1, 0, 0),                          // 3: slow load → x1=0x5a
        lw(2, 0, 0),                          // 4: slow load → x2=0x5a
        beq(1, 2, 12),                        // 5: taken → idx8（跳过 idx6/7）
        sw(9, 0x40, 0),                       // 6: killed store
        enc_csr(1, 0, ch::ch_cpu::kCsrMscratch, 9),  // 7: killed CSR write（会写 0x22）
        enc_csr(2, 10, ch::ch_cpu::kCsrMscratch, 0), // 8: x10 = mscratch（必须 0x11）
        sw(10, 0, 0),                         // 9
        sw(9, 4, 0),                          // 10
        jal(0, 0),                            // 11
    };
    tb.load_program(prog);
    tb.run(600);
    REQUIRE(tb.read_data(0x40) == 0u);
    REQUIRE(tb.read_data(0) == 0x11u);
    REQUIRE(tb.read_data(4) == 0x22u);
    bool killed_store_accepted = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1 && ev.addr == 0x40u) killed_store_accepted = true;
    }
    REQUIRE_FALSE(killed_store_accepted);
}

TEST_CASE("ch-cpu V3 控制面: trap 杀年轻 store/CSR 写 + 不退休",
          "[ch-cpu][v3][control][trap]") {
    // 两条慢 D load 堵住流水：lw1(MEM) · lw2(EX) · ecall(ID)；排队期间 store/csr 在后。
    // 释放后 ecall 到 MEM 输出（WB 消费）触发 trap，年轻 store(EX)/csr(ID)/filler 全被杀。
    // 手推 minstret@handler idx12 = 6 (idx0..5) + 1 (handler idx11) = 7。
    ChCpuTb tb;
    tb.reset();
    tb.slave.rsp_delay[1] = 40;
    tb.load_data({0x5au}, 0);
    const std::vector<std::uint32_t> prog = {
        lui(1, 0x80000),                      // 0
        addi(1, 1, 0x2c),                     // 1: handler = 0x8000002c (idx11)
        enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1),  // 2
        addi(2, 0, 0x111),                    // 3: x2 marker
        lw(3, 0, 0),                          // 4: slow load → x3=0x5a
        lw(4, 0, 0),                          // 5: slow load → x4=0x5a
        kEcall,                               // 6: trap @ pc=0x18
        sw(2, 0x40, 0),                       // 7: killed younger store
        enc_csr(1, 0, ch::ch_cpu::kCsrMscratch, 2),  // 8: killed younger CSR write
        addi(5, 0, 0x55),                     // 9: killed filler
        addi(6, 0, 0x66),                     // 10: killed filler
        enc_csr(2, 7, ch::ch_cpu::kCsrMscratch, 0),  // 11: handler: x7=mscratch
        enc_csr(2, 8, ch::ch_cpu::kCsrMinstret, 0),  // 12: handler: x8=minstret
        enc_csr(2, 9, ch::ch_cpu::kCsrMepc, 0),      // 13: handler: x9=mepc
        enc_csr(2, 10, ch::ch_cpu::kCsrMcause, 0),   // 14: handler: x10=mcause
        sw(2, 0, 0),                          // 15: 0x111
        sw(3, 4, 0),                          // 16: 0x5a
        sw(7, 8, 0),                          // 17: mscratch (must 0)
        sw(8, 12, 0),                         // 18: minstret
        sw(9, 16, 0),                         // 19: mepc
        sw(10, 20, 0),                        // 20: mcause
        jal(0, 0),                            // 21
    };
    tb.load_program(prog);
    tb.run(700);
    REQUIRE(tb.read_data(0) == 0x111u);
    REQUIRE(tb.read_data(4) == 0x5au);
    REQUIRE(tb.read_data(8) == 0u);               // killed csrrw 未写 mscratch
    REQUIRE(tb.read_data(12) == 7u);              // minstret: 6 pre-trap + handler idx11
    REQUIRE(tb.read_data(16) == 0x80000018u);     // ecall pc = base+0x18
    REQUIRE(tb.read_data(20) == 11u);             // mcause = ECALL
    REQUIRE(tb.read_data(0x40) == 0u);            // killed store 未写盘
    bool killed_store_accepted = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1 && ev.addr == 0x40u) killed_store_accepted = true;
    }
    REQUIRE_FALSE(killed_store_accepted);

    // trap 指令不退休：MRET 冻结使流水停在 WB 前 ⇒ obs_instret 精确等于陷阱前 3 条
    {
        ChCpuTb tbf;
        tbf.reset();
        tbf.load_program({addi(1, 0, 1), addi(2, 0, 2), addi(3, 0, 3), kMret,
                          addi(4, 0, 4), addi(5, 0, 5)});
        tbf.run(400);
        REQUIRE(static_cast<std::uint64_t>(tbf.sim->get_port_value(tbf.io().obs_instret)) == 3u);
    }
}

TEST_CASE("ch-cpu V4 trap 同拍年轻 taken branch：trap 胜出",
          "[ch-cpu][v4][isa][trap]") {
    // 两条慢 D load 排队：lw1(MEM) · lw2(EX) · ecall(ID)；释放后 ecall 到 MEM 输出时
    // 年轻 taken branch 在 EX 同拍 ⇒ trap 优先级胜出；branch target 路径不得执行。
    // branch idx7: pc=0x1c, imm=44 → target idx18 (0x48)。
    ChCpuTb tb;
    tb.reset();
    tb.slave.rsp_delay[1] = 40;
    tb.load_data({0x5au}, 0);
    const std::vector<std::uint32_t> prog = {
        lui(1, 0x80000),                      // 0
        addi(1, 1, 0x2c),                     // 1: handler = 0x8000002c (idx11)
        enc_csr(1, 0, ch::ch_cpu::kCsrMtvec, 1),  // 2
        addi(2, 0, 0x33),                     // 3
        lw(3, 0, 0),                          // 4: slow load → x3=0x5a
        lw(4, 0, 0),                          // 5: slow load → x4=0x5a
        kEcall,                               // 6: trap @ pc=0x18
        beq(0, 0, 44),                        // 7: taken branch → idx18 (若误胜出)
        addi(5, 0, 0x55),                     // 8: filler (killed)
        addi(6, 0, 0x66),                     // 9: filler (killed)
        addi(7, 0, 0x77),                     // 10: filler (killed)
        enc_csr(2, 8, ch::ch_cpu::kCsrMepc, 0),    // 11: handler
        enc_csr(2, 9, ch::ch_cpu::kCsrMcause, 0),  // 12
        sw(2, 0, 0),                          // 13: 0x33
        sw(8, 4, 0),                          // 14: mepc
        sw(9, 8, 0),                          // 15: mcause
        sw(3, 12, 0),                         // 16: lw result 0x5a
        jal(0, 0),                            // 17
        addi(20, 0, 0x88),                    // 18: branch target marker
        sw(20, 0x44, 0),                      // 19
        jal(0, 0),                            // 20
    };
    tb.load_program(prog);
    tb.run(700);
    REQUIRE(tb.read_data(0) == 0x33u);
    REQUIRE(tb.read_data(4) == 0x80000018u);  // mepc = ecall pc
    REQUIRE(tb.read_data(8) == 11u);          // mcause = ECALL
    REQUIRE(tb.read_data(12) == 0x5au);       // 前序 lw 已提交
    REQUIRE(tb.read_data(0x44) == 0u);        // branch target 未执行
    bool branch_target_written = false;
    for (const auto &ev : tb.slave.accepts) {
        if (ev.leg == 1 && ev.addr == 0x44u) branch_target_written = true;
    }
    REQUIRE_FALSE(branch_target_written);
}

// ══════════════════════════════════════════════════════════════════════
// P2-7 / P2-8 decoder / ALU 表驱动边界
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V2 decoder: 立即数 I/S/B/U/J + 非法保留组合表 + freeze/rd_we",
          "[ch-cpu][v2][decoder]") {
    ch::core::context ctx("dec_tbl");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuDecoder> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };
    auto d = [&](std::uint32_t instr) {
        sim.set_input_value(io.instr, instr);
        sim.eval_combinational();
    };

    // I-type 立即数（负值符号扩展）+ 字段
    d(addi(1, 2, -3));
    REQUIRE(u64(io.rd) == 1u);
    REQUIRE(u64(io.rs1) == 2u);
    REQUIRE(u64(io.imm) == 0xfffffffdu);
    REQUIRE(u64(io.rd_we) == 1u);
    REQUIRE(u64(io.alu_op) == kAluAdd);
    REQUIRE(u64(io.b_sel) == 1u);
    REQUIRE(u64(io.is_load) == 0u);
    REQUIRE(u64(io.is_store) == 0u);

    // S-type 立即数（负值）+ 字段
    d(sw(5, -8, 3));
    REQUIRE(u64(io.is_store) == 1u);
    REQUIRE(u64(io.rd_we) == 0u);
    REQUIRE(u64(io.rs1) == 3u);
    REQUIRE(u64(io.rs2) == 5u);
    REQUIRE(u64(io.imm) == 0xfffffff8u);
    REQUIRE(u64(io.funct3) == 2u);
    REQUIRE(u64(io.alu_op) == kAluAdd);
    REQUIRE(u64(io.b_sel) == 1u);

    // B-type 立即数（负/正）+ 字段
    d(beq(1, 2, -8));
    REQUIRE(u64(io.is_branch) == 1u);
    REQUIRE(u64(io.branch_f3) == 0u);
    REQUIRE(u64(io.imm) == 0xfffffff8u);
    REQUIRE(u64(io.rd_we) == 0u);
    d(beq(1, 2, 16));
    REQUIRE(u64(io.imm) == 16u);

    // J-type 立即数（正/负）+ link rd_we
    d(jal(5, 12));
    REQUIRE(u64(io.is_jal) == 1u);
    REQUIRE(u64(io.is_jalr) == 0u);
    REQUIRE(u64(io.rd) == 5u);
    REQUIRE(u64(io.rd_we) == 1u);
    REQUIRE(u64(io.imm) == 12u);
    d(jal(5, -4));
    REQUIRE(u64(io.imm) == 0xfffffffcu);

    // JALR 立即数 + 字段
    d(jalr(6, 7, -1));
    REQUIRE(u64(io.is_jalr) == 1u);
    REQUIRE(u64(io.is_jal) == 0u);
    REQUIRE(u64(io.rd) == 6u);
    REQUIRE(u64(io.rs1) == 7u);
    REQUIRE(u64(io.imm) == 0xffffffffu);
    REQUIRE(u64(io.rd_we) == 1u);

    // U-type 立即数 + 选择子
    d(lui(4, 0x12345));
    REQUIRE(u64(io.rd) == 4u);
    REQUIRE(u64(io.rd_we) == 1u);
    REQUIRE(u64(io.imm) == 0x12345000u);
    REQUIRE(u64(io.a_sel) == 2u);
    REQUIRE(u64(io.b_sel) == 1u);
    REQUIRE(u64(io.alu_op) == kAluPassB);
    d(auipc(4, 0x12345));
    REQUIRE(u64(io.imm) == 0x12345000u);
    REQUIRE(u64(io.a_sel) == 1u);
    REQUIRE(u64(io.b_sel) == 1u);
    REQUIRE(u64(io.alu_op) == kAluAdd);

    // 非法保留组合表（reason=3）
    REQUIRE(u64(io.freeze) == 0u);
    const std::uint32_t illegal_cases[] = {
        // 未知 opcode ⇒ reason=2（单独断言）
        (0x01u << 25) | (1u << 12) | (1u << 7) | (1u << 15) | 0x13u,  // SLLI f7=1
        (0x20u << 25) | (1u << 12) | (1u << 7) | (1u << 15) | 0x13u,  // SLLI f7=0x20
        (0x01u << 25) | (5u << 12) | (1u << 7) | (1u << 15) | 0x13u,  // SRLI f7=1
        enc_s(0x23, 3, 1, 2, 0),      // STORE f3=3
        enc_b(2, 1, 2, 0),            // BRANCH f3=2
        enc_b(3, 1, 2, 0),            // BRANCH f3=3
        enc_i(0x67, 1, 1, 2, 0),      // JALR f3!=0
        enc_i(0x0F, 0, 1, 0, 0),      // FENCE f3!=0
        enc_csr(4, 1, 0x340, 0),      // SYSTEM f3=4
        enc_r(0x33, 1, 0, 1, 2, 0x01),  // OP f7=0x01
        enc_r(0x33, 1, 1, 1, 2, 0x20),  // SLL f7=0x20
    };
    for (std::uint32_t ins : illegal_cases) {
        d(ins);
        REQUIRE(u64(io.illegal_reason) == 3u);
        REQUIRE(u64(io.freeze) == 0u);
    }
    d(0xffffffffu);
    REQUIRE(u64(io.illegal_reason) == 2u);
    d(enc_u(0x7b, 0, 0));
    REQUIRE(u64(io.illegal_reason) == 2u);

    // FENCE f3=0 = NOP；rd_we=0
    d(enc_i(0x0F, 0, 0, 0, 0));
    REQUIRE(u64(io.illegal_reason) == 0u);
    REQUIRE(u64(io.rd_we) == 0u);
    REQUIRE(u64(io.is_load) == 0u);
    REQUIRE(u64(io.is_store) == 0u);

    // SYSTEM 细分：MRET 冻结 / SRET trap / ECALL / EBREAK / WFI
    d(kMret);
    REQUIRE(u64(io.illegal_reason) == 1u);
    REQUIRE(u64(io.freeze) == 1u);
    REQUIRE(u64(io.sys_trap_kind) == 0u);
    REQUIRE(u64(io.rd_we) == 0u);
    d(kSret);
    REQUIRE(u64(io.illegal_reason) == 3u);
    REQUIRE(u64(io.freeze) == 0u);
    d(kEcall);
    REQUIRE(u64(io.illegal_reason) == 0u);
    REQUIRE(u64(io.sys_trap_kind) == 1u);
    d(kEbreak);
    REQUIRE(u64(io.illegal_reason) == 0u);
    REQUIRE(u64(io.sys_trap_kind) == 2u);
    d(kWfi);
    REQUIRE(u64(io.illegal_reason) == 0u);
    REQUIRE(u64(io.sys_trap_kind) == 0u);

    // CSR 字段：6 条指令的 op/imm/zimm 映射
    d(enc_csr(5, 4, 0x340, 0x15));
    REQUIRE(u64(io.is_csr) == 1u);
    REQUIRE(u64(io.csr_op) == 1u);
    REQUIRE(u64(io.csr_imm) == 1u);
    REQUIRE(u64(io.csr_zimm) == 0x15u);
    REQUIRE(u64(io.csr_addr) == 0x340u);
    REQUIRE(u64(io.rd_we) == 1u);
    d(enc_csr(2, 4, 0x340, 2));
    REQUIRE(u64(io.csr_op) == 2u);
    REQUIRE(u64(io.csr_imm) == 0u);
    REQUIRE(u64(io.rs1) == 2u);
    d(enc_csr(3, 4, 0x340, 2));
    REQUIRE(u64(io.csr_op) == 3u);
    REQUIRE(u64(io.csr_imm) == 0u);
    d(enc_csr(6, 4, 0x340, 0x1f));
    REQUIRE(u64(io.csr_op) == 2u);
    REQUIRE(u64(io.csr_imm) == 1u);
    REQUIRE(u64(io.csr_zimm) == 0x1fu);
    d(enc_csr(7, 4, 0x340, 0x1f));
    REQUIRE(u64(io.csr_op) == 3u);
    REQUIRE(u64(io.csr_imm) == 1u);
    REQUIRE(u64(io.csr_zimm) == 0x1fu);
}

TEST_CASE("ch-cpu V2 ALU: shamt 掩码与比较/移位边界表", "[ch-cpu][v2][alu]") {
    ch::core::context ctx("alu_tbl");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<ChCpuAlu> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) {
        return static_cast<std::uint64_t>(sim.get_port_value(p));
    };
    auto eval = [&](std::uint64_t op, std::uint32_t a, std::uint32_t b) {
        sim.set_input_value(io.alu_op, op);
        sim.set_input_value(io.a, a);
        sim.set_input_value(io.b, b);
        sim.eval_combinational();
        return static_cast<std::uint32_t>(u64(io.y));
    };
    // shamt 掩码 b[4:0]（32/33/0xffffffff）+ 0/31
    REQUIRE(eval(kAluSll, 1u, 0u) == 1u);
    REQUIRE(eval(kAluSll, 1u, 1u) == 2u);
    REQUIRE(eval(kAluSll, 1u, 31u) == 0x80000000u);
    REQUIRE(eval(kAluSll, 1u, 32u) == 1u);
    REQUIRE(eval(kAluSll, 1u, 33u) == 2u);
    REQUIRE(eval(kAluSll, 1u, 0xffffffffu) == 0x80000000u);
    REQUIRE(eval(kAluSrl, 0x80000000u, 0u) == 0x80000000u);
    REQUIRE(eval(kAluSrl, 0x80000000u, 31u) == 1u);
    REQUIRE(eval(kAluSrl, 0x80000000u, 32u) == 0x80000000u);
    REQUIRE(eval(kAluSrl, 0x80000000u, 33u) == 0x40000000u);
    REQUIRE(eval(kAluSra, 0x80000000u, 0u) == 0x80000000u);
    REQUIRE(eval(kAluSra, 0x80000000u, 4u) == 0xf8000000u);
    REQUIRE(eval(kAluSra, 0x80000000u, 31u) == 0xffffffffu);
    REQUIRE(eval(kAluSra, 0x80000000u, 32u) == 0x80000000u);
    REQUIRE(eval(kAluSra, 0x80000000u, 33u) == 0xc0000000u);
    REQUIRE(eval(kAluSra, 0x7fffffffu, 4u) == 0x07ffffffu);

    // 回绕 / 位运算边界
    REQUIRE(eval(kAluAdd, 0xffffffffu, 1u) == 0u);
    REQUIRE(eval(kAluSub, 0u, 1u) == 0xffffffffu);
    REQUIRE(eval(kAluAnd, 0xffffffffu, 0u) == 0u);
    REQUIRE(eval(kAluOr, 0x80000000u, 1u) == 0x80000001u);
    REQUIRE(eval(kAluXor, 0xffffffffu, 0xffffffffu) == 0u);

    // SLT / SLTU 极值与相等边界
    REQUIRE(eval(kAluSlt, 0x80000000u, 0x7fffffffu) == 1u);
    REQUIRE(eval(kAluSlt, 0x7fffffffu, 0x80000000u) == 0u);
    REQUIRE(eval(kAluSltu, 0x80000000u, 0x7fffffffu) == 0u);
    REQUIRE(eval(kAluSltu, 0x7fffffffu, 0x80000000u) == 1u);
    REQUIRE(eval(kAluSlt, 0xffffffffu, 0u) == 1u);
    REQUIRE(eval(kAluSltu, 0xffffffffu, 0u) == 0u);
    REQUIRE(eval(kAluSlt, 5u, 5u) == 0u);
    REQUIRE(eval(kAluSltu, 5u, 5u) == 0u);

    // 比较输出 eq/lt/lt_u
    sim.set_input_value(io.a, 0x80000000u);
    sim.set_input_value(io.b, 0x80000000u);
    sim.eval_combinational();
    REQUIRE(u64(io.eq) == 1u);
    REQUIRE(u64(io.lt) == 0u);
    REQUIRE(u64(io.lt_u) == 0u);
    sim.set_input_value(io.a, 0x80000000u);
    sim.set_input_value(io.b, 0x7fffffffu);
    sim.eval_combinational();
    REQUIRE(u64(io.eq) == 0u);
    REQUIRE(u64(io.lt) == 1u);
    REQUIRE(u64(io.lt_u) == 0u);
    sim.set_input_value(io.a, 0x7fffffffu);
    sim.set_input_value(io.b, 0x80000000u);
    sim.eval_combinational();
    REQUIRE(u64(io.lt) == 0u);
    REQUIRE(u64(io.lt_u) == 1u);
    sim.set_input_value(io.a, 0u);
    sim.set_input_value(io.b, 0xffffffffu);
    sim.eval_combinational();
    REQUIRE(u64(io.lt) == 0u);
    REQUIRE(u64(io.lt_u) == 1u);
}

// ══════════════════════════════════════════════════════════════════════
// P2-9 访存字节道（SB 四偏移 / LB·LBU 跨偏移 / LH·LHU / SH@3 / SH@1 怪癖 / SW 对齐）
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V4 访存字节道: SB 四偏移 + LB/LBU 跨偏移 + SH@3 + SH@1 怪癖",
          "[ch-cpu][v4][isa][loadstore]") {
    // SB 四偏移（每个偏移只改一个字节道；手推最终字 0xDDCCBBAA）
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_data({0x11223344u}, 0x100);
        tb.load_program({
            addi(10, 0, 0x100),
            addi(1, 0, 0xAA), sb(1, 0, 10),
            addi(2, 0, 0xBB), sb(2, 1, 10),
            addi(3, 0, 0xCC), sb(3, 2, 10),
            addi(4, 0, 0xDD), sb(4, 3, 10),
            jal(0, 0),
        });
        tb.run(400);
        REQUIRE(tb.read_data(0x100) == 0xDDCCBBAAu);
        // 事务字段：SB ⇒ PutPartial(2)，mask 严格 1<<offset
        std::vector<std::uint32_t> masks;
        for (const auto &ev : tb.slave.accepts) {
            if (ev.leg != 1) continue;
            REQUIRE(ev.opcode == 2u);
            masks.push_back(ev.mask);
        }
        REQUIRE(masks.size() == 4u);
        REQUIRE(masks[0] == 0x1u);
        REQUIRE(masks[1] == 0x2u);
        REQUIRE(masks[2] == 0x4u);
        REQUIRE(masks[3] == 0x8u);
    }

    // LB/LBU @1..3 + LH/LHU @0..3 + LW @0..3（忽略低位）
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_data({0x8ABCDEFFu}, 0x100);
        std::vector<std::uint32_t> prog;
        prog.push_back(addi(10, 0, 0x100));
        // LB @0..3 → x1..x4
        prog.push_back(lb(1, 0, 10)); prog.push_back(lb(2, 1, 10));
        prog.push_back(lb(3, 2, 10)); prog.push_back(lb(4, 3, 10));
        for (int i = 0; i < 4; ++i) prog.push_back(sw(i + 1, i * 4, 0));
        // LBU @0..3 → x5..x8
        prog.push_back(lbu(5, 0, 10)); prog.push_back(lbu(6, 1, 10));
        prog.push_back(lbu(7, 2, 10)); prog.push_back(lbu(8, 3, 10));
        for (int i = 0; i < 4; ++i) prog.push_back(sw(i + 5, 16 + i * 4, 0));
        // LH @0..3 → x11..x14
        prog.push_back(lh(11, 0, 10)); prog.push_back(lh(12, 1, 10));
        prog.push_back(lh(13, 2, 10)); prog.push_back(lh(14, 3, 10));
        for (int i = 0; i < 4; ++i) prog.push_back(sw(i + 11, 32 + i * 4, 0));
        // LHU @0..3 → x15..x18
        prog.push_back(lhu(15, 0, 10)); prog.push_back(lhu(16, 1, 10));
        prog.push_back(lhu(17, 2, 10)); prog.push_back(lhu(18, 3, 10));
        for (int i = 0; i < 4; ++i) prog.push_back(sw(i + 15, 48 + i * 4, 0));
        // LW @0..3 → x19..x22
        prog.push_back(lw(19, 0, 10)); prog.push_back(lw(20, 1, 10));
        prog.push_back(lw(21, 2, 10)); prog.push_back(lw(22, 3, 10));
        for (int i = 0; i < 4; ++i) prog.push_back(sw(i + 19, 64 + i * 4, 0));
        prog.push_back(jal(0, 0));
        tb.load_program(prog);
        tb.run(900);
        // LB
        REQUIRE(tb.read_data(0) == 0xffffffffu);
        REQUIRE(tb.read_data(4) == 0xffffffdeu);
        REQUIRE(tb.read_data(8) == 0xffffffbcu);
        REQUIRE(tb.read_data(12) == 0xffffff8au);
        // LBU
        REQUIRE(tb.read_data(16) == 0xffu);
        REQUIRE(tb.read_data(20) == 0xdeu);
        REQUIRE(tb.read_data(24) == 0xbcu);
        REQUIRE(tb.read_data(28) == 0x8au);
        // LH（addr[1] 选择半字；忽略 addr[0]）
        REQUIRE(tb.read_data(32) == 0xffffdeffu);
        REQUIRE(tb.read_data(36) == 0xffffdeffu);
        REQUIRE(tb.read_data(40) == 0xffff8abcu);
        REQUIRE(tb.read_data(44) == 0xffff8abcu);
        // LHU
        REQUIRE(tb.read_data(48) == 0xdeffu);
        REQUIRE(tb.read_data(52) == 0xdeffu);
        REQUIRE(tb.read_data(56) == 0x8abcu);
        REQUIRE(tb.read_data(60) == 0x8abcu);
        // LW（忽略 addr[1:0]）
        for (int i = 0; i < 4; ++i) {
            REQUIRE(tb.read_data(64 + i * 4) == 0x8abcdeffu);
        }
    }

    // SH @0/2/3/1：mask 按 addr[1] 取 0011/1100；SH@1 沿用旧线怪癖（数据左移 8 位、mask=0011）
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_data({0x8ABCDEFFu}, 0x100);
        tb.load_program({
            addi(10, 0, 0x100),
            addi(1, 0, 0x2233), sh(1, 0, 10),  // 0x8ABC2233
            addi(2, 0, 0x4455), sh(2, 2, 10),  // 0x44552233
            addi(3, 0, 0x6677), sh(3, 3, 10),  // 0x77002233
            addi(4, 0, 0x8899), sh(4, 1, 10),  // 怪癖 → 0x77009900
            jal(0, 0),
        });
        tb.run(500);
        REQUIRE(tb.read_data(0x100) == 0x77009900u);
        std::vector<std::uint32_t> masks;
        for (const auto &ev : tb.slave.accepts) {
            if (ev.leg != 1) continue;
            REQUIRE(ev.opcode == 2u);  // PutPartial
            masks.push_back(ev.mask);
        }
        REQUIRE(masks.size() == 4u);
        REQUIRE(masks[0] == 0x3u);   // @0
        REQUIRE(masks[1] == 0xcu);   // @2
        REQUIRE(masks[2] == 0xcu);   // @3
        REQUIRE(masks[3] == 0x3u);   // @1（怪癖）
    }

    // SW 忽略低两位；opcode = PutFull(1)、mask=0xF；读回同样忽略低位
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_data({0x8ABCDEFFu}, 0x100);
        tb.load_program({
            addi(10, 0, 0x100),
            addi(1, 0, 0x234),
            sw(1, 1, 10),  // addr=0x101 → 写对齐字 0x100
            lw(2, 1, 10),  // addr=0x101 → 读对齐字 0x100
            sw(2, 0, 0),
            jal(0, 0),
        });
        tb.run(300);
        REQUIRE(tb.read_data(0x100) == 0x234u);
        REQUIRE(tb.read_data(0) == 0x234u);
        bool saw_put_full = false;
        for (const auto &ev : tb.slave.accepts) {
            if (ev.leg != 1 || ev.opcode == 0) continue;
            REQUIRE(ev.opcode == 1u);
            REQUIRE(ev.mask == 0xfu);
            if (ev.addr == 0x101u) saw_put_full = true;
        }
        REQUIRE(saw_put_full);
    }
}

// ══════════════════════════════════════════════════════════════════════
// P2-10/P2-11/P2-12 组件直测（Fetch / Data / Stage / Adapter helper）
// ══════════════════════════════════════════════════════════════════════

class FetchUnitDut : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    using OP = ch::ch_cpu::IfIdPayloadT<ch::ch_cpu::Rv32iIsa>;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_uint<32>> pc_in{"pc_in"};
        ch_in<ch_bool> redirect{"redirect"};
        ch_in<ch_bool> a_ready{"a_ready"};
        ch_in<ch_bool> r_valid{"r_valid"};
        ch_in<ch_uint<32>> r_data{"r_data"};
        ch_in<ch_uint<3>> r_status{"r_status"};
        ch_in<ch_uint<4>> r_tag{"r_tag"};
        ch_in<ch_bool> r_bad{"r_bad"};
        ch_in<ch_bool> out_ready{"out_ready"};
        ch_out<ch_bool> a_valid{"a_valid"};
        ch_out<ch_uint<32>> a_addr{"a_addr"};
        ch_out<ch_uint<3>> a_size{"a_size"};
        ch_out<ch_uint<8>> a_len{"a_len"};
        ch_out<ch_uint<4>> a_mask{"a_mask"};
        ch_out<ch_uint<4>> a_tag{"a_tag"};
        ch_out<ch_uint<4>> a_opcode{"a_opcode"};
        ch_out<ch_bool> r_ready{"r_ready"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_out<ch_uint<32>> out_pc{"out_pc"};
        ch_out<ch_uint<32>> out_instr{"out_instr"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )
    FetchUnitDut(ch::Component *parent = nullptr, const std::string &name = "fetch_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChFetchUnitT<ch::ch_cpu::Rv32iIsa, 32, 4, 32, 4>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().pc_in <<= ch_uint<32>(io().pc_in.impl());
        u.io().redirect <<= ch_bool(io().redirect.impl());
        u.io().a_out.ready <<= ch_bool(io().a_ready.impl());
        io().a_valid <<= ch_bool(u.io().a_out.valid.impl());
        auto pa = ch::ch_cpu::ch_cpu_unpack<PA>(
            ch_uint<get_bundle_width<PA>()>(u.io().a_out.payload.impl()));
        io().a_addr <<= ch_uint<32>(pa.fields.addr.impl());
        io().a_size <<= ch_uint<3>(pa.fields.size.impl());
        io().a_len <<= ch_uint<8>(pa.fields.len.impl());
        io().a_mask <<= ch_uint<4>(pa.fields.mask.impl());
        io().a_tag <<= ch_uint<4>(pa.fields.tag.impl());
        io().a_opcode <<= ch_uint<4>(pa.opcode.impl());
        PR pr;
        pr.fields.data = ch_uint<32>(io().r_data.impl());
        pr.fields.mask = ch_uint<4>(0xf);
        pr.fields.status = ch_uint<3>(io().r_status.impl());
        pr.fields.tag = ch_uint<4>(io().r_tag.impl());
        pr.fields.bad = ch_bool(io().r_bad.impl());
        pr.dst = ch_uint<4>(0_d);
        pr.opcode = ch_uint<4>(0_d);
        pr.last = ch_bool(true);
        u.io().r_in.payload <<= ch::ch_cpu::ch_cpu_pack(pr);
        u.io().r_in.valid <<= ch_bool(io().r_valid.impl());
        io().r_ready <<= ch_bool(u.io().r_in.ready.impl());
        u.io().out.ready <<= ch_bool(io().out_ready.impl());
        io().out_valid <<= ch_bool(u.io().out.valid.impl());
        auto op = ch::ch_cpu::ch_cpu_unpack<OP>(
            ch_uint<get_bundle_width<OP>()>(u.io().out.payload.impl()));
        io().out_pc <<= ch_uint<32>(op.pc.impl());
        io().out_instr <<= ch_uint<32>(op.instr.impl());
        io().fetch_err <<= ch_bool(u.io().fetch_err.impl());
        io().opcode_err <<= ch_bool(u.io().opcode_err.impl());
    }
};

class DataUnitDut : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> req_valid{"req_valid"};
        ch_out<ch_bool> req_ready{"req_ready"};
        ch_in<ch_bool> req_write{"req_write"};
        ch_in<ch_uint<32>> req_addr{"req_addr"};
        ch_in<ch_uint<32>> req_wdata{"req_wdata"};
        ch_in<ch_uint<4>> req_mask{"req_mask"};
        ch_out<ch_bool> rsp_valid{"rsp_valid"};
        ch_out<ch_uint<32>> rsp_rdata{"rsp_rdata"};
        ch_out<ch_bool> rsp_err{"rsp_err"};
        ch_in<ch_bool> a_ready{"a_ready"};
        ch_in<ch_bool> dw_ready{"dw_ready"};
        ch_in<ch_bool> r_valid{"r_valid"};
        ch_in<ch_uint<32>> r_data{"r_data"};
        ch_in<ch_uint<3>> r_status{"r_status"};
        ch_in<ch_uint<4>> r_tag{"r_tag"};
        ch_in<ch_bool> r_bad{"r_bad"};
        ch_out<ch_bool> r_ready{"r_ready"};
        ch_out<ch_bool> a_valid{"a_valid"};
        ch_out<ch_uint<32>> a_addr{"a_addr"};
        ch_out<ch_uint<3>> a_size{"a_size"};
        ch_out<ch_uint<8>> a_len{"a_len"};
        ch_out<ch_uint<4>> a_mask{"a_mask"};
        ch_out<ch_uint<4>> a_tag{"a_tag"};
        ch_out<ch_uint<4>> a_opcode{"a_opcode"};
        ch_out<ch_bool> dw_valid{"dw_valid"};
        ch_out<ch_uint<32>> dw_data{"dw_data"};
        ch_out<ch_uint<4>> dw_mask{"dw_mask"};
        ch_out<ch_uint<4>> dw_tag{"dw_tag"};
        ch_out<ch_uint<4>> dw_opcode{"dw_opcode"};
        ch_out<ch_bool> data_err{"data_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )
    DataUnitDut(ch::Component *parent = nullptr, const std::string &name = "data_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChDataUnitT<ch::ch_cpu::Rv32iIsa, 32, 4, 32, 4>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().req_valid <<= ch_bool(io().req_valid.impl());
        io().req_ready <<= ch_bool(u.io().req_ready.impl());
        u.io().req_write <<= ch_bool(io().req_write.impl());
        u.io().req_addr <<= ch_uint<32>(io().req_addr.impl());
        u.io().req_wdata <<= ch_uint<32>(io().req_wdata.impl());
        u.io().req_mask <<= ch_uint<4>(io().req_mask.impl());
        io().rsp_valid <<= ch_bool(u.io().rsp_valid.impl());
        io().rsp_rdata <<= ch_uint<32>(u.io().rsp_rdata.impl());
        io().rsp_err <<= ch_bool(u.io().rsp_err.impl());
        u.io().a_out.ready <<= ch_bool(io().a_ready.impl());
        u.io().dw_out.ready <<= ch_bool(io().dw_ready.impl());
        io().a_valid <<= ch_bool(u.io().a_out.valid.impl());
        auto pa = ch::ch_cpu::ch_cpu_unpack<PA>(
            ch_uint<get_bundle_width<PA>()>(u.io().a_out.payload.impl()));
        io().a_addr <<= ch_uint<32>(pa.fields.addr.impl());
        io().a_size <<= ch_uint<3>(pa.fields.size.impl());
        io().a_len <<= ch_uint<8>(pa.fields.len.impl());
        io().a_mask <<= ch_uint<4>(pa.fields.mask.impl());
        io().a_tag <<= ch_uint<4>(pa.fields.tag.impl());
        io().a_opcode <<= ch_uint<4>(pa.opcode.impl());
        io().dw_valid <<= ch_bool(u.io().dw_out.valid.impl());
        auto pdw = ch::ch_cpu::ch_cpu_unpack<PDW>(
            ch_uint<get_bundle_width<PDW>()>(u.io().dw_out.payload.impl()));
        io().dw_data <<= ch_uint<32>(pdw.fields.data.impl());
        io().dw_mask <<= ch_uint<4>(pdw.fields.mask.impl());
        io().dw_tag <<= ch_uint<4>(pdw.fields.tag.impl());
        io().dw_opcode <<= ch_uint<4>(pdw.opcode.impl());
        PR pr;
        pr.fields.data = ch_uint<32>(io().r_data.impl());
        pr.fields.mask = ch_uint<4>(0xf);
        pr.fields.status = ch_uint<3>(io().r_status.impl());
        pr.fields.tag = ch_uint<4>(io().r_tag.impl());
        pr.fields.bad = ch_bool(io().r_bad.impl());
        pr.dst = ch_uint<4>(0_d);
        pr.opcode = ch_uint<4>(0_d);
        pr.last = ch_bool(true);
        u.io().r_in.payload <<= ch::ch_cpu::ch_cpu_pack(pr);
        u.io().r_in.valid <<= ch_bool(io().r_valid.impl());
        io().r_ready <<= ch_bool(u.io().r_in.ready.impl());
        io().data_err <<= ch_bool(u.io().data_err.impl());
        io().opcode_err <<= ch_bool(u.io().opcode_err.impl());
    }
};

class IfStageDut : public ch::Component {
public:
    using P = ch::ch_cpu::IfIdPayloadT<ch::ch_cpu::Rv32iIsa>;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<32>> in_instr{"in_instr"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_bool> out_ready{"out_ready"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_out<ch_uint<32>> out_pc{"out_pc"};
        ch_out<ch_uint<32>> out_instr{"out_instr"};
    )
    IfStageDut(ch::Component *parent = nullptr, const std::string &name = "if_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChIfStageT<ch::ch_cpu::Rv32iIsa>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().flush <<= ch_bool(io().flush.impl());
        P p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.instr = ch_uint<32>(io().in_instr.impl());
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().out.ready <<= ch_bool(io().out_ready.impl());
        io().out_valid <<= ch_bool(u.io().out.valid.impl());
        auto o = ch::ch_cpu::ch_cpu_unpack<P>(
            ch_uint<get_bundle_width<P>()>(u.io().out.payload.impl()));
        io().out_pc <<= ch_uint<32>(o.pc.impl());
        io().out_instr <<= ch_uint<32>(o.instr.impl());
    }
};

class IdStageDut : public ch::Component {
public:
    using InP = ch::ch_cpu::IfIdPayloadT<ch::ch_cpu::Rv32iIsa>;
    using OutP = ch::ch_cpu::IdExPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> stall{"stall"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<32>> in_instr{"in_instr"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_bool> out_ready{"out_ready"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_out<ch_uint<32>> out_pc{"out_pc"};
        ch_out<ch_uint<5>> out_rd{"out_rd"};
        ch_out<ch_bool> out_rd_we{"out_rd_we"};
        ch_in<ch_uint<32>> rf_rs1_data{"rf_rs1_data"};
        ch_in<ch_uint<32>> rf_rs2_data{"rf_rs2_data"};
        ch_in<ch_uint<32>> sys_rdata{"sys_rdata"};
        ch_out<ch_uint<5>> rf_rs1{"rf_rs1"};
        ch_out<ch_uint<5>> rf_rs2{"rf_rs2"};
        ch_out<ch_uint<12>> sys_raddr{"sys_raddr"};
        ch_out<ch_uint<5>> cur_rs1{"cur_rs1"};
        ch_out<ch_uint<5>> cur_rs2{"cur_rs2"};
        ch_out<ch_bool> cur_key_valid{"cur_key_valid"};
        ch_out<ch_uint<12>> cur_key{"cur_key"};
        ch_out<ch_bool> tok_dest_we{"tok_dest_we"};
        ch_out<ch_uint<5>> tok_dest_idx{"tok_dest_idx"};
        ch_out<ch_bool> tok_key_valid{"tok_key_valid"};
        ch_out<ch_uint<12>> tok_key{"tok_key"};
    )
    IdStageDut(ch::Component *parent = nullptr, const std::string &name = "id_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChIdStageT<ch::ch_cpu::Rv32iIsa>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().flush <<= ch_bool(io().flush.impl());
        u.io().stall <<= ch_bool(io().stall.impl());
        InP p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.instr = ch_uint<32>(io().in_instr.impl());
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().out.ready <<= ch_bool(io().out_ready.impl());
        io().out_valid <<= ch_bool(u.io().out.valid.impl());
        auto o = ch::ch_cpu::ch_cpu_unpack<OutP>(
            ch_uint<get_bundle_width<OutP>()>(u.io().out.payload.impl()));
        io().out_pc <<= ch_uint<32>(o.pc.impl());
        io().out_rd <<= ch_uint<5>(o.rd.impl());
        io().out_rd_we <<= ch_bool(o.rd_we.impl());
        u.io().rf_rs1_data <<= ch_uint<32>(io().rf_rs1_data.impl());
        u.io().rf_rs2_data <<= ch_uint<32>(io().rf_rs2_data.impl());
        u.io().sys_rdata <<= ch_uint<32>(io().sys_rdata.impl());
        io().rf_rs1 <<= ch_uint<5>(u.io().rf_rs1.impl());
        io().rf_rs2 <<= ch_uint<5>(u.io().rf_rs2.impl());
        io().sys_raddr <<= ch_uint<12>(u.io().sys_raddr.impl());
        io().cur_rs1 <<= ch_uint<5>(u.io().cur_rs1.impl());
        io().cur_rs2 <<= ch_uint<5>(u.io().cur_rs2.impl());
        io().cur_key_valid <<= ch_bool(u.io().cur_key_valid.impl());
        io().cur_key <<= ch_uint<12>(u.io().cur_key.impl());
        io().tok_dest_we <<= ch_bool(u.io().tok_dest_we.impl());
        io().tok_dest_idx <<= ch_uint<5>(u.io().tok_dest_idx.impl());
        io().tok_key_valid <<= ch_bool(u.io().tok_key_valid.impl());
        io().tok_key <<= ch_uint<12>(u.io().tok_key.impl());
    }
};

class ExStageDut : public ch::Component {
public:
    using InP = ch::ch_cpu::IdExPayload;
    using OutP = ch::ch_cpu::ExMemPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_bool> out_ready{"out_ready"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_out<ch_uint<32>> out_pc{"out_pc"};
        ch_out<ch_uint<32>> out_result{"out_result"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<32>> in_rs1_val{"in_rs1_val"};
        ch_in<ch_uint<32>> in_rs2_val{"in_rs2_val"};
        ch_in<ch_uint<32>> in_imm{"in_imm"};
        ch_in<ch_uint<3>> in_branch_f3{"in_branch_f3"};
        ch_in<ch_bool> in_is_branch{"in_is_branch"};
        ch_in<ch_uint<5>> in_rd{"in_rd"};
        ch_in<ch_bool> in_rd_we{"in_rd_we"};
        ch_out<ch_bool> taken{"taken"};
        ch_out<ch_uint<32>> target{"target"};
        ch_out<ch_bool> tok_dest_we{"tok_dest_we"};
        ch_out<ch_uint<5>> tok_dest_idx{"tok_dest_idx"};
        ch_out<ch_bool> tok_key_valid{"tok_key_valid"};
        ch_out<ch_uint<12>> tok_key{"tok_key"};
    )
    ExStageDut(ch::Component *parent = nullptr, const std::string &name = "ex_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChExStageT<ch::ch_cpu::Rv32iIsa>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().flush <<= ch_bool(io().flush.impl());
        InP p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.rs1_val = ch_uint<32>(io().in_rs1_val.impl());
        p.rs2_val = ch_uint<32>(io().in_rs2_val.impl());
        p.rd = ch_uint<5>(io().in_rd.impl());
        p.imm = ch_uint<32>(io().in_imm.impl());
        p.alu_op = ch_uint<4>(0_d);
        p.a_sel = ch_uint<2>(0_d);
        p.b_sel = ch_uint<2>(0_d);
        p.funct3 = ch_uint<3>(0_d);
        p.rd_we = ch_bool(io().in_rd_we.impl());
        p.is_load = ch_bool(false);
        p.is_store = ch_bool(false);
        p.is_branch = ch_bool(io().in_is_branch.impl());
        p.branch_f3 = ch_uint<3>(io().in_branch_f3.impl());
        p.is_jal = ch_bool(false);
        p.is_jalr = ch_bool(false);
        p.is_csr = ch_bool(false);
        p.csr_op = ch_uint<2>(0_d);
        p.csr_addr = ch_uint<12>(0_d);
        p.csr_imm = ch_bool(false);
        p.csr_zimm = ch_uint<5>(0_d);
        p.csr_old = ch_uint<32>(0_d);
        p.illegal_reason = ch_uint<2>(0_d);
        p.sys_trap_kind = ch_uint<2>(0_d);
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().out.ready <<= ch_bool(io().out_ready.impl());
        io().out_valid <<= ch_bool(u.io().out.valid.impl());
        auto o = ch::ch_cpu::ch_cpu_unpack<OutP>(
            ch_uint<get_bundle_width<OutP>()>(u.io().out.payload.impl()));
        io().out_pc <<= ch_uint<32>(o.pc.impl());
        io().out_result <<= ch_uint<32>(o.result.impl());
        io().taken <<= ch_bool(u.io().taken.impl());
        io().target <<= ch_uint<32>(u.io().target.impl());
        io().tok_dest_we <<= ch_bool(u.io().tok_dest_we.impl());
        io().tok_dest_idx <<= ch_uint<5>(u.io().tok_dest_idx.impl());
        io().tok_key_valid <<= ch_bool(u.io().tok_key_valid.impl());
        io().tok_key <<= ch_uint<12>(u.io().tok_key.impl());
    }
};

class MemStageDut : public ch::Component {
public:
    using InP = ch::ch_cpu::ExMemPayload;
    using OutP = ch::ch_cpu::MemWbPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_bool> out_ready{"out_ready"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_out<ch_uint<32>> out_pc{"out_pc"};
        ch_out<ch_uint<32>> out_result{"out_result"};
        ch_out<ch_uint<5>> out_rd{"out_rd"};
        ch_out<ch_bool> out_rd_we{"out_rd_we"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<32>> in_result{"in_result"};
        ch_in<ch_uint<32>> in_store_data{"in_store_data"};
        ch_in<ch_uint<5>> in_rd{"in_rd"};
        ch_in<ch_bool> in_rd_we{"in_rd_we"};
        ch_in<ch_bool> in_is_load{"in_is_load"};
        ch_in<ch_bool> in_is_store{"in_is_store"};
        ch_in<ch_uint<3>> in_funct3{"in_funct3"};
        ch_in<ch_bool> in_is_csr{"in_is_csr"};
        ch_in<ch_uint<2>> in_csr_op{"in_csr_op"};
        ch_in<ch_uint<12>> in_csr_addr{"in_csr_addr"};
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
        ch_out<ch_bool> haz_token_key_valid{"haz_token_key_valid"};
        ch_out<ch_uint<12>> haz_token_key{"haz_token_key"};
    )
    MemStageDut(ch::Component *parent = nullptr, const std::string &name = "mem_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChMemStageT<ch::ch_cpu::Rv32iIsa, 32, 32, 4>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        u.io().flush <<= ch_bool(io().flush.impl());
        InP p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.result = ch_uint<32>(io().in_result.impl());
        p.store_data = ch_uint<32>(io().in_store_data.impl());
        p.rd = ch_uint<5>(io().in_rd.impl());
        p.rd_we = ch_bool(io().in_rd_we.impl());
        p.is_load = ch_bool(io().in_is_load.impl());
        p.is_store = ch_bool(io().in_is_store.impl());
        p.funct3 = ch_uint<3>(io().in_funct3.impl());
        p.is_csr = ch_bool(io().in_is_csr.impl());
        p.csr_op = ch_uint<2>(io().in_csr_op.impl());
        p.csr_addr = ch_uint<12>(io().in_csr_addr.impl());
        p.csr_src = ch_uint<32>(0_d);
        p.csr_old = ch_uint<32>(0_d);
        p.illegal_reason = ch_uint<2>(0_d);
        p.sys_trap_kind = ch_uint<2>(0_d);
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().out.ready <<= ch_bool(io().out_ready.impl());
        io().out_valid <<= ch_bool(u.io().out.valid.impl());
        auto o = ch::ch_cpu::ch_cpu_unpack<OutP>(
            ch_uint<get_bundle_width<OutP>()>(u.io().out.payload.impl()));
        io().out_pc <<= ch_uint<32>(o.pc.impl());
        io().out_result <<= ch_uint<32>(o.result.impl());
        io().out_rd <<= ch_uint<5>(o.rd.impl());
        io().out_rd_we <<= ch_bool(o.rd_we.impl());
        io().mem_req_valid <<= ch_bool(u.io().mem_req_valid.impl());
        u.io().mem_req_ready <<= ch_bool(io().mem_req_ready.impl());
        io().mem_req_write <<= ch_bool(u.io().mem_req_write.impl());
        io().mem_req_addr <<= ch_uint<32>(u.io().mem_req_addr.impl());
        io().mem_req_wdata <<= ch_uint<32>(u.io().mem_req_wdata.impl());
        io().mem_req_mask <<= ch_uint<4>(u.io().mem_req_mask.impl());
        u.io().mem_rsp_valid <<= ch_bool(io().mem_rsp_valid.impl());
        u.io().mem_rsp_rdata <<= ch_uint<32>(io().mem_rsp_rdata.impl());
        u.io().mem_rsp_err <<= ch_bool(io().mem_rsp_err.impl());
        io().haz_token_valid <<= ch_bool(u.io().haz_token_valid.impl());
        io().haz_token_pending <<= ch_bool(u.io().haz_token_pending.impl());
        io().haz_token_we <<= ch_bool(u.io().haz_token_we.impl());
        io().haz_token_rd <<= ch_uint<5>(u.io().haz_token_rd.impl());
        io().haz_token_key_valid <<= ch_bool(u.io().haz_token_key_valid.impl());
        io().haz_token_key <<= ch_uint<12>(u.io().haz_token_key.impl());
    }
};

class WbStageDut : public ch::Component {
public:
    using InP = ch::ch_cpu::MemWbPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<32>> in_result{"in_result"};
        ch_in<ch_uint<5>> in_rd{"in_rd"};
        ch_in<ch_bool> in_rd_we{"in_rd_we"};
        ch_in<ch_bool> in_is_csr{"in_is_csr"};
        ch_in<ch_uint<2>> in_csr_op{"in_csr_op"};
        ch_in<ch_uint<12>> in_csr_addr{"in_csr_addr"};
        ch_in<ch_uint<32>> in_csr_src{"in_csr_src"};
        ch_in<ch_uint<32>> in_csr_old{"in_csr_old"};
        ch_in<ch_uint<2>> in_illegal_reason{"in_illegal_reason"};
        ch_in<ch_uint<2>> in_sys_trap_kind{"in_sys_trap_kind"};
        ch_in<ch_uint<32>> sys_trap_target{"sys_trap_target"};
        ch_out<ch_bool> rf_we{"rf_we"};
        ch_out<ch_uint<5>> rf_rd{"rf_rd"};
        ch_out<ch_uint<32>> rf_wdata{"rf_wdata"};
        ch_out<ch_bool> sys_we{"sys_we"};
        ch_out<ch_uint<12>> sys_waddr{"sys_waddr"};
        ch_out<ch_uint<32>> sys_wdata{"sys_wdata"};
        ch_out<ch_bool> sys_tr_we{"sys_tr_we"};
        ch_out<ch_uint<12>> sys_tr_waddr{"sys_tr_waddr"};
        ch_out<ch_uint<32>> sys_tr_wdata{"sys_tr_wdata"};
        ch_out<ch_bool> commit{"commit"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )
    WbStageDut(ch::Component *parent = nullptr, const std::string &name = "wb_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ch::ch_cpu::ChWbStageT<ch::ch_cpu::Rv32iIsa>> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        InP p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.result = ch_uint<32>(io().in_result.impl());
        p.rd = ch_uint<5>(io().in_rd.impl());
        p.rd_we = ch_bool(io().in_rd_we.impl());
        p.is_csr = ch_bool(io().in_is_csr.impl());
        p.csr_op = ch_uint<2>(io().in_csr_op.impl());
        p.csr_addr = ch_uint<12>(io().in_csr_addr.impl());
        p.csr_src = ch_uint<32>(io().in_csr_src.impl());
        p.csr_old = ch_uint<32>(io().in_csr_old.impl());
        p.illegal_reason = ch_uint<2>(io().in_illegal_reason.impl());
        p.sys_trap_kind = ch_uint<2>(io().in_sys_trap_kind.impl());
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().sys_trap_target <<= ch_uint<32>(io().sys_trap_target.impl());
        io().rf_we <<= ch_bool(u.io().rf_we.impl());
        io().rf_rd <<= ch_uint<5>(u.io().rf_rd.impl());
        io().rf_wdata <<= ch_uint<32>(u.io().rf_wdata.impl());
        io().sys_we <<= ch_bool(u.io().sys_we.impl());
        io().sys_waddr <<= ch_uint<12>(u.io().sys_waddr.impl());
        io().sys_wdata <<= ch_uint<32>(u.io().sys_wdata.impl());
        io().sys_tr_we <<= ch_bool(u.io().sys_tr_we.impl());
        io().sys_tr_waddr <<= ch_uint<12>(u.io().sys_tr_waddr.impl());
        io().sys_tr_wdata <<= ch_uint<32>(u.io().sys_tr_wdata.impl());
        io().commit <<= ch_bool(u.io().commit.impl());
        io().trap_redirect <<= ch_bool(u.io().trap_redirect.impl());
        io().trap_target <<= ch_uint<32>(u.io().trap_target.impl());
    }
};

class WbLegacyDut : public ch::Component {
public:
    using InP = ch::ch_cpu::MemWbPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_out<ch_bool> in_ready{"in_ready"};
        ch_in<ch_uint<32>> in_pc{"in_pc"};
        ch_in<ch_uint<2>> in_sys_trap_kind{"in_sys_trap_kind"};
        ch_in<ch_uint<32>> csr_mtvec{"csr_mtvec"};
        ch_out<ch_bool> tr_mepc_we{"tr_mepc_we"};
        ch_out<ch_uint<32>> tr_mepc_val{"tr_mepc_val"};
        ch_out<ch_bool> tr_mcause_we{"tr_mcause_we"};
        ch_out<ch_uint<32>> tr_mcause_val{"tr_mcause_val"};
        ch_out<ch_bool> commit{"commit"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )
    WbLegacyDut(ch::Component *parent = nullptr, const std::string &name = "wbl_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<ChWbStage> u{"u"};
        u.io().rst_n <<= ch_bool(io().rst_n.impl());
        InP p;
        p.pc = ch_uint<32>(io().in_pc.impl());
        p.result = ch_uint<32>(0_d);
        p.rd = ch_uint<5>(0_d);
        p.rd_we = ch_bool(false);
        p.is_csr = ch_bool(false);
        p.csr_op = ch_uint<2>(0_d);
        p.csr_addr = ch_uint<12>(0_d);
        p.csr_src = ch_uint<32>(0_d);
        p.csr_old = ch_uint<32>(0_d);
        p.illegal_reason = ch_uint<2>(0_d);
        p.sys_trap_kind = ch_uint<2>(io().in_sys_trap_kind.impl());
        u.io().in.payload <<= ch::ch_cpu::ch_cpu_pack(p);
        u.io().in.valid <<= ch_bool(io().in_valid.impl());
        io().in_ready <<= ch_bool(u.io().in.ready.impl());
        u.io().csr_mtvec <<= ch_uint<32>(io().csr_mtvec.impl());
        io().tr_mepc_we <<= ch_bool(u.io().tr_mepc_we.impl());
        io().tr_mepc_val <<= ch_uint<32>(u.io().tr_mepc_val.impl());
        io().tr_mcause_we <<= ch_bool(u.io().tr_mcause_we.impl());
        io().tr_mcause_val <<= ch_uint<32>(u.io().tr_mcause_val.impl());
        io().commit <<= ch_bool(u.io().commit.impl());
        io().trap_redirect <<= ch_bool(u.io().trap_redirect.impl());
        io().trap_target <<= ch_uint<32>(u.io().trap_target.impl());
    }
};

class MasterStreamOutDut : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using MP = ch::ch_cpu::ChCpuMasterPorts<32, 4, 32, 4>;
    __io(
        ch_in<ch_bool> a_valid{"a_valid"};
        ch_in<ch_uint<32>> a_addr{"a_addr"};
        ch_in<ch_uint<3>> a_size{"a_size"};
        ch_in<ch_uint<8>> a_len{"a_len"};
        ch_in<ch_uint<4>> a_mask{"a_mask"};
        ch_in<ch_uint<4>> a_tag{"a_tag"};
        ch_in<ch_uint<4>> a_opcode{"a_opcode"};
        ch_in<ch_uint<4>> a_dst{"a_dst"};
        ch_in<ch_bool> dw_valid{"dw_valid"};
        ch_in<ch_uint<32>> dw_data{"dw_data"};
        ch_in<ch_uint<4>> dw_mask{"dw_mask"};
        ch_in<ch_uint<4>> dw_tag{"dw_tag"};
        ch_in<ch_bool> m_a_ready{"m_a_ready"};
        ch_in<ch_bool> m_dw_ready{"m_dw_ready"};
        ch_out<ch_uint<32>> m_a_addr{"m_a_addr"};
        ch_out<ch_uint<3>> m_a_size{"m_a_size"};
        ch_out<ch_uint<8>> m_a_len{"m_a_len"};
        ch_out<ch_uint<4>> m_a_mask{"m_a_mask"};
        ch_out<ch_uint<4>> m_a_tag{"m_a_tag"};
        ch_out<ch_uint<4>> m_a_opcode{"m_a_opcode"};
        ch_out<ch_uint<4>> m_a_dst{"m_a_dst"};
        ch_out<ch_bool> m_a_valid{"m_a_valid"};
        ch_out<ch_uint<32>> m_dw_data{"m_dw_data"};
        ch_out<ch_uint<4>> m_dw_mask{"m_dw_mask"};
        ch_out<ch_uint<4>> m_dw_tag{"m_dw_tag"};
        ch_out<ch_bool> m_dw_valid{"m_dw_valid"};
        ch_out<ch_bool> a_ready{"a_ready"};
        ch_out<ch_bool> dw_ready{"dw_ready"};
    )
    MasterStreamOutDut(ch::Component *parent = nullptr, const std::string &name = "mso_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MP m{"m_"};
        m.a_ready <<= ch_bool(io().m_a_ready.impl());
        m.dw_ready <<= ch_bool(io().m_dw_ready.impl());
        ch_stream<PA> a;
        PA pa;
        pa.fields.addr = ch_uint<32>(io().a_addr.impl());
        pa.fields.size = ch_uint<3>(io().a_size.impl());
        pa.fields.len = ch_uint<8>(io().a_len.impl());
        pa.fields.mask = ch_uint<4>(io().a_mask.impl());
        pa.fields.tag = ch_uint<4>(io().a_tag.impl());
        pa.dst = ch_uint<4>(io().a_dst.impl());
        pa.opcode = ch_uint<4>(io().a_opcode.impl());
        pa.last = ch_bool(true);
        a.payload = pa;
        a.valid = ch_bool(io().a_valid.impl());
        ch_stream<PDW> dw;
        PDW pdw;
        pdw.fields.data = ch_uint<32>(io().dw_data.impl());
        pdw.fields.mask = ch_uint<4>(io().dw_mask.impl());
        pdw.fields.tag = ch_uint<4>(io().dw_tag.impl());
        pdw.dst = ch_uint<4>(io().a_dst.impl());
        pdw.opcode = ch_uint<4>(io().a_opcode.impl());
        pdw.last = ch_bool(true);
        dw.payload = pdw;
        dw.valid = ch_bool(io().dw_valid.impl());
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_stream_out(m, a, dw);
        io().m_a_addr <<= ch_uint<32>(m.a_addr.impl());
        io().m_a_size <<= ch_uint<3>(m.a_size.impl());
        io().m_a_len <<= ch_uint<8>(m.a_len.impl());
        io().m_a_mask <<= ch_uint<4>(m.a_mask.impl());
        io().m_a_tag <<= ch_uint<4>(m.a_tag.impl());
        io().m_a_opcode <<= ch_uint<4>(m.a_opcode.impl());
        io().m_a_dst <<= ch_uint<4>(m.a_dst.impl());
        io().m_a_valid <<= ch_bool(m.a_valid.impl());
        io().m_dw_data <<= ch_uint<32>(m.dw_data.impl());
        io().m_dw_mask <<= ch_uint<4>(m.dw_mask.impl());
        io().m_dw_tag <<= ch_uint<4>(m.dw_tag.impl());
        io().m_dw_valid <<= ch_bool(m.dw_valid.impl());
        io().a_ready <<= ch_bool(a.ready.impl());
        io().dw_ready <<= ch_bool(dw.ready.impl());
    }
};

class MasterReverseOutDut : public ch::Component {
public:
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    using MP = ch::ch_cpu::ChCpuMasterPorts<32, 4, 32, 4>;
    __io(
        ch_in<ch_bool> r_valid{"r_valid"};
        ch_in<ch_uint<32>> r_data{"r_data"};
        ch_in<ch_uint<4>> r_mask{"r_mask"};
        ch_in<ch_uint<3>> r_status{"r_status"};
        ch_in<ch_uint<4>> r_tag{"r_tag"};
        ch_out<ch_uint<32>> m_r_data{"m_r_data"};
        ch_out<ch_uint<4>> m_r_mask{"m_r_mask"};
        ch_out<ch_uint<3>> m_r_status{"m_r_status"};
        ch_out<ch_uint<4>> m_r_tag{"m_r_tag"};
        ch_out<ch_bool> m_r_bad{"m_r_bad"};
        ch_out<ch_bool> m_r_valid{"m_r_valid"};
    )
    MasterReverseOutDut(ch::Component *parent = nullptr, const std::string &name = "mro_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MP m{"m_"};
        ch_stream<PR> r;
        PR pr;
        pr.fields.data = ch_uint<32>(io().r_data.impl());
        pr.fields.mask = ch_uint<4>(io().r_mask.impl());
        pr.fields.status = ch_uint<3>(io().r_status.impl());
        pr.fields.tag = ch_uint<4>(io().r_tag.impl());
        pr.fields.bad = ch_bool(false);
        pr.dst = ch_uint<4>(0_d);
        pr.opcode = ch_uint<4>(0_d);
        pr.last = ch_bool(true);
        r.payload = pr;
        r.valid = ch_bool(io().r_valid.impl());
        r.ready <<= ch_bool(false);
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_reverse_out(m, r);
        io().m_r_data <<= ch_uint<32>(m.r_data.impl());
        io().m_r_mask <<= ch_uint<4>(m.r_mask.impl());
        io().m_r_status <<= ch_uint<3>(m.r_status.impl());
        io().m_r_tag <<= ch_uint<4>(m.r_tag.impl());
        io().m_r_bad <<= ch_bool(m.r_bad.impl());
        io().m_r_valid <<= ch_bool(m.r_valid.impl());
    }
};

class SlaveReadyDut : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    using SP = ch::ch_cpu::ChCpuSlavePorts<32, 4, 32, 4>;
    __io(
        ch_in<ch_bool> a_push_ready{"a_push_ready"};
        ch_in<ch_bool> dw_push_ready{"dw_push_ready"};
        ch_in<ch_bool> r_push_ready{"r_push_ready"};
        ch_out<ch_bool> s_a_ready{"s_a_ready"};
        ch_out<ch_bool> s_dw_ready{"s_dw_ready"};
        ch_out<ch_bool> s_r_ready{"s_r_ready"};
    )
    SlaveReadyDut(ch::Component *parent = nullptr, const std::string &name = "sr_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        SP s{"s_"};
        ch_stream<PA> a_push;
        ch_stream<PDW> dw_push;
        ch_stream<PR> r_push;
        a_push.ready <<= ch_bool(io().a_push_ready.impl());
        dw_push.ready <<= ch_bool(io().dw_push_ready.impl());
        r_push.ready <<= ch_bool(io().r_push_ready.impl());
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::slave_forward_ready(s, a_push, dw_push);
        ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::slave_reverse_ready(s, r_push);
        io().s_a_ready <<= ch_bool(s.a_ready.impl());
        io().s_dw_ready <<= ch_bool(s.dw_ready.impl());
        io().s_r_ready <<= ch_bool(s.r_ready.impl());
    }
};

TEST_CASE("ch-cpu V3 取指单元: served_valid 去重 / stale tag / redirect / addr=0 / 输出反压",
          "[ch-cpu][v3][fetch][unit]") {
    ch::core::context ctx("fetch_unit");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<FetchUnitDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
    auto drive_idle = [&]() {
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.pc_in, 0u);
        sim.set_input_value(io.redirect, 0u);
        sim.set_input_value(io.a_ready, 1u);
        sim.set_input_value(io.r_valid, 0u);
        sim.set_input_value(io.r_data, 0u);
        sim.set_input_value(io.r_status, 0u);
        sim.set_input_value(io.r_tag, 0u);
        sim.set_input_value(io.r_bad, 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
    };
    drive_idle();
    sim.set_input_value(io.a_ready, 0u);
    for (int i = 0; i < 8 && u64(io.a_valid) == 0; ++i) sim.tick();
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_addr) == 0u);
    REQUIRE(u64(io.a_size) == 2u);
    REQUIRE(u64(io.a_len) == 0u);
    REQUIRE(u64(io.a_mask) == 0xfu);
    REQUIRE(u64(io.a_tag) == 1u);
    REQUIRE(u64(io.a_opcode) == 0u);
    REQUIRE(u64(io.r_ready) == 1u);
    for (int i = 0; i < 3; ++i) {
        sim.tick();
        REQUIRE(u64(io.a_valid) == 1u);
        REQUIRE(u64(io.a_addr) == 0u);
        REQUIRE(u64(io.a_size) == 2u);
        REQUIRE(u64(io.a_tag) == 1u);
        REQUIRE(u64(io.a_opcode) == 0u);
    }
    sim.set_input_value(io.a_ready, 1u);
    sim.tick();
    REQUIRE(u64(io.a_valid) == 0u);
    sim.set_input_value(io.r_valid, 1u);
    sim.set_input_value(io.r_tag, 9u);
    sim.set_input_value(io.r_data, 0xdeadbeefu);
    sim.tick();
    sim.set_input_value(io.r_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.fetch_err) == 0u);
    sim.set_input_value(io.r_valid, 1u);
    sim.set_input_value(io.r_tag, 1u);
    sim.set_input_value(io.r_data, 0x12345678u);
    sim.tick();
    sim.set_input_value(io.r_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 1u);
    REQUIRE(u64(io.out_pc) == 0u);
    REQUIRE(u64(io.out_instr) == 0x12345678u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    for (int i = 0; i < 4; ++i) {
        sim.tick();
        REQUIRE(u64(io.a_valid) == 0u);
    }
    sim.set_input_value(io.pc_in, 4u);
    for (int i = 0; i < 10 && u64(io.a_valid) == 0; ++i) sim.tick();
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_addr) == 4u);
    REQUIRE(u64(io.a_tag) == 2u);
    sim.tick();
    REQUIRE(u64(io.a_valid) == 0u);
    sim.set_input_value(io.redirect, 1u);
    sim.tick();
    sim.set_input_value(io.redirect, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.a_valid) == 0u);
    REQUIRE(u64(io.out_valid) == 0u);
    sim.set_input_value(io.pc_in, 8u);
    for (int i = 0; i < 10 && u64(io.a_valid) == 0; ++i) sim.tick();
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_addr) == 8u);
    REQUIRE(u64(io.a_tag) == 3u);
    REQUIRE(u64(io.opcode_err) == 0u);
}

TEST_CASE("ch-cpu V3 数据单元: 单 outstanding / stale tag / 输出反压 / 响应脉冲",
          "[ch-cpu][v3][data][unit]") {
    ch::core::context ctx("data_unit");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<DataUnitDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.req_valid, 0u);
    sim.set_input_value(io.req_write, 0u);
    sim.set_input_value(io.req_addr, 0u);
    sim.set_input_value(io.req_wdata, 0u);
    sim.set_input_value(io.req_mask, 0u);
    sim.set_input_value(io.a_ready, 1u);
    sim.set_input_value(io.dw_ready, 1u);
    sim.set_input_value(io.r_valid, 0u);
    sim.set_input_value(io.r_data, 0u);
    sim.set_input_value(io.r_status, 0u);
    sim.set_input_value(io.r_tag, 0u);
    sim.set_input_value(io.r_bad, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    REQUIRE(u64(io.req_ready) == 1u);
    sim.set_input_value(io.req_valid, 1u);
    sim.set_input_value(io.req_write, 0u);
    sim.set_input_value(io.req_addr, 0x100u);
    sim.set_input_value(io.req_mask, 0xfu);
    sim.tick();
    sim.set_input_value(io.req_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.req_ready) == 0u);
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_addr) == 0x100u);
    REQUIRE(u64(io.a_size) == 2u);
    REQUIRE(u64(io.a_len) == 0u);
    REQUIRE(u64(io.a_mask) == 0xfu);
    REQUIRE(u64(io.a_opcode) == 0u);
    const std::uint64_t tag1 = u64(io.a_tag);
    sim.set_input_value(io.a_ready, 0u);
    for (int i = 0; i < 3; ++i) {
        sim.tick();
        REQUIRE(u64(io.a_valid) == 1u);
        REQUIRE(u64(io.a_addr) == 0x100u);
        REQUIRE(u64(io.a_tag) == tag1);
        REQUIRE(u64(io.a_opcode) == 0u);
    }
    sim.set_input_value(io.a_ready, 1u);
    sim.tick();
    sim.set_input_value(io.r_valid, 1u);
    sim.set_input_value(io.r_tag, 0xfu);
    sim.set_input_value(io.r_data, 0xdeadbeefu);
    sim.tick();
    sim.set_input_value(io.r_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.rsp_valid) == 0u);
    sim.set_input_value(io.r_valid, 1u);
    sim.set_input_value(io.r_tag, tag1);
    sim.set_input_value(io.r_data, 0x12345678u);
    sim.set_input_value(io.r_status, 0u);
    sim.set_input_value(io.r_bad, 0u);
    sim.tick();
    sim.set_input_value(io.r_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.rsp_valid) == 1u);
    REQUIRE(u64(io.rsp_rdata) == 0x12345678u);
    REQUIRE(u64(io.rsp_err) == 0u);
    REQUIRE(u64(io.req_ready) == 1u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.rsp_valid) == 0u);
    REQUIRE(u64(io.data_err) == 0u);
    REQUIRE(u64(io.opcode_err) == 0u);

    sim.set_input_value(io.req_valid, 1u);
    sim.set_input_value(io.req_write, 1u);
    sim.set_input_value(io.req_addr, 0x200u);
    sim.set_input_value(io.req_wdata, 0xdeadbeefu);
    sim.set_input_value(io.req_mask, 0xfu);
    sim.tick();
    sim.set_input_value(io.req_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_opcode) == 1u);
    REQUIRE(u64(io.a_mask) == 0xfu);
    const std::uint64_t tag2 = u64(io.a_tag);
    sim.set_input_value(io.a_ready, 1u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.a_valid) == 0u);
    REQUIRE(u64(io.dw_valid) == 1u);
    REQUIRE(u64(io.dw_data) == 0xdeadbeefu);
    REQUIRE(u64(io.dw_mask) == 0xfu);
    REQUIRE(u64(io.dw_tag) == tag2);
    REQUIRE(u64(io.dw_opcode) == 1u);
    sim.set_input_value(io.dw_ready, 0u);
    for (int i = 0; i < 2; ++i) {
        sim.tick();
        REQUIRE(u64(io.dw_valid) == 1u);
        REQUIRE(u64(io.dw_data) == 0xdeadbeefu);
        REQUIRE(u64(io.dw_mask) == 0xfu);
        REQUIRE(u64(io.dw_tag) == tag2);
        REQUIRE(u64(io.dw_opcode) == 1u);
    }
    sim.set_input_value(io.dw_ready, 1u);
    sim.tick();
    sim.set_input_value(io.r_valid, 1u);
    sim.set_input_value(io.r_tag, tag2);
    sim.set_input_value(io.r_status, 0u);
    sim.tick();
    sim.set_input_value(io.r_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.rsp_valid) == 1u);
    REQUIRE(u64(io.rsp_err) == 0u);
    sim.tick();

    sim.set_input_value(io.req_valid, 1u);
    sim.set_input_value(io.req_write, 1u);
    sim.set_input_value(io.req_addr, 0x204u);
    sim.set_input_value(io.req_wdata, 0x11223344u);
    sim.set_input_value(io.req_mask, 0x3u);
    sim.tick();
    sim.set_input_value(io.req_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.a_valid) == 1u);
    REQUIRE(u64(io.a_opcode) == 2u);
    REQUIRE(u64(io.a_mask) == 0x3u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.dw_valid) == 1u);
    REQUIRE(u64(io.dw_opcode) == 2u);
    REQUIRE(u64(io.dw_mask) == 0x3u);
    REQUIRE(u64(io.dw_data) == 0x11223344u);

    sim.set_input_value(io.rst_n, 0u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.a_valid) == 0u);
    REQUIRE(u64(io.dw_valid) == 0u);
    REQUIRE(u64(io.rsp_valid) == 0u);
    REQUIRE(u64(io.data_err) == 0u);
    sim.set_input_value(io.rst_n, 1u);
    sim.eval_combinational();
    REQUIRE(u64(io.req_ready) == 1u);
}

TEST_CASE("ch-cpu V3 stage 级: IF/ID/EX 握手/反压/flush/stall/token",
          "[ch-cpu][v3][stage][unit]") {
    {
        ch::core::context ctx("if_stage");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<IfStageDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.in_pc, 0u);
        sim.set_input_value(io.in_instr, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.out_ready, 0u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
        sim.set_input_value(io.in_pc, 0x100u);
        sim.set_input_value(io.in_instr, 0x11111111u);
        sim.set_input_value(io.in_valid, 1u);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.in_pc, 0x200u);
        sim.set_input_value(io.in_instr, 0x22222222u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 1u);
        REQUIRE(u64(io.out_pc) == 0x100u);
        REQUIRE(u64(io.out_instr) == 0x11111111u);
        REQUIRE(u64(io.in_ready) == 0u);
        for (int i = 0; i < 2; ++i) {
            sim.tick();
            REQUIRE(u64(io.out_valid) == 1u);
            REQUIRE(u64(io.out_pc) == 0x100u);
            REQUIRE(u64(io.out_instr) == 0x11111111u);
        }
        sim.set_input_value(io.flush, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 0u);
        REQUIRE(u64(io.in_ready) == 0u);
        sim.tick();
        sim.set_input_value(io.flush, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 0u);
        REQUIRE(u64(io.in_ready) == 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 1u);
        REQUIRE(u64(io.out_pc) == 0x200u);
    }

    {
        ch::core::context ctx("id_stage");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<IdStageDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.stall, 0u);
        sim.set_input_value(io.in_pc, 0u);
        sim.set_input_value(io.in_instr, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.out_ready, 0u);
        sim.set_input_value(io.rf_rs1_data, 0x111u);
        sim.set_input_value(io.rf_rs2_data, 0x222u);
        sim.set_input_value(io.sys_rdata, 0x333u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
        sim.set_input_value(io.in_pc, 0x400u);
        sim.set_input_value(io.in_instr, addi(1, 0, 5));
        sim.set_input_value(io.in_valid, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.cur_rs1) == 0u);
        REQUIRE(u64(io.cur_key_valid) == 0u);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 1u);
        REQUIRE(u64(io.out_pc) == 0x400u);
        REQUIRE(u64(io.out_rd) == 1u);
        REQUIRE(u64(io.out_rd_we) == 1u);
        REQUIRE(u64(io.tok_dest_we) == 1u);
        REQUIRE(u64(io.tok_dest_idx) == 1u);
        REQUIRE(u64(io.in_ready) == 0u);
        for (int i = 0; i < 2; ++i) {
            sim.tick();
            REQUIRE(u64(io.out_valid) == 1u);
            REQUIRE(u64(io.out_pc) == 0x400u);
            REQUIRE(u64(io.out_rd) == 1u);
        }
        sim.set_input_value(io.flush, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 0u);
        sim.tick();
        sim.set_input_value(io.flush, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.tok_dest_we) == 1u);
        REQUIRE(u64(io.tok_dest_idx) == 1u);
        REQUIRE(u64(io.out_valid) == 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.set_input_value(io.stall, 1u);
        sim.set_input_value(io.in_pc, 0x500u);
        sim.set_input_value(io.in_instr, addi(7, 0, 9));
        sim.set_input_value(io.in_valid, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 0u);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 0u);
        sim.set_input_value(io.stall, 0u);
        sim.set_input_value(io.in_pc, 0x600u);
        sim.set_input_value(io.in_instr, enc_csr(1, 2, ch::ch_cpu::kCsrMscratch, 3));
        sim.eval_combinational();
        REQUIRE(u64(io.cur_key_valid) == 1u);
        REQUIRE(u64(io.cur_key) == ch::ch_cpu::kCsrMscratch);
        REQUIRE(u64(io.sys_raddr) == ch::ch_cpu::kCsrMscratch);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 1u);
        REQUIRE(u64(io.out_pc) == 0x600u);
        REQUIRE(u64(io.out_rd) == 2u);
        REQUIRE(u64(io.tok_key_valid) == 1u);
        REQUIRE(u64(io.tok_key) == ch::ch_cpu::kCsrMscratch);
    }

    {
        ch::core::context ctx("ex_stage");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<ExStageDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.flush, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.out_ready, 0u);
        sim.set_input_value(io.in_pc, 0x800u);
        sim.set_input_value(io.in_rs1_val, 5u);
        sim.set_input_value(io.in_rs2_val, 5u);
        sim.set_input_value(io.in_imm, 8u);
        sim.set_input_value(io.in_branch_f3, 0u);
        sim.set_input_value(io.in_is_branch, 1u);
        sim.set_input_value(io.in_rd, 3u);
        sim.set_input_value(io.in_rd_we, 0u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 1u);
        REQUIRE(u64(io.taken) == 1u);
        REQUIRE(u64(io.target) == 0x808u);
        REQUIRE(u64(io.out_pc) == 0x800u);
        for (int i = 0; i < 2; ++i) {
            sim.tick();
            REQUIRE(u64(io.out_valid) == 1u);
            REQUIRE(u64(io.out_pc) == 0x800u);
            REQUIRE(u64(io.taken) == 1u);
            REQUIRE(u64(io.target) == 0x808u);
        }
        sim.set_input_value(io.flush, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.taken) == 0u);
        REQUIRE(u64(io.out_valid) == 0u);
        sim.tick();
        sim.set_input_value(io.flush, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.out_valid) == 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.set_input_value(io.in_is_branch, 0u);
        sim.set_input_value(io.in_rd_we, 0u);
        sim.set_input_value(io.in_pc, 0x900u);
        sim.tick();
        sim.set_input_value(io.in_is_branch, 1u);
        sim.set_input_value(io.in_rd_we, 1u);
        sim.set_input_value(io.in_rd, 7u);
        sim.set_input_value(io.in_pc, 0x904u);
        sim.tick();
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.tok_dest_we) == 1u);
        REQUIRE(u64(io.tok_dest_idx) == 7u);
    }
}

TEST_CASE("ch-cpu V3 stage 级: MEM phase0/1/2 + flush phase2 排空",
          "[ch-cpu][v3][stage][unit]") {
    ch::core::context ctx("mem_stage");
    ch::core::ctx_swap swap(&ctx);
    ch::ch_device<MemStageDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.flush, 0u);
    sim.set_input_value(io.in_valid, 0u);
    sim.set_input_value(io.out_ready, 1u);
    sim.set_input_value(io.in_pc, 0u);
    sim.set_input_value(io.in_result, 0u);
    sim.set_input_value(io.in_store_data, 0u);
    sim.set_input_value(io.in_rd, 0u);
    sim.set_input_value(io.in_rd_we, 0u);
    sim.set_input_value(io.in_is_load, 0u);
    sim.set_input_value(io.in_is_store, 0u);
    sim.set_input_value(io.in_funct3, 0u);
    sim.set_input_value(io.in_is_csr, 0u);
    sim.set_input_value(io.in_csr_op, 0u);
    sim.set_input_value(io.in_csr_addr, 0u);
    sim.set_input_value(io.mem_req_ready, 0u);
    sim.set_input_value(io.mem_rsp_valid, 0u);
    sim.set_input_value(io.mem_rsp_rdata, 0u);
    sim.set_input_value(io.mem_rsp_err, 0u);
    sim.tick();
    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.in_pc, 0x100u);
    sim.set_input_value(io.in_result, 0x55u);
    sim.set_input_value(io.in_rd, 3u);
    sim.set_input_value(io.in_rd_we, 1u);
    sim.set_input_value(io.in_is_load, 0u);
    sim.set_input_value(io.in_is_store, 0u);
    sim.set_input_value(io.out_ready, 0u);
    sim.set_input_value(io.in_valid, 1u);
    sim.tick();
    sim.set_input_value(io.in_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 1u);
    REQUIRE(u64(io.out_pc) == 0x100u);
    REQUIRE(u64(io.out_result) == 0x55u);
    sim.set_input_value(io.flush, 1u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 1u);
    sim.tick();
    sim.set_input_value(io.flush, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.in_ready) == 1u);

    sim.set_input_value(io.in_pc, 0x200u);
    sim.set_input_value(io.in_result, 0x300u);
    sim.set_input_value(io.in_rd, 5u);
    sim.set_input_value(io.in_rd_we, 1u);
    sim.set_input_value(io.in_is_load, 1u);
    sim.set_input_value(io.in_is_store, 0u);
    sim.set_input_value(io.in_funct3, 2u);
    sim.set_input_value(io.out_ready, 1u);
    sim.set_input_value(io.in_valid, 1u);
    sim.tick();
    sim.set_input_value(io.in_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.mem_req_valid) == 1u);
    REQUIRE(u64(io.mem_req_write) == 0u);
    REQUIRE(u64(io.mem_req_addr) == 0x300u);
    REQUIRE(u64(io.mem_req_mask) == 0xfu);
    REQUIRE(u64(io.in_ready) == 0u);
    REQUIRE(u64(io.haz_token_valid) == 1u);
    REQUIRE(u64(io.haz_token_pending) == 1u);
    REQUIRE(u64(io.haz_token_we) == 1u);
    REQUIRE(u64(io.haz_token_rd) == 5u);
    sim.set_input_value(io.mem_req_ready, 1u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.mem_req_valid) == 0u);
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.in_ready) == 0u);
    REQUIRE(u64(io.haz_token_pending) == 1u);
    sim.set_input_value(io.flush, 1u);
    sim.tick();
    sim.set_input_value(io.flush, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.in_ready) == 0u);
    REQUIRE(u64(io.haz_token_valid) == 0u);
    sim.set_input_value(io.mem_rsp_valid, 1u);
    sim.set_input_value(io.mem_rsp_rdata, 0x12345678u);
    sim.set_input_value(io.mem_rsp_err, 0u);
    sim.tick();
    sim.set_input_value(io.mem_rsp_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.in_ready) == 1u);
    sim.set_input_value(io.in_pc, 0x400u);
    sim.set_input_value(io.in_rd, 6u);
    sim.set_input_value(io.in_is_load, 0u);
    sim.set_input_value(io.in_valid, 1u);
    sim.tick();
    sim.set_input_value(io.in_valid, 0u);
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 1u);
    REQUIRE(u64(io.out_pc) == 0x400u);
    REQUIRE(u64(io.out_rd) == 6u);
    sim.set_input_value(io.rst_n, 0u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(u64(io.out_valid) == 0u);
    REQUIRE(u64(io.mem_req_valid) == 0u);
    REQUIRE(u64(io.haz_token_valid) == 0u);
}

TEST_CASE("ch-cpu V3 stage 级: WB consume 门控（normal/trap/freeze/busy）+ 兼容门面 tr_* 分解",
          "[ch-cpu][v3][stage][unit]") {
    {
        ch::core::context ctx("wb_stage");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<WbStageDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.in_pc, 0u);
        sim.set_input_value(io.in_result, 0u);
        sim.set_input_value(io.in_rd, 0u);
        sim.set_input_value(io.in_rd_we, 0u);
        sim.set_input_value(io.in_is_csr, 0u);
        sim.set_input_value(io.in_csr_op, 0u);
        sim.set_input_value(io.in_csr_addr, 0u);
        sim.set_input_value(io.in_csr_src, 0u);
        sim.set_input_value(io.in_csr_old, 0u);
        sim.set_input_value(io.in_illegal_reason, 0u);
        sim.set_input_value(io.in_sys_trap_kind, 0u);
        sim.set_input_value(io.sys_trap_target, 0x80000100u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.set_input_value(io.in_pc, 0x100u);
        sim.set_input_value(io.in_result, 0x55u);
        sim.set_input_value(io.in_rd, 3u);
        sim.set_input_value(io.in_rd_we, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 1u);
        REQUIRE(u64(io.rf_we) == 1u);
        REQUIRE(u64(io.rf_rd) == 3u);
        REQUIRE(u64(io.rf_wdata) == 0x55u);
        REQUIRE(u64(io.commit) == 1u);
        REQUIRE(u64(io.trap_redirect) == 0u);
        REQUIRE(u64(io.sys_we) == 0u);
        sim.set_input_value(io.in_is_csr, 1u);
        sim.set_input_value(io.in_csr_op, 2u);
        sim.set_input_value(io.in_csr_addr, ch::ch_cpu::kCsrMscratch);
        sim.set_input_value(io.in_csr_old, 0xf0u);
        sim.set_input_value(io.in_csr_src, 0x0fu);
        sim.eval_combinational();
        REQUIRE(u64(io.sys_we) == 1u);
        REQUIRE(u64(io.sys_waddr) == ch::ch_cpu::kCsrMscratch);
        REQUIRE(u64(io.sys_wdata) == 0xffu);
        sim.set_input_value(io.in_is_csr, 0u);
        sim.set_input_value(io.in_csr_op, 0u);
        sim.set_input_value(io.in_csr_src, 0u);
        sim.set_input_value(io.in_illegal_reason, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 0u);
        REQUIRE(u64(io.rf_we) == 0u);
        REQUIRE(u64(io.sys_we) == 0u);
        REQUIRE(u64(io.commit) == 0u);
        REQUIRE(u64(io.trap_redirect) == 0u);
        sim.set_input_value(io.in_illegal_reason, 0u);
        sim.set_input_value(io.in_sys_trap_kind, 1u);
        sim.set_input_value(io.in_pc, 0x80000020u);
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 1u);
        REQUIRE(u64(io.commit) == 0u);
        REQUIRE(u64(io.rf_we) == 0u);
        REQUIRE(u64(io.sys_we) == 0u);
        REQUIRE(u64(io.trap_redirect) == 1u);
        REQUIRE(u64(io.trap_target) == 0x80000100u);
        REQUIRE(u64(io.sys_tr_we) == 1u);
        REQUIRE(u64(io.sys_tr_waddr) == ch::ch_cpu::kCsrMepc);
        REQUIRE(u64(io.sys_tr_wdata) == 0x80000020u);
        sim.tick();
        sim.set_input_value(io.in_sys_trap_kind, 0u);
        sim.set_input_value(io.in_pc, 0x80000030u);
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 0u);
        REQUIRE(u64(io.rf_we) == 0u);
        REQUIRE(u64(io.sys_we) == 0u);
        REQUIRE(u64(io.commit) == 0u);
        REQUIRE(u64(io.sys_tr_we) == 1u);
        REQUIRE(u64(io.sys_tr_waddr) == ch::ch_cpu::kCsrMcause);
        REQUIRE(u64(io.sys_tr_wdata) == 11u);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(u64(io.in_ready) == 1u);
        REQUIRE(u64(io.rf_we) == 1u);
        REQUIRE(u64(io.commit) == 1u);
    }

    {
        ch::core::context ctx("wb_legacy");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<WbLegacyDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.rst_n, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.set_input_value(io.in_pc, 0u);
        sim.set_input_value(io.in_sys_trap_kind, 0u);
        sim.set_input_value(io.csr_mtvec, 0x80000100u);
        sim.tick();
        sim.set_input_value(io.rst_n, 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.set_input_value(io.in_pc, 0x80000040u);
        sim.set_input_value(io.in_sys_trap_kind, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.tr_mepc_we) == 1u);
        REQUIRE(u64(io.tr_mepc_val) == 0x80000040u);
        REQUIRE(u64(io.tr_mcause_we) == 0u);
        REQUIRE(u64(io.trap_redirect) == 1u);
        REQUIRE(u64(io.trap_target) == 0x80000100u);
        sim.tick();
        sim.set_input_value(io.in_sys_trap_kind, 0u);
        sim.set_input_value(io.in_valid, 0u);
        sim.eval_combinational();
        REQUIRE(u64(io.tr_mcause_we) == 1u);
        REQUIRE(u64(io.tr_mcause_val) == 11u);
        REQUIRE(u64(io.tr_mepc_we) == 0u);
    }
}

TEST_CASE("ch-cpu V2 adapter helper: stream_out/reverse_out + slave ready + size_log2",
          "[ch-cpu][v2][adapter]") {
    static_assert(ch::ch_cpu::ch_cpu_size_log2(1) == 0u);
    static_assert(ch::ch_cpu::ch_cpu_size_log2(2) == 1u);
    static_assert(ch::ch_cpu::ch_cpu_size_log2(4) == 2u);
    static_assert(ch::ch_cpu::ch_cpu_size_log2(8) == 3u);
    {
        ch::core::context ctx("mso");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<MasterStreamOutDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.a_valid, 1u);
        sim.set_input_value(io.a_addr, 0x1234u);
        sim.set_input_value(io.a_size, 2u);
        sim.set_input_value(io.a_len, 0u);
        sim.set_input_value(io.a_mask, 0xfu);
        sim.set_input_value(io.a_tag, 5u);
        sim.set_input_value(io.a_opcode, 1u);
        sim.set_input_value(io.a_dst, 3u);
        sim.set_input_value(io.dw_valid, 1u);
        sim.set_input_value(io.dw_data, 0xdeadbeefu);
        sim.set_input_value(io.dw_mask, 0xfu);
        sim.set_input_value(io.dw_tag, 5u);
        sim.set_input_value(io.m_a_ready, 0u);
        sim.set_input_value(io.m_dw_ready, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.m_a_addr) == 0x1234u);
        REQUIRE(u64(io.m_a_size) == 2u);
        REQUIRE(u64(io.m_a_len) == 0u);
        REQUIRE(u64(io.m_a_mask) == 0xfu);
        REQUIRE(u64(io.m_a_tag) == 5u);
        REQUIRE(u64(io.m_a_opcode) == 1u);
        REQUIRE(u64(io.m_a_dst) == 3u);
        REQUIRE(u64(io.m_a_valid) == 1u);
        REQUIRE(u64(io.m_dw_data) == 0xdeadbeefu);
        REQUIRE(u64(io.m_dw_mask) == 0xfu);
        REQUIRE(u64(io.m_dw_tag) == 5u);
        REQUIRE(u64(io.m_dw_valid) == 1u);
        REQUIRE(u64(io.a_ready) == 0u);
        REQUIRE(u64(io.dw_ready) == 1u);
        sim.set_input_value(io.m_a_ready, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.a_ready) == 1u);
    }
    {
        ch::core::context ctx("mro");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<MasterReverseOutDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.r_valid, 1u);
        sim.set_input_value(io.r_data, 0x12345678u);
        sim.set_input_value(io.r_mask, 0xfu);
        sim.set_input_value(io.r_status, 0u);
        sim.set_input_value(io.r_tag, 7u);
        sim.eval_combinational();
        REQUIRE(u64(io.m_r_data) == 0x12345678u);
        REQUIRE(u64(io.m_r_mask) == 0xfu);
        REQUIRE(u64(io.m_r_status) == 0u);
        REQUIRE(u64(io.m_r_tag) == 7u);
        REQUIRE(u64(io.m_r_bad) == 0u);
        REQUIRE(u64(io.m_r_valid) == 1u);
        for (std::uint32_t st : {2u, 3u, 5u}) {
            sim.set_input_value(io.r_status, st);
            sim.eval_combinational();
            REQUIRE(u64(io.m_r_status) == st);
            REQUIRE(u64(io.m_r_bad) == 1u);
        }
    }
    {
        ch::core::context ctx("sr");
        ch::core::ctx_swap swap(&ctx);
        ch::ch_device<SlaveReadyDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto u64 = [&](auto &&p) { return static_cast<std::uint64_t>(sim.get_port_value(p)); };
        sim.set_input_value(io.a_push_ready, 1u);
        sim.set_input_value(io.dw_push_ready, 0u);
        sim.set_input_value(io.r_push_ready, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.s_a_ready) == 1u);
        REQUIRE(u64(io.s_dw_ready) == 0u);
        REQUIRE(u64(io.s_r_ready) == 1u);
        sim.set_input_value(io.a_push_ready, 0u);
        sim.set_input_value(io.dw_push_ready, 1u);
        sim.eval_combinational();
        REQUIRE(u64(io.s_a_ready) == 0u);
        REQUIRE(u64(io.s_dw_ready) == 1u);
    }
}

// ══════════════════════════════════════════════════════════════════════
// P2-14 错误路径全集 + 运行中复位 / 多次陈旧响应
// ══════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu V3 错误路径: 全部非 Okay 状态注入（fetch/load/store）",
          "[ch-cpu][v3][error]") {
    // canonical 非 Okay：ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5
    for (std::uint32_t st : {1u, 2u, 3u, 4u, 5u}) {
        // ── fetch 错误：单拍脉冲、不粘、重发同 pc、不 trap（PC 停在复位值） ──
        {
            ChCpuTb tb;
            tb.reset();
            tb.load_program({addi(1, 0, 1), jal(0, 0)});
            tb.slave.err_leg = 0;
            tb.slave.err_word = kIBase >> 2;
            tb.slave.err_status = st;
            auto u64 = [&](auto &&p) {
                return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
            };
            std::size_t pulses = 0;
            bool prev = false;
            for (int c = 0; c < 80; ++c) {
                tb.step();
                const bool e = u64(tb.io().fetch_err) != 0u;
                if (e) {
                    ++pulses;
                    REQUIRE_FALSE(prev);  // 单拍不粘
                }
                prev = e;
            }
            REQUIRE(pulses >= 1u);
            REQUIRE(u64(tb.io().obs_pc) == kIBase);  // 不 trap、不前进
            std::size_t retries = 0;
            for (const auto &ev : tb.slave.accepts) {
                if (ev.leg == 0 && (ev.addr & 0xfffffffcu) == kIBase) ++retries;
            }
            REQUIRE(retries >= 2u);  // 错误后可重发同 pc
        }
        // ── load / store 错误：同一程序命中 D 字 0（读错 + 写错） ──
        {
            ChCpuTb tb;
            tb.reset();
            tb.load_program({addi(1, 0, 0x55), lw(2, 0, 0), addi(3, 2, 1),
                             sw(1, 0, 0), sw(3, 4, 0), jal(0, 0)});
            tb.slave.err_leg = 1;
            tb.slave.err_word = 0u;
            tb.slave.err_status = st;
            auto u64 = [&](auto &&p) {
                return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
            };
            std::size_t pulses = 0;
            bool prev = false;
            bool fetch_err_seen = false;
            for (int c = 0; c < 300; ++c) {
                tb.step();
                REQUIRE(u64(tb.io().fetch_err) == 0u);  // 仅 D 腿注入
                const bool e = u64(tb.io().data_err) != 0u;
                if (e) {
                    ++pulses;
                    REQUIRE_FALSE(prev);
                }
                prev = e;
                if (u64(tb.io().fetch_err) != 0u) fetch_err_seen = true;
            }
            REQUIRE_FALSE(fetch_err_seen);
            REQUIRE(pulses >= 2u);  // load 错 + store 错各一次
            REQUIRE(tb.read_data(0) == 0u);   // 错写不落盘
            REQUIRE(tb.read_data(4) == 1u);   // load 错 ⇒ x2 保持 0；x3=1 正常写
            REQUIRE(u64(tb.io().obs_instret) >= 4u);  // 照常退休、不 trap
            REQUIRE(u64(tb.io().obs_pc) < 0x80000100u);  // 未跳 mtvec
        }
    }
}

TEST_CASE("ch-cpu V3 复位: 运行中 rst_n=0 输出 valid=0 + 多次中途复位陈旧响应",
          "[ch-cpu][v3][reset]") {
    // ── ① 取指请求在途（stall_a[0] 保持 a_valid=1）时运行中复位 ──
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program({addi(1, 0, 0x11), jal(0, 0)});
        tb.slave.stall_a[0] = true;
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
        };
        int guard = 0;
        while (u64(tb.io().i_m.a_valid) == 0 && guard++ < 20) tb.step();
        REQUIRE(u64(tb.io().i_m.a_valid) == 1u);
        tb.begin_reset();
        for (int c = 0; c < 3; ++c) {
            tb.step();
            REQUIRE(u64(tb.io().i_m.a_valid) == 0u);
            REQUIRE(u64(tb.io().d_m.a_valid) == 0u);
            REQUIRE(u64(tb.io().d_m.dw_valid) == 0u);
        }
        tb.end_reset();
        tb.slave.stall_a[0] = false;
        // 释放后新程序正常跑（无陈旧 accept/交付）
        tb.load_program({addi(1, 0, 0x22), sw(1, 16, 0), jal(0, 0)});
        tb.run(150);
        REQUIRE(tb.read_data(16) == 0x22u);
    }

    // ── ② D 写在途（A 已握手等 DW，stall_dw 保持）时运行中复位 ──
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program({addi(1, 0, 0x11), sw(1, 0, 0), jal(0, 0)});
        tb.slave.stall_dw[1] = true;
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(tb.sim->get_port_value(p));
        };
        int guard = 0;
        while (!tb.slave.pending[1].active && guard++ < 400) tb.step();
        REQUIRE(tb.slave.pending[1].active);
        tb.begin_reset();  // clear_slave=true ⇒ pending 清空
        REQUIRE_FALSE(tb.slave.pending[1].active);
        REQUIRE_FALSE(tb.slave.early[1].valid);
        for (int c = 0; c < 3; ++c) {
            tb.step();
            REQUIRE(u64(tb.io().i_m.a_valid) == 0u);
            REQUIRE(u64(tb.io().d_m.a_valid) == 0u);
            REQUIRE(u64(tb.io().d_m.dw_valid) == 0u);
        }
        tb.end_reset();
        tb.slave.stall_dw[1] = false;
        tb.load_program({addi(1, 0, 0x77), sw(1, 8, 0), jal(0, 0)});
        tb.run(150);
        REQUIRE(tb.read_data(8) == 0x77u);
        REQUIRE(tb.read_data(0) == 0u);  // 复位前未完成写不落盘
    }

    // ── ③ 多次中途复位 + 陈旧响应注入：旧 tag 丢弃、tag 单调续号、不死锁 ──
    {
        ChCpuTb tb;
        tb.reset();
        tb.load_program({lui(6, 0x80010), addi(1, 0, 0x11), sw(1, 0, 6), jal(0, 0)});
        tb.run(120);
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
        REQUIRE(old_tag == 1u);  // 首笔 D 事务 tag=1（上电初值 1）
        REQUIRE(tb.read_data(kDBase) == 0x11u);
        for (int k = 0; k < 5; ++k) {
            tb.reset();  // 清 slave 响应队列；核 next_tag 不随复位清零
            Response stale;
            stale.tag = old_tag;
            stale.data = 0xBADBAD00u;
            stale.mask = 0xFu;
            stale.status = 0;
            stale.bad = false;
            stale.delay = 0;
            stale.seq = 0;
            tb.slave.rsp[1].push_back(stale);
            const std::uint32_t addr = kDBase + 0x40u + 4u * static_cast<std::uint32_t>(k);
            const std::uint32_t val = 0x20u + static_cast<std::uint32_t>(k);
            tb.load_program({lui(6, 0x80010), addi(2, 0, static_cast<int>(val)),
                             sw(2, 0x40 + 4 * k, 6), jal(0, 0)});
            tb.run(120);
            REQUIRE(tb.slave.rsp[1].empty());  // 陈旧响应被排空丢弃
            REQUIRE(tb.read_data(addr) == val);
            REQUIRE(tb.read_data(kDBase) == 0x11u);  // 旧地址未被破坏
            std::uint32_t new_tag = 0;
            bool found = false;
            for (const auto &ev : tb.slave.accepts) {
                if (ev.leg == 1 && ev.addr == addr) {
                    new_tag = ev.tag;
                    found = true;
                }
            }
            REQUIRE(found);
            // tag 续号 1..15,0：第 k 次新事务 tag = 2+k
            REQUIRE(new_tag == static_cast<std::uint32_t>((2 + k) % 16));
        }
    }
}

}  // namespace

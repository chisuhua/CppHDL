// examples/riscv-full-soc/tests/full_soc_program.h
//
// **full SoC 产物面判据的固件与手推期望**（change `rv32i-full-interconnect-parity-2026-12`
// · p2 批 · 判据设计项 Q1 = ①）
//
// ⚠️ 本头只被 **C++ 侧**的两个载体共用（产品级 TB `tb_riscv_full_soc.cpp` 的默认
//   验证模式 + `tests/test_full_soc_dual_parity.cpp` 的 hand-crafted dual）⇒ ⇒
//   它们跑的是**同一条固件** ⇒ ⇒ 期望值**不**产生第二份。
//   `.sv` 侧（`tb_riscv_full_soc.sv`）MUST **独立手推**同一组字面量（两侧一致
//   **不是**正确性证据：解释器与 codegen 由同一份 C++ 生成 ⇒ 同构缺陷一致地错）。
//
// ## 程序（13 字 + NOP 填充 · 编码由 `riscv::` 编码器产出 · 字面量已手算交叉核对）
//
// | 字 | 指令 | 作用 |
// |---|---|---|
// | 0 | `lui  x2, kDtcm>>12` | x2 = D-TCM 基址 |
// | 1 | `lui  x3, 0xDEADB` | x3 = 0xDEADB000 |
// | 2 | `addi x3, x3, 0x5A5` | x3 = **0xDEADB5A5**（非零哨兵 · imm 为正）|
// | 3 | `sw   x3, 0(x2)` | D-TCM[0] = 哨兵 ⇒ store #1 |
// | 4 | `addi x9, x0, 0` | 间隔拍（让写通路落定 ⇒ 读后写不靠竞态）|
// | 5 | `lw   x4, 0(x2)` | x4 = 读回值 |
// | 6 | `bne  x4, x3, +8` | 读回 ≠ 哨兵 ⇒ 跳过下一条（**控制流判别**）|
// | 7 | `addi x5, x0, 1` | 命中时执行（多 1 次写回）|
// | 8 | `lui  x6, 0x90000` | x6 = 0x9000_0000（**未映射**且**非 MMIO**）|
// | 9 | `lw   x7, 0(x6)` | DECERR ⇒ 读回 0 · 程序**继续**（活性）|
// | 10 | `addi x8, x0, 7` | 活性证明（能到这一步 ⇒ 未挂死 / 未 trap）|
// | 11 | `sw  x8, 0(x2)` | D-TCM[0] = 7 ⇒ store #2（**活性**的唯一根端口证据）|
// | 12 | `jal x0, 0` | 自环（rd = x0 ⇒ 不写回）|
//
// ## 手推期望（ISA 语义 · 禁从仿真输出转录）
//
// 写回 = rd != x0 的指令：0/1/2/4/5/7/8/9/10 各 1 次 ⇒ **9**。
// store = 字 3 与字 11 ⇒ **2**。
//
// 两条失败路径的**可区分**终值（判据的判别力来源）：
//   · 命中侧坏（读回 ≠ 哨兵）⇒ `bne` 跳字 7 ⇒ 写回 **8**（store 仍 2）
//   · 未映射侧坏（DECERR 挂死 / trap）⇒ 到不了字 11 ⇒ store **1**（写回 ≤ 8）
//
// ⚠️ `store_count` **对路由盲**（事件源 = 核提交脉冲 · D-L1 write-through 不等写响应）
//   ⇒ ⇒ 它**不是**「命中 s1」的证据；它的用途是**活性**（第二条 store 只能由
//   「跨过 DECERR 读之后继续执行」产生）。

#pragma once

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>

namespace riscv_full_soc::e2e {

/// I-TCM 装载字数（`ch_mem` 初值 0 = 未知 opcode ⇒ MUST 填满 NOP）
inline constexpr std::size_t kFillWords = 64;

/// 程序字数（其余填 NOP）
inline constexpr std::size_t kProgramWords = 13;

/// 观测窗口 / 尾段基准（拍）
///
/// 手推下界：4 个 I-cache 行（13 字 = 52 B）+ 2 个 D-cache 行各一次 miss
/// （AR + 4 beat + fill）+ 13 条指令 ⇒ ~60 拍；
/// 实测（interpreter 与 verilator **逐拍一致**）程序在第 **61** 拍达到终值
/// ⇒ ⇒ 窗口取 **300**（余量 > 4x）；尾段基准 240（此时程序必已进入自环）。
inline constexpr std::size_t kCycles = 300;
inline constexpr std::size_t kTailCycle = 240;

/// 非零哨兵（0 与 DECERR 的应答数据不可区分 ⇒ 哨兵 MUST 非零）
inline constexpr std::uint32_t kSentinel = 0xDEADB5A5u;

/// 未映射且非 MMIO 的地址（`0x8010_0000` 是 MMIO · `0xF000_0000`/`0xF001_0000`
/// 是 b 批预留窗口 ⇒ 三者都不可用）
inline constexpr std::uint32_t kUnmapped = 0x9000'0000u;

/// 固件（编码 = `riscv::` 编码器 · 字面量与 `.sv` 侧各自独立推导）
inline constexpr std::uint32_t kProgram[kProgramWords] = {
    riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),  // 0
    riscv::LUI(3, kSentinel >> 12),                                     // 1
    riscv::ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu)),   // 2
    riscv::SW(3, 2, 0),                                                 // 3
    riscv::ADDI(9, 0, 0),                                               // 4
    riscv::LW(4, 2, 0),                                                 // 5
    riscv::BNE(4, 3, 8),                                                // 6
    riscv::ADDI(5, 0, 1),                                               // 7
    riscv::LUI(6, kUnmapped >> 12),                                     // 8
    riscv::LW(7, 6, 0),                                                 // 9
    riscv::ADDI(8, 0, 7),                                               // 10
    riscv::SW(8, 2, 0),                                                 // 11
    riscv::JAL(0, 0),                                                   // 12
};

/// 第 `i` 个字（越界 ⇒ NOP 填充）
inline constexpr std::uint32_t word(std::size_t i) {
    return i < kProgramWords ? kProgram[i] : riscv::NOP;
}

/// 手推终值（两条判据的期望值）
inline constexpr std::uint64_t kExpectStores = 2;      ///< 字 3 + 字 11
inline constexpr std::uint64_t kExpectWritebacks = 9;  ///< rd != x0 的 9 条

}  // namespace riscv_full_soc::e2e

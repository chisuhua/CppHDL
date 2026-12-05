// examples/riscv-full-soc/tests/full_soc_dram_program.h
//
// **DRAM 经 L2 读回**的 SoC 级判据固件（change `rv32i-full-l2-dram-2026-12` · b2/b3 批
// · T2.3 / T3.3 · 与 `full_soc_program.h` 是**两条独立固件**，期望值各自手推）
//
// ## 判的是什么（**端到端** · 根端口面 9 根 ⇒ 只能靠计数观测）
//
// ① **装载值经 CPU 经 L2 读回同值**：装载通道把哨兵写进 **DRAM 记忆体**
//    （`riscv::kDram.base`），固件 `lw` 读回 ⇒ 若相等则继续（否则跳过 store/writeback）；
// ② **未装载处读回 0**：同一行的 word1 未装载 ⇒ 读回 0（否则跳过 store/writeback）；
// ③ **内存段（w3）⇒ 互连 s3（= L2）⇒ 私有 DRAM** 的**整条链路**可达且正确
//    （路由错 / L2 坏 / DRAM 未装载 ⇒ 读回 ≠ 期望 ⇒ 计数下降 ⇒ 红）。
//
// ## 程序（13 字 + NOP 填充）
//
// | 字 | 指令 | 作用 |
// |---|---|---|
// | 0  | `lui  x2, kDtcm>>12` | x2 = D-TCM 基址 |
// | 1  | `lui  x3, kDram>>12` | x3 = DRAM 基址（`0xF001_0000`）|
// | 2  | `lui  x5, kSentinel>>12` | x5 = 哨兵高 20 位 |
// | 3  | `addi x5, x5, 0x5A5` | x5 = **0xDEADB5A5**（哨兵）|
// | 4  | `lw   x4, 0(x3)` | x4 = DRAM[0]（**经 L2** 读回）|
// | 5  | `bne  x4, x5, +12` | 读回 ≠ 哨兵 ⇒ 跳到字 8（跳过 6/7）|
// | 6  | `addi x6, x0, 1` | 命中侧写回 |
// | 7  | `sw   x6, 0(x2)` | D-TCM[0]=1 ⇒ **store #1**（读回对的证据）|
// | 8  | `lw   x8, 4(x3)` | x8 = DRAM[1]（**未装载 ⇒ 0**）|
// | 9  | `bne  x8, x0, +12` | 读回 ≠ 0 ⇒ 跳到字 12（跳过 10/11）|
// | 10 | `addi x9, x0, 1` | 零值侧写回 |
// | 11 | `sw   x9, 0(x2)` | D-TCM[0]=1 ⇒ **store #2**（未装载读 0 的证据）|
// | 12 | `jal  x0, 0` | 自环 |
//
// ## 手推期望（ISA 语义 · **禁**从仿真输出转录）
//
// 写回（rd != x0）：字 0/1/2/3/4/6/8/10 各 1 次 ⇒ **8**。
// store：字 7 与字 11 ⇒ **2**。
// 两条失败路径的终值（判别力来源）：
//   · 读回 ≠ 哨兵（装载丢 / L2 坏 / 路由错）⇒ 字 6 被跳 ⇒ 写回 **7**
//   · 未装载处读回 ≠ 0 ⇒ 字 10 被跳 ⇒ 写回 **7**

#pragma once

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>

namespace riscv_full_soc::dram_e2e {

/// I-TCM 装载字数（`ch_mem` 初值 0 = 未知 opcode ⇒ MUST 填满 NOP）
inline constexpr std::size_t kFillWords = 64;

/// 程序字数（其余填 NOP）
inline constexpr std::size_t kProgramWords = 13;

/// 观测窗口（拍）—— D 侧一次 DRAM 行填充（4 beat）+ 若干指令 ⇒ 远小于该窗口
inline constexpr std::size_t kCycles = 300;

/// 非零哨兵（0 与 DECERR 应答不可区分 ⇒ 哨兵 MUST 非零；与 `e2e` 同一常量值）
inline constexpr std::uint32_t kSentinel = 0xDEADB5A5u;

/// 固件（编码 = `riscv::` 编码器 · 字面量手算交叉核对）
inline constexpr std::uint32_t kProgram[kProgramWords] = {
    riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),  // 0
    riscv::LUI(3, static_cast<std::uint32_t>(riscv::kDram.base) >> 12),  // 1
    riscv::LUI(5, kSentinel >> 12),                                     // 2
    riscv::ADDI(5, 5, static_cast<std::int32_t>(kSentinel & 0xFFFu)),   // 3
    riscv::LW(4, 3, 0),                                                 // 4
    riscv::BNE(4, 5, 12),                                               // 5
    riscv::ADDI(6, 0, 1),                                               // 6
    riscv::SW(6, 2, 0),                                                 // 7
    riscv::LW(8, 3, 4),                                                 // 8
    riscv::BNE(8, 0, 12),                                               // 9
    riscv::ADDI(9, 0, 1),                                               // 10
    riscv::SW(9, 2, 0),                                                 // 11
    riscv::JAL(0, 0),                                                   // 12
};

/// 第 `i` 个字（越界 ⇒ NOP 填充）
inline constexpr std::uint32_t word(std::size_t i) {
    return i < kProgramWords ? kProgram[i] : riscv::NOP;
}

/// 手推终值（两条判据的期望值）
inline constexpr std::uint64_t kExpectStores = 2;      ///< 字 7 + 字 11
inline constexpr std::uint64_t kExpectWritebacks = 8;  ///< rd != x0 的 8 条

/// 装载进 DRAM 的字 0 的值（= 哨兵）
inline constexpr std::uint32_t kDramWord0 = kSentinel;

}  // namespace riscv_full_soc::dram_e2e

// examples/riscv-full-soc/tests/full_soc_dram_store_program.h
//
// **store 方向**（CPU `sw` → 互连 s3（= L2）→ 私有 DRAM）的 SoC 级判据固件
// （change `rv32i-full-l2-dram-2026-12` · **b4** 批 · 与 `full_soc_dram_program.h`
//  是**两条独立固件**，期望值各自手推）
//
// ## 判的是什么（**端到端** · 根端口面 9 根 ⇒ 只能靠**控制流终值**观测）
//
// ① **store 方向可达且正确**：CPU `sw` 写进**内存段**（w3）⇒ ⇒ MUST 经互连 s3（= L2）
//    ⇒ ⇒ **写穿**到私有 DRAM ⇒ ⇒ 随后的 `lw` MUST 读回**同值**；
// ② **非零偏移**：store 落 DRAM **+0x40**（MUST NOT 取 0 —— 偏移 0 时「AW 偏移未锁存」的
//    错误落点（= 段首 `0x00`）与**正确**落点**逐字相同** ⇒ ⇒ 该形态零判别力）；
// ③ **控制流终值**：读回值经 `bne` **接进控制流** ⇒ ⇒ 命中侧多一次写回 ⇒ ⇒
//    **终值写回计数**是判别力来源（**不是**双后端 parity —— 同源 ⇒ 同构缺陷一致地错
//    ⇒ ⇒ parity 对本类缺陷**结构性恒绿**）。
//
// ## ⚠️ **MUST NOT 预载同一行**（本固件**无** `lw` 预载 ⇒ 顺序固定为「store → 读回」）
//
//   D-L1 在**写命中**时更新自己的副本（`include/cpu/cache/d_cache_sync.h:312-314`
//   `do_write = aw_fire & hit` ⇒ `data_mem_way*.write(...)`）⇒ ⇒ 若先 `lw` 再 `sw`
//   同一地址 ⇒ ⇒ 随后的读回**命中 D-L1**（拿到**新**值）⇒ ⇒ **L2 的写穿缺陷被完全
//   掩盖** ⇒ ⇒ 判据恒绿 ⇒ ⇒ 零判别力。
//   ⇒ ⇒ 本固件 MUST 是「**store → 读回**」两步。
//   （「预载 → store → 再读」的三步形态**只**适用于**组件级**判据
//   `test_full_soc_l2.cpp` 的 J8 —— 那里**没有 D-L1** 参与 ⇒ ⇒ 两级判据分工互补：
//   **组件级**抓「地址 + 作废」两面，**SoC 级**抓「地址面 + 路由」。）
//
// ## 程序（8 字 + NOP 填充）
//
// | 字 | 指令 | 作用 |
// |---|---|---|
// | 0  | `lui  x2, kDram>>12` | x2 = DRAM 基址（`0xF001_0000`）|
// | 1  | `lui  x3, kSentinel>>12` | x3 = 哨兵高 20 位 |
// | 2  | `addi x3, x3, 0x5A5` | x3 = **0xDEADB5A5**（哨兵）|
// | 3  | `sw   x3, 64(x2)` | ★ **store 哨兵 → DRAM+0x40**（**非零偏移**）|
// | 4  | `lw   x4, 64(x2)` | ★ **读回** ⇒ MUST 得哨兵 |
// | 5  | `bne  x4, x3, +8` | 读回 ≠ 哨兵 ⇒ 跳到字 7（**跳过**字 6 的写回）|
// | 6  | `addi x5, x0, 1` | ★ 命中侧写回 |
// | 7  | `jal  x0, 0` | 自环 |
//
// ⚠️ 分支偏移是**字节**偏移（RISC-V B 型）⇒ `+8` ⇒ 字 5（字节 20）+ 8 = 字节 28 = **字 7**。
//
// ## 手推期望（ISA 语义 · **禁**从仿真输出转录）
//
// 写回（rd != x0）：字 0（`lui x2`）/ 字 1（`lui x3`）/ 字 2（`addi x3`）/ 字 4（`lw x4`）/
//   字 6（`addi x5`）各 1 次 ⇒ ⇒ **成功路径 5**。
// store：字 3 ⇒ ⇒ **1**。
// 失败路径（读回 ≠ 哨兵 ⇒ L2 写穿错地址 / 路由错 / DRAM 未被写 ⇒ 字 6 被跳）⇒ 写回 **4**。
// ⚠️ **两个终值 MUST 不同**（5 ≠ 4）⇒ ⇒ 否则判据无判别力。

#pragma once

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>

namespace riscv_full_soc::dram_store_e2e {

/// I-TCM 装载字数（`ch_mem` 初值 0 = 未知 opcode ⇒ MUST 填满 NOP）
inline constexpr std::size_t kFillWords = 64;

/// 程序字数（其余填 NOP）
inline constexpr std::size_t kProgramWords = 8;

/// 观测窗口（拍）—— D 侧一次 DRAM 行填充（4 beat）+ 若干指令 ⇒ 远小于该窗口
inline constexpr std::size_t kCycles = 300;

/// 非零哨兵（0 与 DECERR 应答不可区分 ⇒ 哨兵 MUST 非零；与既有固件同一常量值）
inline constexpr std::uint32_t kSentinel = 0xDEADB5A5u;

/// store 的**段内字节偏移**（**MUST 非 0** · 理由见文件头 ②）
inline constexpr std::uint32_t kStoreOffset = 64u;

/// 固件（编码 = `riscv::` 编码器 · 字面量手算交叉核对）
inline constexpr std::uint32_t kProgram[kProgramWords] = {
    riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDram.base) >> 12),  // 0
    riscv::LUI(3, kSentinel >> 12),                                     // 1
    riscv::ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu)),   // 2
    riscv::SW(3, 2, static_cast<std::int32_t>(kStoreOffset)),           // 3
    riscv::LW(4, 2, static_cast<std::int32_t>(kStoreOffset)),           // 4
    riscv::BNE(4, 3, 8),                                                // 5
    riscv::ADDI(5, 0, 1),                                               // 6
    riscv::JAL(0, 0),                                                   // 7
};

/// 第 `i` 个字（越界 ⇒ NOP 填充）
inline constexpr std::uint32_t word(std::size_t i) {
    return i < kProgramWords ? kProgram[i] : riscv::NOP;
}

/// 手推终值（**判别力来源**）
inline constexpr std::uint64_t kExpectStores = 1;        ///< 字 3
inline constexpr std::uint64_t kExpectWritebacks = 5;    ///< 成功路径（字 0/1/2/4/6）
inline constexpr std::uint64_t kExpectWritebacksFail = 4; ///< 失败路径（字 6 被跳）

/// **不**预载 DRAM 哨兵（见文件头「MUST NOT 预载同一行」⇒ ⇒ 装载器跳过 DRAM[0]）
inline constexpr std::uint32_t kPreloadDramWord0 = 0;

}  // namespace riscv_full_soc::dram_store_e2e

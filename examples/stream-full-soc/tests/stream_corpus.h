#pragma once
// examples/stream-full-soc/tests/stream_corpus.h
//
// **共享差分语料**（ADR-088 D5 · A2=V2）：程序 = `riscv::` 编码器组装（与 legacy
// `full_soc_program.h` 同型 ⇒ 编码侧零手写错误）；期望 = **手推**（逐字表在本头注释）。
//   · 「语料新增」类别已登记 golden manifest §5（**非** bugfix · legacy 文件逐字不动）；
//   · P1 DRAM 程序 = 复用 legacy `full_soc_dram_store_program.h`（差分既有面）。
//   · P2 是 M1 变异锚（「末 store 的 W 拍被删 ⇒ 落点证据判据必须红」）；
//     P3 是 I5 边界集 + DECERR 活性面 —— ⚠️ **P3 仅 stream 侧运行**（Δ1：legacy 对
//     kReserved = 挂死，不可进共享差分语料；其期望只用于 stream 判据 A3）。

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>

namespace stream_corpus {

using namespace riscv;

inline constexpr std::size_t kFillWords = 64;

/// 非零哨兵（0 与 DECERR 应答数据不可区分）
inline constexpr std::uint32_t kSentinel = 0xDEADB5A5u;
inline constexpr std::uint32_t kSentinel2 = 0x00001234u;

// ── P2：末 store 读回哨兵（13+3 字）─────────────────────────────────────────
//
// | 字 | 指令 | 写回? |
// |---|---|---|
// | 0 | lui x2, kDtcm>>12 | ✓ |
// | 1 | lui x3, kSentinel>>12 | ✓ |
// | 2 | addi x3,x3,kSentinel&0xFFF | ✓ |
// | 3 | sw x3,0(x2) | — store #1 |
// | 4 | addi x9,x0,0 | ✓ |
// | 5 | lw x4,0(x2) | ✓ |
// | 6 | bne x4,x3,+8 | —（命中侧坏 ⇒ 跳字 7）|
// | 7 | addi x5,x0,1 | ✓ |
// | 8 | lui x6, kSentinel2>>12 | ✓ |
// | 9 | addi x6,x6,kSentinel2&0xFFF | ✓ |
// | 10 | sw x6,4(x2) | — store #2 |
// | 11 | addi x7,x0,0 | ✓ |
// | 12 | lw x8,4(x2) | ✓ **末 store 读回**（M1 锚主体）|
// | 13 | bne x8,x6,+8 | —（读回落丢 ⇒ 跳字 14）|
// | 14 | addi x10,x0,1 | ✓ |
// | 15 | jal x0,0 | — |
//
// 手推：store = 字 3,10 ⇒ **2**；写回 = 字 0,1,2,4,5,7,8,9,11,12,14 ⇒ **11**。
// 失败形态可区分：末 store 的 W 拍丢失 ⇒ 字 12 读回 ≠ 哨兵 ⇒ 跳字 14 ⇒ 写回 **10**（store 仍 2）。
inline constexpr std::size_t kP2Words = 16;
inline constexpr std::uint32_t kP2Program[kP2Words] = {
    LUI(2, static_cast<std::uint32_t>(kDtcm.base) >> 12),          // 0
    LUI(3, kSentinel >> 12),                                        // 1
    ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu)),      // 2
    SW(3, 2, 0),                                                    // 3
    ADDI(9, 0, 0),                                                  // 4
    LW(4, 2, 0),                                                    // 5
    BNE(4, 3, 8),                                                   // 6
    ADDI(5, 0, 1),                                                  // 7
    LUI(6, kSentinel2 >> 12),                                       // 8
    ADDI(6, 6, static_cast<std::int32_t>(kSentinel2 & 0xFFFu)),     // 9
    SW(6, 2, 4),                                                    // 10
    ADDI(7, 0, 0),                                                  // 11
    LW(8, 2, 4),                                                    // 12
    BNE(8, 6, 8),                                                   // 13
    ADDI(10, 0, 1),                                                 // 14
    JAL(0, 0),                                                      // 15
};
inline constexpr std::uint64_t kP2ExpectStore = 2;
inline constexpr std::uint64_t kP2ExpectWriteback = 11;
inline constexpr std::uint64_t kP2ExpectWritebackBroken = 10;

// ── P3：I5 边界集（仅 stream 侧 · 11 字）─────────────────────────────
//
// ⚠️ 偏移算术：i 型/S 型 imm 是 **12 位有符号**（0xFFC ⇒ -4）⇒ 段末字 MUST 用
//   「LUI 段尾下一页 + (-4)」表达（初稿的 +0xFFC 会落到页首 -4 = 错地址）。
//
// | 字 | 指令 | 写回? |
// |---|---|---|
// | 0 | addi x3,x0,7 | ✓ 数据 |
// | 1 | lui x2, (kDram+kDram.size)>>12 | ✓ x2=0xF001_4000 |
// | 2 | sw x3,-4(x2) | — **DRAM 段末字** 0xF001_3FFC（store #1）|
// | 3 | lui x9, kDram>>12 | ✓ x9=0xF001_0000 |
// | 4 | sw x3,0(x9) | — 段首（store #2）|
// | 5 | lw x4,0(x2) | ✓ **段外首字** 0xF001_4000 → 总线 DECERR · ISA 读回 0 |
// | 6 | addi x5,x4,1 | ✓ 活性 + x5=1（ISA 值面证据）|
// | 7 | lui x6, (kReserved+0x1000)>>12 | ✓ 0xF000_1000 |
// | 8 | lw x7,-4(x6) | ✓ **预留段末字** 0xF000_0FFC → DECERR 读回 0 |
// | 9 | addi x8,x7,9 | ✓ 跨过两处 DECERR 的活性根证据 |
// | 10 | jal x0,0 | — |
//
// 手推：store = 字 2,4 ⇒ **2**；写回（rd≠x0）= 字 0,1,3,5,6,7,8,9 ⇒ **8**。
// ⚠️ 该程序在 legacy 上会挂死（Δ1）⇒ 只进 stream 判据（A3），不进 A2 差分对照。
inline constexpr std::size_t kP3Words = 11;
inline constexpr std::uint32_t kP3Program[kP3Words] = {
    ADDI(3, 0, 7),                                                  // 0
    LUI(2, static_cast<std::uint32_t>(kDram.base + kDram.size) >> 12), // 1  0xF001_4000
    SW(3, 2, -4),                                                   // 2  0xF001_3FFC 段末字
    LUI(9, static_cast<std::uint32_t>(kDram.base) >> 12),            // 3  0xF001_0000
    SW(3, 9, 0),                                                    // 4  段首
    LW(4, 2, 0),                                                    // 5  段外首字 DECERR
    ADDI(5, 4, 1),                                                  // 6  x5=1 活性
    LUI(6, static_cast<std::uint32_t>(kReserved.base + 0x1000ull) >> 12), // 7 0xF000_1000
    LW(7, 6, -4),                                                   // 8  预留段末字 DECERR
    ADDI(8, 7, 9),                                                  // 9  活性
    JAL(0, 0),                                                      // 10
};
inline constexpr std::uint64_t kP3ExpectStore = 2;
inline constexpr std::uint64_t kP3ExpectWriteback = 8;
inline constexpr std::uint32_t kP3ExpectX5AfterDecerr = 1u;  // lw 返回 0 ⇒ x5 = 0+1

/// 第 i 字（越界填 NOP）
constexpr std::uint32_t p2_word(std::size_t i) {
    return i < kP2Words ? kP2Program[i] : NOP;
}
constexpr std::uint32_t p3_word(std::size_t i) {
    return i < kP3Words ? kP3Program[i] : NOP;
}

}  // namespace stream_corpus

#pragma once
// examples/stream-full-core/tests/stream_full_core_corpus.h
//
// **手推语料**（stream-full-core IP 级第二形态 · ADR-090 · 非测试源头文件）。
//
// ⚠️ 所有期望值 / 程序编码手推（禁抄仿真输出；「两后端一致」不是正确性证据）。
// ⚠️ `prog_addr` 是**字索引**（低 `kTcmAddrWidth` 位，高位截断回绕）—— 不是 SoC 级的绝对字节地址。

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace stream_full_core_test {

/// 装载填充字数（64 字 = 256 B · 尾部 NOP 填充，防未知 opcode 冻结）
inline constexpr std::size_t kFillWords = 64;

inline constexpr std::uint32_t kSentinel = 0xDEADB5A5u;
inline constexpr std::uint32_t kSentinel2 = 0x00001234u;
inline constexpr std::uint32_t kMtvecValue = 0xF0000000u;  // kReserved 基址（未映射）
inline constexpr std::uint32_t kTrapTarget = 0xF0001000u;  // 未映射取指目标
inline constexpr std::uint32_t kReasonUnknownOpcode = 2u;
inline constexpr std::uint32_t kMcauseIllegal = 2u;

/// `csrrw x0, 0x305, x1`（mtvec ← x1 · funct3=001 · CSRRW · opcode 0x73）
inline constexpr std::uint32_t kCsrrwMtvec = riscv::enc_i(0, 1, 1, 0x305, 0x73u);

inline std::vector<std::uint32_t> fill_nop(std::size_t n = kFillWords) {
    return std::vector<std::uint32_t>(n, riscv::NOP);
}

/// **T1 程序**（D-TCM 写→延时→读回→再写→终值 · 手推）：
///   w0  LUI  x2, 0x80010       ⇒ x2 = 0x8001_0000（kDtcm.base）
///   w1  LUI  x3, 0xDEADB       ⇒ x3 = 0xDEAD_B000
///   w2  ADDI x3, x3, 0x5A5     ⇒ x3 = 0xDEAD_B5A5（kSentinel）
///   w3  SW   x3, 0(x2)         ⇒ 写 D-TCM[kDtcm.base]（store 事件 #1）
///   w4..w9  NOP ×6             ⇒ 延时下界（禁紧邻 store 后 load）
///   w10 LW   x4, 0(x2)         ⇒ x4 = kSentinel（有界轮询读回）
///   w11 SW   x4, 4(x2)         ⇒ 写 D-TCM[kDtcm.base+4]（store 事件 #2 · 第二次写：
///                                  首笔 B 若未消费则此 AW 被从口 B-pending 堵死 ⇒ 红）
///   w12 ADDI x10, x0, 42       ⇒ 终值 x10 = 42
///   w13 JAL  x0, 0             ⇒ 自环（pc = 0x8000_0034）
inline std::vector<std::uint32_t> program_dtcm_roundtrip() {
    auto v = fill_nop();
    v[0] = riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12);
    v[1] = riscv::LUI(3, kSentinel >> 12);
    v[2] = riscv::ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu));
    v[3] = riscv::SW(3, 2, 0);
    v[10] = riscv::LW(4, 2, 0);
    v[11] = riscv::SW(4, 2, 4);
    v[12] = riscv::ADDI(10, 0, 42);
    v[13] = riscv::JAL(0, 0);
    return v;
}

/// `prog_*` 字索引 + 高位截断回绕：word5 经 `prog_addr = (1<<kTcmAddrWidth) + 5` 写入
///   w0  JAL  x0, 20      ⇒ pc 0x8000_0000 + 20 = 0x8000_0014 = word5
///   w5  ADDI x10, x0, 42 ⇒ 终值 x10 = 42
///   w6  JAL  x0, 0
inline std::vector<std::uint32_t> program_jump_word5() {
    auto v = fill_nop();
    v[0] = riscv::JAL(0, 20);
    v[5] = riscv::ADDI(10, 0, 42);
    v[6] = riscv::JAL(0, 0);
    return v;
}

/// D-TCM 预装载路径（`dtcm_init`）读回程序：x4 = D-TCM word0，x10 = x4
inline std::vector<std::uint32_t> program_dtcm_read() {
    auto v = fill_nop();
    v[0] = riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12);
    v[1] = riscv::LW(4, 2, 0);
    v[2] = riscv::ADDI(10, 4, 0);
    v[3] = riscv::JAL(0, 0);
    return v;
}

/// I-TCM 预装载路径（`itcm_init`）：w0 ADDI x10, x0, 7 · w1 JAL x0, 0
inline std::vector<std::uint32_t> program_itcm_init() {
    auto v = fill_nop();
    v[0] = riscv::ADDI(10, 0, 7);
    v[1] = riscv::JAL(0, 0);
    return v;
}

/// 未映射取指 ⇒ trap 三元组程序（同 ADR-071 v1.3 · P6-3 判据框架）：
///   w0  LUI   x1, 0xF0000      ⇒ x1 = 0xF000_0000
///   w1  csrrw x0, 0x305, x1    ⇒ mtvec ← 0xF000_0000
///   w2  LUI   x2, 0xF0001      ⇒ x2 = 0xF000_1000
///   w3  JALR  x0, x2, 0        ⇒ PC ← 0xF000_1000（未映射 ⇒ 陷阱）
///   w4  JAL   x0, 0            ⇒ 兜底（不应到达）
///   稳态：reason==2 · mcause==2 · mepc==0xF000_0000
inline std::vector<std::uint32_t> program_trap() {
    std::vector<std::uint32_t> v = {
        riscv::LUI(1, 0xF0000u),
        kCsrrwMtvec,
        riscv::LUI(2, 0xF0001u),
        riscv::JALR(0, 2, 0),
        riscv::JAL(0, 0),
    };
    return v;
}


/// 延时循环 + 跳 word40 程序（T2/T7 用：DMA 在循环运行期间写 word40）：
///   w0  ADDI x1, x0, 16      ⇒ 循环计数（≈ 数十拍延时；够 DMA 事务完成）
///   w1  ADDI x1, x1, -1
///   w2  BNE  x1, x0, -4      ⇒ 回 w1（循环 16 轮）
///   w3  JAL  x0, 148         ⇒ pc = word3 + 148/4 = word40
///   w41 JAL  x0, 0           ⇒ 自环
///   w40 = 初值 NOP（由 DMA / prog_* 写入目标指令）
inline std::vector<std::uint32_t> program_delay_to_word40() {
    auto v = fill_nop();
    v[0] = riscv::ADDI(1, 0, 16);
    v[1] = riscv::ADDI(1, 1, -1);
    v[2] = riscv::BNE(1, 0, -4);
    v[3] = riscv::JAL(0, 148);
    v[41] = riscv::JAL(0, 0);
    return v;
}

}  // namespace stream_full_core_test

#pragma once
// include/ch-cpu/ch_cpu_mem_map.h —— ch-cpu 自有 ISA / 地址 / opcode 常量
//
// 独立定义（ADR-096 D1：零 include/cpu 依赖、零常量复用；登记 address-map-sites.tsv）。
#include <cstdint>

namespace ch::ch_cpu {

// ── 复位与地址映射（双 TCM 布局：I 0x8000_0000 / D+tohost 0x8001_0000）──
inline constexpr uint32_t kPcReset = 0x80000000u;
inline constexpr uint32_t kMtvecResetBase = 0x80000000u;
inline constexpr uint32_t kMtvecResetValue = 0x80000100u;  // BASE | MODE=0
inline constexpr uint32_t kToHostAddr = 0x80010000u;

// ── CPU profile 自有 opcode（canonical 4-bit；不引用 fields.h 的 kOp*）──
inline constexpr uint64_t kChCpuOpGet = 0;        // 读
inline constexpr uint64_t kChCpuOpPutFull = 1;    // 写：mask 全 1
inline constexpr uint64_t kChCpuOpPutPartial = 2; // 写：mask 非全 1（SB/SH 等）

// ── CSR 地址（首期 9 个）──
inline constexpr uint32_t kCsrMstatus = 0x300;
inline constexpr uint32_t kCsrMtvec = 0x305;
inline constexpr uint32_t kCsrMscratch = 0x340;
inline constexpr uint32_t kCsrMepc = 0x341;
inline constexpr uint32_t kCsrMcause = 0x342;
inline constexpr uint32_t kCsrMtval = 0x343;
inline constexpr uint32_t kCsrMhartid = 0xF14;
inline constexpr uint32_t kCsrMcycle = 0xB00;
inline constexpr uint32_t kCsrMinstret = 0xB02;

inline constexpr uint32_t kMstatusReset = 0x00000080u;

// ── 异常原因码 ──
inline constexpr uint32_t kCauseIllegal = 2;
inline constexpr uint32_t kCauseBreakpoint = 3;
inline constexpr uint32_t kCauseEcallM = 11;

} // namespace ch::ch_cpu

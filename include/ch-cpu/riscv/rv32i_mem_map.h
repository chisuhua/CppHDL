#pragma once
// include/ch-cpu/riscv/rv32i_mem_map.h —— RV32I address / CSR / cause constants
// 独立定义（ADR-096 D1：零 include/cpu 依赖、零常量复用；登记 address-map-sites.tsv）。
#include <cstdint>

namespace ch::ch_cpu {

// ── 复位与地址映射（双 TCM 布局：I 0x8000_0000 / D+tohost 0x8001_0000）──
inline constexpr uint32_t kPcReset = 0x80000000u;
inline constexpr uint32_t kMtvecResetBase = 0x80000000u;
inline constexpr uint32_t kMtvecResetValue = 0x80000100u;  // BASE | MODE=0
inline constexpr uint32_t kToHostAddr = 0x80010000u;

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

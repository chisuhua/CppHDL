#pragma once
// include/ch-cpu/ch_cpu_mem_map.h —— legacy forwarding header
// RV32I constants now live in include/ch-cpu/riscv/rv32i_mem_map.h;
// CPU-profile opcode globals are re-exported here from core/channel_profile.h.
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/riscv/rv32i_mem_map.h"
#include <cstdint>

namespace ch::ch_cpu {

// Legacy global names (single definition point for global kChCpuOp*)
inline constexpr uint64_t kChCpuOpGet = ChCpuChannelProfile::kOpGet;
inline constexpr uint64_t kChCpuOpPutFull = ChCpuChannelProfile::kOpPutFull;
inline constexpr uint64_t kChCpuOpPutPartial = ChCpuChannelProfile::kOpPutPartial;

} // namespace ch::ch_cpu

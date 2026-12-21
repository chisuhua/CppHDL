// tests/compile_fail/ch_cpu_mem_bridge_dw_mismatch.cpp
// 负例：DW != 8*SW ⇒ 固定诊断 token `ch_cpu_dw_width_violation`
#include "ch-cpu/core/mem_bridge.h"

using Bad = ch::ch_cpu::ChCpuMemBridge<32, 4, 16, 4, true>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

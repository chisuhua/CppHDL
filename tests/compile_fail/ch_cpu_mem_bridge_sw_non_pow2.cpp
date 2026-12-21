// tests/compile_fail/ch_cpu_mem_bridge_sw_non_pow2.cpp
// 负例：SW 非 2 的幂 ⇒ 固定诊断 token `ch_cpu_sw_pow2_violation`
#include "ch-cpu/core/mem_bridge.h"

using Bad = ch::ch_cpu::ChCpuMemBridge<32, 4, 24, 3, true>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

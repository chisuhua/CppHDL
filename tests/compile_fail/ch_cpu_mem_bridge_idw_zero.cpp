// tests/compile_fail/ch_cpu_mem_bridge_idw_zero.cpp
// 负例：IDW = 0 ⇒ 固定诊断 token `ch_cpu_idw_violation`
#include "ch-cpu/core/mem_bridge.h"

using Bad = ch::ch_cpu::ChCpuMemBridge<32, 0, 32, 4, true>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

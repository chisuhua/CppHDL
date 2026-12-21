// tests/compile_fail/ch_cpu_mem_bridge_positive_control.cpp
// 正例对照：合法宽度下两个变体（D 腿读写 / I 腿只读）均可实例化
#include "ch-cpu/core/mem_bridge.h"

using OkRw = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, true>;
using OkRo = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, false>;
static_assert(sizeof(OkRw) > 0, "read-write variant must compile");
static_assert(sizeof(OkRo) > 0, "read-only variant must compile");

// tests/compile_fail/ch_dev_window_violation.cpp
// 负例：WindowBase 未按 WindowSize 对齐 ⇒ 固定诊断 token `ch_dev_window_violation`
#include "ch-dev/ch_mem_mapped_ram_slave.h"

using Bad = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 1024,
                                            0x8000'0004ull, 0x1000>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

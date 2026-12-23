// tests/compile_fail/ch_dev_capacity_violation.cpp
// 负例：Words * (DW/8) != WindowSize ⇒ 固定诊断 token `ch_dev_capacity_violation`
#include "ch-dev/ch_mem_mapped_ram_slave.h"

using Bad = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 4,
                                            0x8000'0000ull, 0x100>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

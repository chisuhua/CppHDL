// tests/compile_fail/ch_dev_width_violation.cpp
// 负例：DW != 32（SW 仍等 DW/8 保持容量-窗口一致）⇒ 固定诊断 token `ch_dev_width_violation`
#include "ch-dev/ch_mem_mapped_ram_slave.h"

using Bad = ch::ch_dev::ChMemMappedRamSlave<32, 4, 16, 2, 4,
                                            0x8000'0000ull, 8>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

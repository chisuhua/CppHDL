// tests/compile_fail/ch_dev_regspec_violation.cpp
// 负例：寄存器表偏移重叠 ⇒ 固定诊断 token `ch_dev_regspec_violation`
#include "ch-dev/ch_mem_mapped_reg_block.h"

using RegAccess = ch::ch_dev::RegAccess;
using BadSpec = ch::ch_dev::ChRegSpec<
    0x1000'0000ull, 0x1000,
    ch::ch_dev::RegEntry<0x00, 32, 0, RegAccess::RW>,
    ch::ch_dev::RegEntry<0x00, 32, 0, RegAccess::RW>>;
using BadBlock = ch::ch_dev::ChMemMappedRegBlock<32, 4, 32, 4, BadSpec>;
static_assert(sizeof(BadSpec) > 0, "instantiation must fail");
static_assert(sizeof(BadBlock) > 0, "instantiation must fail");

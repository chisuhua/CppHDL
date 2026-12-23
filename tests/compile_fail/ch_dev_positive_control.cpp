// tests/compile_fail/ch_dev_positive_control.cpp
// 正例对照：合法参数实例化（RAM 从端 + 寄存器块）⇒ 编译通过
#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"

using GoodRam = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 16,
                                                0x8000'0000ull, 64>;
using GoodRegSpec = ch::ch_dev::ChDevBasicRegSpec<0x1000'0000ull, 0x1000>;
using GoodReg = ch::ch_dev::ChMemMappedRegBlock<32, 4, 32, 4, GoodRegSpec>;

static_assert(sizeof(GoodRam) > 0, "good ram config must instantiate");
static_assert(sizeof(GoodReg) > 0, "good reg config must instantiate");

// 负例：寄存器表 offset+4 > WindowSize ⇒ 固定诊断 token `ch_dev_regspec_violation`
#include "ch-dev/peripherals/ch_dma.h"
using Bad = ch::ch_dev::ChDma<32, 4, 32, 4, 4, 0x1000'0000ull, 0x10>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

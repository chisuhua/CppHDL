// 负例：DW != 32 ⇒ 固定诊断 token `ch_dev_width_violation`
#include "ch-dev/peripherals/ch_gpio.h"
using Bad = ch::ch_dev::ChGpio<32, 4, 16, 2, 0x1000'0000ull, 0x1000, 8>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

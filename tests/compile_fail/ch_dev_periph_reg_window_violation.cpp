// 负例：寄存器表 offset+4 > WindowSize ⇒ `ch_dev_reg_window_violation`
#include "ch-dev/peripherals/ch_gpio.h"
using Bad = ch::ch_dev::ChGpio<32, 4, 32, 4, 0x1000'0000ull, 0x8, 8>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

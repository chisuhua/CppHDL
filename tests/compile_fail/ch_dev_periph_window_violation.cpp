// 负例：窗口 base 未按 size 对齐 ⇒ `ch_dev_window_violation`
#include "ch-dev/peripherals/ch_gpio.h"
using Bad = ch::ch_dev::ChGpio<32, 4, 32, 4, 0x1000'0004ull, 0x1000, 8>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

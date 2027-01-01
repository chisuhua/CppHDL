// 负例：COUNTER_WIDTH != 32 ⇒ `ch_dev_timer_width_violation`
#include "ch-dev/peripherals/ch_timer.h"
using Bad = ch::ch_dev::ChTimer<32, 4, 32, 4, 0x1000'0000ull, 0x1000, 16>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

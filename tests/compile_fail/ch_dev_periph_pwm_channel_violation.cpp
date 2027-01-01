// 负例：NUM_CHANNELS != 4 ⇒ `ch_dev_pwm_channel_violation`
#include "ch-dev/peripherals/ch_pwm.h"
using Bad = ch::ch_dev::ChPwm<32, 4, 32, 4, 0x1000'0000ull, 0x1000, 16, 2>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

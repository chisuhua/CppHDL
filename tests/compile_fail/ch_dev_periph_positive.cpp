// 正例对照：合法参数实例化 6 个外设 IP 与骨架 ⇒ 编译通过
#include "ch-dev/peripherals/ch_gpio.h"
#include "ch-dev/peripherals/ch_uart.h"
#include "ch-dev/peripherals/ch_timer.h"
#include "ch-dev/peripherals/ch_pwm.h"
#include "ch-dev/peripherals/ch_i2c.h"
#include "ch-dev/peripherals/ch_spi.h"
using GoodGpio  = ch::ch_dev::ChGpio<32,4,32,4,0x1000'0000ull,0x1000,8>;
using GoodUart  = ch::ch_dev::ChUart<32,4,32,4,0x1000'0000ull,0x1000,16>;
using GoodTimer = ch::ch_dev::ChTimer<32,4,32,4,0x1000'0000ull,0x1000,32>;
using GoodPwm   = ch::ch_dev::ChPwm<32,4,32,4,0x1000'0000ull,0x1000,16,4>;
using GoodI2c   = ch::ch_dev::ChI2c<32,4,32,4,0x1000'0000ull,0x1000,16>;
using GoodSpi   = ch::ch_dev::ChSpi<32,4,32,4,0x1000'0000ull,0x1000,8,16>;
static_assert(sizeof(GoodGpio) > 0);
static_assert(sizeof(GoodUart) > 0);
static_assert(sizeof(GoodTimer) > 0);
static_assert(sizeof(GoodPwm) > 0);
static_assert(sizeof(GoodI2c) > 0);
static_assert(sizeof(GoodSpi) > 0);

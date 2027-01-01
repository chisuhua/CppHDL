// tests/odr/test_ch_dev_odr_b.cpp
//
// ch-dev 头 ODR 双 TU 链接判据（ADR-106 V7）：TU B 同样 include 骨架头 + 6 叶头
// 并触达公共类型面（确保模板/内联体在本 TU 也被实例化）。
#include "ch-dev/ch_dev_slave_core.h"
#include "ch-dev/peripherals/ch_gpio.h"
#include "ch-dev/peripherals/ch_uart.h"
#include "ch-dev/peripherals/ch_timer.h"
#include "ch-dev/peripherals/ch_pwm.h"
#include "ch-dev/peripherals/ch_i2c.h"
#include "ch-dev/peripherals/ch_spi.h"

#include <cstddef>

int ch_dev_odr_b_touch() {
    using GpioT = ch::ch_dev::ChGpio<32, 4, 32, 4, 0x2000'0000ull, 0x1000, 8>;
    using UartT = ch::ch_dev::ChUart<32, 4, 32, 4, 0x2000'1000ull, 0x1000, 16>;
    using TimerT = ch::ch_dev::ChTimer<32, 4, 32, 4, 0x2000'2000ull, 0x1000, 32>;
    using PwmT = ch::ch_dev::ChPwm<32, 4, 32, 4, 0x2000'3000ull, 0x1000, 16, 4>;
    using I2cT = ch::ch_dev::ChI2c<32, 4, 32, 4, 0x2000'4000ull, 0x1000, 16>;
    using SpiT = ch::ch_dev::ChSpi<32, 4, 32, 4, 0x2000'5000ull, 0x1000, 8, 16>;
    const std::size_t n = sizeof(GpioT) + sizeof(UartT) + sizeof(TimerT) + sizeof(PwmT) +
                          sizeof(I2cT) + sizeof(SpiT);
    auto *rd = &ch::ch_dev::read_ssig_from_up<32, 4, 32, 4>;
    auto *dr = &ch::ch_dev::drive_up_from_ssig<32, 4, 32, 4>;
    return (n != 0 && rd != nullptr && dr != nullptr) ? 7 : 0;
}

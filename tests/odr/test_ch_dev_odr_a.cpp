// tests/odr/test_ch_dev_odr_a.cpp
//
// ch-dev 头 ODR 双 TU 链接判据（ADR-106 V7）：TU A 与 TU B 各自 include
// 共享骨架头 + 6 个外设 IP 叶头并链接同一二进制 ⇒ 头内任何非 inline 定义
// 会触发 `multiple definition`。
#include "catch_amalgamated.hpp"
#include "ch-dev/ch_dev_slave_core.h"
#include "ch-dev/peripherals/ch_gpio.h"
#include "ch-dev/peripherals/ch_uart.h"
#include "ch-dev/peripherals/ch_timer.h"
#include "ch-dev/peripherals/ch_pwm.h"
#include "ch-dev/peripherals/ch_i2c.h"
#include "ch-dev/peripherals/ch_spi.h"

int ch_dev_odr_b_touch();

TEST_CASE("ch-dev headers link cleanly across two TUs", "[ch_dev][odr]") {
    REQUIRE(ch_dev_odr_b_touch() == 7);
}

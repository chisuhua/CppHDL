// tests/odr/test_ch_dev_dma_odr_a.cpp
//
// ch-dev DMA 头 ODR 双 TU 链接判据（ADR-107 V8）：TU A 与 TU B 各自 include
// `ch_dma.h`（含骨架头 + `down↔MSig` helper）并链接同一二进制 ⇒ 头内任何
// 非 inline 定义会触发 `multiple definition`。
#include "catch_amalgamated.hpp"
#include "ch-dev/ch_dev_slave_core.h"
#include "ch-dev/peripherals/ch_dma.h"

int ch_dev_dma_odr_b_touch();

TEST_CASE("ch-dev dma header links cleanly across two TUs", "[ch_dev][dma][odr]") {
    REQUIRE(ch_dev_dma_odr_b_touch() == 7);
}

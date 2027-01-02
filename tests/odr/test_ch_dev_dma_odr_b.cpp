// tests/odr/test_ch_dev_dma_odr_b.cpp
//
// ch-dev DMA 头 ODR 双 TU 链接判据（ADR-107 V8）：TU B 同样 include `ch_dma.h`
// 并触达公共类型面（模板 / 内联体在本 TU 也被实例化）。
#include "ch-dev/ch_dev_slave_core.h"
#include "ch-dev/peripherals/ch_dma.h"

#include <cstddef>

int ch_dev_dma_odr_b_touch() {
    using DmaT = ch::ch_dev::ChDma<32, 4, 32, 4, 4, 0x2000'0000ull, 0x1000>;
    const std::size_t n = sizeof(DmaT);
    auto *rd = &ch::ch_dev::read_msig_from_down<32, 4, 32, 4>;
    auto *dr = &ch::ch_dev::drive_down_from_msig<32, 4, 32, 4>;
    return (n != 0 && rd != nullptr && dr != nullptr) ? 7 : 0;
}

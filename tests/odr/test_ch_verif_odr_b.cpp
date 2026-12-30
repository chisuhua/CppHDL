// tests/odr/test_ch_verif_odr_b.cpp
//
// ch-verif 头 ODR 双 TU 链接判据（ADR-104 · V11）：TU B 同样 include 聚合头，
// 并触达公共类型面（确保模板/内联体在本 TU 也被实例化）。
#include "ch-verif/ch_verif.h"

int ch_verif_odr_b_touch() {
    ch::ch_verif::MemMappedWrBeatSpec beat;
    beat.data = 7;
    beat.wstrb = 0xF;
    beat.last = true;
    ch::ch_verif::MemMappedError err("odr-probe");
    return static_cast<int>(beat.data) +
           (std::string(err.what()).empty() ? 1 : 0);
}

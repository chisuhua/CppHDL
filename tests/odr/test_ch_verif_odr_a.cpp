// tests/odr/test_ch_verif_odr_a.cpp
//
// ch-verif 头 ODR 双 TU 链接判据（ADR-104 · V11）：TU A 与 TU B 各自 include
// `ch-verif/ch_verif.h` 并链接同一二进制 ⇒ 头内任何非 inline 定义会触发
// `multiple definition`。
#include "catch_amalgamated.hpp"
#include "ch-verif/ch_verif.h"

int ch_verif_odr_b_touch();

TEST_CASE("ch-verif headers link cleanly across two TUs", "[ch-verif][odr]") {
    // @expect-source: protocol-invariant
    // @observe: link-time ODR check (no DUT port)
    REQUIRE(ch_verif_odr_b_touch() == 7);
}

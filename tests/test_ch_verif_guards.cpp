// tests/test_ch_verif_guards.cpp
//
// 两个新护栏的 `--self-test` 判别力自证（ADR-104 · V6/V9/V10）：
//   · scripts/verify_ch_verif_no_forbidden_dep.sh --self-test
//   · scripts/verify_ch_verif_oracle_whitelist.sh --self-test
//
// ⚠️ 本文件自身也是 `tests/test_ch_verif_*.cpp` ⇒ 受 oracle 护栏的登记注释集判据约束。
#include "catch_amalgamated.hpp"

#include <cstdlib>
#include <string>

namespace {

int run_guard_self_test(const char *script) {
    std::string cmd = "bash \"" + std::string(CPPHDL_SOURCE_DIR) + "/scripts/" +
                      script + "\" --self-test > /dev/null";
    return std::system(cmd.c_str());
}

} // namespace

TEST_CASE("ch-verif dependency guard self-test passes",
          "[ch-verif][guards]") {
    // @expect-source: protocol-invariant
    // @observe: guard self-test exit code (no DUT port)
    REQUIRE(run_guard_self_test("verify_ch_verif_no_forbidden_dep.sh") == 0);
}

TEST_CASE("ch-verif oracle whitelist guard self-test passes",
          "[ch-verif][guards]") {
    // @expect-source: protocol-invariant
    // @observe: guard self-test exit code (no DUT port)
    REQUIRE(run_guard_self_test("verify_ch_verif_oracle_whitelist.sh") == 0);
}

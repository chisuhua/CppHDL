# examples/riscv-full/CMakeLists.txt
#
# **full 产品线**的 IP 级目录（ADR-078 · change `rv32i-full-soc-assembly-2026-12` · C2 批）
#
# ⚠️ **本目录的产品级可执行在 C3 批落地**（SoC 级顶层接线）⇒ ⇒ 本目录当前只有
#    **一个 Catch2 判据 target**（核装配的端到端 smoke）。
#
# ⚠️ **为什么 smoke 住在 examples/**（而不是根 `tests/`）：
#   根 `tests/CMakeLists.txt` **MUST NOT** 出现指向 `examples/**` 的 `-I`
#   （护栏 `verify_no_duplicate_rv32i_headers.sh` 的 C2 · ADR-046 D3 反向耦合）
#   ⇒ ⇒ 核顶层（example-only 头）**只能**被 examples 侧的 TU 消费。

# ── Catch2 判据（进 CTest）──
# ⚠️ **target 名与测试源 MUST 同行**（护栏 `verify_example_test_wiring.sh` 的 MAP 解析
#    取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）
#    ⇒ ⇒ 测试源独占第一行（唯一的 `.cpp`）· amalgamated 走 `target_sources`。
add_executable(test_rv32i_full_core tests/test_rv32i_full_core.cpp)
target_sources(test_rv32i_full_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_rv32i_full_core PRIVATE cpphdl)
target_include_directories(test_rv32i_full_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_rv32i_full_core PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_rv32i_full_core COMMAND test_rv32i_full_core)
set_tests_properties(test_rv32i_full_core PROPERTIES LABELS "base" TIMEOUT 300)

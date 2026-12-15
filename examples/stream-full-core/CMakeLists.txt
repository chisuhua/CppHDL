# examples/stream-full-core/CMakeLists.txt
#
# stream-bus 产品线 IP 级第二形态（ADR-090 · change `stream-full-core-ip-form-2026-12`）
#
# ⚠️ 归线：本目录登记进 `examples/riscv-full/.rddf-line.yaml::members` ⇒ 本目录新增的
#   ctest target 落在 **riscv-full 桶**（`verify_test_counts` 每线判据）。
# ⚠️ target 名与测试源同行（`verify_example_test_wiring.sh` MAP 解析纪律）。
# ⚠️ `compile_fail/` **不进 CMake**（负例由 scripts/verify_stream_ic_compile_guards.sh 驱动 ·
#   不进 ctest ⇒ CTEST_TOTAL 只数本文件的判据 target）。

# ── Catch2 判据：唯一测试源（A1–A4 · 映射/写落点/DMA/DECERR/陷入/复位/prog_* 边界/init）──
add_executable(test_stream_full_core tests/test_stream_full_core.cpp)
target_sources(test_stream_full_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_stream_full_core PRIVATE cpphdl)
target_include_directories(test_stream_full_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_stream_full_core PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_stream_full_core COMMAND test_stream_full_core)
set_tests_properties(test_stream_full_core PROPERTIES LABELS "base" TIMEOUT 600
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# ── 产品级可执行（三模式：默认验证 / --emit-rtl 扁平 / --hierarchical）──
add_executable(tb_stream_full_core tb_stream_full_core.cpp)
target_link_libraries(tb_stream_full_core PRIVATE cpphdl)
target_include_directories(tb_stream_full_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${PROJECT_SOURCE_DIR}/tests
)
set_target_properties(tb_stream_full_core PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

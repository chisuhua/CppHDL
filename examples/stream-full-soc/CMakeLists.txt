# examples/stream-full-soc/CMakeLists.txt
#
# stream-bus 产品线 SoC 级单元（ADR-088 并行轨 · change `stream-interface-hw-and-soc-2026-12`）
#
# ⚠️ 归线：本目录登记进 `examples/riscv-full/.rddf-line.yaml::members`（b5 批）⇒
#   本目录新增的每个 ctest target 都落在 **riscv-full 桶**（`verify_test_counts` 每线判据）。
# ⚠️ **target 名与测试源同行**（`verify_example_test_wiring.sh` MAP 解析纪律 · 同 riscv-full-soc）。
# ⚠️ `compile_fail/` **不进 CMake**（负例由 scripts/verify_stream_ic_compile_guards.sh 驱动 ·
#   不进 ctest ⇒ CTEST_TOTAL 只数本文件的判据 target）。

# ── Catch2 判据：StreamFullIc 在途复位 + B 代际（A5/I3）──
add_executable(test_stream_ic_reset tests/test_stream_ic_reset.cpp)
target_sources(test_stream_ic_reset PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_stream_ic_reset PRIVATE cpphdl)
target_include_directories(test_stream_ic_reset PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_stream_ic_reset PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_stream_ic_reset COMMAND test_stream_ic_reset)
set_tests_properties(test_stream_ic_reset PROPERTIES LABELS "base" TIMEOUT 300)

# ── Catch2 判据：**golden differential**（A2 · stream vs legacy 逐值 + I6 监视）──
add_executable(test_stream_full_diff tests/test_stream_full_diff.cpp)
target_sources(test_stream_full_diff PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_stream_full_diff PRIVATE cpphdl)
target_include_directories(test_stream_full_diff PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full-soc/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full-soc/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_stream_full_diff PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_stream_full_diff COMMAND test_stream_full_diff)
set_tests_properties(test_stream_full_diff PROPERTIES LABELS "base" TIMEOUT 600)

# ── Catch2 判据：**未映射 DECERR 穿透 wrapper**（A3 · D1-D4 + M2 锚）──
add_executable(test_stream_full_decerr tests/test_stream_full_decerr.cpp)
target_sources(test_stream_full_decerr PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_stream_full_decerr PRIVATE cpphdl)
target_include_directories(test_stream_full_decerr PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_stream_full_decerr PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_stream_full_decerr COMMAND test_stream_full_decerr)
set_tests_properties(test_stream_full_decerr PROPERTIES LABELS "base" TIMEOUT 300)

# ── 产品级可执行（四模式：默认验证 / --emit-rtl 扁平 / --hierarchical / fail-closed）──
add_executable(tb_stream_full_soc tb_stream_full_soc.cpp)
target_link_libraries(tb_stream_full_soc PRIVATE cpphdl)
target_include_directories(tb_stream_full_soc PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full-soc/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full-soc/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
)
set_target_properties(tb_stream_full_soc PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

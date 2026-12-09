# examples/stream-riscv-mini/CMakeLists.txt
#
# stream-bus 产品线的 mini 线 stream 变体（ADR-088 D2 · change stream-interface-hw-and-soc-2026-12 b6）
# ⚠️ 归线 = riscv-mini 线 members（`.rddf-line.yaml`）⇒ ctest target 计 riscv-mini 桶。
# ⚠️ target 名与测试源同行（verify_example_test_wiring MAP 纪律）。

add_executable(test_stream_riscv_mini tests/test_stream_riscv_mini.cpp)
target_sources(test_stream_riscv_mini PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_stream_riscv_mini PRIVATE cpphdl)
target_include_directories(test_stream_riscv_mini PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-mini/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_stream_riscv_mini PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_stream_riscv_mini COMMAND test_stream_riscv_mini)
set_tests_properties(test_stream_riscv_mini PROPERTIES LABELS "base" TIMEOUT 600
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

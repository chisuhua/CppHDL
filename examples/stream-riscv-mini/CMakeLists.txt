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

# ── b6.5-①：激励驱动（产物面发射入口 = TB 自身 · A9=V9）──
# ⚠️ 目标名 = 源文件同名（verify_example_test_wiring MAP 纪律）。
# ⚠️ 发射产物顶层层级 = **IP 级**（本变体是核的 drop-in 变体 ⇒ 顶层就是核本身），
#    ⇒ 与 legacy riscv-mini 的 **SoC 级** 发射器（examples/riscv-soc/tb_riscv_soc）不同层。
add_executable(tb_stream_riscv_mini tb_stream_riscv_mini.cpp)
target_link_libraries(tb_stream_riscv_mini PRIVATE cpphdl)
target_include_directories(tb_stream_riscv_mini PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-mini/src
    ${PROJECT_SOURCE_DIR}/tests
)
set_target_properties(tb_stream_riscv_mini PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

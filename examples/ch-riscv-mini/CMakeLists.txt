# examples/ch-riscv-mini/CMakeLists.txt
#
# ch-riscv-mini 示例（ADR-096 D3 / D6 / D7 R1）
#
# ⚠️ **只一个 target**：`tb_ch_riscv_mini`（激励驱动 + 发射入口）。
#    设计定义在 `ch_riscv_mini_top.h`（**无 main**）⇒ ⇒ 根 `tests/**`
#    **不得** include 本目录（护栏 `verify_no_duplicate_rv32i_headers.sh` C3）
#    ⇒ ⇒ 根测试自带头（`tests/ch_cpu_tb.h` 的 `ChCpuTbTop`）。
#
# ⚠️ **不进 CTest**：示例级 TB 由 `scripts/run_all_ported_tests.sh` 跑
#    （运行护栏）⇒ ⇒ `CTEST_TOTAL` 不变。
add_executable(tb_ch_riscv_mini tb_ch_riscv_mini.cpp)
target_link_libraries(tb_ch_riscv_mini PRIVATE cpphdl)
target_include_directories(tb_ch_riscv_mini PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/include
)
set_target_properties(tb_ch_riscv_mini PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(tb_ch_riscv_mini PRIVATE CPPHDL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
install(TARGETS tb_ch_riscv_mini RUNTIME DESTINATION bin/examples/ch-riscv-mini)

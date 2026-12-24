# examples/ch-riscv-mini-soc/CMakeLists.txt
#
# mini 档 ch-riscv SoC 产品级可执行（change `ch-riscv-mini-soc-2026-12`）。
# ⚠️ 设计定义在 `ch_riscv_mini_soc_top.h`（无 main）⇒ 本 target 只是 TB + emit 入口。
add_executable(tb_ch_riscv_mini_soc tb_ch_riscv_mini_soc.cpp)
target_link_libraries(tb_ch_riscv_mini_soc PRIVATE cpphdl)
target_include_directories(tb_ch_riscv_mini_soc PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../ch-riscv-soc-common
    ${PROJECT_SOURCE_DIR}/include
)
set_target_properties(tb_ch_riscv_mini_soc PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(tb_ch_riscv_mini_soc PRIVATE CPPHDL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
install(TARGETS tb_ch_riscv_mini_soc RUNTIME DESTINATION bin/examples/ch-riscv-mini-soc)

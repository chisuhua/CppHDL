# examples/ch-riscv-soc-common/CMakeLists.txt
#
# 共享 SoC core / 协议薄 wrapper 组件判据（change `ch-riscv-mini-soc-2026-12`）。
# ⚠️ target 名与测试源 MUST 同行（护栏 `verify_example_test_wiring.sh` MAP 解析）。
add_executable(test_ch_riscv_soc_protocols tests/test_ch_riscv_soc_protocols.cpp)
target_sources(test_ch_riscv_soc_protocols PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_ch_riscv_soc_protocols PRIVATE cpphdl)
target_include_directories(test_ch_riscv_soc_protocols PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_ch_riscv_soc_protocols PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ch_riscv_soc_protocols COMMAND test_ch_riscv_soc_protocols)
# 双后端 parity（interpreter + verilator）⇒ `verilator_e2e` 标签 + 资源锁 +
# verilator 安装目录的 PATH 注入（与 `examples/riscv-full-soc/tests/test_full_soc_dual_parity` 同款）。
if(CPPHDL_VERILATOR_WRAPPER)
    get_filename_component(_soc_common_vl_bin_dir "${CPPHDL_VERILATOR_WRAPPER}" DIRECTORY)
    set(_soc_common_vl_path_env "PATH=$ENV{PATH}:${_soc_common_vl_bin_dir}")
else()
    set(_soc_common_vl_path_env "")
endif()
set_tests_properties(test_ch_riscv_soc_protocols PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_soc_common_vl_path_env}"
    TIMEOUT 600
)

# ch-verif 端到端业务场景（ADR-104 · V7 · Task 13）：s1 MMIO 寄存器 + s0 RAM
add_executable(test_ch_verif_soc_scenario tests/test_ch_verif_soc_scenario.cpp)
target_sources(test_ch_verif_soc_scenario PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_ch_verif_soc_scenario PRIVATE cpphdl)
target_include_directories(test_ch_verif_soc_scenario PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_ch_verif_soc_scenario PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ch_verif_soc_scenario COMMAND test_ch_verif_soc_scenario)
set_tests_properties(test_ch_verif_soc_scenario PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_soc_common_vl_path_env}"
    TIMEOUT 600
)

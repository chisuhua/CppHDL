# examples/ch-cache/CMakeLists.txt
#
# ch-cache 器件级完整业务场景（**独立 change** `ch-verif-dev-cache-scenarios-2026-12` ·
# **与 ADR-105 解耦** —— 不依赖流族新能力 ⇒ 不计入 ADR-105 表 B 求和）：
# 预装载图案驱动的 D-cache 场景（冷 miss / 温命中 / 写穿合并 / 窗口外旁路 · 双后端）。
#
# ⚠️ target 名与测试源 MUST 同行（护栏 `verify_example_test_wiring.sh` MAP 解析）。
add_executable(test_ch_verif_cache_scenario tests/test_ch_verif_cache_scenario.cpp)
target_sources(test_ch_verif_cache_scenario PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_ch_verif_cache_scenario PRIVATE cpphdl)
target_include_directories(test_ch_verif_cache_scenario PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_ch_verif_cache_scenario PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ch_verif_cache_scenario COMMAND test_ch_verif_cache_scenario)
# 双后端 parity（interpreter + verilator）⇒ `verilator_e2e` 标签 + 资源锁 +
# verilator 安装目录的 PATH 注入（与 `examples/ch-riscv-soc-common` 同款）。
if(CPPHDL_VERILATOR_WRAPPER)
    get_filename_component(_ch_cache_vl_bin_dir "${CPPHDL_VERILATOR_WRAPPER}" DIRECTORY)
    set(_ch_cache_vl_path_env "PATH=$ENV{PATH}:${_ch_cache_vl_bin_dir}")
else()
    set(_ch_cache_vl_path_env "")
endif()
set_tests_properties(test_ch_verif_cache_scenario PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_ch_cache_vl_path_env}"
    TIMEOUT 600
)

# examples/ch-dev/CMakeLists.txt
#
# ch-dev 器件级完整业务场景（**独立 change** `ch-verif-dev-cache-scenarios-2026-12` ·
# **与 ADR-105 解耦** —— 不依赖流族新能力 ⇒ 不计入 ADR-105 表 B 求和）：
# 器件真值表驱动的 RAM / 寄存器块场景（激励与期望同源表 · 手推期望 · 双后端）。
#
# ⚠️ target 名与测试源 MUST 同行（护栏 `verify_example_test_wiring.sh` MAP 解析）。
add_executable(test_ch_verif_dev_scenario tests/test_ch_verif_dev_scenario.cpp)
target_sources(test_ch_verif_dev_scenario PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_ch_verif_dev_scenario PRIVATE cpphdl)
target_include_directories(test_ch_verif_dev_scenario PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_ch_verif_dev_scenario PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ch_verif_dev_scenario COMMAND test_ch_verif_dev_scenario)
# 双后端 parity（interpreter + verilator）⇒ `verilator_e2e` 标签 + 资源锁 +
# verilator 安装目录的 PATH 注入（与 `examples/ch-riscv-soc-common` 同款）。
if(CPPHDL_VERILATOR_WRAPPER)
    get_filename_component(_ch_dev_vl_bin_dir "${CPPHDL_VERILATOR_WRAPPER}" DIRECTORY)
    set(_ch_dev_vl_path_env "PATH=$ENV{PATH}:${_ch_dev_vl_bin_dir}")
else()
    set(_ch_dev_vl_path_env "")
endif()
set_tests_properties(test_ch_verif_dev_scenario PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_ch_dev_vl_path_env}"
    TIMEOUT 600
)

# V9 装配级链路 · AXI 腿（ADR-106 dated addendum 2027-01-01 · V9 两腿载体分离）：
# `Axi4LiteAdapter` ingress 链路必然 include `interconnect/proto/**` ⇒ 落 examples 侧
# （不入 ADR-099 D7 ⑥ 护栏 `verify_ch_dev_no_forbidden_dep.sh` 的扫描面）；target 名
# 不含连续子串 `ch_dev`（C3 按 `.d` 文件名子串匹配）。
add_executable(test_periph_assembly_axi tests/test_periph_assembly_axi.cpp)
target_sources(test_periph_assembly_axi PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_periph_assembly_axi PRIVATE cpphdl)
target_include_directories(test_periph_assembly_axi PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_periph_assembly_axi PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_periph_assembly_axi COMMAND test_periph_assembly_axi)
set_tests_properties(test_periph_assembly_axi PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_ch_dev_vl_path_env}"
    TIMEOUT 600
)

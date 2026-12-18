# examples/interconnect/CMakeLists.txt
#
# 通用互连层真实协议示例集（ADR-095）：`<proto>_example_top.h`（设计定义 · 无 main）+
# `tb_<proto>_example.cpp`（激励驱动 · 含 main · `--emit-rtl` 复用 rtl_emit/cli.h）。
# 每个 tb 进 `CH_TRACKED_EXAMPLE_TARGETS`（被 all-examples 构建 + run_all_ported_tests.sh 运行）；
# 落选登记 = `.rddf/checks/examples-rtl-sim-exclusions.tsv`（非 RTL 产品单元）。

function(interconnect_example_target TARGET PROTO)
    add_executable(${TARGET} ${PROTO}/tb_${PROTO}_example.cpp)
    target_link_libraries(${TARGET} PRIVATE cpphdl)
    target_include_directories(${TARGET} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/${PROTO}
        ${PROJECT_SOURCE_DIR}/include)
    set_target_properties(${TARGET} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
    install(TARGETS ${TARGET} RUNTIME DESTINATION bin/examples/interconnect)
endfunction()

interconnect_example_target(tb_ic_axi4_full_example axi4_full)
interconnect_example_target(tb_ic_axi4_lite_example axi4_lite)
interconnect_example_target(tb_ic_apb_example apb)
interconnect_example_target(tb_ic_wishbone_classic_example wishbone_classic)
interconnect_example_target(tb_ic_wishbone_pipelined_example wishbone_pipelined)
interconnect_example_target(tb_ic_ahb_lite_example ahb_lite)
interconnect_example_target(tb_ic_avalon_mm_example avalon_mm)
interconnect_example_target(tb_ic_tilelink_ul_example tilelink_ul)
interconnect_example_target(tb_ic_tilelink_uh_example tilelink_uh)
interconnect_example_target(tb_ic_axi4_stream_example axi4_stream)
interconnect_example_target(tb_ic_tilelink_c_example tilelink_c)
interconnect_example_target(tb_ic_chi_example chi)

# examples/riscv-full-soc/CMakeLists.txt
#
# full 产品线的 SoC 级产品单元（ADR-077 D1 两级顶层 · ADR-078 ·
# change `rv32i-full-product-line-2026-11` S4c-0 → `rv32i-full-soc-assembly-2026-12` C5 批）
#
# ⚠️ **S4c-0 的「空壳」已结束**（C3 批接真核 · C5 批补产物面）⇒ ⇒ 本目录两个 target：
#    · `tb_riscv_full_soc`     —— 产品级可执行（有 main · **进运行护栏的跟踪集合**）
#      · **C5 批起兼作 RTL 发射入口**（`--emit-rtl` 扁平 / `--emit-rtl --hierarchical` 层次化）
#      ⇒ ⇒ 登记在 `.rddf/checks/examples-rtl-sim-targets.tsv`
#      （`kind=target` + `kind=hier` 两行）⇒ ⇒ **已从**
#      `.rddf/checks/examples-rtl-sim-exclusions.tsv` 的**落选登记**里移出
#    · `test_rv32i_full_soc`   —— Catch2 判据（**进 CTest** · `LABELS "base"`）
#
# ⚠️ **为什么当初空壳也要有 target**：新线 MUST **立即进入**全部清单与护栏的扫描面
#    ⇒ ⇒ 「漏登记」当场红（而不是静默不覆盖）⇒ ⇒ 空壳就是那把探针。

# ── 产品级可执行（有 main）──
add_executable(tb_riscv_full_soc tb_riscv_full_soc.cpp)
target_link_libraries(tb_riscv_full_soc PRIVATE cpphdl)
# ⚠️ 核复合体住 `examples/riscv-full/src/`（ADR-078 D14 的 fork 落点）
#    ⇒ 本目录以**局部** include 注入该路径（不是全局 `-I` ⇒ 不影响根 tests 的 C2 判据）。
#    ⚠️ SoC 级观测基建 `SocTraceCounter` 住 `examples/riscv-soc/src/`（通用件 · 跨线复用）
#       ⇒ 同样以**局部** include 注入（顶层头用相对路径，这里给测试/TB 兜底）。
target_include_directories(tb_riscv_full_soc PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
)
set_target_properties(tb_riscv_full_soc PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

# ── Catch2 判据（进 CTest）──
# ⚠️ **target 名与测试源 MUST 同行**（护栏 `verify_example_test_wiring.sh` 的 MAP 解析
#    逐行取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）⇒ ⇒
#    若把 `catch_amalgamated.cpp` 写在同一行 ⇒ ⇒ 关联会落到它身上 ⇒ ⇒
#    测试源变成「未被任何已覆盖的 target 编译」⇒ ⇒ 护栏报红。
#    ⇒ ⇒ 故拆成两行：**测试源独占第一行**（唯一的 `.cpp`）· amalgamated 走 `target_sources`。
add_executable(test_rv32i_full_soc tests/test_rv32i_full_soc.cpp)
target_sources(test_rv32i_full_soc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_rv32i_full_soc PRIVATE cpphdl)
target_include_directories(test_rv32i_full_soc PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_rv32i_full_soc PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_rv32i_full_soc COMMAND test_rv32i_full_soc)
set_tests_properties(test_rv32i_full_soc PROPERTIES LABELS "base" TIMEOUT 300)

# ── Catch2 判据：**DMA boot 端到端**（change `rv32i-full-dma-boot-2026-12` · C6 批）──
# ⚠️ 与上面同一条纪律：**target 名与测试源同行**（`verify_example_test_wiring.sh` 的 MAP
#    解析逐行取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）。
add_executable(test_dma_boot tests/test_dma_boot.cpp)
target_sources(test_dma_boot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_dma_boot PRIVATE cpphdl)
target_include_directories(test_dma_boot PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_dma_boot PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_dma_boot COMMAND test_dma_boot)
set_tests_properties(test_dma_boot PROPERTIES LABELS "base" TIMEOUT 300)

# ── Catch2 判据：**full 互连的窗口路由 + DECERR + 读后写序**（change
#    `rv32i-full-interconnect-2026-12` · a2 判据批）──
# ⚠️ 与上面同一条纪律：**target 名与测试源同行**（`verify_example_test_wiring.sh` 的
#    MAP 解析逐行取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）。
add_executable(test_full_interconnect tests/test_full_interconnect.cpp)
target_sources(test_full_interconnect PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_full_interconnect PRIVATE cpphdl)
target_include_directories(test_full_interconnect PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_full_interconnect PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_full_interconnect COMMAND test_full_interconnect)
set_tests_properties(test_full_interconnect PROPERTIES LABELS "base" TIMEOUT 300)

# ── Catch2 判据：**根端口面的产物级路由判据**（hand-crafted dual · change
#    `rv32i-full-interconnect-parity-2026-12` · p2 批）──
# ⚠️ 与上面同一条纪律：**target 名与测试源同行**（`verify_example_test_wiring.sh`
#    的 MAP 解析逐行取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）。
add_executable(test_full_soc_dual_parity tests/test_full_soc_dual_parity.cpp)
target_sources(test_full_soc_dual_parity PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_full_soc_dual_parity PRIVATE cpphdl)
target_include_directories(test_full_soc_dual_parity PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_full_soc_dual_parity PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_full_soc_dual_parity COMMAND test_full_soc_dual_parity)
# 本测试跑 verilator 后端 ⇒ `verilator_e2e` 标签 + `verilator_backend` 资源锁 +
# verilator 安装目录的 PATH 注入（与 `examples/riscv-mini` 的 dual parity 同款）。
if(CPPHDL_VERILATOR_WRAPPER)
    get_filename_component(_full_soc_vl_bin_dir "${CPPHDL_VERILATOR_WRAPPER}" DIRECTORY)
    set(_full_soc_vl_path_env "PATH=$ENV{PATH}:${_full_soc_vl_bin_dir}")
else()
    set(_full_soc_vl_path_env "")
endif()
set_tests_properties(test_full_soc_dual_parity PROPERTIES
    LABELS "base;verilator_e2e"
    RESOURCE_LOCK "verilator_backend"
    ENVIRONMENT "${_full_soc_vl_path_env}"
    TIMEOUT 900
)

# ── Catch2 判据：**SoC 级 L2 的组件级判据**（change `rv32i-full-l2-dram-2026-12`
#    · **b2/b3** 批 · T3.2）──
# ⚠️ 与上面同一条纪律：**target 名与测试源同行**（`verify_example_test_wiring.sh` 的 MAP
#    解析逐行取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）。
add_executable(test_full_soc_l2 tests/test_full_soc_l2.cpp)
target_sources(test_full_soc_l2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_full_soc_l2 PRIVATE cpphdl)
target_include_directories(test_full_soc_l2 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-full/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-soc/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_full_soc_l2 PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_full_soc_l2 COMMAND test_full_soc_l2)
set_tests_properties(test_full_soc_l2 PROPERTIES LABELS "base" TIMEOUT 300)

# ADR-085 D4：预算按构建配置定值（登记表 = .rddf/checks/runtime-budget-registry.tsv）。
ch_apply_test_budget(test_dma_boot)
ch_apply_test_budget(test_full_soc_dual_parity)

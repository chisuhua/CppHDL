# examples/riscv-full/CMakeLists.txt
#
# **full 产品线**的 IP 级目录（ADR-078 · change `rv32i-full-soc-assembly-2026-12` · C2 批）
#
# ⚠️ **本目录的产品级可执行在 C3 批落地**（SoC 级顶层接线）⇒ ⇒ 本目录当前有
#    **三个 Catch2 判据 target**（核装配 smoke / 两线取指分叉 / 核级 MMIO）+ 产品 TB `tb_rv32i_full_core`。
#
# ⚠️ **为什么 smoke 住在 examples/**（而不是根 `tests/`）：
#   根 `tests/CMakeLists.txt` **MUST NOT** 出现指向 `examples/**` 的 `-I`
#   （护栏 `verify_no_duplicate_rv32i_headers.sh` 的 C2 · ADR-046 D3 反向耦合）
#   ⇒ ⇒ 核顶层（example-only 头）**只能**被 examples 侧的 TU 消费。

# ── Catch2 判据（进 CTest）──
# ⚠️ **target 名与测试源 MUST 同行**（护栏 `verify_example_test_wiring.sh` 的 MAP 解析
#    取「`fn(` 的首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）
#    ⇒ ⇒ 测试源独占第一行（唯一的 `.cpp`）· amalgamated 走 `target_sources`。
add_executable(test_rv32i_full_core tests/test_rv32i_full_core.cpp)
target_sources(test_rv32i_full_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_rv32i_full_core PRIVATE cpphdl)
target_include_directories(test_rv32i_full_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_rv32i_full_core PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_rv32i_full_core COMMAND test_rv32i_full_core)
set_tests_properties(test_rv32i_full_core PROPERTIES LABELS "base" TIMEOUT 300)

# ── 两线取指**行为分叉**的可观测性（improvement 的 AC-S4c1b-10 · ADR-078 R3）──
# ⚠️ **为什么跨线引用 mini 的核顶层**：本用例要**对比**两条线的取指时序 ⇒ ⇒ 必须
#   同时看到两个核顶层 ⇒ ⇒ mini 的用**相对路径**引入（测试源内）⇒ ⇒ CMake 侧
#   额外注入 mini 的 `src/`（仅为满足它的 `#include "axil_mmio_master.h"`）。
#   ⇒ ⇒ **只影响本 target**（局部 include）⇒ ⇒ 不建立全局 `-I` 耦合。
# ⚠️ **不是双后端用例**：本判据是**设计级**的结构性质（I-L1 miss vs TCM 直连）⇒ ⇒
#   解释器路径即可 ⇒ ⇒ 双后端 parity 锚点**不变**。
add_executable(test_full_line_fetch_divergence tests/test_full_line_fetch_divergence.cpp)
target_sources(test_full_line_fetch_divergence PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_full_line_fetch_divergence PRIVATE cpphdl)
target_include_directories(test_full_line_fetch_divergence PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../riscv-mini/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_full_line_fetch_divergence PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_full_line_fetch_divergence COMMAND test_full_line_fetch_divergence)
set_tests_properties(test_full_line_fetch_divergence PROPERTIES LABELS "base" TIMEOUT 300)

# ── 核的 **MMIO 通道**（C4 批 · change `rv32i-full-dma-boot-2026-12` · AC4）──
# 判：核级 AXI4-Lite 主口真的工作 + 读数据回路 + pre-cache 旁路（MMIO 不进 D-L1）
add_executable(test_full_mmio tests/test_full_mmio.cpp)
target_sources(test_full_mmio PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_full_mmio PRIVATE cpphdl)
target_include_directories(test_full_mmio PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_full_mmio PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_full_mmio COMMAND test_full_mmio)
set_tests_properties(test_full_mmio PROPERTIES LABELS "base" TIMEOUT 300)
# Debug 实测 172.7 s（CI run 47293835928 attempt 2）⇒ 300 s 预算只剩 42% 余量 ⇒ 慢机翻车
# （run 47311840577 实测 2.15x 慢 ⇒ Timeout）。登记行见 runtime-budget-registry.tsv。
ch_apply_test_budget(test_full_mmio)

# ── 产品级可执行（IP 级 RTL 发射入口 · 有 main）──
#    · 默认 = 验证模式（解释器路径 · 7 条手推判据）
#    · `--emit-rtl` / `--emit-rtl --hierarchical` = 扁平 / 层次化 RTL 产物
#    ⇒ ⇒ 登记在 `.rddf/checks/examples-rtl-sim-targets.tsv`（`kind=target` + `kind=hier` 两行）
add_executable(tb_rv32i_full_core tb_rv32i_full_core.cpp)
target_link_libraries(tb_rv32i_full_core PRIVATE cpphdl)
target_include_directories(tb_rv32i_full_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
)
set_target_properties(tb_rv32i_full_core PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

# ADR-085 D4：预算按构建配置定值（登记表 = .rddf/checks/runtime-budget-registry.tsv）。
ch_apply_test_budget(test_full_line_fetch_divergence)

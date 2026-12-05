# CMakeLists.txt (根目录)
cmake_minimum_required(VERSION 3.14)
project(CppHDL LANGUAGES C CXX VERSION 1.0.0)

# 设置C++标准
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 日志配置选项
option(ENABLE_DEBUG_LOGGING "Enable debug level logging" OFF)
option(ENABLE_VERBOSE_LOGGING "Enable verbose logging with source locations" OFF)
option(CH_JIT_ENABLE "Enable LLVM ORC JIT compilation (default OFF)" ON)

# ChipForge 集成门控:让父项目可以选择性关闭 CppHDL 子树 (tests + examples) 的
# ctest 注册,以避免污染 ChipForge 自身的测试列表 (默认 ON,保持 CppHDL 独立
# build 时的原有行为)。ChipForge 父项目 CMakeLists.txt 中通过
# `set(CHIPFORGE_CPPHDL_BUILD_TESTS OFF FORCE)` 显式关闭。
# 注意:这些开关只影响 add_subdirectory 范围,不影响 cpphdl 库本身的构建。
option(CPPHDL_BUILD_TESTS    "Build CppHDL tests subtree (default ON for upstream compatibility)"    ON)
option(CPPHDL_BUILD_EXAMPLES "Build CppHDL examples subtree (default ON for upstream compatibility)" ON)

# 设置编译定义
if(ENABLE_DEBUG_LOGGING)
    add_compile_definitions(CH_DEBUG=1)
    message(STATUS "Debug logging enabled")
endif()

if(ENABLE_VERBOSE_LOGGING)
    add_compile_definitions(CH_LOG_VERBOSE=1)
    message(STATUS "Verbose logging with source locations enabled")
else()
    add_compile_definitions(CH_LOG_VERBOSE=0)
    message(STATUS "Simple logging enabled")
endif()

# 编译器特定选项
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    # 强制 ch_op enum switch 完整性（让 jit_compiler.cpp 中的
    # "#pragma GCC diagnostic error \"-Wswitch-enum\"" 真正生效）
    add_compile_options(-Wswitch-enum)
    # 针对格式化安全警告
    add_compile_options(-Wno-format-security)
    # 禁用一些不必要的警告
    add_compile_options(-Wno-deprecated-copy)
    add_compile_options(-Wno-unused-parameter)
    add_compile_options(-Wno-unused-variable)
    
    # 位移溢出警告（预防 UB）
    # -Wshift-overflow=2: 警告有符号和无符号位移溢出
    add_compile_options(-Wshift-overflow=2)
endif()

find_program(CCACHE_FOUND ccache)
if(CCACHE_FOUND)
    set(CMAKE_C_COMPILER_LAUNCHER "ccache")
    set(CMAKE_CXX_COMPILER_LAUNCHER "ccache")
endif()

# AddressSanitizer 选项
option(ENABLE_ASAN "Enable AddressSanitizer for memory leak detection" OFF)
if(ENABLE_ASAN)
    message(STATUS "AddressSanitizer enabled")
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

# JIT 编译选项 (default OFF)
if(CH_JIT_ENABLE)
    message(STATUS "JIT compilation enabled (LLVM ORC)")
    # 尝试查找 LLVM
    find_package(LLVM REQUIRED)
    if(LLVM_FOUND)
        message(STATUS "LLVM version: ${LLVM_VERSION}")
        add_compile_definitions(CH_JIT_ENABLED=1)
        # 添加 LLVM include 目录
        include_directories(${LLVM_INCLUDE_DIRS})
        # 添加 LLVM library 目录到 link search path.
        # On Linux this is /usr/lib/llvm-<ver>/lib which the linker finds
        # by default, but on macOS Homebrew installs LLVM at
        # /opt/homebrew/opt/llvm@<ver>/lib which is NOT in the default
        # linker search path. Without this, sample/test executables that
        # transitively link LLVM-18 (via cpphdl) fail at link time with
        # "ld: library 'LLVM-18' not found" on macos-14 CI.
        if(LLVM_LIBRARY_DIRS)
            link_directories(${LLVM_LIBRARY_DIRS})
        endif()
        # On macOS, LLVM-18 uses the libc++ ABI ([abi:ue170006] in
        # link errors) but linking against LLVM-18 does NOT propagate the
        # libc++ link itself. Every target that ends up calling
        # std::length_error / std::runtime_error / std::bad_function_call
        # (cpphdl + every sample/example/test executable) then fails at
        # link with "Undefined symbols" for those types. On Linux the
        # system libstdc++ is found automatically, so this is macOS-only.
        if(APPLE)
            link_libraries("-lc++")
        endif()
        # 使用检测到的 LLVM 主版本链接 (避免硬编码版本号)
        set(LLVM_LIBS "LLVM-${LLVM_VERSION_MAJOR}")
    else()
        message(FATAL_ERROR "CH_JIT_ENABLE=ON but LLVM not found. Install LLVM or set CH_JIT_ENABLE=OFF.")
    endif()
endif()

# 优化构建类型
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release")
endif()

# ---------------------------------------------------------------------------
# ADR-085 D4：ctest 的 `TIMEOUT` 属性 MUST 按**构建配置**分别定值，且每个
# 调整 MUST 登记在**脚本可读**的载体里（`runtime-budget-registry.tsv`）。
#
# ⇒ 本段让**登记表成为唯一真相**：CMake 在 configure 期读取该 TSV，`ctest`
#   层的行按 `build_config` 匹配当前 `CMAKE_BUILD_TYPE`（或 `any`）后覆盖
#   对应 test 的 `TIMEOUT`。子目录只需在测试注册之后调用
#   `ch_apply_test_budget(<test>)`。
#
# ⚠️ 缺表 / 表不可读 ⇒ **不覆盖**（保持调用点的基线值），并由
#    `scripts/verify_runtime_budget_registry.sh` 的 fail-closed 检查判红——
#    本段**不是**判定点，只是数据通道（判红 MUST 在脚本层，见 ADR-085 D4/D5）。
# ---------------------------------------------------------------------------
set(CPPHDL_RUNTIME_BUDGET_REGISTRY
    "${CMAKE_CURRENT_SOURCE_DIR}/.rddf/checks/runtime-budget-registry.tsv")
if(EXISTS "${CPPHDL_RUNTIME_BUDGET_REGISTRY}")
    # 只取数据行（首列以字母数字开头）；表头/注释以 `#` 开头 ⇒ 被排除。
    file(STRINGS "${CPPHDL_RUNTIME_BUDGET_REGISTRY}" _cpphdl_rb_rows
         REGEX "^[A-Za-z0-9]")
else()
    set(_cpphdl_rb_rows "")
    message(WARNING
        "runtime-budget-registry.tsv missing ⇒ ctest TIMEOUT overrides disabled "
        "(ADR-085 D4; scripts/verify_runtime_budget_registry.sh enforces fail-closed)")
endif()
set_property(GLOBAL PROPERTY CPPHDL_RB_ROWS "${_cpphdl_rb_rows}")

function(ch_apply_test_budget TEST_NAME)
    get_property(_rows GLOBAL PROPERTY CPPHDL_RB_ROWS)
    foreach(_row IN LISTS _rows)
        string(REPLACE "\t" ";" _cols "${_row}")
        list(LENGTH _cols _n)
        if(_n LESS 6)
            continue()
        endif()
        list(GET _cols 0 _key)
        list(GET _cols 1 _layer)
        list(GET _cols 2 _cfg)
        list(GET _cols 5 _budget)
        if(_layer STREQUAL "ctest" AND _key STREQUAL "${TEST_NAME}"
           AND (_cfg STREQUAL "${CMAKE_BUILD_TYPE}" OR _cfg STREQUAL "any"))
            set_tests_properties(${TEST_NAME} PROPERTIES TIMEOUT "${_budget}")
            message(STATUS
                "ch_apply_test_budget: ${TEST_NAME} TIMEOUT=${_budget} (config=${_cfg})")
        endif()
    endforeach()
endfunction()

# 根据构建类型设置优化选项
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O2 -DNDEBUG")

# 包含目录（使用相对路径）
set(CH_INCLUDE_DIRS 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ast
    ${CMAKE_CURRENT_SOURCE_DIR}/include/abstract
    ${CMAKE_CURRENT_SOURCE_DIR}/include/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/external/inipp
)

# 创建接口库用于包含目录
add_library(ch_includes INTERFACE)
target_include_directories(ch_includes INTERFACE 
    $<BUILD_INTERFACE:${CH_INCLUDE_DIRS}>
    $<INSTALL_INTERFACE:include>
)

# 创建 bitvector 接口库
add_library(bitvector INTERFACE)
target_include_directories(bitvector INTERFACE 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(bitvector INTERFACE ch_includes)

# 收集源文件（显式列表，避免 GLOB_RECURSE 反模式）
set(CORE_SOURCES
    src/core/context.cpp
    src/core/lnodeimpl.cpp
)

set(AST_SOURCES
    src/ast/ast_nodes.cpp
    src/ast/clockimpl.cpp
    src/ast/instr_clock.cpp
    src/ast/instr_io.cpp
    src/ast/instr_mem.cpp
    src/ast/instr_proxy.cpp
    src/ast/instr_reg.cpp
    src/ast/mem_port_impl.cpp
    src/ast/memimpl.cpp
    src/ast/muximpl.cpp
    src/ast/resetimpl.cpp
)

set(CH_SOURCES
    ${CORE_SOURCES}
    ${AST_SOURCES}
    src/component.cpp
    src/hierarchy_analysis.cpp
    src/hierarchy_equivalence.cpp
    src/hierarchy_verilog.cpp
    src/simulator.cpp
    src/simulator_trace.cpp
    src/simulator_init.cpp
    src/codegen_verilog.cpp
    src/rtl_emit/manifest.cpp
    src/rtl_emit/tb_stub.cpp
    src/rtl_emit/cli.cpp
    src/rtl_emit/product_check.cpp
    src/rtl_emit/verif_scan.cpp
    src/rtl_emit/verif_run.cpp
    src/rtl_emit/verif_render.cpp
    src/codegen_dag.cpp
    src/utils/types.cpp
    src/lnode/bool.cpp
    src/jit/jit_compiler.cpp
    src/jit/jit_ir_gen_lnode_io.cpp
    src/jit/jit_ir_gen_lnode_state.cpp
    src/jit/jit_ir_gen_lnode_logic.cpp
    src/jit/jit_ir_gen_lnode_meta.cpp
    src/jit/jit_llvm_mem.cpp
    src/jit/jit_llvm_const.cpp
    src/jit/jit_llvm_arith.cpp
    src/jit/jit_llvm_bit.cpp
    src/jit/jit_llvm_compare.cpp
    src/jit/jit_llvm_control.cpp
    src/jit/jit_finalize.cpp
    src/core/interpreter_backend.cpp
    src/core/verilator_backend.cpp
)

# 创建主库
add_library(cpphdl ${CH_SOURCES})

# 设置库属性
set_target_properties(cpphdl PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# 链接依赖
target_link_libraries(cpphdl 
    PUBLIC bitvector
    PRIVATE ${LLVM_LIBS}
)

# 设置包含目录
target_include_directories(cpphdl 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# ─── ChipForge 集成支持:install 规则 (vendored 副本本地增强) ───
# CppHDL 上游根 CMakeLists.txt 默认不提供 install,导致 ChipForge 父项目
# 无法用 find_package()/find_path() 消费已构建的 cpphdl 库。本地 vendored
# 副本补 install(DIRECTORY include/) + install(TARGETS cpphdl) 以支持
# ExternalProject_Add 隔离构建(详见 ChipForge/CMakeLists.txt)。
#
# 注意:
#   - 这是本地 vendored 副本的修改,不会同步到上游 chisuhua/CppHDL
#   - 仅当 CPPHDL_BUILD_TESTS=ON 时,tests 子目录也会被 add — 但 tests
#     不在 install 范围内,不影响 ChipForge 消费
#   - bitvector 是 INTERFACE 库,作为 cpphdl 的 PUBLIC 依赖 install 会
#     把它装走(无文件但有配置),无副作用
install(DIRECTORY include/ DESTINATION include/cpp-hdl
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "*.tpp"   # 模板实现文件 (如 lnode/context.tpp)
        PATTERN "*.inc"   # 可能存在的 include 片段
)
# inipp 是 CppHDL 头文件依赖(inipp/inipp.h),通过 simulator.h 等被间接引用
# 源: external/inipp/inipp/inipp.h
# install 目标: include/cpp-hdl/ (让 include path = cpp-hdl/ 时能解析 inipp/inipp.h)
# Cmake install DIRECTORY 保留源子目录结构,所以:
#   源 external/inipp/inipp/inipp.h → cpp-hdl/inipp/inipp/inipp.h
install(DIRECTORY external/inipp/ DESTINATION include/cpp-hdl
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp"
)
install(TARGETS cpphdl bitvector ch_includes
    EXPORT cpphdlTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include/cpp-hdl
)

# ⚠️ 2026-10-23（change `riscv-mini-test-triage-2026-10`）：`enable_testing()`
# MUST 在**任何**注册了 `add_test()` 的子目录被处理**之前**调用 —— CMake 只会为
# testing 已启用的目录生成 `CTestTestfile.cmake`。
# 此前 `enable_testing()` 在本文件第 324 行，而 `add_subdirectory(examples)` 在
# 第 257 行 ⇒ examples 子目录在 testing 启用**之前**被处理 ⇒ 其中的
# `add_test()` 是**空操作** ⇒ `build/examples/riscv-mini/CTestTestfile.cmake`
# 根本不会生成 ⇒ examples 内的测试 target「每次 CI 都编译、却从未被执行」。
# ⇒ 把 `enable_testing()` 提到所有子目录之前。
enable_testing()

# 添加示例子目录 (可由父项目通过 CPPHDL_BUILD_EXAMPLES=OFF 关闭)
if(CPPHDL_BUILD_EXAMPLES)
    # ⚠️ **必须早于 `add_subdirectory(examples)`**（2026-12-05 修）：
    #   example 侧的两条重量级测试（`test_rv32i_hier_rtl` / `test_rv32i_soc_dual_parity`）
    #   用 `CPPHDL_VERILATOR_WRAPPER` 构造 ctest 的 PATH 注入（`_soc_vl_path_env`）。
    #   这两处赋值原先在 examples **之后**（与 ExternalProject_Add 同块）⇒ 恒为空
    #   ⇒ 测试进程拿不到 `verilator` ⇒ `sh: 1: verilator: not found`（rc=127）
    #   ⇒ 只在真正 shell 调 verilator 的用例上炸（`hier_rtl` 的 lint 门）。
    #   暴露路径 = `nightly-verilator` 手动 dispatch（run `47470592581`）；
    #   该 job 此前数周卡在更早的阻塞项 ⇒ 缺陷一直未被看见。
    if(BUILD_VERILATOR)
        set(CPPHDL_VERILATOR_DIR     "${CMAKE_BINARY_DIR}/verilator-install" CACHE PATH "Verilator install directory")
        set(CPPHDL_VERILATOR_WRAPPER "${CPPHDL_VERILATOR_DIR}/bin/verilator"  CACHE PATH "Verilator Perl wrapper")
        set(CPPHDL_VERILATOR_BIN     "${CPPHDL_VERILATOR_DIR}/bin/verilator_bin" CACHE PATH "Verilator binary")
    else()
        set(CPPHDL_VERILATOR_DIR     "" CACHE PATH "Verilator install directory (empty when BUILD_VERILATOR=OFF)")
        set(CPPHDL_VERILATOR_WRAPPER "" CACHE PATH "Verilator Perl wrapper (empty when BUILD_VERILATOR=OFF)")
        set(CPPHDL_VERILATOR_BIN     "" CACHE PATH "Verilator binary (empty when BUILD_VERILATOR=OFF)")
    endif()

    add_subdirectory(samples)

    # examples/ 的聚合入口：子目录清单 + **被运行护栏跟踪**的 target 单一来源
    # （CH_TRACKED_EXAMPLE_TARGETS）+ 聚合 target `all-examples`。
    # ⚠️ 迁移前这里是 21 个 `add_subdirectory(examples/...)`；迁入
    # `examples/CMakeLists.txt` 后，二进制目录**完全一致**
    # （`build/examples/<相对路径>/`），因为 `add_subdirectory(examples)`
    # 的 binary dir 就是 `build/examples`。
    add_subdirectory(examples)

    # ⚠️ `tools/` 的二进制 **MUST NOT** 链 `examples/**`（C1 硬要求）
    #    ⇒ ⇒ `cpphdl-emit-rtl` 用自己的小设计 ⇒ ⇒ 工具不依赖 examples
    add_subdirectory(tools)
endif()

# ===========================================================================
# Verilator integration (perf-report-followup spec v4, commit 4f9eb16)
# ===========================================================================
option(BUILD_VERILATOR "Build Verilator from git submodule" ON)

if(BUILD_VERILATOR)
    # ⚠️⚠️ **Verilator 后端显式限制为 Linux**（2026-11-03 裁决，理由与备选方案见
    # `.rddf/improvements/stdlib-expected-missing-in-libcxx-2026-11.md` §7）：macOS /
    # Windows 上**显式排除**，在 configure 期给出**可行动**的报错，而不是让它在编译期
    # 以 `no template named 'expected'`（或更晚的 `dlopen` / `libVtop.so` 语义差异）
    # 的形式炸掉。
    #   ⇒ 判据是**平台**而不是「标准库能力」：后端还有 POSIX 假设
    #     （`dlopen` / `libVtop.so` / fork-exec），超出「有没有 std::expected」。
    #   ⇒ 想在这些平台上**编译库本身**（不含后端）⇒ 用 `-DBUILD_VERILATOR=OFF`
    #     （CI 的 macos-14 leg 就是这么跑的）。
    if(APPLE OR WIN32)
        message(FATAL_ERROR
            "BUILD_VERILATOR=ON is not supported on ${CMAKE_SYSTEM_NAME}.\n"
            "  The Verilator backend is explicitly Linux-only:\n"
            "    - it assumes POSIX dlopen()/libVtop.so semantics;\n"
            "    - its public header uses C++23 std::expected, which is not\n"
            "      available on every toolchain/stdlib combination.\n"
            "  Configure with -DBUILD_VERILATOR=OFF to build the library and all\n"
            "  non-Verilator tests on this platform.\n"
            "  See docs/developer_guide/verilator-integration.md §Supported platforms.")
    endif()

    # REQUIRED so the developer gets a clear error at configure time,
    # not a cryptic failure in the middle of Verilator's own build.
    # Upstream's CMakeLists.txt uses find_package(BISON/FLEX) WITHOUT
    # REQUIRED, so missing tools yield a silent empty BISON_EXECUTABLE
    # and the build dies late with '/bin/sh: -d: not found'.
    # Project-local names to avoid colliding with FindFLEX/FindBISON
    # module output variables (which would silently break if those
    # find_package calls are added later).
    find_program(VERILATOR_PERL perl REQUIRED)
    find_program(VERILATOR_FLEX flex REQUIRED)
    find_program(VERILATOR_BISON bison REQUIRED)

    # Submodule must be present and non-empty.
    set(_verilator_src "${CMAKE_SOURCE_DIR}/third_party/verilator")
    if(NOT EXISTS "${_verilator_src}/CMakeLists.txt")
        message(FATAL_ERROR
            "third_party/verilator is empty or missing. Run:\n"
            "  ./scripts/init-submodules.sh\n"
            "Or, to skip the Verilator build:\n"
            "  cmake -B build -DBUILD_VERILATOR=OFF")
    endif()

    # Build Verilator into the build tree (hermetic, no system pollution).
    # ExternalProject_Add is EXCLUDE_FROM_ALL by default — developers
    # must explicitly run 'cmake --build build --target verilator'.
    #
    # ⚠️ **PCH 选项必须由本仓注入**（`verilator-pch-toolchain-fix-2026-11`）：
    #   上游 **autoconf** 构建会探测并定义 `CFG_CXXFLAGS_PCH_I` / `CFG_GCH_IF_CLANG`
    #   （`third_party/verilator/configure.ac:704-712`），而 vendored verilator 走
    #   **CMake** 构建（`third_party/verilator/CMakeLists.txt:125` 的
    #   `configure_file(include/verilated.mk.in … @ONLY)`）⇒ ⇒ **没有变量源**
    #   ⇒ ⇒ 生成的 `verilated.mk` 里 `CFG_CXXFLAGS_PCH_I = `（**空**）
    #   ⇒ ⇒ `VK_PCH_I_FAST` 只剩裸文件名 ⇒ GCC 按未知扩展名当 **linker input**
    #   ⇒ ⇒ `g++: error: Vtb_xxx__pch.h.fast: linker input file not found`
    #   ⇒ ⇒ **任何「自动 output-split」的模型（> 20000 statements）C++ 构建必失败**
    #   （实测：rv32i_soc 3066 行 Verilog ⇒ 自动 split ⇒ 编译失败）。
    #   ⇒ ⇒ 这里**镜像上游 autoconf 的判定**：GCC 用 `-include`（GCC 自动找
    #   `<hdr>.gch`）；Clang 用 `-include-pch` + `.gch` 后缀。
    #   ⚠️ **零 submodule 改动** ⇒ ⇒ 升级 submodule 时**须复核**本注入是否仍需要
    #   （正解 = 给上游提 PR ⇒ 届时可删掉这两行）。
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(_cppp_vlt_pch_i "-include-pch")
        set(_cppp_vlt_gch ".gch")
    else()
        set(_cppp_vlt_pch_i "-include")
        set(_cppp_vlt_gch "")
    endif()
    include(ExternalProject)
    ExternalProject_Add(verilator
        SOURCE_DIR    "${_verilator_src}"
        BINARY_DIR    "${CMAKE_BINARY_DIR}/verilator-build"
        INSTALL_DIR   "${CMAKE_BINARY_DIR}/verilator-install"
        CMAKE_ARGS
            -DCMAKE_BUILD_TYPE=Release
            -DCMAKE_INSTALL_PREFIX=${CMAKE_BINARY_DIR}/verilator-install
            -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
            -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
            -DCFG_CXXFLAGS_PCH_I=${_cppp_vlt_pch_i}
            -DCFG_GCH_IF_CLANG=${_cppp_vlt_gch}
        BUILD_ALWAYS   TRUE
        USES_TERMINAL TRUE
        COMMENT       "Building Verilator (10-30 min cold; seconds warm)"
    )

    # （三个 `CPPHDL_VERILATOR_*` 路径已在**文件上方**（`add_subdirectory(examples)`
    #   之前）定义 —— 见那里的说明；此处只打印。）
    message(STATUS "Verilator (BUILD_VERILATOR=ON):")
    message(STATUS "  wrapper: ${CPPHDL_VERILATOR_WRAPPER}")
    message(STATUS "  binary:  ${CPPHDL_VERILATOR_BIN}")
    message(STATUS "  install: ${CPPHDL_VERILATOR_DIR}")
else()
    message(STATUS "Verilator (BUILD_VERILATOR=OFF): skipping submodule build")
endif()

# 添加测试
# ⚠️ `enable_testing()` 已提到本文件上方（examples/samples 子目录之前）——
# 见那里的注释：examples 内的 `add_test()` 曾因顺序问题而静默失效。
# 添加测试子目录 (可由父项目通过 CPPHDL_BUILD_TESTS=OFF 关闭)
if(CPPHDL_BUILD_TESTS)
    add_subdirectory(tests)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

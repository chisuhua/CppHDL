# tests/fixtures/install_tree_consumer/CMakeLists.txt
#
# 单一 include 根的安装树消费工程（ADR-100 V7 / ADR-102 V1 的长期载体）。
#
# 由 `scripts/verify_downstream_consumer.sh` 的 R7 / R8 使用：对
# `cmake --install` 的临时 prefix，**仅**以 `<prefix>/include/cpp-hdl` 一个
# include 目录编译并运行 consumer TU（不借上游的 5 个 CH_INCLUDE_DIRS）。
#
# 本工程**不** add_subdirectory 上游、**不** include 上游 CMake 逻辑；只消费
# 安装产物。被编译的 TU 由 `CPPHDL_TU_SOURCE` 指定（R7 = ch-stream consumer，
# R8 = noc 发射）。
cmake_minimum_required(VERSION 3.20)
project(cpphdl_install_tree_consumer CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED CPPHDL_PREFIX)
    message(FATAL_ERROR "CPPHDL_PREFIX is required (the install prefix)")
endif()
if(NOT DEFINED CPPHDL_TU_SOURCE OR NOT DEFINED CPPHDL_TU_NAME)
    message(FATAL_ERROR "CPPHDL_TU_SOURCE and CPPHDL_TU_NAME are required")
endif()

# libcpphdl.a 的 JIT 目标文件带 LLVM 符号引用 => 静态链接的下游需要解析它们
# （与上游 build 同口径：find_package(LLVM) 取 libdir + LLVM-<major>）。
find_package(LLVM REQUIRED CONFIG)

add_executable(${CPPHDL_TU_NAME} ${CPPHDL_TU_SOURCE})
# ⚠️ **仅**这一个 include 根（V7 / V1 的字面口径）
target_include_directories(${CPPHDL_TU_NAME} PRIVATE
    ${CPPHDL_PREFIX}/include/cpp-hdl)
target_link_directories(${CPPHDL_TU_NAME} PRIVATE
    ${CPPHDL_PREFIX}/lib
    ${LLVM_LIBRARY_DIRS})
target_link_libraries(${CPPHDL_TU_NAME} PRIVATE
    cpphdl
    LLVM-${LLVM_VERSION_MAJOR})

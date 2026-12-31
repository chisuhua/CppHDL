# tests/compile_fail/ch_verif_stream_diag_selftest.cmake
#
# ADR-105 V2 **诊断行判据自测**（`expect_compile_failure.cmake` · STRICT_STATIC_ASSERT=ON）：
#
#   · 正例：真实负例 TU（静态断言 + token）⇒ 判据 MUST 通过（rc == 0）
#   · 负例（投毒）：**硬错误** 且**源码行里含 token 字样** ⇒ 判据 MUST **失败**（rc != 0）
#     ⇒ 证明判据是「静态断言**诊断行**含 token」，不是「输出里出现过 token」的裸 grep。
#
# 参数：CXX INC_DIRS SRC_POSITIVE TOKEN WORKDIR

if(NOT WORKDIR)
    message(FATAL_ERROR "WORKDIR is required")
endif()
file(MAKE_DIRECTORY "${WORKDIR}")

set(_expect "${CMAKE_CURRENT_LIST_DIR}/../chlib/compile_fail/expect_compile_failure.cmake")

# ── ① 正例：真负例 TU MUST 通过判据 ─────────────────────────────────────
execute_process(
    COMMAND "${CMAKE_COMMAND}"
        "-DCXX=${CXX}" "-DINC_DIRS=${INC_DIRS}" "-DSRC=${SRC_POSITIVE}"
        "-DTOKEN=${TOKEN}" "-DSTRICT_STATIC_ASSERT=ON"
        -P "${_expect}"
    RESULT_VARIABLE rc_pos
    OUTPUT_VARIABLE out_pos
    ERROR_VARIABLE err_pos)
if(NOT rc_pos EQUAL 0)
    message(FATAL_ERROR "positive probe FAILED (rc=${rc_pos})\n${out_pos}\n${err_pos}")
endif()

# ── ② 投毒：硬错误 + 源码行含 token 字样 ⇒ 判据 MUST 失败 ───────────────
set(_poison "${WORKDIR}/ch_verif_stream_diag_poison.cpp")
file(WRITE "${_poison}"
"// ADR-105 V2 判据自测投毒（**硬错误** · 源码行含 token 字样）\n"
"#include \"ch-verif/ch_verif_stream.h\"\n"
"struct Poison { int x; };\n"
"void poison() {\n"
"    Poison p;\n"
"    (void)p.payload; // ${TOKEN}\n"
"}\n")
execute_process(
    COMMAND "${CMAKE_COMMAND}"
        "-DCXX=${CXX}" "-DINC_DIRS=${INC_DIRS}" "-DSRC=${_poison}"
        "-DTOKEN=${TOKEN}" "-DSTRICT_STATIC_ASSERT=ON"
        -P "${_expect}"
    RESULT_VARIABLE rc_neg
    OUTPUT_VARIABLE out_neg
    ERROR_VARIABLE err_neg)
if(rc_neg EQUAL 0)
    message(FATAL_ERROR
        "poison probe unexpectedly PASSED — the criterion is a bare grep on token text\n"
        "${out_neg}\n${err_neg}")
endif()

message(STATUS "diag criterion self-test OK (positive probe passes / poisoned probe fails)")

# 编译失败负例断言（ADR-091 D3.5 width adapter padding=false；ADR-105 V2 诊断行判据）
# 参数：CXX INC_DIRS SRC TOKEN [STRICT_STATIC_ASSERT=ON]
#
# 基线判据（始终生效）：
#   ① 编译 MUST 失败（rc != 0）；
#   ② 输出 MUST 含 token。
#
# 加强判据（`-DSTRICT_STATIC_ASSERT=ON` ⇒ ADR-105 V2 用；既有负例不传 ⇒ 行为不变）：
#   ③ 输出 MUST 含 **静态断言诊断行** 且该行含 token
#      （`error: static assertion failed: <token>`）⇒ 判据是**诊断行**，
#      不是「token 字样在输出里出现过」（源码行含 token 的硬错误 MUST 判失败）；
#   ④ 输出 MUST NOT 含**形状硬错误**诊断（`no member named` /
#      `no matching constructor` / `no type named`）⇒ 防级联硬错误冒名顶替。

set(_flags "")
foreach(_d IN LISTS INC_DIRS)
    list(APPEND _flags "-I${_d}")
endforeach()

execute_process(
    COMMAND "${CXX}" -std=c++23 ${_flags} -fsyntax-only "${SRC}"
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err)

if(rc EQUAL 0)
    message(FATAL_ERROR "compile unexpectedly succeeded: ${SRC}")
endif()

set(all "${out}\n${err}")
if(NOT all MATCHES "${TOKEN}")
    message(FATAL_ERROR
        "compile failed without expected token '${TOKEN}'\n"
        "rc=${rc}\n${all}")
endif()

if(STRICT_STATIC_ASSERT)
    # ③ 静态断言诊断行（该行本身 MUST 含 token）
    set(_sa_hit FALSE)
    string(REPLACE ";" "\\;" _all_lines "${all}")
    string(REGEX MATCHALL "[^\n]*static assertion failed:[^\n]*" _sa_lines "${_all_lines}")
    foreach(_line IN LISTS _sa_lines)
        if(_line MATCHES "${TOKEN}")
            set(_sa_hit TRUE)
        endif()
    endforeach()
    if(NOT _sa_hit)
        message(FATAL_ERROR
            "compile failed without a **static-assertion diagnostic line** carrying token "
            "'${TOKEN}' (token appearing only in a hard-error source line does NOT count)\n"
            "rc=${rc}\n${all}")
    endif()

    # ④ 形状硬错误排除
    if(all MATCHES "no member named|no matching constructor|no type named")
        message(FATAL_ERROR
            "diagnostic contains a shape hard-error ('no member named' / "
            "'no matching constructor' / 'no type named') — the guard MUST fire via "
            "its static_assert without cascade hard errors\n"
            "rc=${rc}\n${all}")
    endif()
    message(STATUS "compile failed as expected (static-assert diagnostic line carries token '${TOKEN}')")
else()
    message(STATUS "compile failed as expected (token '${TOKEN}' found)")
endif()

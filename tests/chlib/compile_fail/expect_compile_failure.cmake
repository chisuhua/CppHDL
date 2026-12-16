# 编译失败负例断言（ADR-091 D3.5 width adapter padding=false）
# 参数：CXX INC_DIRS SRC TOKEN
# 判据：编译 MUST 失败，且输出 MUST 含预期的 static_assert token（任意编译错误不算）。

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
message(STATUS "compile failed as expected (token '${TOKEN}' found)")

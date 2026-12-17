# 正例对照：编译 MUST 成功（A3 负例的对照面）
# 参数：CXX INC_DIRS SRC
set(_flags "")
foreach(_d IN LISTS INC_DIRS)
    list(APPEND _flags "-I${_d}")
endforeach()
execute_process(
    COMMAND "${CXX}" -std=c++23 ${_flags} -fsyntax-only "${SRC}"
    RESULT_VARIABLE rc
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "positive control compile failed\nrc=${rc}\n${out}\n${err}")
endif()
message(STATUS "positive control compile succeeded: ${SRC}")

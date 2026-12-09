// G7 单窗口非法夹具（stream_lite · LiteWindowDesc）：size 非 2 的幂 ⇒ 必须编译失败并命中 SINGLE token。
#include "axi4/stream_interconnect_lite.h"
struct TestMap {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'0300ull, 0u},  // size 非 2 的幂 ⇒ 单窗口非法
        {0x0000'8000ull, 0x0000'1000ull, 1u},  // 与上面不重叠 ⇒ 只触发单窗口守卫
    };
};
using Dut = axi4::LiteWindowDesc<TestMap, 2>;
static_assert(sizeof(Dut) > 0, "");

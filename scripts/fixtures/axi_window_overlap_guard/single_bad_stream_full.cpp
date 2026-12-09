// G7 单窗口非法夹具（stream_full · FullWindowDesc）：size 非 2 的幂 ⇒ 必须编译失败并命中 SINGLE token。
#include "axi4/stream_interconnect.h"
struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {0x0000'0000ull, 0x0000'0300ull},  // size 非 2 的幂 ⇒ 单窗口非法
        {0x0000'8000ull, 0x0000'1000ull},  // 与上面不重叠 ⇒ 只触发单窗口守卫
    };
};
using Dut = axi4::FullWindowDesc<TestMap>;
static_assert(sizeof(Dut) > 0, "");

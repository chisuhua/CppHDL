// G3 放行夹具（stream_lite · LiteWindowDesc）：两窗口不重叠 ⇒ 必须编译成功。
#include "axi4/stream_interconnect_lite.h"
struct TestMap {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u},
        {0x0000'1000ull, 0x0000'1000ull, 1u},
    };
};
using Dut = axi4::LiteWindowDesc<TestMap, 2>;
static_assert(sizeof(Dut) > 0, "");

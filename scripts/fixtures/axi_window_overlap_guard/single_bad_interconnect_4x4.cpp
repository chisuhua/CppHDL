// G7 单窗口非法夹具（4×4）：窗口 0 的 size 非 2 的幂 ⇒ 必须编译失败并命中
// SINGLE token。其余窗口两两不重叠 ⇒ 只触发单窗口守卫。
#include "axi4/axi_interconnect_4x4.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[4] = {
        {0x0000'0000ull, 0x0000'0300ull},
        {0x0000'4000ull, 0x0000'1000ull},
        {0x0000'6000ull, 0x0000'1000ull},
        {0x0000'7000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiInterconnect4x4<32, 32, 4, TestMap>;
static_assert(sizeof(Dut) > 0, "");

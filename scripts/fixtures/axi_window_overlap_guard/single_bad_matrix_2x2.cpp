// G7 单窗口非法夹具（2×2）：窗口 0 的 base 未按 size 对齐 ⇒ 必须编译失败并命中
// SINGLE token。两窗口不重叠 ⇒ 只触发单窗口守卫。
#include "axi4/axi4_lite_matrix.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {0x0000'0100ull, 0x0000'1000ull},  // base 未按 size 对齐
        {0x0000'4000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiLiteMatrix2x2<32, 32, TestMap>;
static_assert(sizeof(Dut) > 0, "");

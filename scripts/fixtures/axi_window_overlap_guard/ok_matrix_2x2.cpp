// G3 放行夹具（2×2）：2 个窗口不重叠 ⇒ 必须编译成功。
#include "axi4/axi4_lite_matrix.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {0x0000'0000ull, 0x0000'1000ull},
        {0x0000'1000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiLiteMatrix2x2<32, 32, TestMap>;
static_assert(sizeof(Dut) > 0, "");

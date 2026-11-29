// G2/G4 拒收夹具（2×2）：窗口 1 含于窗口 0（两窗口均合法）⇒ 必须编译失败并命中
// OVERLAP token。窗口数 MUST 恰好为 2。
#include "axi4/axi4_lite_matrix.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {0x0000'0000ull, 0x0000'2000ull},  // ⊃ 窗口 1
        {0x0000'1000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiLiteMatrix2x2<32, 32, TestMap>;
static_assert(sizeof(Dut) > 0, "");

// G2/G4 拒收夹具（4×4）：窗口 1 含于窗口 0（两窗口均合法）⇒ 必须编译失败并命中
// OVERLAP token。窗口数 MUST 恰好为 4（硬下标契约）。
#include "axi4/axi_interconnect_4x4.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[4] = {
        {0x0000'0000ull, 0x0000'2000ull},  // ⊃ 窗口 1
        {0x0000'1000ull, 0x0000'1000ull},
        {0x0000'4000ull, 0x0000'1000ull},
        {0x0000'5000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiInterconnect4x4<32, 32, 4, TestMap>;
static_assert(sizeof(Dut) > 0, "");

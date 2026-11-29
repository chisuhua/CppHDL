// G3 放行夹具（4×4）：4 个窗口两两不重叠 ⇒ 必须编译成功。
#include "axi4/axi_interconnect_4x4.h"

struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[4] = {
        {0x0000'0000ull, 0x0000'1000ull},
        {0x0000'1000ull, 0x0000'1000ull},
        {0x0000'2000ull, 0x0000'1000ull},
        {0x0000'3000ull, 0x0000'1000ull},
    };
};

using Dut = axi4::AxiInterconnect4x4<32, 32, 4, TestMap>;
static_assert(sizeof(Dut) > 0, "");

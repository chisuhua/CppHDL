// G3 放行夹具（crossbar）：两窗口**不重叠** ⇒ 必须编译成功。
#include "axi4/axi_lite_crossbar.h"

struct TestMap {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'1000ull, 0u},
        {0x0000'1000ull, 0x0000'1000ull, 1u},
    };
};

using Dut = axi4::AxiLiteCrossbar<TestMap>;
static_assert(sizeof(Dut) > 0, "");

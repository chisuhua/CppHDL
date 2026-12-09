// G3 放行夹具（stream_full · FullWindowDesc）：两窗口**不重叠** ⇒ 必须编译成功。
#include "axi4/stream_interconnect.h"
struct TestMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {0x0000'0000ull, 0x0000'1000ull},
        {0x0000'1000ull, 0x0000'1000ull},
    };
};
using Dut = axi4::FullWindowDesc<TestMap>;
static_assert(sizeof(Dut) > 0, "");

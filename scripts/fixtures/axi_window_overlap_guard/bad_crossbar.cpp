// G2/G4 拒收夹具（crossbar）：两窗口**均合法**且**重叠** ⇒ 必须编译失败并命中
// OVERLAP token（MUST NOT 依赖非法窗口 ⇒ 否则失败原因不唯一）。
#include "axi4/axi_lite_crossbar.h"

struct TestMap {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'2000ull, 0u},  // ⊃ 窗口 1
        {0x0000'1000ull, 0x0000'1000ull, 1u},  // base 按 size 对齐 ⇒ 合法
    };
};

using Dut = axi4::AxiLiteCrossbar<TestMap>;
static_assert(sizeof(Dut) > 0, "");

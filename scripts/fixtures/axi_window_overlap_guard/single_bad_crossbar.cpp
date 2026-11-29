// G7 单窗口非法夹具（crossbar）：size 非 2 的幂 ⇒ 必须编译失败并命中
// SINGLE token（证明「断言真的在类作用域生效」⇒ 取代不可判的文本位置分析）。
#include "axi4/axi_lite_crossbar.h"

struct TestMap {
    static constexpr axi4::AxiLiteMapWindow windows[2] = {
        {0x0000'0000ull, 0x0000'0300ull, 0u},  // size 非 2 的幂 ⇒ 单窗口非法
        {0x0000'8000ull, 0x0000'1000ull, 1u},  // 与上面不重叠 ⇒ 只触发单窗口守卫
    };
};

using Dut = axi4::AxiLiteCrossbar<TestMap>;
static_assert(sizeof(Dut) > 0, "");

// 负例：窗口重叠 MUST 编译期拒收（即使 target 不同）
// 几何对齐且重叠：0x2000..0x3FFF 与 0x3000..0x3FFF；target 0/1 均合法（S=2）。
#include "interconnect/window_desc.h"
using namespace ch::interconnect;
struct BadMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x2000ull, 0x2000ull, 0u}, {0x3000ull, 0x1000ull, 1u}};
};
int main() { (void)WindowTable<BadMap, 2>::N; return 0; }

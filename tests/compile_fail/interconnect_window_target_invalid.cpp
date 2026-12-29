// 负例：路由窗口 target 非法（>= S 且 != kErr）MUST 编译期拒收
// 其余条件（几何合法且不重叠、N/S 任意）全部合法且隔离。
#include "interconnect/window_desc.h"
using namespace ch::interconnect;
struct BadTargetMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x1000ull, 0x1000ull, 0u},
        {0x2000ull, 0x1000ull, 2u},
    };
};
int main() { (void)WindowTable<BadTargetMap, 2>::N; return 0; }

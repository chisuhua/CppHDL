// 负例：窗口重叠 MUST 编译期拒收
#include "interconnect/window_desc.h"
using namespace ch::interconnect;
struct BadMap {
    static constexpr WindowDesc windows[2] = {
        {0x1000ull, 0x2000ull}, {0x2000ull, 0x1000ull}};
};
int main() { (void)WindowTable<BadMap, 2>::N; return 0; }

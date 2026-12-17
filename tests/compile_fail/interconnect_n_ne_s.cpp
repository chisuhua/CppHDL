// 负例：N != S MUST 编译期拒收
#include "interconnect/window_desc.h"
using namespace ch::interconnect;
struct OneMap { static constexpr WindowDesc windows[1] = {{0x1000ull, 0x1000ull}}; };
int main() { (void)WindowTable<OneMap, 2>::N; return 0; }

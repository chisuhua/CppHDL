#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
// 负例：AW > 64 ⇒ 编译期拒收（值通道走 uint64_t；Verilator 端口访问表上限 64 bit）
using Bad = MemMappedDriver<72, 1, 32, 4>;   // AW=72 > 64
int main() { (void)sizeof(Bad); return 0; }

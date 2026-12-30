#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
// 负例：DW != 8*SW ⇒ 编译期拒收（ADR-104 §2.2 D2 · V1）
using Bad = MemMappedDriver<32, 1, 16, 4>;   // DW=16 ≠ 8*SW=32
int main() { (void)sizeof(Bad); return 0; }

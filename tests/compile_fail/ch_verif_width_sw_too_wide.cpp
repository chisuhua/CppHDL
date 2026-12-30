#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
// 负例：SW > 8 ⇒ 编译期拒收（字节道最多 8 lane）
using Bad = MemMappedDriver<32, 1, 32, 16>;  // SW=16 > 8
int main() { (void)sizeof(Bad); return 0; }

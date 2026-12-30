#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
// 正例对照：边界合法宽度（SW=8 / DW=64 / AW=64 / IDW=64）⇒ MUST 编译通过
using Good = MemMappedDriver<64, 64, 64, 8>;
int main() { (void)sizeof(Good); return 0; }

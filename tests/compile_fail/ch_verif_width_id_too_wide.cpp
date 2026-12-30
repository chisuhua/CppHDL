#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
// 负例：IDW > 64 ⇒ 编译期拒收
using Bad = MemMappedDriver<32, 72, 32, 4>;  // IDW=72 > 64
int main() { (void)sizeof(Bad); return 0; }

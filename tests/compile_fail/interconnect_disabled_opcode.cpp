// 负例：编译期禁用 opcode 请求 MUST 编译期拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedOpcodeGuard<kDefaultOpcodeMask, kOpHint>::ok; return 0; }

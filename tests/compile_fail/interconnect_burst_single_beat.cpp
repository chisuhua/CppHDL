// 负例：单拍协议请求 burst MUST 编译期拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

// 负例：单拍协议（wishbone_classic）请求 burst MUST 编译期拒收
#include "interconnect/proto/wishbone_classic/wishbone_classic_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

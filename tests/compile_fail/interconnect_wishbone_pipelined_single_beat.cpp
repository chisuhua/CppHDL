// 负例：单拍协议（wishbone_pipelined）请求 burst MUST 编译期拒收
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

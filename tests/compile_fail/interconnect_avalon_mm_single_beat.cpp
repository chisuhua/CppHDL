// 负例：单拍协议（avalon_mm）请求 burst MUST 编译期拒收
#include "interconnect/proto/avalon_mm/avalon_mm_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

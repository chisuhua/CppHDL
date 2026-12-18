// 负例：单拍协议（TL-UL）请求 burst MUST 编译期拒收
#include "interconnect/proto/tilelink_ul/tilelink_ul_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

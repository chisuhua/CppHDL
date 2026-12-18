// 负例：单拍协议（AXI4-Lite）请求 burst MUST 编译期拒收
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

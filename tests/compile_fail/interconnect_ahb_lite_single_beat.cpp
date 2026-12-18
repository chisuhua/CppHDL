// 负例：单拍协议（ahb_lite）请求 burst MUST 编译期拒收
#include "interconnect/proto/ahb_lite/ahb_lite_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstSupport<true, true>::ok; return 0; }

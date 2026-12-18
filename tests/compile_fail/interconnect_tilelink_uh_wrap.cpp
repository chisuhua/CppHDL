// 负例：TL-UH 的 WRAP 突发 MUST 编译期拒收（首期无 WRAP）
#include "interconnect/proto/tilelink_uh/tilelink_uh_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstGuard<kBurstWrap>::ok; return 0; }

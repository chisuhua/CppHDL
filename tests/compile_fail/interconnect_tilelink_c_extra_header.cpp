// 负例：TL-C ExtraHeader 超宽（>64 位）MUST 编译期拒收
#include "interconnect/proto/tilelink_c/tilelink_c_adapter.h"
using namespace ch::interconnect::canonical;
int main() { (void)PacketChannelExtraHeaderGuard<65>::ok; return 0; }

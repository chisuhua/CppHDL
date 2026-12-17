// 负例：超宽 ExtraHeader MUST 编译期拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)PacketChannelExtraHeaderGuard<128>::ok; return 0; }

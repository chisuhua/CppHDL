// 负例：无 TLAST 的多拍/连续流 MUST 编译期拒收
#include "interconnect/canonical/stream_link.h"
using namespace ch::interconnect::canonical;
int main() { (void)StreamLinkFraming<true, false>::multi_beat_allowed; return 0; }

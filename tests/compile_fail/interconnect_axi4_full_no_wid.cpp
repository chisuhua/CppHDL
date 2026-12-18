// 负例：旧方言端口（含 wid）MUST 被 Axi4FullPortContract 编译期拒收
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
using namespace ch::interconnect::proto;
struct LegacyWithWid { int wid; int awlen; int arlen; int awprot; int arprot; };
int main() { (void)Axi4FullPortContract<LegacyWithWid>::ok; return 0; }

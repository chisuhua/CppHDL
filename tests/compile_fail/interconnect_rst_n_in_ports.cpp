// 负例：rst_n 放进 XxxPorts MUST 拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)InterconnectRstNPortsGuard<true>::ok; return 0; }

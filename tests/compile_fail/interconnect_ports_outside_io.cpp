// 负例：XxxPorts 脱离宿主 __io MUST 拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)InterconnectPortsIoGuard<false>::ok; return 0; }

// 负例：隐式跨族连接 MUST 编译期拒收（仅显式桥接）
#include "interconnect/canonical/fields.h"
namespace cf_a { struct Tag {}; }
namespace cf_b { struct Tag {}; }
using namespace ch::interconnect::canonical;
int main() { (void)InterconnectCrossFamilyGuard<cf_a::Tag, cf_b::Tag>::ok; return 0; }

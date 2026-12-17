// 负例：WRAP 首期不支持 MUST 编译期拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedBurstGuard<kBurstWrap>::ok; return 0; }

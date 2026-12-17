// 负例：首期多 outstanding MUST 编译期拒收
#include "interconnect/canonical/fields.h"
using namespace ch::interconnect::canonical;
int main() { (void)MemMappedOutstandingGuard<2>::ok; return 0; }

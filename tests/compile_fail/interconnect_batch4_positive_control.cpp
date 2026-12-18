// 正例对照：批 4（TL-C / CHI）适配器合规用法 MUST 编译通过
#include "interconnect/proto/tilelink_c/tilelink_c_adapter.h"
#include "interconnect/proto/chi/chi_adapter.h"
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;
int main() {
    (void)sizeof(TileLinkCAdapter<32, 4, 32, 4>);
    (void)sizeof(ChiAdapter<32, 4, 32>);
    (void)PacketChannelExtraHeaderGuard<64>::ok;
    return 0;
}

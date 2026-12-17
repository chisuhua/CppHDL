// 正例对照：全部守卫的合规用法 MUST 编译通过
#include "interconnect.h"
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
struct GoodMap { static constexpr WindowDesc windows[2] = {{0x1000ull, 0x1000ull}, {0x2000ull, 0x1000ull}}; };
using Ch0 = PacketChannelPayload<proto::PilotNocCh0Fields, proto::PilotNocExtraHeader, 4>;
int main() {
    (void)MemMappedBurstSupport<false, true>::ok;
    (void)MemMappedBurstGuard<kBurstIncr>::ok;
    (void)MemMappedOutstandingGuard<1>::ok;
    (void)MemMappedOpcodeGuard<kDefaultOpcodeMask, kOpGet>::ok;
    (void)InterconnectCrossFamilyGuard<Ch0, Ch0>::ok;
    (void)PacketChannelExtraHeaderGuard<8>::ok;
    (void)InterconnectPortsIoGuard<true>::ok;
    (void)InterconnectRstNPortsGuard<false>::ok;
    (void)WindowTable<GoodMap, 2>::N;
    (void)StreamLinkFraming<true, true>::multi_beat_allowed;
    return 0;
}

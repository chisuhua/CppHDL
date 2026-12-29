// 正例对照：全部守卫的合规用法 MUST 编译通过
#include "interconnect.h"
#include "axi4/interconnect_common.h"
#include <type_traits>
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;

// 路由 map（N=2, S=2 · 非恒等 target）
struct GoodMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x1000ull, 0x1000ull, 1u},
        {0x2000ull, 0x1000ull, 0u},
    };
};
// 路由 map（N=3, S=2 · 多窗同 target + kErr 窗）
struct RoutedNNeSMap {
    static constexpr RoutedWindowDesc windows[3] = {
        {0x1'0000ull, 0x1000ull, 1u},
        {0x1'1000ull, 0x1000ull, 1u},
        {0x1'2000ull, 0x1000ull, kErr},
    };
};
// 几何 map（非路由）⇒ is_routed_window_map 负断言
struct LegacyWindowDescMap {
    static constexpr WindowDesc windows[2] = {
        {0x1000ull, 0x1000ull},
        {0x2000ull, 0x1000ull},
    };
};

static_assert(is_routed_window_map<GoodMap>);
static_assert(is_routed_window_map<RoutedNNeSMap>);
static_assert(!is_routed_window_map<LegacyWindowDescMap>);
static_assert(!std::is_aggregate_v<RoutedWindowDesc>);
static_assert(!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>);
static_assert(window_is_valid(RoutedWindowDesc{0x1000ull, 0x1000ull, 0u}));
static_assert(window_fits(RoutedWindowDesc{0x1000ull, 0x1000ull, 0u}, 32));
static_assert(window_overlap(WindowDesc{0x1000ull, 0x1000ull},
                             RoutedWindowDesc{0x1800ull, 0x1000ull, 0u}));
static_assert(!window_overlap(WindowDesc{0x1000ull, 0x1000ull},
                              RoutedWindowDesc{0x2000ull, 0x1000ull, 0u}));
static_assert(window_overlap(RoutedWindowDesc{0x1000ull, 0x1000ull, 0u},
                             RoutedWindowDesc{0x1800ull, 0x1000ull, 1u}));
static_assert(!window_overlap(RoutedWindowDesc{0x1000ull, 0x1000ull, 0u},
                              RoutedWindowDesc{0x2000ull, 0x1000ull, 1u}));
static_assert(ch::interconnect::kErr == axi4::kErr);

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
    (void)WindowTable<RoutedNNeSMap, 2>::N;
    (void)StreamLinkFraming<true, true>::multi_beat_allowed;
    return 0;
}

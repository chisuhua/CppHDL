// tests/compile_fail/noc_node_count_exceeds_dst_w.cpp
// 负例：Route::kNodeCount > 2^kDstWidth ⇒ 固定诊断 token `NODE_COUNT_EXCEEDS_DST_W`
// （守卫随 Task 4 NocRouter 落地；CTest 注册在 Task 7）
#include "noc/noc_router.h"
#include "interconnect/canonical/packet_channel.h"

namespace {
struct Fields : public ch::core::bundle_base<Fields> {
    using Self = Fields;
    ch::core::ch_uint<16> data;
    CH_BUNDLE_FIELDS_T(data)
};
using Payload = ch::interconnect::canonical::PacketChannelPayload<Fields, void, 2>;

struct BadRoute {
    static constexpr unsigned kDEG = 3;
    static constexpr unsigned kLocalPort = 0;
    static constexpr unsigned kDropPort = kDEG;
    static constexpr unsigned kDstWidth = 2;
    static constexpr unsigned kNodeCount = 5; // > 2^2
    static constexpr unsigned kSelW = 2;

    static constexpr unsigned route_port(uint32_t, unsigned, uint64_t) { return 0; }
    static ch::core::ch_uint<kSelW> select_port(uint32_t, unsigned,
                                                ch::core::ch_uint<kDstWidth>) {
        return ch::core::ch_uint<kSelW>(0_d);
    }
    template <typename P>
    using Ports = ch::noc::RoutePorts<P, kDEG>;
};
} // namespace

using Bad = ch::noc::NocRouter<Payload, BadRoute>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

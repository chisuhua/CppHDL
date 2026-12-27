// tests/compile_fail/noc_w_total_gt_64.cpp
// 负例：W_total > 64 ⇒ 固定诊断 token `W_TOTAL_GT_64`
#include "noc/route.h"
#include "interconnect/canonical/packet_channel.h"

namespace {
struct WideFields : public ch::core::bundle_base<WideFields> {
    using Self = WideFields;
    ch::core::ch_uint<60> data;
    CH_BUNDLE_FIELDS_T(data)
};
using WidePayload =
    ch::interconnect::canonical::PacketChannelPayload<WideFields, void, 4>;
} // namespace

using Bad = ch::noc::RoutePorts<WidePayload, 5>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

// tests/compile_fail/noc_dst_width_mismatch.cpp
// 负例：Payload.dst 位宽 != Route::kDstWidth ⇒ 固定诊断 token `DST_WIDTH_MISMATCH`
// （守卫随 Task 4 NocRouter 落地；CTest 注册在 Task 7）
#include "noc/noc_router.h"
#include "noc/mesh_2d_xy.h"

namespace {
struct Fields : public ch::core::bundle_base<Fields> {
    using Self = Fields;
    ch::core::ch_uint<16> data;
    CH_BUNDLE_FIELDS_T(data)
};
// Mesh2DXY<2,2>::kDstWidth == 2，但 payload dst 为 3 位
using Payload = ch::interconnect::canonical::PacketChannelPayload<Fields, void, 3>;
} // namespace

using Bad = ch::noc::NocRouter<Payload, ch::noc::Mesh2DXY<2, 2>>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

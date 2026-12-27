// tests/compile_fail/noc_positive_control.cpp
// 正例对照：合法宽度 + 匹配 DST_W ⇒ RoutePorts / Mesh2DXY / NocRouter / NocMesh2D 可实例化
#include "noc/noc_mesh_2d.h"
#include "noc/noc_router.h"
#include "noc/mesh_2d_xy.h"

namespace {
struct Fields : public ch::core::bundle_base<Fields> {
    using Self = Fields;
    ch::core::ch_uint<8> data;
    CH_BUNDLE_FIELDS_T(data)
};
using Payload2 = ch::interconnect::canonical::PacketChannelPayload<Fields, void, 2>;
using Payload3 = ch::interconnect::canonical::PacketChannelPayload<Fields, void, 3>;

// 边界正例：fields 57 + dst 2 + opcode 4 + last 1 = 64（上界含等号）
struct Wide64Fields : public ch::core::bundle_base<Wide64Fields> {
    using Self = Wide64Fields;
    ch::core::ch_uint<57> data;
    CH_BUNDLE_FIELDS_T(data)
};
using Payload64 =
    ch::interconnect::canonical::PacketChannelPayload<Wide64Fields, void, 2>;
static_assert(ch::core::get_bundle_width<Payload64>() == 64, "W_total == 64");
} // namespace

using Ports2 = ch::noc::Mesh2DXY<2, 2>::Ports<Payload2>;
using Ports3 = ch::noc::Mesh2DXY<3, 2>::Ports<Payload3>;
static_assert(sizeof(Ports2) > 0, "2x2 ports must compile");
static_assert(sizeof(Ports3) > 0, "3x2 ports must compile");
static_assert(Ports2::kWTotal <= 64, "W_total <= 64");
static_assert(ch::noc::Mesh2DXY<1, 1>::kDstWidth == 1, "1x1 DST_W");
static_assert(ch::noc::Mesh2DXY<2, 2>::kDstWidth == 2, "2x2 DST_W");
static_assert(ch::noc::Mesh2DXY<3, 2>::kDstWidth == 3, "3x2 DST_W");

using Router2 = ch::noc::NocRouter<Payload2, ch::noc::Mesh2DXY<2, 2>>;
using Mesh2 = ch::noc::NocMesh2D<2, 2, Payload2>;
static_assert(sizeof(Router2) > 0, "NocRouter must compile");
static_assert(sizeof(Mesh2) > 0, "NocMesh2D must compile");

using Router64 = ch::noc::NocRouter<Payload64, ch::noc::Mesh2DXY<2, 2>>;
static_assert(sizeof(Router64) > 0, "W_total == 64 boundary must compile");

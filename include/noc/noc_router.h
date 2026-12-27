#pragma once
// ────────────────────────────────────────────────────────────────
// noc/noc_router.h —— NocRouter<Payload, Route> Component 薄包装（ADR-102 D3）
//
// 全部逻辑在 NocRouterCore（helper）；本类仅持有 __io（rst_n + Route::Ports）
// 并在构造实参 node_id 越界时于 describe() 抛 CHFATAL_EXCEPTION。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "noc/noc_router_core.h"
#include "noc/route.h"
#include "utils/logger.h"

#include <cstdint>
#include <string>

namespace ch::noc {

using ch::core::ch_bool;
using ch::core::ch_in;

template <typename Payload, typename Route>
class NocRouter : public ch::Component {
public:
    using PortsT = typename Route::template Ports<Payload>;
    static constexpr unsigned kDEG = Route::kDEG;
    static constexpr unsigned kWTotal = ch::core::get_bundle_width<Payload>();
    static constexpr unsigned kDstW = payload_dst_width_v<Payload>;

    static_assert(kWTotal <= 64, "W_TOTAL_GT_64: noc 首期要求 W_total <= 64");
    static_assert(kDstW == Route::kDstWidth,
                  "DST_WIDTH_MISMATCH: Payload dst 位宽 MUST == Route::kDstWidth");
    static_assert(Route::kDropPort == Route::kDEG, "noc-route: kDropPort == kDEG");
    static_assert(Route::kLocalPort < Route::kDEG, "noc-route: kLocalPort < kDEG");
    static_assert(Route::kDEG >= 2, "noc-route: kDEG >= 2");
    static_assert(Route::kDstWidth >= 1 && Route::kDstWidth < 64 &&
                      static_cast<uint64_t>(Route::kNodeCount) <=
                          (uint64_t{1} << Route::kDstWidth),
                  "NODE_COUNT_EXCEEDS_DST_W: kNodeCount must fit in kDstWidth");

    __io(ch_in<ch_bool> rst_n{"rst_n"}; PortsT ports;)

    explicit NocRouter(ch::Component *parent = nullptr,
                       const std::string &name = "noc_router",
                       uint32_t node_id = 0)
        : ch::Component(parent, name), node_id_(node_id) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        if (node_id_ >= Route::kNodeCount) {
            CHFATAL_EXCEPTION(
                "[noc_router] node_id %u out of range (Route::kNodeCount = %u)",
                static_cast<unsigned>(node_id_),
                static_cast<unsigned>(Route::kNodeCount));
        }
        NocRouterCore<Payload, Route>::build(
            io().ports, ch_bool(io().rst_n.impl()), node_id_);
    }

private:
    uint32_t node_id_;
};

} // namespace ch::noc

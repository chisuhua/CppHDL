#pragma once
// ────────────────────────────────────────────────────────────────
// noc/route.h —— Route 策略接口 + 绑定接口（ADR-102 D3）
//
// 约束（ADR-102）：
//   · 双模型：标量 route_port（constexpr）+ 硬件 select_port（select/==/位选）
//   · select_port MUST NOT 使用 if(dst...) 控制流 / 整数强转
//   · Route::Ports 提供四方法绑定接口，操作 io() 端口原有节点（不重绑）
//   · kDropPort == kDEG · kLocalPort < kDEG · kDEG >= 2
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "core/bool.h"
#include "core/bundle/bundle_traits.h"
#include "core/uint.h"
#include "lnode/literal_ext.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

namespace ch::noc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::core::ch_width_v;
using ch::core::get_bundle_width;
using ch::core::is_bundle_v;
using ch::core::select;

// DST_W 由 Payload.dst 位宽提取（与 interconnect 侧 trait 习惯一致）
template <typename Payload>
inline constexpr unsigned payload_dst_width_v =
    ch_width_v<std::remove_cvref_t<decltype(std::declval<Payload>().dst)>>;

template <typename Payload>
concept PacketChannelPayloadLike = is_bundle_v<Payload> && requires(Payload &p) {
    p.dst;
    p.opcode;
    p.last;
};

template <typename R, typename Payload>
concept RouteLike = PacketChannelPayloadLike<Payload> && requires {
    { R::kDEG } -> std::convertible_to<unsigned>;
    { R::kLocalPort } -> std::convertible_to<unsigned>;
    { R::kDropPort } -> std::convertible_to<unsigned>;
    { R::kDstWidth } -> std::convertible_to<unsigned>;
    { R::kNodeCount } -> std::convertible_to<unsigned>;
    { R::kSelW } -> std::convertible_to<unsigned>;
};


// 单个方向/本地口的平铺端口（构造时按字面名前缀命名）
template <unsigned I, unsigned WTotal>
struct NocLinkPort {
    ch_in<ch_bool> in_valid;
    ch_in<ch_uint<WTotal>> in_payload;
    ch_out<ch_bool> in_ready;
    ch_out<ch_bool> out_valid;
    ch_out<ch_uint<WTotal>> out_payload;
    ch_in<ch_bool> out_ready;

    explicit NocLinkPort(const std::string &pfx = std::string("p") + std::to_string(I) + "_")
        : in_valid{pfx + "in_valid"},
          in_payload{pfx + "in_payload"},
          in_ready{pfx + "in_ready"},
          out_valid{pfx + "out_valid"},
          out_payload{pfx + "out_payload"},
          out_ready{pfx + "out_ready"} {}
};

// 本地口视图接口（ADR-102 D3）：对节点 n ∈ [0,kNodeCount) 提供
// l{n}_in_* / l{n}_out_* 的绑定与驱动；has_local(n) 为假表示该节点本地口
// 不向宿主引出（mesh 装配侧按真实位宽 tie-off 子 router 本地口）。
template <typename PortsT, typename Payload>
concept LocalPortsView =
    PacketChannelPayloadLike<Payload> &&
    requires {
        { PortsT::kNodeCount } -> std::convertible_to<unsigned>;
        { PortsT::kWTotal } -> std::convertible_to<unsigned>;
        { PortsT::has_local(0u) } -> std::convertible_to<bool>;
    } &&
    requires(PortsT &p, unsigned n, ch_bool b, ch_uint<PortsT::kWTotal> w) {
        p.bind_in(n);
        p.drive_in_ready(n, b);
        p.out_ready(n);
        p.drive_out(n, b, w);
    };

// Route::Ports：按 DEG + Payload 实例化的具名端口结构体（平铺 p{i}_*）
// 提供 D3 要求的四方法绑定接口（操作 io() 原有节点，不重绑）。
template <typename Payload, unsigned DEG>
struct RoutePorts {
    static_assert(PacketChannelPayloadLike<Payload>,
                  "noc-route: Payload MUST 为含 dst/opcode/last 的 bundle");
    static constexpr unsigned kDEG = DEG;
    static constexpr unsigned kWTotal = get_bundle_width<Payload>();
    static_assert(kWTotal > 0 && kWTotal <= 64,
                  "W_TOTAL_GT_64: noc 首期要求 W_total <= 64");

    template <std::size_t... Is>
    static auto make_ports(std::index_sequence<Is...>) {
        return std::tuple<NocLinkPort<static_cast<unsigned>(Is), kWTotal>...>{};
    }
    using PortsTuple = decltype(make_ports(std::make_index_sequence<DEG>{}));
    PortsTuple ports = make_ports(std::make_index_sequence<DEG>{});

    template <unsigned I>
    auto &port() {
        return std::get<I>(ports);
    }
    template <unsigned I>
    const auto &port() const {
        return std::get<I>(ports);
    }

    // 绑定输入视图：返回 ch_stream<ch_uint<W_total>> 数组（payload/valid 绑定既有节点）
    std::array<ch_stream<ch_uint<kWTotal>>, DEG> bind_in() {
        return bind_in_impl(std::make_index_sequence<DEG>{});
    }

    void drive_in_ready(const std::array<ch_bool, DEG> &ready_arr) {
        drive_in_ready_impl(ready_arr, std::make_index_sequence<DEG>{});
    }

    std::array<ch_bool, DEG> out_ready() const {
        return out_ready_impl(std::make_index_sequence<DEG>{});
    }

    void drive_out(const std::array<ch_bool, DEG> &valid_arr,
                   const std::array<ch_uint<kWTotal>, DEG> &payload_arr) {
        drive_out_impl(valid_arr, payload_arr, std::make_index_sequence<DEG>{});
    }

private:
    template <std::size_t... Is>
    std::array<ch_stream<ch_uint<kWTotal>>, DEG>
    bind_in_impl(std::index_sequence<Is...>) {
        std::array<ch_stream<ch_uint<kWTotal>>, DEG> out;
        ((out[Is].payload = ch_uint<kWTotal>(std::get<Is>(ports).in_payload.impl()),
          out[Is].valid = ch_bool(std::get<Is>(ports).in_valid.impl()),
          out[Is].ready = ch_bool(false)),
         ...);
        return out;
    }

    template <std::size_t... Is>
    void drive_in_ready_impl(const std::array<ch_bool, DEG> &ready_arr,
                             std::index_sequence<Is...>) {
        ((std::get<Is>(ports).in_ready <<= ready_arr[Is]), ...);
    }

    template <std::size_t... Is>
    std::array<ch_bool, DEG> out_ready_impl(std::index_sequence<Is...>) const {
        return {ch_bool(std::get<Is>(ports).out_ready.impl())...};
    }

    template <std::size_t... Is>
    void drive_out_impl(const std::array<ch_bool, DEG> &valid_arr,
                        const std::array<ch_uint<kWTotal>, DEG> &payload_arr,
                        std::index_sequence<Is...>) {
        ((std::get<Is>(ports).out_valid <<= valid_arr[Is],
          std::get<Is>(ports).out_payload <<=
              select(valid_arr[Is], payload_arr[Is], ch_uint<kWTotal>(0_d))),
         ...);
    }
};

} // namespace ch::noc

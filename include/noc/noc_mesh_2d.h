#pragma once
// ────────────────────────────────────────────────────────────────
// noc/noc_mesh_2d.h —— NocMesh2D<W,H,Payload> + NocMesh2DBuilder<W,H,Payload>
//
// NocMesh2D：自包含 Component（根 rst_n + MeshLocalPorts 本地口视图成员），
//   内部 W*H 个 NocRouter（Mesh2DXY 策略）+ E↔W / N↔S 邻接 + 边界真实位宽 tie-off；
//   根端口数 = 6*W*H + 1，本地口命名 l{n}_in_* / l{n}_out_*（n = y*W + x）。
// NocMesh2DBuilder：helper（非 Component），宿主声明本地口视图（同 LocalPortsView
//   concept）；与 NocMesh2D 共用同一装配实现。未引出本地口（has_local(n)==false）
//   的节点对子 router 本地口做 p0_in_valid=0 / p0_in_payload=0 / p0_out_ready=1
//   tie-off（真实位宽）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/uint.h"
#include "module.h"
#include "noc/mesh_2d_xy.h"
#include "noc/noc_router.h"
#include "noc/route.h"

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace ch::noc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::core::get_bundle_width;
using ch::core::select;

// 单个节点本地口平铺端口（构造时按字面名 l{n}_* 命名）
template <unsigned N, unsigned WTotal>
struct MeshLocalLinkPort {
    ch_in<ch_bool> in_valid;
    ch_in<ch_uint<WTotal>> in_payload;
    ch_out<ch_bool> in_ready;
    ch_out<ch_bool> out_valid;
    ch_out<ch_uint<WTotal>> out_payload;
    ch_in<ch_bool> out_ready;

    explicit MeshLocalLinkPort(const std::string &pfx =
                                   std::string("l") + std::to_string(N) + "_")
        : in_valid{pfx + "in_valid"},
          in_payload{pfx + "in_payload"},
          in_ready{pfx + "in_ready"},
          out_valid{pfx + "out_valid"},
          out_payload{pfx + "out_payload"},
          out_ready{pfx + "out_ready"} {}
};

// 本地口视图实现（NocMesh2D 的 __io 成员；满足 LocalPortsView concept）
template <unsigned W, unsigned H, typename Payload>
struct MeshLocalPorts {
    static constexpr unsigned kNodeCount = W * H;
    static constexpr unsigned kWTotal = get_bundle_width<Payload>();
    static constexpr bool has_local(unsigned n) { return n < kNodeCount; }

    template <std::size_t... Is>
    static auto make_ports(std::index_sequence<Is...>) {
        return std::tuple<MeshLocalLinkPort<static_cast<unsigned>(Is), kWTotal>...>{};
    }
    using PortsTuple = decltype(make_ports(std::make_index_sequence<kNodeCount>{}));
    PortsTuple ports = make_ports(std::make_index_sequence<kNodeCount>{});

    template <unsigned I>
    auto &port() {
        return std::get<I>(ports);
    }
    template <unsigned I>
    const auto &port() const {
        return std::get<I>(ports);
    }

    ch_stream<ch_uint<kWTotal>> bind_in(unsigned n) {
        ch_stream<ch_uint<kWTotal>> s;
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                 if (static_cast<unsigned>(Is) == n) {
                     s.payload = ch_uint<kWTotal>(port<Is>().in_payload.impl());
                     s.valid = ch_bool(port<Is>().in_valid.impl());
                     s.ready = ch_bool(false);
                 }
             }()),
             ...);
        }(std::make_index_sequence<kNodeCount>{});
        return s;
    }

    void drive_in_ready(unsigned n, const ch_bool &b) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                 if (static_cast<unsigned>(Is) == n) {
                     port<Is>().in_ready <<= b;
                 }
             }()),
             ...);
        }(std::make_index_sequence<kNodeCount>{});
    }

    ch_bool out_ready(unsigned n) {
        ch_bool r(false);
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                 if (static_cast<unsigned>(Is) == n) {
                     r = ch_bool(port<Is>().out_ready.impl());
                 }
             }()),
             ...);
        }(std::make_index_sequence<kNodeCount>{});
        return r;
    }

    void drive_out(unsigned n, const ch_bool &v, const ch_uint<kWTotal> &p) {
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                 if (static_cast<unsigned>(Is) == n) {
                     port<Is>().out_valid <<= v;
                     port<Is>().out_payload <<= select(v, p, ch_uint<kWTotal>(0_d));
                 }
             }()),
             ...);
        }(std::make_index_sequence<kNodeCount>{});
    }
};

// 共用装配实现（NocMesh2D 与 NocMesh2DBuilder 共用）
template <unsigned W, unsigned H, typename Payload, typename ViewT>
struct NocMesh2DAssembly {
    using Route = Mesh2DXY<W, H>;
    using RouterT = NocRouter<Payload, Route>;
    using RouterPortsT = typename Route::template Ports<Payload>;
    static constexpr unsigned kNodeCount = W * H;
    static constexpr unsigned kWTotal = get_bundle_width<Payload>();
    // Mesh2DXY 端口序：0=local 1=E 2=W 3=N 4=S
    static constexpr unsigned kLocal = Route::kLocalPort;
    static constexpr unsigned kE = 1;
    static constexpr unsigned kWPort = 2;
    static constexpr unsigned kNPort = 3;
    static constexpr unsigned kSPort = 4;

    static void build(ViewT &view, const ch_bool &rst_n) {
        static_assert(LocalPortsView<ViewT, Payload>,
                      "noc-mesh: view MUST satisfy LocalPortsView");

        std::vector<std::unique_ptr<ch::ch_module<RouterT, uint32_t>>> r;
        r.reserve(kNodeCount);
        for (unsigned n = 0; n < kNodeCount; ++n) {
            r.push_back(std::make_unique<ch::ch_module<RouterT, uint32_t>>(
                "r" + std::to_string(n), static_cast<uint32_t>(n)));
            r[n]->instance().io().rst_n <<= rst_n;
        }
        auto rports = [&](unsigned n) -> RouterPortsT & {
            return r[n]->instance().io().ports;
        };

        // 1. 本地口（node n ↔ 宿主 l{n}_*；未引出 ⇒ 真实位宽 tie-off）
        for (unsigned n = 0; n < kNodeCount; ++n) {
            auto &lp = rports(n).template port<kLocal>();
            if (view.has_local(n)) {
                auto in = view.bind_in(n);
                lp.in_valid <<= ch_bool(in.valid.impl());
                lp.in_payload <<= ch_uint<kWTotal>(in.payload.impl());
                lp.out_ready <<= view.out_ready(n);
                view.drive_in_ready(n, ch_bool(lp.in_ready.impl()));
                view.drive_out(n, ch_bool(lp.out_valid.impl()),
                               ch_uint<kWTotal>(lp.out_payload.impl()));
            } else {
                tieoff_in(lp);
            }
        }

        // 2. 方向口邻接 / 边界 tie-off
        for (unsigned y = 0; y < H; ++y) {
            for (unsigned x = 0; x < W; ++x) {
                const unsigned n = y * W + x;
                // E↔W
                if (x + 1 < W) {
                    const unsigned e = n + 1;
                    wire_adj(rports(n).template port<kE>(), rports(e).template port<kWPort>());
                    wire_adj(rports(e).template port<kWPort>(), rports(n).template port<kE>());
                } else {
                    tieoff_dir(rports(n).template port<kE>());
                }
                if (x == 0) {
                    tieoff_dir(rports(n).template port<kWPort>());
                }
                // N↔S
                if (y + 1 < H) {
                    const unsigned north = n + W;
                    wire_adj(rports(n).template port<kNPort>(), rports(north).template port<kSPort>());
                    wire_adj(rports(north).template port<kSPort>(), rports(n).template port<kNPort>());
                } else {
                    tieoff_dir(rports(n).template port<kNPort>());
                }
                if (y == 0) {
                    tieoff_dir(rports(n).template port<kSPort>());
                }
            }
        }
    }

private:
    template <unsigned I, unsigned WT>
    static void tieoff_in(NocLinkPort<I, WT> &p) {
        p.in_valid <<= ch_bool(false);
        p.in_payload <<= ch_uint<WT>(0_d);
        p.out_ready <<= ch_bool(true);
    }

    template <unsigned I, unsigned WT>
    static void tieoff_dir(NocLinkPort<I, WT> &p) {
        // 边界方向口：输入侧无邻居 + 输出侧永不接受（真实位宽）
        p.in_valid <<= ch_bool(false);
        p.in_payload <<= ch_uint<WT>(0_d);
        p.out_ready <<= ch_bool(true);
    }

    // A 的 out 侧 → B 的 in 侧 + B 的 out 侧 → A 的 in 侧
    template <unsigned IA, unsigned IB, unsigned WT>
    static void wire_adj(NocLinkPort<IA, WT> &a, NocLinkPort<IB, WT> &b) {
        b.in_valid <<= a.out_valid;
        b.in_payload <<= a.out_payload;
        a.out_ready <<= b.in_ready;
    }
};

// helper（非 Component）：宿主声明本地口面（满足 LocalPortsView）并调用 build
template <unsigned W, unsigned H, typename Payload>
struct NocMesh2DBuilder {
    template <typename ViewT>
    static void build(ViewT &view, const ch_bool &rst_n) {
        NocMesh2DAssembly<W, H, Payload, ViewT>::build(view, rst_n);
    }
};

// Component 形态：根 rst_n + 本地口视图成员（端口名 l{n}_* · 总 6*W*H+1 根）
template <unsigned W, unsigned H, typename Payload>
class NocMesh2D : public ch::Component {
public:
    using Route = Mesh2DXY<W, H>;
    using ViewT = MeshLocalPorts<W, H, Payload>;
    static constexpr unsigned kNodeCount = W * H;
    static constexpr unsigned kWTotal = get_bundle_width<Payload>();
    static constexpr unsigned kDstW = payload_dst_width_v<Payload>;

    static_assert(kWTotal <= 64, "W_TOTAL_GT_64: noc 首期要求 W_total <= 64");
    static_assert(kDstW == Route::kDstWidth,
                  "DST_WIDTH_MISMATCH: Payload dst 位宽 MUST == Mesh2DXY::kDstWidth");
    static_assert(static_cast<uint64_t>(Route::kNodeCount) <=
                      (uint64_t{1} << Route::kDstWidth),
                  "NODE_COUNT_EXCEEDS_DST_W: kNodeCount must fit in kDstWidth");

    __io(ch_in<ch_bool> rst_n{"rst_n"}; ViewT local;)

    explicit NocMesh2D(ch::Component *parent = nullptr,
                       const std::string &name = "noc_mesh_2d")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        NocMesh2DAssembly<W, H, Payload, ViewT>::build(
            io().local, ch_bool(io().rst_n.impl()));
    }
};

} // namespace ch::noc

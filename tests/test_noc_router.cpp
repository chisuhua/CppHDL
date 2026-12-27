// tests/test_noc_router.cpp
//
// noc-routing-layer 判据源（ADR-102 V1–V14 · change A1–A14）：
//   · Route 双模型穷举等价 / XY / 越界 drain
//   · wormhole 锁 / 全驱动 / 复位 / RR / 公平
//   · toy Route 可插拔 / node_id 边界
//   · 端口表 / 协议不透明 / CDG 无环
// 期望值手推（禁抄仿真输出）。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"

#include "ch.hpp"
#include "component.h"
#include "hierarchy_verilog.h"
#include "rtl_emit/manifest.h"
#include "simulator.h"

#include "interconnect/canonical/packet_channel.h"
#include "noc/mesh_2d_xy.h"
#include "noc/noc_mesh_2d.h"
#include "noc/noc_router.h"
#include "noc.h"

#include <array>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::noc;
using namespace ch::interconnect::canonical;

namespace {

std::vector<std::string> product_port_names(const ch::rtl_emit::RtlManifest &m) {
    std::vector<std::string> out;
    for (const auto &p : m.port_table) {
        out.push_back(p.name);
    }
    return out;
}

bool has_name(const std::vector<std::string> &names, const std::string &n) {
    for (const auto &x : names) {
        if (x == n) {
            return true;
        }
    }
    return false;
}

// ── Task 1 端口名探针 ────────────────────────────────────────────────
// 探针目的：确认 `__io( ...; Ports ports; )` 下，Ports 内部构造时写死的
// 端口名（如 "p0_in_valid"）在产物中是否保持原样（而非被外层成员名加前缀）。
struct ProbePorts {
    ch_in<ch_bool> p0_in_valid{"p0_in_valid"};
    ch_in<ch_uint<8>> p0_in_payload{"p0_in_payload"};
    ch_out<ch_bool> p0_in_ready{"p0_in_ready"};
    ch_out<ch_bool> p0_out_valid{"p0_out_valid"};
    ch_out<ch_uint<8>> p0_out_payload{"p0_out_payload"};
    ch_in<ch_bool> p0_out_ready{"p0_out_ready"};
};

class ProbePortsDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; ProbePorts ports;)

    explicit ProbePortsDut(ch::Component *parent = nullptr,
                           const std::string &name = "probe_ports")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // 全驱动：无效拍清零
        io().ports.p0_in_ready <<= ch_bool(true);
        io().ports.p0_out_valid <<= io().ports.p0_in_valid;
        io().ports.p0_out_payload <<= io().ports.p0_in_payload;
    }
};


template <typename Route, unsigned NodeId, unsigned InPort>
class RouteHwProbe : public ch::Component {
public:
    static constexpr unsigned kDW = Route::kDstWidth;
    static constexpr unsigned kSW = Route::kSelW;
    __io(ch_in<ch_uint<kDW>> dst{"dst"}; ch_out<ch_uint<kSW>> sel{"sel"};)

    explicit RouteHwProbe(ch::Component *parent = nullptr,
                          const std::string &name = "route_hw_probe")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().sel <<= Route::select_port(static_cast<uint32_t>(NodeId), InPort,
                                        ch_uint<kDW>(io().dst.impl()));
    }
};

template <typename Route, unsigned NodeId, unsigned InPort>
void check_route_exhaustive(const char *label) {
    using P = RouteHwProbe<Route, NodeId, InPort>;
    ch::ch_device<P> dev;
    ch::Simulator sim(dev.context());
    const unsigned max_dst = (1u << Route::kDstWidth);
    for (unsigned d = 0; d < max_dst; ++d) {
        sim.set_input_value(dev.instance().io().dst, d);
        sim.eval_combinational();
        const uint64_t got =
            static_cast<uint64_t>(sim.get_port_value(dev.instance().io().sel));
        const unsigned ref = Route::route_port(NodeId, InPort, d);
        INFO(label << " node=" << NodeId << " in_port=" << InPort << " dst=" << d);
        REQUIRE(got == static_cast<uint64_t>(ref));
    }
}

} // namespace

TEST_CASE("noc probe: __io nested Ports member keeps inner port names",
          "[noc][probe][ports]") {
    ch::ch_device<ProbePortsDut> dev;
    const auto m =
        ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
    const auto names = product_port_names(m);

    // 期望：端口名保持 Ports 构造时给定的名字（不被 'ports_' 前缀化）
    REQUIRE(has_name(names, "top_p0_in_valid"));
    REQUIRE(has_name(names, "top_p0_in_payload"));
    REQUIRE(has_name(names, "top_p0_in_ready"));
    REQUIRE(has_name(names, "top_p0_out_valid"));
    REQUIRE(has_name(names, "top_p0_out_payload"));
    REQUIRE(has_name(names, "top_p0_out_ready"));
    REQUIRE(has_name(names, "top_rst_n"));

    // 不应出现 ports_ 前缀化形态
    for (const auto &n : names) {
        REQUIRE(n.find("ports_") == std::string::npos);
        REQUIRE(n.find("unnamed_") == std::string::npos);
    }
}

TEST_CASE("noc route: Mesh2DXY scalar/hardware exhaustive equivalence",
          "[noc][route][equiv]") {
    // 2x2 (2幂, DST_W=2)
    check_route_exhaustive<Mesh2DXY<2, 2>, 0, 0>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 0, 1>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 0, 2>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 0, 3>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 0, 4>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 3, 0>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 3, 1>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 3, 2>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 3, 3>("2x2");
    check_route_exhaustive<Mesh2DXY<2, 2>, 3, 4>("2x2");

    // 3x2 (非2幂, DST_W=3, dst 0..7 含越界 6,7)
    check_route_exhaustive<Mesh2DXY<3, 2>, 0, 0>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 0, 1>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 0, 2>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 0, 3>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 0, 4>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 4, 0>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 4, 1>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 4, 2>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 4, 3>("3x2");
    check_route_exhaustive<Mesh2DXY<3, 2>, 4, 4>("3x2");

    // 1x1 (退化, DST_W=1)
    check_route_exhaustive<Mesh2DXY<1, 1>, 0, 0>("1x1");
}

// ── router 判据（Task 4）────────────────────────────────────────────
namespace {

struct NocFields : public ch::core::bundle_base<NocFields> {
    using Self = NocFields;
    ch_uint<8> data;
    CH_BUNDLE_FIELDS_T(data)
};
struct NocExtra : public ch::core::bundle_base<NocExtra> {
    using Self = NocExtra;
    ch_uint<8> sentinel;
    CH_BUNDLE_FIELDS_T(sentinel)
};
using Payload22 =
    ch::interconnect::canonical::PacketChannelPayload<NocFields, NocExtra, 2>;
using Router22Route = Mesh2DXY<2, 2>;
using Router22 = ch::noc::NocRouter<Payload22, Router22Route>;

// 手推布局：fields[7:0] · dst[9:8] · opcode[13:10] · last[14] · extra sentinel[22:15]
// ⇒ W_total = 23
constexpr unsigned kDstOff = 8;
constexpr unsigned kLastOff = 14;
constexpr unsigned kExtraOff = 15;
static_assert(ch::core::get_bundle_width<Payload22>() == 23, "payload width hand-derived");
static_assert(noc_bundle_field_offset<Payload22>("dst") == kDstOff, "dst layout");
static_assert(noc_bundle_field_offset<Payload22>("last") == kLastOff, "last layout");

constexpr uint64_t make_beat(uint64_t data, uint64_t dst, uint64_t opcode, bool last) {
    return (data & 0xFFull) | ((dst & 0x3ull) << kDstOff) |
           ((opcode & 0xFull) << 10) | ((last ? 1ull : 0ull) << kLastOff);
}
constexpr uint64_t make_beat_extra(uint64_t data, uint64_t dst, uint64_t opcode,
                                   bool last, uint64_t extra) {
    return make_beat(data, dst, opcode, last) |
           ((extra & 0xFFull) << kExtraOff);
}

template <typename DevT, unsigned I>
auto &router_port(DevT &dev) {
    return dev.instance().io().ports.template port<I>();
}

template <typename DevT, std::size_t... Is>
void router_idle_inputs_impl(ch::Simulator &sim, DevT &dev, std::index_sequence<Is...>) {
    ((sim.set_input_value(router_port<DevT, static_cast<unsigned>(Is)>(dev).in_valid, 0),
      sim.set_input_value(router_port<DevT, static_cast<unsigned>(Is)>(dev).in_payload, 0),
      sim.set_input_value(router_port<DevT, static_cast<unsigned>(Is)>(dev).out_ready, 0)),
     ...);
}

// file-scope 复位助手（每 TEST_CASE 调用 ⇒ per-case rst_n 驱动义务）
template <typename DevT>
void router_reset(ch::Simulator &sim, DevT &dev) {
    using P = std::remove_reference_t<decltype(dev.instance().io().ports)>;
    constexpr unsigned D = P::kDEG;
    sim.set_input_value(dev.instance().io().rst_n, 0);
    router_idle_inputs_impl(sim, dev, std::make_index_sequence<D>{});
    sim.tick();
    sim.set_input_value(dev.instance().io().rst_n, 1);
    router_idle_inputs_impl(sim, dev, std::make_index_sequence<D>{});
    sim.tick();
}

template <unsigned I, typename DevT>
uint64_t out_v(ch::Simulator &sim, DevT &dev) {
    return static_cast<uint64_t>(sim.get_port_value(router_port<DevT, I>(dev).out_valid));
}
template <unsigned I, typename DevT>
uint64_t out_p(ch::Simulator &sim, DevT &dev) {
    return static_cast<uint64_t>(sim.get_port_value(router_port<DevT, I>(dev).out_payload));
}
template <unsigned I, typename DevT>
uint64_t in_r(ch::Simulator &sim, DevT &dev) {
    return static_cast<uint64_t>(sim.get_port_value(router_port<DevT, I>(dev).in_ready));
}
template <unsigned I, typename DevT>
void set_in(ch::Simulator &sim, DevT &dev, uint64_t valid, uint64_t payload) {
    sim.set_input_value(router_port<DevT, I>(dev).in_valid, valid);
    sim.set_input_value(router_port<DevT, I>(dev).in_payload, payload);
}
template <unsigned I, typename DevT>
void set_out_ready(ch::Simulator &sim, DevT &dev, uint64_t rdy) {
    sim.set_input_value(router_port<DevT, I>(dev).out_ready, rdy);
}

template <typename DevT>
void check_all_idle_zero(ch::Simulator &sim, DevT &dev) {
    using P = std::remove_reference_t<decltype(dev.instance().io().ports)>;
    constexpr unsigned D = P::kDEG;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        (([&] {
             constexpr unsigned I = static_cast<unsigned>(Is);
             REQUIRE(out_v<I>(sim, dev) == 0);
             REQUIRE(out_p<I>(sim, dev) == 0);
         }()),
         ...);
    }(std::make_index_sequence<D>{});
}

template <typename DevT>
void check_others_zero(ch::Simulator &sim, DevT &dev, unsigned only_port) {
    using P = std::remove_reference_t<decltype(dev.instance().io().ports)>;
    constexpr unsigned D = P::kDEG;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        (([&] {
             constexpr unsigned I = static_cast<unsigned>(Is);
             if (I != only_port) {
                 REQUIRE(out_v<I>(sim, dev) == 0);
                 REQUIRE(out_p<I>(sim, dev) == 0);
             }
         }()),
         ...);
    }(std::make_index_sequence<D>{});
}

template <typename DevT>
void check_all_in_ready(ch::Simulator &sim, DevT &dev, uint64_t expected) {
    using P = std::remove_reference_t<decltype(dev.instance().io().ports)>;
    constexpr unsigned D = P::kDEG;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        (([&] {
             constexpr unsigned I = static_cast<unsigned>(Is);
             REQUIRE(in_r<I>(sim, dev) == expected);
         }()),
         ...);
    }(std::make_index_sequence<D>{});
}

} // namespace

// 1) 单拍包 + 空闲全零 + out_valid 不组合依赖 out_ready
namespace {
template <typename DevT>
void router_single_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    check_all_idle_zero(sim, dev);
    REQUIRE(in_r<0>(sim, dev) == 1);

    const uint64_t beat = make_beat(0xA5, 1, 0x3, true); // dst=1 → E(port1)
    set_in<0>(sim, dev, 1, beat);
    set_out_ready<1>(sim, dev, 1);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == beat);
    check_others_zero(sim, dev, 1);

    // out_valid / out_payload 不组合依赖 out_ready
    set_out_ready<1>(sim, dev, 0);
    sim.eval_combinational();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == beat);
    set_out_ready<1>(sim, dev, 1);
    sim.eval_combinational();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == beat);

    set_in<0>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);
    REQUIRE(in_r<0>(sim, dev) == 1);
}
} // namespace

// 2) 背靠背包（连续两拍单拍包 ⇒ 满吞吐 1 beat/拍）
namespace {
template <typename DevT>
void router_b2b_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1);
    const uint64_t a = make_beat(0x11, 1, 0x0, true);
    const uint64_t b = make_beat(0x22, 1, 0x1, true);

    set_in<0>(sim, dev, 1, a);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == a);

    set_in<0>(sim, dev, 1, b);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b);

    set_in<0>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);
}
} // namespace

// 3) 全双工独立：一方向反压不阻塞其它方向
namespace {
template <typename DevT>
void router_fullduplex_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<0>(sim, dev, 0); // 端口 0 输出被反压
    set_out_ready<1>(sim, dev, 1);
    const uint64_t b0 = make_beat(0x30, 0, 0x0, true); // dst=0 → local(port0)
    const uint64_t b1 = make_beat(0x41, 1, 0x0, true); // dst=1 → E(port1)

    set_in<0>(sim, dev, 1, b0);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == b0);

    set_in<0>(sim, dev, 0, 0);
    set_in<1>(sim, dev, 1, b1);
    sim.tick();
    // 端口 0 仍保持（stalled），端口 1 独立推进
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == b0);
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b1);

    set_in<1>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == b0);

    set_out_ready<0>(sim, dev, 1);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0);
    REQUIRE(out_p<0>(sim, dev) == 0);
}
} // namespace

// ── toy Route 可插拔 + node_id 边界（Task 5）────────────────────────
namespace {

// 非对称 toy 策略：DEG=3 · kLocalPort=2 · 方向口索引置换 · kDropPort=3
struct ToyRoute {
    static constexpr unsigned kDEG = 3;
    static constexpr unsigned kLocalPort = 2;
    static constexpr unsigned kDropPort = kDEG;
    static constexpr unsigned kDstWidth = 2;
    static constexpr unsigned kNodeCount = 3;
    static constexpr unsigned kSelW = 2;

    static constexpr unsigned route_port(uint32_t node_id, unsigned /*in_port*/,
                                         uint64_t dst) {
        if (dst >= kNodeCount) {
            return kDropPort;
        }
        if (dst == node_id) {
            return kLocalPort;
        }
        // 方向口索引置换：目标 0 → 端口 1 · 目标 1 → 端口 0
        return (dst == 0) ? 1u : 0u;
    }

    static ch_uint<kSelW> select_port(uint32_t node_id, unsigned in_port,
                                      ch_uint<kDstWidth> dst) {
        ch_uint<kSelW> r = ch_uint<kSelW>(static_cast<uint64_t>(kLocalPort));
        for (unsigned d = 0; d < (1u << kDstWidth); ++d) {
            r = select(dst == ch_uint<kDstWidth>(static_cast<uint64_t>(d)),
                       ch_uint<kSelW>(static_cast<uint64_t>(route_port(node_id, in_port, d))),
                       r);
        }
        return r;
    }

    template <typename Payload>
    using Ports = RoutePorts<Payload, kDEG>;
};

// 宿主要给子 router 传 node_id（DUAL_BACKEND_TEST_PAIR 的 ch_device 无实参）
template <typename Payload, typename Route, uint32_t NodeId>
class RouterWrap : public ch::Component {
public:
    using PortsT = typename Route::template Ports<Payload>;
    __io(ch_in<ch_bool> rst_n{"rst_n"}; PortsT ports;)

    explicit RouterWrap(ch::Component *parent = nullptr,
                        const std::string &name = "router_wrap")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ch::noc::NocRouter<Payload, Route>, uint32_t> inner{
            "inner", static_cast<uint32_t>(NodeId)};
        inner.instance().io().rst_n <<= io().rst_n;
        wire(inner.instance().io().ports, io().ports,
             std::make_index_sequence<PortsT::kDEG>{});
    }

private:
    template <std::size_t... Is>
    static void wire(PortsT &c, PortsT &p, std::index_sequence<Is...>) {
        auto one = [](auto &cp, auto &pp) {
            cp.in_valid <<= pp.in_valid;
            cp.in_payload <<= pp.in_payload;
            cp.out_ready <<= pp.out_ready;
            pp.in_ready <<= cp.in_ready;
            pp.out_valid <<= cp.out_valid;
            pp.out_payload <<= cp.out_payload;
        };
        (one(c.template port<Is>(), p.template port<Is>()), ...);
    }
};

using ToyRouterDut = RouterWrap<Payload22, ToyRoute, 1>;

} // namespace

// 4) 复位清空 + 中途复位丢包 + 复位期 out_valid=0 / in_ready=0
namespace {
template <typename DevT>
void router_reset_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<0>(sim, dev, 1);
    const uint64_t head = make_beat(0x51, 0, 0x2, false);
    set_in<0>(sim, dev, 1, head);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == head);

    // 头拍被消费（last=0）⇒ 锁住端口 0；此时包未完成
    set_in<0>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0); // 包内空泡（已锁 · FIFO 空）
    REQUIRE(out_p<0>(sim, dev) == 0);

    // 中途复位（rst_n=0）⇒ out_valid=0 · in_ready=0 · 清空在途包
    sim.set_input_value(dev.instance().io().rst_n, 0);
    router_idle_inputs_impl(sim, dev, std::make_index_sequence<Router22Route::kDEG>{});
    set_out_ready<0>(sim, dev, 1);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0);
    REQUIRE(out_p<0>(sim, dev) == 0);
    check_all_in_ready(sim, dev, 0);

    // 释放复位 ⇒ 旧包不出现；新包正常
    sim.set_input_value(dev.instance().io().rst_n, 1);
    router_idle_inputs_impl(sim, dev, std::make_index_sequence<Router22Route::kDEG>{});
    sim.tick();
    check_all_idle_zero(sim, dev);
    REQUIRE(in_r<0>(sim, dev) == 1);

    set_out_ready<0>(sim, dev, 1);
    const uint64_t fresh = make_beat(0x62, 0, 0x3, true);
    set_in<0>(sim, dev, 1, fresh);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == fresh);
    set_in<0>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0);
}
} // namespace

// 5) 判别场景 ①：无 stall 头拍直通后插入竞争者（仅 present_na 置锁 ⇒ 必红）
namespace {
template <typename DevT>
void router_lock1_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1); // dst=1 → port 1
    const uint64_t a_head = make_beat(0xA1, 1, 0x1, false);
    const uint64_t a_body = make_beat(0xA2, 1, 0x1, true);
    const uint64_t b_head = make_beat(0xB1, 1, 0x2, true);

    // 仅 p2 有请求（ptr=0 扫描 ⇒ 胜者 p2）
    set_in<2>(sim, dev, 1, a_head);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == a_head);

    // 头拍无 stall 直通（out_ready=1 · last=0）+ 同时送入 p2 body 与 p1 竞争者
    set_in<2>(sim, dev, 1, a_body);
    set_in<1>(sim, dev, 1, b_head);
    sim.tick();
    // 头拍已握手但未 last ⇒ 锁到 p2；body 仍连续发出（不得被 p1 抢）
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == a_body);

    // body last 拍完成 + 竞争者仍在
    set_in<2>(sim, dev, 0, 0);
    set_in<1>(sim, dev, 0, 0);
    sim.tick();
    // last_fire 推进 ptr 到 (2+1)%5=3 ⇒ 仍能组合扫描（回绕）到 p1
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b_head);

    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);
}
} // namespace

// 6) 判别场景 ②：包内空泡期竞争者持续请求（以 out_valid==0 清锁 ⇒ 必红）
namespace {
template <typename DevT>
void router_lock2_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1);
    const uint64_t a_head = make_beat(0xC1, 1, 0x1, false);
    const uint64_t a_body = make_beat(0xC2, 1, 0x1, true);
    const uint64_t b_head = make_beat(0xD1, 1, 0x2, true);

    set_in<2>(sim, dev, 1, a_head);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == a_head);

    // 头拍消费（last=0）⇒ 锁住 p2；p1 竞争者进入 FIFO 持续请求
    set_in<2>(sim, dev, 0, 0);
    set_in<1>(sim, dev, 1, b_head);
    sim.tick();
    // 包内空泡：已锁到 p2 但 p2 FIFO 空 ⇒ out_valid=0（竞争者不得被授予）
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);

    // 竞争者保持（FIFO 中等待），p2 body 到达 ⇒ 仍走 p2
    set_in<1>(sim, dev, 0, 0);
    set_in<2>(sim, dev, 1, a_body);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == a_body);

    set_in<2>(sim, dev, 0, 0);
    sim.tick(); // last_fire ⇒ 解锁 · ptr=3
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b_head);

    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
}
} // namespace

// 7) 判别场景 ③：败者不弹 FIFO（去掉 sel_owner==i 门控 ⇒ 必红）
namespace {
template <typename DevT>
void router_lock3_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1);
    const uint64_t b1 = make_beat(0x71, 1, 0x0, true);
    const uint64_t b2 = make_beat(0x82, 1, 0x1, true);

    set_in<1>(sim, dev, 1, b1);
    set_in<2>(sim, dev, 1, b2);
    sim.tick();
    // ptr=0 扫描 ⇒ 胜者 p1
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b1);

    set_in<1>(sim, dev, 0, 0);
    set_in<2>(sim, dev, 0, 0);
    sim.tick();
    // p1 完成 · 败者 p2 的 beat 必须仍在 FIFO（不得被误弹）
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b2);

    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);
}
} // namespace

// 8) toy Route 可插拔：置换方向口 / kLocalPort=2 / node_id=1 / kDropPort
namespace {
template <typename DevT>
void toy_body(ch::Simulator &sim, DevT &dev) {

    router_reset(sim, dev);

    // dst=0 → 方向口 1（置换）
    const uint64_t b11 = make_beat(0x11, 0, 0x0, true);
    set_in<0>(sim, dev, 1, b11);
    set_out_ready<1>(sim, dev, 1);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b11);
    check_others_zero(sim, dev, 1);
    set_in<0>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<1>(sim, dev) == 0);
    REQUIRE(out_p<1>(sim, dev) == 0);

    // dst=1 == node_id(1) → local 口 2（kLocalPort=2 非 0）
    const uint64_t b22 = make_beat(0x22, 1, 0x0, true);
    set_out_ready<2>(sim, dev, 1);
    set_in<1>(sim, dev, 1, b22);
    sim.tick();
    REQUIRE(out_v<2>(sim, dev) == 1);
    REQUIRE(out_p<2>(sim, dev) == b22);
    check_others_zero(sim, dev, 2);
    set_in<1>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<2>(sim, dev) == 0);
    REQUIRE(out_p<2>(sim, dev) == 0);

    // dst=2 → 方向口 0
    const uint64_t b33 = make_beat(0x33, 2, 0x0, true);
    set_out_ready<0>(sim, dev, 1);
    set_in<2>(sim, dev, 1, b33);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == b33);
    check_others_zero(sim, dev, 0);
    set_in<2>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0);
    REQUIRE(out_p<0>(sim, dev) == 0);

    // dst=3 (kDropPort) → drain · 无输出 · 无错误应答；并发合法包不受扰动
    const uint64_t bdrop = make_beat(0x44, 3, 0x0, true);
    const uint64_t b55 = make_beat(0x55, 2, 0x0, true);
    set_out_ready<0>(sim, dev, 1);
    set_in<0>(sim, dev, 1, bdrop);
    set_in<1>(sim, dev, 1, b55);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 1);
    REQUIRE(out_p<0>(sim, dev) == b55);
    check_others_zero(sim, dev, 0);
    set_in<0>(sim, dev, 0, 0);
    set_in<1>(sim, dev, 0, 0);
    sim.tick();
    REQUIRE(out_v<0>(sim, dev) == 0);
    check_all_idle_zero(sim, dev);
}
} // namespace

// 9) node_id 边界：kNodeCount-1 合法 · kNodeCount 抛 CHFATAL_EXCEPTION
TEST_CASE("noc router: node_id boundary (kNodeCount-1 legal, kNodeCount throws)",
          "[noc][router][nodeid]") {
    using R = ch::noc::NocRouter<Payload22, ToyRoute>;
    using Device = ch::ch_device<R, uint32_t>;
    REQUIRE_NOTHROW([] {
        Device ok(static_cast<uint32_t>(ToyRoute::kNodeCount - 1));
    }());
    auto make_bad = [] {
        Device bad(static_cast<uint32_t>(ToyRoute::kNodeCount));
    };
    REQUIRE_THROWS_AS(make_bad(), std::runtime_error);
}

// ── NocMesh2D 判据（Task 6）────────────────────────────────────────
namespace {

using Payload1 = ch::interconnect::canonical::PacketChannelPayload<NocFields, void, 1>;
using Payload3 = ch::interconnect::canonical::PacketChannelPayload<NocFields, void, 3>;

template <unsigned DST_W>
constexpr uint64_t make_beat_w(uint64_t data, uint64_t dst, uint64_t opcode, bool last) {
    constexpr unsigned dst_off = 8;
    constexpr unsigned op_off = 8 + DST_W;
    constexpr unsigned last_off = 8 + DST_W + 4;
    return (data & 0xFFull) | ((dst & ((1ull << DST_W) - 1)) << dst_off) |
           ((opcode & 0xFull) << op_off) | ((last ? 1ull : 0ull) << last_off);
}
static_assert(noc_bundle_field_offset<Payload1>("dst") == 8, "p1 dst layout");
static_assert(noc_bundle_field_offset<Payload1>("last") == 13, "p1 last layout");
static_assert(noc_bundle_field_offset<Payload3>("dst") == 8, "p3 dst layout");
static_assert(noc_bundle_field_offset<Payload3>("last") == 15, "p3 last layout");
static_assert(ch::core::get_bundle_width<Payload1>() == 14, "p1 width");
static_assert(ch::core::get_bundle_width<Payload3>() == 16, "p3 width");

using Mesh22 = ch::noc::NocMesh2D<2, 2, Payload22>;
using Mesh32 = ch::noc::NocMesh2D<3, 2, Payload3>;
using Mesh12 = ch::noc::NocMesh2D<1, 2, Payload1>;
using Mesh21 = ch::noc::NocMesh2D<2, 1, Payload1>;
using Mesh11 = ch::noc::NocMesh2D<1, 1, Payload1>;

template <typename DevT, unsigned N>
auto &mesh_port(DevT &dev) {
    return dev.instance().io().local.template port<N>();
}
template <unsigned N, typename DevT>
uint64_t mesh_out_v(ch::Simulator &sim, DevT &dev) {
    return static_cast<uint64_t>(sim.get_port_value(mesh_port<DevT, N>(dev).out_valid));
}
template <unsigned N, typename DevT>
uint64_t mesh_out_p(ch::Simulator &sim, DevT &dev) {
    return static_cast<uint64_t>(sim.get_port_value(mesh_port<DevT, N>(dev).out_payload));
}
template <unsigned N, typename DevT>
void mesh_set_in(ch::Simulator &sim, DevT &dev, uint64_t valid, uint64_t payload) {
    sim.set_input_value(mesh_port<DevT, N>(dev).in_valid, valid);
    sim.set_input_value(mesh_port<DevT, N>(dev).in_payload, payload);
}
template <unsigned N, typename DevT>
void mesh_set_out_ready(ch::Simulator &sim, DevT &dev, uint64_t rdy) {
    sim.set_input_value(mesh_port<DevT, N>(dev).out_ready, rdy);
}

template <typename DevT, std::size_t... Is>
void mesh_idle_impl(ch::Simulator &sim, DevT &dev, std::index_sequence<Is...>) {
    ((sim.set_input_value(mesh_port<DevT, static_cast<unsigned>(Is)>(dev).in_valid, 0),
      sim.set_input_value(mesh_port<DevT, static_cast<unsigned>(Is)>(dev).in_payload, 0),
      sim.set_input_value(mesh_port<DevT, static_cast<unsigned>(Is)>(dev).out_ready, 0)),
     ...);
}

// file-scope 复位助手（每 TEST_CASE 调用 ⇒ per-case rst_n 驱动义务）
template <typename DevT>
void mesh_reset(ch::Simulator &sim, DevT &dev) {
    using V = std::remove_reference_t<decltype(dev.instance().io().local)>;
    constexpr unsigned N = V::kNodeCount;
    sim.set_input_value(dev.instance().io().rst_n, 0);
    mesh_idle_impl(sim, dev, std::make_index_sequence<N>{});
    sim.tick();
    sim.set_input_value(dev.instance().io().rst_n, 1);
    mesh_idle_impl(sim, dev, std::make_index_sequence<N>{});
    sim.tick();
}

template <typename DevT>
void mesh_check_idle_zero(ch::Simulator &sim, DevT &dev) {
    using V = std::remove_reference_t<decltype(dev.instance().io().local)>;
    constexpr unsigned N = V::kNodeCount;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        (([&] {
             constexpr unsigned I = static_cast<unsigned>(Is);
             REQUIRE(mesh_out_v<I>(sim, dev) == 0);
             REQUIRE(mesh_out_p<I>(sim, dev) == 0);
         }()),
         ...);
    }(std::make_index_sequence<N>{});
}

template <typename DevT>
void mesh_check_only_valid(ch::Simulator &sim, DevT &dev, unsigned only_node,
                           uint64_t payload) {
    using V = std::remove_reference_t<decltype(dev.instance().io().local)>;
    constexpr unsigned N = V::kNodeCount;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
        (([&] {
             constexpr unsigned I = static_cast<unsigned>(Is);
             if (I == only_node) {
                 REQUIRE(mesh_out_v<I>(sim, dev) == 1);
                 REQUIRE(mesh_out_p<I>(sim, dev) == payload);
             } else {
                 REQUIRE(mesh_out_v<I>(sim, dev) == 0);
                 REQUIRE(mesh_out_p<I>(sim, dev) == 0);
             }
         }()),
         ...);
    }(std::make_index_sequence<N>{});
}

} // namespace

// M1) 2x2 XY 维序：(0,0) node0 → dst=3 (1,1) node3 路径 E→N→local
namespace {
template <typename DevT>
void mesh22_xy_body(ch::Simulator &sim, DevT &dev) {

    mesh_reset(sim, dev);
    mesh_set_out_ready<3>(sim, dev, 1);
    const uint64_t beat = make_beat_w<2>(0x5A, 3, 0x9, true);
    mesh_set_in<0>(sim, dev, 1, beat);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    sim.tick();
    mesh_check_only_valid(sim, dev, 3, beat);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
}
} // namespace

// M2) 2x2 loopback / 西+北折线 (1,0)->(0,1) / 东边界不 wrap
namespace {
template <typename DevT>
void mesh22_xy2_body(ch::Simulator &sim, DevT &dev) {

    mesh_reset(sim, dev);

    // dst==本节点 loopback：node2(0,1) 自身
    mesh_set_out_ready<2>(sim, dev, 1);
    const uint64_t b2 = make_beat_w<2>(0x21, 2, 0x1, true);
    mesh_set_in<2>(sim, dev, 1, b2);
    sim.tick();
    mesh_check_only_valid(sim, dev, 2, b2);
    mesh_set_in<2>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);

    // (1,0) node1 → dst=2 (0,1)：先 W 到 node0，再 N 到 node2
    const uint64_t b3 = make_beat_w<2>(0x32, 2, 0x2, true);
    mesh_set_in<1>(sim, dev, 1, b3);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<1>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    sim.tick();
    mesh_check_only_valid(sim, dev, 2, b3);
    sim.tick(); // l2_out_ready=1 ⇒ 完成并清空
    mesh_check_idle_zero(sim, dev);

    // 东边界节点 node1 loopback（dst==1）：边界不 wrap ⇒ 走本地口
    mesh_set_out_ready<1>(sim, dev, 1);
    const uint64_t b1 = make_beat_w<2>(0x41, 1, 0x3, true);
    mesh_set_in<1>(sim, dev, 1, b1);
    sim.tick();
    mesh_check_only_valid(sim, dev, 1, b1);
    mesh_set_in<1>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
}
} // namespace

// M3) 3x2 越界 dst=6,7 drain + 并发合法包不受扰动 + drop 后 FIFO 已排空
DUAL_BACKEND_TEST_PAIR(Mesh32, "noc mesh 3x2: out-of-range dst 6/7 drain + concurrent legal",
                       "[noc][mesh][drop]", [&]() {
    mesh_reset(sim, dev);
    mesh_set_out_ready<0>(sim, dev, 1);
    mesh_set_out_ready<1>(sim, dev, 1);

    const uint64_t drop6 = make_beat_w<3>(0x66, 6, 0x0, true);
    const uint64_t drop7 = make_beat_w<3>(0x77, 7, 0x0, true);
    const uint64_t legal = make_beat_w<3>(0x55, 0, 0x1, true);
    mesh_set_in<0>(sim, dev, 1, drop6);
    mesh_set_in<1>(sim, dev, 1, drop7);
    mesh_set_in<5>(sim, dev, 1, legal);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    mesh_set_in<1>(sim, dev, 0, 0);
    mesh_set_in<5>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    sim.tick();
    mesh_check_only_valid(sim, dev, 0, legal);
    sim.tick();
    mesh_check_idle_zero(sim, dev);

    // drop beat 已 drain ⇒ l0 新合法包（dst=1）不被旧 beat 阻塞，2 拍到达 node1
    const uint64_t legal2 = make_beat_w<3>(0x88, 1, 0x2, true);
    mesh_set_in<0>(sim, dev, 1, legal2);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_only_valid(sim, dev, 1, legal2);
});

// M4) 退化几何：1x2（W=1）· 2x1（H=1）· 1x1
DUAL_BACKEND_TEST_PAIR(Mesh12, "noc mesh 1x2 (W=1): north/south routing + loopback",
                       "[noc][mesh][degen]", [&]() {
    mesh_reset(sim, dev);
    mesh_set_out_ready<1>(sim, dev, 1);
    const uint64_t b = make_beat_w<1>(0x12, 1, 0x0, true); // node0 → node1 (N)
    mesh_set_in<0>(sim, dev, 1, b);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_only_valid(sim, dev, 1, b);
    mesh_set_out_ready<0>(sim, dev, 1);
    const uint64_t b2 = make_beat_w<1>(0x21, 0, 0x1, true); // node1 → node0 (S)
    mesh_set_in<1>(sim, dev, 1, b2);
    sim.tick(); // node1 push b2（上一拍 l1_out 的 b 同时 fire）
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<1>(sim, dev, 0, 0);
    sim.tick(); // node0 push b2 ⇒ 本地口输出
    mesh_check_only_valid(sim, dev, 0, b2);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
});

DUAL_BACKEND_TEST_PAIR(Mesh21, "noc mesh 2x1 (H=1): east/west routing",
                       "[noc][mesh][degen2]", [&]() {
    mesh_reset(sim, dev);
    mesh_set_out_ready<1>(sim, dev, 1);
    const uint64_t b = make_beat_w<1>(0x34, 1, 0x2, true); // node0 → node1 (E)
    mesh_set_in<0>(sim, dev, 1, b);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_only_valid(sim, dev, 1, b);
    mesh_set_out_ready<0>(sim, dev, 1);
    const uint64_t b2 = make_beat_w<1>(0x43, 0, 0x3, true); // node1 → node0 (W)
    mesh_set_in<1>(sim, dev, 1, b2);
    sim.tick(); // node1 push b2（同时 l1_out 的 b fire）
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<1>(sim, dev, 0, 0);
    sim.tick(); // node0 push b2 ⇒ 本地口输出
    mesh_check_only_valid(sim, dev, 0, b2);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
});

DUAL_BACKEND_TEST_PAIR(Mesh11, "noc mesh 1x1 (DST_W=1): loopback + dst=1 drain",
                       "[noc][mesh][degen1]", [&]() {
    mesh_reset(sim, dev);
    mesh_set_out_ready<0>(sim, dev, 1);
    const uint64_t b = make_beat_w<1>(0x51, 0, 0x0, true);
    mesh_set_in<0>(sim, dev, 1, b);
    sim.tick();
    mesh_check_only_valid(sim, dev, 0, b);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);

    // dst=1（越界 · 1x1 上唯一越界编码）⇒ drain · 无输出
    const uint64_t drop = make_beat_w<1>(0x62, 1, 0x1, true);
    mesh_set_in<0>(sim, dev, 1, drop);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
    mesh_check_idle_zero(sim, dev);
    // drain 后仍可正常 loopback
    mesh_set_in<0>(sim, dev, 1, b);
    sim.tick();
    mesh_check_only_valid(sim, dev, 0, b);
    mesh_set_in<0>(sim, dev, 0, 0);
    sim.tick();
});

// M5) 标量：XY 维序 / 边界不 wrap / 2 幂全编码合法 / 几何↔DST_W 表
TEST_CASE("noc mesh: scalar route legality, boundary no-wrap, geometry DST_W table",
          "[noc][mesh][scalar]") {
    STATIC_REQUIRE(ch::noc::Mesh2DXY<1, 1>::kDstWidth == 1);
    STATIC_REQUIRE(ch::noc::Mesh2DXY<1, 2>::kDstWidth == 1);
    STATIC_REQUIRE(ch::noc::Mesh2DXY<2, 1>::kDstWidth == 1);
    STATIC_REQUIRE(ch::noc::Mesh2DXY<2, 2>::kDstWidth == 2);
    STATIC_REQUIRE(ch::noc::Mesh2DXY<3, 2>::kDstWidth == 3);
    STATIC_REQUIRE(ch::noc::Mesh2DXY<4, 4>::kDstWidth == 4);

    auto boundary_ok = [](unsigned W, unsigned H, unsigned node, unsigned port) -> bool {
        const unsigned x = node % W;
        const unsigned y = node / W;
        switch (port) {
        case 0:
            return true; // local
        case 1:
            return x + 1 < W; // E
        case 2:
            return x > 0; // W
        case 3:
            return y + 1 < H; // N
        case 4:
            return y > 0; // S
        default:
            return false;
        }
    };

    // 2x2（2 幂节点数）：全编码合法、不触边界口
    for (unsigned n = 0; n < 4; ++n) {
        for (unsigned ip = 0; ip < 5; ++ip) {
            for (unsigned d = 0; d < (1u << 2); ++d) {
                const unsigned p = ch::noc::Mesh2DXY<2, 2>::route_port(n, ip, d);
                REQUIRE(p != ch::noc::Mesh2DXY<2, 2>::kDropPort);
                REQUIRE(p < 5);
                REQUIRE(boundary_ok(2, 2, n, p));
            }
        }
    }

    // 3x2（非 2 幂）：dst<6 合法；dst=6,7 越界 ⇒ drop
    for (unsigned n = 0; n < 6; ++n) {
        for (unsigned ip = 0; ip < 5; ++ip) {
            for (unsigned d = 0; d < 6; ++d) {
                const unsigned p = ch::noc::Mesh2DXY<3, 2>::route_port(n, ip, d);
                REQUIRE(p != ch::noc::Mesh2DXY<3, 2>::kDropPort);
                REQUIRE(boundary_ok(3, 2, n, p));
            }
            REQUIRE(ch::noc::Mesh2DXY<3, 2>::route_port(n, ip, 6) ==
                    ch::noc::Mesh2DXY<3, 2>::kDropPort);
            REQUIRE(ch::noc::Mesh2DXY<3, 2>::route_port(n, ip, 7) ==
                    ch::noc::Mesh2DXY<3, 2>::kDropPort);
        }
    }

    // 1x1：dst=0 loopback；dst=1 drop
    REQUIRE(ch::noc::Mesh2DXY<1, 1>::route_port(0, 0, 0) ==
            ch::noc::Mesh2DXY<1, 1>::kLocalPort);
    REQUIRE(ch::noc::Mesh2DXY<1, 1>::route_port(0, 0, 1) ==
            ch::noc::Mesh2DXY<1, 1>::kDropPort);

    // 1x2 / 2x1：1 位 DST_W 两编码全合法
    for (unsigned n = 0; n < 2; ++n) {
        for (unsigned d = 0; d < 2; ++d) {
            REQUIRE(ch::noc::Mesh2DXY<1, 2>::route_port(n, 0, d) !=
                    ch::noc::Mesh2DXY<1, 2>::kDropPort);
            REQUIRE(ch::noc::Mesh2DXY<2, 1>::route_port(n, 0, d) !=
                    ch::noc::Mesh2DXY<2, 1>::kDropPort);
        }
    }

    // XY 维序手推：先 X 后 Y
    REQUIRE(ch::noc::Mesh2DXY<2, 2>::route_port(0, 0, 3) == 1); // (0,0)->(1,1): E
    REQUIRE(ch::noc::Mesh2DXY<2, 2>::route_port(1, 0, 3) == 3); // (1,0)->(1,1): N
    REQUIRE(ch::noc::Mesh2DXY<2, 2>::route_port(2, 0, 3) == 1); // (0,1)->(1,1): E
    REQUIRE(ch::noc::Mesh2DXY<2, 2>::route_port(1, 0, 2) == 2); // (1,0)->(0,1): W
    REQUIRE(ch::noc::Mesh2DXY<2, 2>::route_port(1, 0, 1) == 0); // loopback
}

// ── 端口表断言（Task 6 · 扁平 + 层次化 · Verilator lint）────────────
namespace {

struct ExpectedPort {
    std::string name;
    std::string dir;
    unsigned width;
};

std::vector<ExpectedPort> expected_router_ports(unsigned kdeg, unsigned wtotal) {
    std::vector<ExpectedPort> v;
    v.push_back({"top_rst_n", "input", 1});
    for (unsigned i = 0; i < kdeg; ++i) {
        const std::string p = "top_p" + std::to_string(i) + "_";
        v.push_back({p + "in_valid", "input", 1});
        v.push_back({p + "in_payload", "input", wtotal});
        v.push_back({p + "in_ready", "output", 1});
        v.push_back({p + "out_valid", "output", 1});
        v.push_back({p + "out_payload", "output", wtotal});
        v.push_back({p + "out_ready", "input", 1});
    }
    return v;
}

std::vector<ExpectedPort> expected_mesh_ports(unsigned w, unsigned h, unsigned wtotal) {
    std::vector<ExpectedPort> v;
    v.push_back({"top_rst_n", "input", 1});
    for (unsigned n = 0; n < w * h; ++n) {
        const std::string p = "top_l" + std::to_string(n) + "_";
        v.push_back({p + "in_valid", "input", 1});
        v.push_back({p + "in_payload", "input", wtotal});
        v.push_back({p + "in_ready", "output", 1});
        v.push_back({p + "out_valid", "output", 1});
        v.push_back({p + "out_payload", "output", wtotal});
        v.push_back({p + "out_ready", "input", 1});
    }
    return v;
}

bool expected_has(const std::vector<ExpectedPort> &exp, const std::string &name,
                  const std::string &dir, unsigned width) {
    for (const auto &e : exp) {
        if (e.name == name) {
            return e.dir == dir && e.width == width;
        }
    }
    return false;
}

void check_flat_ports(const ch::rtl_emit::RtlManifest &m,
                      const std::vector<ExpectedPort> &exp) {
    unsigned data = 0;
    unsigned infra = 0;
    for (const auto &p : m.port_table) {
        INFO("port: " << p.name << " dir=" << p.dir << " width=" << p.width
                      << " role=" << p.role);
        REQUIRE(p.name.find("unnamed_") == std::string::npos);
        if (p.role == "data") {
            REQUIRE(expected_has(exp, p.name, p.dir, p.width));
            ++data;
        } else if (p.role == "clock" || p.role == "reset") {
            REQUIRE(p.width == 1);
            ++infra;
        } else {
            FAIL("unexpected port role: " << p.role);
        }
    }
    REQUIRE(data == exp.size());
    REQUIRE(infra == 2);
    REQUIRE(m.port_table.size() == exp.size() + 2);
}

void check_hier_ports(const ch::HierarchyEmitResult &r,
                      const std::vector<ExpectedPort> &exp) {
    unsigned data = 0;
    unsigned infra = 0;
    for (const auto &pp : r.port_provenance) {
        if (pp.module != "top") {
            continue;
        }
        INFO("hier top port: " << pp.port << " input=" << pp.is_input
                               << " width=" << pp.width);
        REQUIRE(pp.port.find("unnamed_") == std::string::npos);
        const std::string dir = pp.is_input ? "input" : "output";
        if (pp.origin == ch::PortProvenanceOrigin::Self) {
            const std::string full = "top_" + pp.port;
            const bool ok = expected_has(exp, full, dir, pp.width) ||
                            expected_has(exp, pp.port, dir, pp.width);
            REQUIRE(ok);
            ++data;
        } else if (pp.origin == ch::PortProvenanceOrigin::ClockReset) {
            REQUIRE(pp.width == 1);
            ++infra;
        } else {
            FAIL("unexpected hierarchy port origin");
        }
    }
    REQUIRE(data == exp.size());
    REQUIRE(infra == 2);
}

} // namespace

TEST_CASE("noc ports: flat + hierarchical port table (router kDEG=5/3 + mesh 2x2)",
          "[noc][ports][hier]") {
    const std::string dir = ch_test::make_temp_dir("_nocports");
    REQUIRE(!dir.empty());

    {
        ch::ch_device<Router22> dev;
        auto m = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
        check_flat_ports(m, expected_router_ports(5, 23));
        const std::string path = dir + "/router22.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("hier router22 error: " << r.error);
        REQUIRE(r.ok);
        check_hier_ports(r, expected_router_ports(5, 23));
        if (ch_test::tool_available("verilator")) {
            auto lint = ch_test::run_tool("verilator --lint-only --top-module top " + path + " 2>&1");
            INFO(lint.stdout_out << lint.stderr_out);
            REQUIRE(lint.exit_code == 0);
        }
    }
    {
        ch::ch_device<ToyRouterDut> dev;
        auto m = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
        check_flat_ports(m, expected_router_ports(3, 23));
        const std::string path = dir + "/toy_router.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("hier toy_router error: " << r.error);
        REQUIRE(r.ok);
        check_hier_ports(r, expected_router_ports(3, 23));
        if (ch_test::tool_available("verilator")) {
            auto lint = ch_test::run_tool("verilator --lint-only --top-module top " + path + " 2>&1");
            INFO(lint.stdout_out << lint.stderr_out);
            REQUIRE(lint.exit_code == 0);
        }
    }
    {
        ch::ch_device<Mesh22> dev;
        auto m = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
        check_flat_ports(m, expected_mesh_ports(2, 2, 23));
        const std::string path = dir + "/mesh22.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("hier mesh22 error: " << r.error);
        REQUIRE(r.ok);
        check_hier_ports(r, expected_mesh_ports(2, 2, 23));
        if (ch_test::tool_available("verilator")) {
            auto lint = ch_test::run_tool("verilator --lint-only --top-module top " + path + " 2>&1");
            INFO(lint.stdout_out << lint.stderr_out);
            REQUIRE(lint.exit_code == 0);
        }

        // 显式成层：W*H 个 router 成为子 module（层次化路径跨 module 端口网）
        // ⚠️ GranularityScope MUST 同时覆盖构造与发射（成层判定在 emit 期求值）
        std::unique_ptr<ch::ch_device<Mesh22>> layered;
        const std::string path2 = dir + "/mesh22_layered.v";
        ch::HierarchyEmitResult r2;
        {
            ch::Component::GranularityScope scope(ch::Granularity::ForceLayer);
            layered = std::make_unique<ch::ch_device<Mesh22>>();
            r2 = ch::toVerilogHierarchical(path2, layered->instance());
        }
        INFO("hier mesh22 layered error: " << r2.error);
        REQUIRE(r2.ok);
        std::vector<std::string> mods;
        for (const auto &pp : r2.port_provenance) {
            bool seen = false;
            for (const auto &m : mods) {
                if (m == pp.module) {
                    seen = true;
                }
            }
            if (!seen) {
                mods.push_back(pp.module);
            }
        }
        REQUIRE(mods.size() > 1);
        if (ch_test::tool_available("verilator")) {
            auto lint = ch_test::run_tool("verilator --lint-only --top-module top " + path2 + " 2>&1");
            INFO(lint.stdout_out << lint.stderr_out);
            REQUIRE(lint.exit_code == 0);
        }
    }
}

// ── NocMesh2DBuilder 宿主视图 + 未引出本地口 tie-off（Task 6）───────
namespace {

// 宿主自声明本地口面：仅引出 node 0（2x1 mesh 的 node 1 本地口未引出 ⇒ tie-off）
template <unsigned W, unsigned H, typename Payload>
class PartialMeshHost : public ch::Component {
public:
    struct View {
        static constexpr unsigned kNodeCount = W * H;
        static constexpr unsigned kWTotal = ch::core::get_bundle_width<Payload>();
        static constexpr bool has_local(unsigned n) { return n == 0; }

        ch_in<ch_bool> l0_in_valid{"l0_in_valid"};
        ch_in<ch_uint<kWTotal>> l0_in_payload{"l0_in_payload"};
        ch_out<ch_bool> l0_in_ready{"l0_in_ready"};
        ch_out<ch_bool> l0_out_valid{"l0_out_valid"};
        ch_out<ch_uint<kWTotal>> l0_out_payload{"l0_out_payload"};
        ch_in<ch_bool> l0_out_ready{"l0_out_ready"};

        ch_stream<ch_uint<kWTotal>> bind_in(unsigned n) {
            ch_stream<ch_uint<kWTotal>> s;
            if (n == 0) {
                s.payload = ch_uint<kWTotal>(l0_in_payload.impl());
                s.valid = ch_bool(l0_in_valid.impl());
                s.ready = ch_bool(false);
            }
            return s;
        }
        void drive_in_ready(unsigned n, const ch_bool &b) {
            if (n == 0) {
                l0_in_ready <<= b;
            }
        }
        ch_bool out_ready(unsigned n) {
            return (n == 0) ? ch_bool(l0_out_ready.impl()) : ch_bool(false);
        }
        void drive_out(unsigned n, const ch_bool &v, const ch_uint<kWTotal> &p) {
            if (n == 0) {
                l0_out_valid <<= v;
                l0_out_payload <<= select(v, p, ch_uint<kWTotal>(0_d));
            }
        }
    };

    __io(ch_in<ch_bool> rst_n{"rst_n"}; View local;)

    explicit PartialMeshHost(ch::Component *parent = nullptr,
                             const std::string &name = "partial_mesh_host")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::noc::NocMesh2DBuilder<W, H, Payload>::build(
            io().local, ch_bool(io().rst_n.impl()));
    }
};

using PartialHost21 = PartialMeshHost<2, 1, Payload1>;

} // namespace

TEST_CASE("noc mesh builder: host view + unexposed local node tie-off",
          "[noc][mesh][builder]") {
    // 端口表：只有 l0_*（未引出 node 1 的本地口）
    {
        ch::ch_device<PartialHost21> dev;
        auto m = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
        check_flat_ports(m, expected_mesh_ports(1, 1, 14));
        const std::string dir = ch_test::make_temp_dir("_nocbuilder");
        REQUIRE(!dir.empty());
        const std::string path = dir + "/partial_host21.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("hier partial_host21 error: " << r.error);
        REQUIRE(r.ok);
        check_hier_ports(r, expected_mesh_ports(1, 1, 14));
        if (ch_test::tool_available("verilator")) {
            auto lint = ch_test::run_tool("verilator --lint-only --top-module top " + path + " 2>&1");
            INFO(lint.stdout_out << lint.stderr_out);
            REQUIRE(lint.exit_code == 0);
        }
    }
    // 行为：node0 loopback（dst=0）正常
    {
        ch::ch_device<PartialHost21> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0);
        sim.set_input_value(io.local.l0_in_valid, 0);
        sim.set_input_value(io.local.l0_in_payload, 0);
        sim.set_input_value(io.local.l0_out_ready, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        sim.set_input_value(io.local.l0_out_ready, 1);
        const uint64_t b = make_beat_w<1>(0x77, 0, 0x1, true);
        sim.set_input_value(io.local.l0_in_valid, 1);
        sim.set_input_value(io.local.l0_in_payload, b);
        sim.tick();
        REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.local.l0_out_valid)) == 1);
        REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.local.l0_out_payload)) == b);
        sim.set_input_value(io.local.l0_in_valid, 0);
        sim.set_input_value(io.local.l0_in_payload, 0);
        sim.tick();
        REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.local.l0_out_valid)) == 0);
    }
}

// ── Task 7：协议不透明 / 公平 / CDG ─────────────────────────────────
// ① 协议不透明：16 opcode × 非零 fields/extra 哨兵 · 多拍+反压逐拍逐位一致
namespace {

template <typename DevT>
void opacity_body(ch::Simulator &sim, DevT &dev) {
    router_reset(sim, dev);
    for (unsigned op = 0; op < 16; ++op) {
        const uint64_t beat =
            make_beat_extra(0xA0 | op, 1, op, true, 0x60 | op);
        set_out_ready<1>(sim, dev, 0);
        set_in<0>(sim, dev, 1, beat);
        sim.tick();
        set_in<0>(sim, dev, 0, 0);
        REQUIRE(out_v<1>(sim, dev) == 1);
        REQUIRE(out_p<1>(sim, dev) == beat);
        check_others_zero(sim, dev, 1);
        // 反压保持：payload/valid 逐位不变
        sim.tick();
        REQUIRE(out_v<1>(sim, dev) == 1);
        REQUIRE(out_p<1>(sim, dev) == beat);
        set_out_ready<1>(sim, dev, 1);
        sim.tick();
        REQUIRE(out_v<1>(sim, dev) == 0);
        REQUIRE(out_p<1>(sim, dev) == 0);
    }

    // 多拍 + 反压：3 beat（不同 opcode/fields/extra）· dst 不改写
    auto push_and_check = [&](uint64_t b) {
        set_out_ready<1>(sim, dev, 0);
        set_in<0>(sim, dev, 1, b);
        sim.tick();
        set_in<0>(sim, dev, 0, 0);
        REQUIRE(out_v<1>(sim, dev) == 1);
        REQUIRE(out_p<1>(sim, dev) == b);
        check_others_zero(sim, dev, 1);
        sim.tick(); // 反压保持一拍
        REQUIRE(out_p<1>(sim, dev) == b);
        set_out_ready<1>(sim, dev, 1);
        sim.tick();
        REQUIRE(out_v<1>(sim, dev) == 0);
    };
    push_and_check(make_beat_extra(0x11, 1, 3, false, 0x81));
    push_and_check(make_beat_extra(0x22, 1, 8, false, 0x92));
    push_and_check(make_beat_extra(0x33, 1, 15, true, 0xA3));
}

} // namespace


// ② hop-local 公平：ΔC_o = C_o(t_fire) − C_o(t) ≤ kDEG（含间歇第三者 + 在途锁包）
namespace {

template <typename DevT>
void fairness_body(ch::Simulator &sim, DevT &dev) {
    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1); // 输出 1 恒就绪 · 所有输入 dst=1
    constexpr unsigned kP = 5;
    struct Src {
        bool outstanding = false;
        uint64_t payload = 0;
        unsigned c_start = 0;
        unsigned pkt_pos = 0;
        unsigned pkt_len = 0;
        uint64_t pkt[2] = {0, 0};
        unsigned accepted = 0;
        unsigned delivered = 0;
    };
    std::array<Src, kP> st{};
    unsigned completed = 0;
    unsigned max_delta = 0;

    auto drive_in = [&](unsigned i, uint64_t v, uint64_t pl) {
        switch (i) {
        case 0: set_in<0>(sim, dev, v, pl); break;
        case 1: set_in<1>(sim, dev, v, pl); break;
        case 2: set_in<2>(sim, dev, v, pl); break;
        case 3: set_in<3>(sim, dev, v, pl); break;
        case 4: set_in<4>(sim, dev, v, pl); break;
        }
    };
    auto read_in_ready = [&](unsigned i) -> uint64_t {
        switch (i) {
        case 0: return in_r<0>(sim, dev);
        case 1: return in_r<1>(sim, dev);
        case 2: return in_r<2>(sim, dev);
        case 3: return in_r<3>(sim, dev);
        case 4: return in_r<4>(sim, dev);
        default: return 0;
        }
    };

    auto step_offer = [&](unsigned t) {
        std::array<bool, kP> offered{};
        std::array<uint64_t, kP> opayload{};
        for (unsigned i = 0; i < kP; ++i) {
            if (st[i].outstanding) {
                continue;
            }
            if (i == 2) {
                if (st[2].pkt_pos >= st[2].pkt_len) {
                    st[2].pkt_len = 2;
                    st[2].pkt_pos = 0;
                    st[2].pkt[0] = make_beat(0x10 | 2, 1, 0x0, false);
                    st[2].pkt[1] = make_beat(0x10 | 2, 1, 0x0, true);
                }
                offered[2] = true;
                opayload[2] = st[2].pkt[st[2].pkt_pos];
            } else if (i == 4) {
                if (t % 4 == 0) {
                    offered[4] = true;
                    opayload[4] = make_beat(0x10 | 4, 1, 0x0, true);
                }
            } else {
                offered[i] = true;
                opayload[i] = make_beat(0x10 | i, 1, 0x0, true);
            }
        }
        for (unsigned i = 0; i < kP; ++i) {
            drive_in(i, offered[i] ? 1 : 0, offered[i] ? opayload[i] : 0);
        }
        sim.eval_combinational();
        for (unsigned i = 0; i < kP; ++i) {
            if (offered[i]) {
                REQUIRE(read_in_ready(i) == 1);
            }
        }
        const bool complete = out_v<1>(sim, dev) == 1;
        const uint64_t outp = out_p<1>(sim, dev);
        if (complete) {
            const unsigned src = static_cast<unsigned>(outp & 0xFull);
            REQUIRE(src < kP);
            REQUIRE(st[src].outstanding);
            REQUIRE(outp == st[src].payload);
            const unsigned delta = completed - st[src].c_start;
            REQUIRE(delta <= 5); // kDEG = 5
            if (delta > max_delta) {
                max_delta = delta;
            }
            st[src].outstanding = false;
            st[src].delivered++;
            check_others_zero(sim, dev, 1);
        }
        sim.tick();
        const unsigned c_after = completed + (complete ? 1u : 0u);
        for (unsigned i = 0; i < kP; ++i) {
            if (offered[i]) {
                st[i].outstanding = true;
                st[i].payload = opayload[i];
                st[i].c_start = c_after;
                st[i].accepted++;
                if (i == 2) {
                    st[2].pkt_pos++;
                }
            }
        }
        completed = c_after;
    };

    for (unsigned t = 1; t <= 120; ++t) {
        step_offer(t);
    }
    // 排空在途 beat（p2 若停在多拍包中间 ⇒ 补完剩余 beat 以释放 framing 锁）
    unsigned drain_ticks = 0;
    unsigned drain_completed = 0;
    for (unsigned t = 0; t < 80; ++t) {
        drain_ticks++;
        const bool offer2 = !st[2].outstanding && st[2].pkt_pos < st[2].pkt_len;
        const uint64_t pl2 = offer2 ? st[2].pkt[st[2].pkt_pos] : 0;
        for (unsigned i = 0; i < kP; ++i) {
            if (i == 2 && offer2) {
                drive_in(2, 1, pl2);
            } else {
                drive_in(i, 0, 0);
            }
        }
        sim.eval_combinational();
        const bool complete = out_v<1>(sim, dev) == 1;
        if (complete) {
            const uint64_t outp = out_p<1>(sim, dev);
            const unsigned src = static_cast<unsigned>(outp & 0xFull);
            REQUIRE(src < kP);
            REQUIRE(st[src].outstanding);
            REQUIRE(outp == st[src].payload);
            const unsigned delta = completed - st[src].c_start;
            REQUIRE(delta <= 5);
            if (delta > max_delta) {
                max_delta = delta;
            }
            st[src].outstanding = false;
            st[src].delivered++;
        }
        sim.tick();
        const unsigned c_after = completed + (complete ? 1u : 0u);
        if (offer2) {
            st[2].outstanding = true;
            st[2].payload = pl2;
            st[2].c_start = c_after;
            st[2].accepted++;
            st[2].pkt_pos++;
        }
        completed = c_after;
        if (complete) {
            drain_completed++;
        }
        bool any = false;
        for (unsigned i = 0; i < kP; ++i) {
            any = any || st[i].outstanding;
        }
        if (!any && st[2].pkt_pos >= st[2].pkt_len) {
            break;
        }
    }
    unsigned accepted_total = 0;
    unsigned delivered_total = 0;
    sim.eval_combinational();
    INFO("after drain out_v1=" << out_v<1>(sim, dev)
                               << " out_p1=" << out_p<1>(sim, dev)
                               << " completed=" << completed
                               << " drain_ticks=" << drain_ticks
                               << " drain_completed=" << drain_completed);
    for (unsigned i = 0; i < kP; ++i) {
        INFO("fair src " << i << " accepted=" << st[i].accepted
                         << " delivered=" << st[i].delivered
                         << " outstanding=" << st[i].outstanding
                         << " payload=" << st[i].payload
                         << " pkt_pos=" << st[i].pkt_pos << " pkt_len=" << st[i].pkt_len);
        REQUIRE(st[i].accepted > 0);
        REQUIRE(st[i].delivered == st[i].accepted);
        accepted_total += st[i].accepted;
        delivered_total += st[i].delivered;
    }
    REQUIRE(delivered_total == accepted_total);
    REQUIRE(max_delta <= 5);
}

} // namespace


// ③ CDG 无环（测试级判据 · host 标量 route_port 枚举全 dst）
namespace {

template <unsigned W, unsigned H>
bool mesh_neighbor_of(unsigned n, unsigned port, unsigned &out_n) {
    const unsigned x = n % W;
    const unsigned y = n / W;
    switch (port) {
    case 1:
        if (x + 1 < W) {
            out_n = y * W + x + 1;
            return true;
        }
        return false;
    case 2:
        if (x > 0) {
            out_n = y * W + x - 1;
            return true;
        }
        return false;
    case 3:
        if (y + 1 < H) {
            out_n = (y + 1) * W + x;
            return true;
        }
        return false;
    case 4:
        if (y > 0) {
            out_n = (y - 1) * W + x;
            return true;
        }
        return false;
    default:
        return false;
    }
}

// 方向级 CDG：顶点 = LinkIn(n,i) / LocalIn(n) / Eject(n) / Drop(n)。
// 从每个 LocalIn(s) × 全可编码 dst 沿 route_port 模拟路径建边（可达依赖），
// 同时校验「边界口无非法出边」（方向口无邻居 ⇒ 策略违规）；DFS 断无环。
template <unsigned W, unsigned H, typename Route>
bool cdg_acyclic() {
    constexpr unsigned N = W * H;
    constexpr unsigned DEG = Route::kDEG;
    constexpr unsigned kStride = DEG + 3;
    auto vid_link = [&](unsigned n, unsigned p) { return static_cast<int>(n * kStride + p); };
    auto vid_local = [&](unsigned n) { return static_cast<int>(n * kStride + DEG); };
    auto vid_eject = [&](unsigned n) {
        return static_cast<int>(n * kStride + DEG + 1);
    };
    auto vid_drop = [&](unsigned n) { return static_cast<int>(n * kStride + DEG + 2); };
    const unsigned V = N * kStride;
    std::vector<std::vector<int>> adj(V);
    auto add_edge = [&](int a, int b) { adj[a].push_back(b); };
    auto opp = [](unsigned p) -> unsigned {
        return p == 1 ? 2 : p == 2 ? 1 : p == 3 ? 4 : p == 4 ? 3 : 0;
    };

    for (unsigned s = 0; s < N; ++s) {
        for (unsigned dst = 0; dst < (1u << Route::kDstWidth); ++dst) {
            unsigned cur = s;
            unsigned in_port = Route::kLocalPort;
            int u = vid_local(s);
            unsigned steps = 0;
            while (true) {
                const unsigned o =
                    Route::route_port(static_cast<uint32_t>(cur), in_port, dst);
                if (o == Route::kDropPort) {
                    add_edge(u, vid_drop(cur));
                    break;
                }
                if (o == Route::kLocalPort) {
                    add_edge(u, vid_eject(cur));
                    break;
                }
                if (o >= DEG) {
                    return false;
                }
                unsigned nxt = 0;
                if (!mesh_neighbor_of<W, H>(cur, o, nxt)) {
                    return false; // 边界口非法出边（策略违规）
                }
                const unsigned nxt_in = opp(o);
                if (nxt_in == 0) {
                    return false;
                }
                const int v = vid_link(nxt, nxt_in);
                add_edge(u, v);
                u = v;
                cur = nxt;
                in_port = nxt_in;
                if (++steps > 4 * N + 8) {
                    return false; // 路径自身成环
                }
            }
        }
    }

    std::vector<int> color(V, 0);
    std::function<bool(int)> dfs = [&](int x) -> bool {
        color[x] = 1;
        for (int y : adj[x]) {
            if (color[y] == 1) {
                return false; // back edge ⇒ cycle
            }
            if (color[y] == 0 && !dfs(y)) {
                return false;
            }
        }
        color[x] = 2;
        return true;
    };
    for (unsigned i = 0; i < V; ++i) {
        if (color[i] == 0 && !dfs(static_cast<int>(i))) {
            return false;
        }
    }
    return true;
}

// 投毒：环转向 toy Route（0-E→1-N→3-W→2-S→0 无限环）
struct CyclicRoute {
    static constexpr unsigned kDEG = 5;
    static constexpr unsigned kLocalPort = 0;
    static constexpr unsigned kDropPort = 5;
    static constexpr unsigned kDstWidth = 2;
    static constexpr unsigned kNodeCount = 4;
    static constexpr unsigned kSelW = 3;
    static constexpr unsigned route_port(uint32_t node_id, unsigned /*in_port*/,
                                         uint64_t /*dst*/) {
        switch (node_id) {
        case 0:
            return 1; // E
        case 1:
            return 3; // N
        case 3:
            return 2; // W
        case 2:
            return 4; // S
        default:
            return kDropPort;
        }
    }
};

// 投毒：边界口非法出边（恒返回 E）
struct BoundaryBadRoute {
    static constexpr unsigned kDEG = 5;
    static constexpr unsigned kLocalPort = 0;
    static constexpr unsigned kDropPort = 5;
    static constexpr unsigned kDstWidth = 2;
    static constexpr unsigned kNodeCount = 4;
    static constexpr unsigned kSelW = 3;
    static constexpr unsigned route_port(uint32_t /*node_id*/, unsigned /*in_port*/,
                                         uint64_t /*dst*/) {
        return 1; // E（东边界节点没有东邻居 ⇒ 非法出边）
    }
};

} // namespace

TEST_CASE("noc mesh: direction-level CDG acyclic (Mesh2DXY) + poison routes red",
          "[noc][mesh][cdg]") {
    REQUIRE(cdg_acyclic<2, 2, ch::noc::Mesh2DXY<2, 2>>());
    REQUIRE(cdg_acyclic<3, 2, ch::noc::Mesh2DXY<3, 2>>());
    REQUIRE(cdg_acyclic<1, 2, ch::noc::Mesh2DXY<1, 2>>());
    REQUIRE(cdg_acyclic<2, 1, ch::noc::Mesh2DXY<2, 1>>());
    REQUIRE(cdg_acyclic<1, 1, ch::noc::Mesh2DXY<1, 1>>());
    REQUIRE_FALSE(cdg_acyclic<2, 2, CyclicRoute>());
    REQUIRE_FALSE(cdg_acyclic<2, 2, BoundaryBadRoute>());
}

namespace {

// 指针空闲不空转：ptr 初值 0 · 4 拍空闲后 p0/p1 同时请求 ⇒ p0 应胜出
template <typename DevT>
void router_ptr_idle_body(ch::Simulator &sim, DevT &dev) {
    router_reset(sim, dev);
    set_out_ready<1>(sim, dev, 1);
    for (int t = 0; t < 4; ++t) {
        sim.tick();
    }
    const uint64_t b0 = make_beat(0xE0, 1, 0x0, true);
    const uint64_t b1 = make_beat(0xE1, 1, 0x0, true);
    set_in<0>(sim, dev, 1, b0);
    set_in<1>(sim, dev, 1, b1);
    sim.tick();
    set_in<0>(sim, dev, 0, 0);
    set_in<1>(sim, dev, 0, 0);
    REQUIRE(out_v<1>(sim, dev) == 1);
    REQUIRE(out_p<1>(sim, dev) == b0);
}

} // namespace

// ── 合并后的双后端 contract suite（每个 DUT 类型只做一次 Verilator 编译）──
DUAL_BACKEND_TEST_PAIR(
    Router22, "noc router: contract suite (single/b2b/fullduplex/reset/lock/fair/opacity)",
    "[noc][router][suite]", [&]() {
        router_reset(sim, dev);
        router_single_body(sim, dev);
        router_b2b_body(sim, dev);
        router_fullduplex_body(sim, dev);
        router_reset_body(sim, dev);
        router_lock1_body(sim, dev);
        router_lock2_body(sim, dev);
        router_lock3_body(sim, dev);
        router_ptr_idle_body(sim, dev);
        opacity_body(sim, dev);
        fairness_body(sim, dev);
    });

DUAL_BACKEND_TEST_PAIR(ToyRouterDut, "noc router: toy Route permutation + drop drain",
                       "[noc][router][toy]", [&]() {
                           router_reset(sim, dev);
                           toy_body(sim, dev);
                       });

DUAL_BACKEND_TEST_PAIR(
    Mesh22, "noc mesh 2x2: XY routing + loopback/west-north/boundary",
    "[noc][mesh][xy]", [&]() {
        mesh_reset(sim, dev);
        mesh22_xy_body(sim, dev);
        mesh22_xy2_body(sim, dev);
    });

// tests/test_interconnect_stream_link.cpp
//
// P0c：StreamLink 规范 beat + 真实 AXI4-Stream 适配器判据（A2b）。
// 手推：AXI4-Stream 握手/反压直通；TLAST 末拍；stall 期 payload 不变；
// 可选 sideband 缺省 = keep all-ones / strb all-ones / user 0；
// sideband 开启时逐位透传；无 TLAST 多拍配置在 `StreamLinkFraming` 编译期拒收（见 compile_fail）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "component.h"
#include "device.h"
#include "interconnect/canonical/stream_link.h"
#include "interconnect/proto/axi4_stream/axi4_stream_adapter.h"
#include "interconnect/proto/axi4_stream/axi4_stream_ports.h"
#include "simulator.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

template <bool HK, bool HS, bool HU>
class Axi4StreamDut : public ch::Component {
public:
    using Sink = Axi4StreamSinkPorts<32, 4, HK, HS, HU>;
    using Source = Axi4StreamSourcePorts<32, 4, HK, HS, HU>;
    using Adapter = Axi4StreamAdapter<32, 4, HK, HS, HU>;
    __io(Sink sink{"sink_"}; Source src{"src_"};
         ch_out<ch_uint<4>> dbg_keep; ch_out<ch_uint<4>> dbg_strb;
         ch_out<ch_bool> dbg_user;)
    Axi4StreamDut(ch::Component *parent = nullptr, const std::string &name = "axi4_stream_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_stream<StreamLinkBeat<32, 4>> link;
        Adapter::sink_in(io().sink, link);
        io().dbg_keep = link.payload.keep;
        io().dbg_strb = link.payload.strb;
        io().dbg_user = link.payload.user;
        Adapter::link_to_source(link, io().src);
        Adapter::sink_out(io().sink, link);
    }
};

template <typename SimT, typename P> inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

inline void clear_sink(ch::Simulator &sim, Axi4StreamSinkPorts<32, 4> &p) {
    sim.set_input_value(p.tdata, 0);
    sim.set_input_value(p.tvalid, 0);
    sim.set_input_value(p.tlast, 0);
}
inline void clear_source(ch::Simulator &sim, Axi4StreamSourcePorts<32, 4> &p) {
    sim.set_input_value(p.tready, 0);
}

template <bool HK, bool HS, bool HU>
inline void clear_opt_sink(ch::Simulator &sim,
                           Axi4StreamSinkPorts<32, 4, HK, HS, HU> &p) {
    if constexpr (HK) sim.set_input_value(p.tkeep, 0);
    if constexpr (HS) sim.set_input_value(p.tstrb, 0);
    if constexpr (HU) sim.set_input_value(p.tuser, 0);
}

} // namespace

TEST_CASE("axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults",
          "[interconnect][stream_link][axi4_stream]") {
    ch::ch_device<Axi4StreamDut<false, false, false>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.sink.tdata, 0);
    sim.set_input_value(io.sink.tvalid, 0);
    sim.set_input_value(io.sink.tlast, 0);
    sim.set_input_value(io.src.tready, 0);
    sim.tick();

    // beat0：valid=1, last=0；下游未就绪 ⇒ 反压；缺省 sideband 常量
    sim.set_input_value(io.sink.tdata, 0x11);
    sim.set_input_value(io.sink.tvalid, 1);
    sim.set_input_value(io.sink.tlast, 0);
    sim.set_input_value(io.src.tready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.src.tvalid) == 1);
    REQUIRE(pv(sim, io.src.tdata) == 0x11);
    REQUIRE(pv(sim, io.src.tlast) == 0);
    REQUIRE(pv(sim, io.sink.tready) == 0);
    REQUIRE(pv(sim, io.dbg_keep) == 0xF);
    REQUIRE(pv(sim, io.dbg_strb) == 0xF);
    REQUIRE(pv(sim, io.dbg_user) == 0);
    sim.tick();
    // stall 期 payload 保持不变
    sim.eval_combinational();
    REQUIRE(pv(sim, io.src.tvalid) == 1);
    REQUIRE(pv(sim, io.src.tdata) == 0x11);
    REQUIRE(pv(sim, io.src.tlast) == 0);

    // 下游就绪 ⇒ 握手完成
    sim.set_input_value(io.src.tready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.sink.tready) == 1);
    REQUIRE(pv(sim, io.src.tvalid) == 1);
    REQUIRE(pv(sim, io.src.tdata) == 0x11);
    sim.tick();

    // beat1：last=1 末拍
    sim.set_input_value(io.sink.tdata, 0x22);
    sim.set_input_value(io.sink.tlast, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.src.tvalid) == 1);
    REQUIRE(pv(sim, io.src.tdata) == 0x22);
    REQUIRE(pv(sim, io.src.tlast) == 1);
    REQUIRE(pv(sim, io.sink.tready) == 1);
    sim.tick();

    sim.set_input_value(io.sink.tvalid, 0);
    sim.set_input_value(io.sink.tlast, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.src.tvalid) == 0);
}

TEST_CASE("axi4_stream - optional sideband pass-through (keep/strb/user)",
          "[interconnect][stream_link][axi4_stream]") {
    ch::ch_device<Axi4StreamDut<true, true, true>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.sink.tdata, 0);
    sim.set_input_value(io.sink.tvalid, 0);
    sim.set_input_value(io.sink.tlast, 0);
    clear_opt_sink(sim, io.sink);
    sim.set_input_value(io.src.tready, 0);
    sim.tick();

    sim.set_input_value(io.sink.tdata, 0x33);
    sim.set_input_value(io.sink.tvalid, 1);
    sim.set_input_value(io.sink.tlast, 1);
    sim.set_input_value(io.sink.tkeep, 0x5);
    sim.set_input_value(io.sink.tstrb, 0x3);
    sim.set_input_value(io.sink.tuser, 1);
    sim.set_input_value(io.src.tready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.dbg_keep) == 0x5);
    REQUIRE(pv(sim, io.dbg_strb) == 0x3);
    REQUIRE(pv(sim, io.dbg_user) == 1);
    REQUIRE(pv(sim, io.src.tdata) == 0x33);
    REQUIRE(pv(sim, io.src.tlast) == 1);
    REQUIRE(pv(sim, io.src.tkeep) == 0x5);
    REQUIRE(pv(sim, io.src.tstrb) == 0x3);
    REQUIRE(pv(sim, io.src.tuser) == 1);
    REQUIRE(pv(sim, io.sink.tready) == 1);
    sim.tick();
}

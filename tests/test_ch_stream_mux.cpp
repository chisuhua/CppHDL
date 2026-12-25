// tests/test_ch_stream_mux.cpp
//
// ADR-100 · change `stream-component-library-2026-12`：
//   `ChStreamMux<N, T>`（`chlib::stream_mux` 的薄 Component 包装）的判据。
//
// 手推期望（权威 = ADR-100 D4 + `include/chlib/stream.h:1093-1154`）：
//   · `in[i].ready == (select == i) & out_ready`
//   · `out_valid == in[select].valid`（越界 ⇒ 0）
//   · `out_payload == in[select].payload`
//   · `select ∉ [0,N)` ⇒ `out_valid == 0` 且全部 `in[i]_ready == 0`（仅 N=3 有越界编码）
//   · 普通 select 是组合语义：stall 期改 select ⇒ 输出改选（本库不得加 select 锁存）
//
// ⚠️ 期望值全部手推（禁抄仿真输出）。核心判据走 `DUAL_BACKEND_TEST_PAIR`。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "dual_backend_fixture.h"
#include "rtl_emit/manifest.h"
#include "simulator.h"

#include "ch-stream/ch_stream_mux.h"

#include <string>
#include <vector>

using namespace ch::core;

namespace {

using Mux2 = ch::ch_stream_component::ChStreamMux<2, ch_uint<8>>;
using Mux3 = ch::ch_stream_component::ChStreamMux<3, ch_uint<8>>;
using Mux4 = ch::ch_stream_component::ChStreamMux<4, ch_uint<8>>;
using Mux8 = ch::ch_stream_component::ChStreamMux<8, ch_uint<8>>;

uint64_t pv(ch::Simulator &sim, auto &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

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

} // namespace

// ── Task 2 / V3：端口面（产物面 + 平铺访问形态）────────────────────────
TEST_CASE("ch-stream mux: flat named ports (no unnamed_*)",
          "[ch-stream][ports]") {
    ch::ch_device<Mux4> dev;
    const auto m =
        ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
    const auto names = product_port_names(m);

    REQUIRE(has_name(names, "top_in0_payload"));
    REQUIRE(has_name(names, "top_in0_valid"));
    REQUIRE(has_name(names, "top_in0_ready"));
    REQUIRE(has_name(names, "top_in1_payload"));
    REQUIRE(has_name(names, "top_in1_valid"));
    REQUIRE(has_name(names, "top_in1_ready"));
    REQUIRE(has_name(names, "top_in2_payload"));
    REQUIRE(has_name(names, "top_in2_valid"));
    REQUIRE(has_name(names, "top_in2_ready"));
    REQUIRE(has_name(names, "top_in3_payload"));
    REQUIRE(has_name(names, "top_in3_valid"));
    REQUIRE(has_name(names, "top_in3_ready"));
    REQUIRE(has_name(names, "top_select"));
    REQUIRE(has_name(names, "top_out_payload"));
    REQUIRE(has_name(names, "top_out_valid"));
    REQUIRE(has_name(names, "top_out_ready"));
    for (const auto &n : names) {
        REQUIRE(n.find("unnamed_") == std::string::npos);
    }
    // 数据端口数 = 4*3 + 1 + 3 = 16（另加 default_clock / default_reset 两根基础设施端口）
    unsigned data_ports = 0;
    for (const auto &p : m.port_table) {
        if (p.role == "data") {
            ++data_ports;
        }
    }
    REQUIRE(data_ports == 16);
    REQUIRE(names.size() == 18);
}

// ── Task 3 / V4：行为委托 chlib::stream_mux（手推期望）──────────────────
DUAL_BACKEND_TEST_PAIR(
    Mux4, "ch-stream mux: select routes payload/valid and ready; backpressure holds; stall select change re-routes",
    "[ch-stream][mux][dual]", [&]() {
    auto &io = dev.instance().io().ports;
    sim.set_input_value(io.in0_payload, 0x11);
    sim.set_input_value(io.in0_valid, 1);
    sim.set_input_value(io.in1_payload, 0x22);
    sim.set_input_value(io.in1_valid, 1);
    sim.set_input_value(io.in2_payload, 0x33);
    sim.set_input_value(io.in2_valid, 0);
    sim.set_input_value(io.in3_payload, 0x44);
    sim.set_input_value(io.in3_valid, 0);
    sim.set_input_value(io.out_ready, 1);

    // select = 1 ⇒ out_payload = 0x22 · out_valid = 1 · in1_ready = 1 · 其余 ready = 0
    sim.set_input_value(io.select, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x22);
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.in0_ready) == 0);
    REQUIRE(pv(sim, io.in1_ready) == 1);
    REQUIRE(pv(sim, io.in2_ready) == 0);
    REQUIRE(pv(sim, io.in3_ready) == 0);

    // select = 0 ⇒ out_payload = 0x11 · in0_ready = 1
    sim.set_input_value(io.select, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x11);
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.in0_ready) == 1);
    REQUIRE(pv(sim, io.in1_ready) == 0);

    // select = 2 ⇒ in2_valid = 0 ⇒ out_valid = 0
    sim.set_input_value(io.select, 2);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_valid) == 0);
    REQUIRE(pv(sim, io.in2_ready) == 1);

    // 背压保持（前提成立：out_ready=0 期间保持 select 与被选中上游稳定 ⇒ payload/valid 保持）
    sim.set_input_value(io.select, 0);
    sim.set_input_value(io.out_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.out_payload) == 0x11);
    REQUIRE(pv(sim, io.in0_ready) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.out_payload) == 0x11);

    // 判别用例：stall 期改变 select ⇒ 输出按组合语义改选（不得有 select 锁存）
    sim.set_input_value(io.select, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x22);
    REQUIRE(pv(sim, io.out_valid) == 1);
});

// ── Task 5 / V4：越界（N=3 · select=3）⇒ out_valid=0 且全部 ready=0 ─────
DUAL_BACKEND_TEST_PAIR(
    Mux3, "ch-stream mux: out-of-range select (N=3) => valid=0 and all ready=0",
    "[ch-stream][mux][oob][dual]", [&]() {
    auto &io = dev.instance().io().ports;
    sim.set_input_value(io.in0_payload, 0x11);
    sim.set_input_value(io.in0_valid, 1);
    sim.set_input_value(io.in1_payload, 0x22);
    sim.set_input_value(io.in1_valid, 1);
    sim.set_input_value(io.in2_payload, 0x33);
    sim.set_input_value(io.in2_valid, 1);
    sim.set_input_value(io.out_ready, 1);

    // select = 3（N=3 的 2 位编码越界）⇒ out_valid == 0 且全部 in[i]_ready == 0
    sim.set_input_value(io.select, 3);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_valid) == 0);
    REQUIRE(pv(sim, io.in0_ready) == 0);
    REQUIRE(pv(sim, io.in1_ready) == 0);
    REQUIRE(pv(sim, io.in2_ready) == 0);

    // 合法 select = 2 ⇒ out_payload = 0x33 · out_valid = 1 · in2_ready = 1
    sim.set_input_value(io.select, 2);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x33);
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.in2_ready) == 1);
});

// ── Task 5 / V6：N=2 / N=8 几何（各 1 个 dual pair）────────────────────
DUAL_BACKEND_TEST_PAIR(
    Mux2, "ch-stream mux: N=2 select width 1 routes correctly",
    "[ch-stream][mux][dual]", [&]() {
    auto &io = dev.instance().io().ports;
    sim.set_input_value(io.in0_payload, 0xAA);
    sim.set_input_value(io.in0_valid, 1);
    sim.set_input_value(io.in1_payload, 0xBB);
    sim.set_input_value(io.in1_valid, 1);
    sim.set_input_value(io.out_ready, 1);

    sim.set_input_value(io.select, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0xAA);
    REQUIRE(pv(sim, io.in0_ready) == 1);
    REQUIRE(pv(sim, io.in1_ready) == 0);

    sim.set_input_value(io.select, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0xBB);
    REQUIRE(pv(sim, io.in0_ready) == 0);
    REQUIRE(pv(sim, io.in1_ready) == 1);
});

DUAL_BACKEND_TEST_PAIR(
    Mux8, "ch-stream mux: N=8 select width 3 routes correctly",
    "[ch-stream][mux][dual]", [&]() {
    auto &io = dev.instance().io().ports;
    sim.set_input_value(io.in0_payload, 0x10);
    sim.set_input_value(io.in0_valid, 1);
    sim.set_input_value(io.in1_payload, 0x11);
    sim.set_input_value(io.in1_valid, 1);
    sim.set_input_value(io.in2_payload, 0x12);
    sim.set_input_value(io.in2_valid, 1);
    sim.set_input_value(io.in3_payload, 0x13);
    sim.set_input_value(io.in3_valid, 1);
    sim.set_input_value(io.in4_payload, 0x14);
    sim.set_input_value(io.in4_valid, 1);
    sim.set_input_value(io.in5_payload, 0x15);
    sim.set_input_value(io.in5_valid, 1);
    sim.set_input_value(io.in6_payload, 0x16);
    sim.set_input_value(io.in6_valid, 1);
    sim.set_input_value(io.in7_payload, 0x17);
    sim.set_input_value(io.in7_valid, 1);
    sim.set_input_value(io.out_ready, 1);

    sim.set_input_value(io.select, 7);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x17);
    REQUIRE(pv(sim, io.out_valid) == 1);
    REQUIRE(pv(sim, io.in7_ready) == 1);
    REQUIRE(pv(sim, io.in0_ready) == 0);

    sim.set_input_value(io.select, 3);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.out_payload) == 0x13);
    REQUIRE(pv(sim, io.in3_ready) == 1);
});

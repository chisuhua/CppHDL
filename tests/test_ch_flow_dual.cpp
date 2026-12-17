// tests/test_ch_flow_dual.cpp
//
// Flow ↔ Stream 转换的双后端 parity 判据（interpreter + verilator）：
//
//   DUT 1 — `ch_flow::toStream(ready)`：payload / valid 原样透传，ready 由
//           调用方实参驱动，`fire()` = valid & ready。
//   DUT 2 — `ch_flow::toStream()`（无参重载）：ready 恒为 1，
//           `fire()` ≡ valid（下游永不反压）。
//   DUT 3 — `ch_flow::fromStream(stream)`：只取 payload / valid，ready 被丢弃
//           ⇒ 输出 `fire()` ≡ valid（即使源 stream ready=0）。
//
// 期望值全部手推（禁抄仿真输出）：三个 DUT 都是纯组合连线，输出逐位等于
// 输入的组合。
#include "bundle/flow_bundle.h"
#include "bundle/stream_bundle.h"
#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "dual_backend_fixture.h"
#include "simulator.h"

using namespace ch;
using namespace ch::core;

namespace {

// ── DUT 1：Flow → Stream（显式 ready）──
class FlowToStreamReadyDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> payload_in; ch_in<ch_bool> valid_in;
         ch_in<ch_bool> ready_in; ch_out<ch_uint<8>> payload_out;
         ch_out<ch_bool> valid_out; ch_out<ch_bool> ready_out;
         ch_out<ch_bool> fire_out;)

    FlowToStreamReadyDut(ch::Component *parent = nullptr,
                         const std::string &name = "flow_to_stream_ready")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_flow<ch_uint<8>> flow;
        flow.payload <<= io().payload_in;
        flow.valid <<= io().valid_in;

        ch_stream<ch_uint<8>> st = flow.toStream(io().ready_in);

        io().payload_out <<= st.payload;
        io().valid_out <<= st.valid;
        io().ready_out <<= st.ready;
        io().fire_out <<= st.fire();
    }
};

// ── DUT 2：Flow → Stream（无参重载，ready 恒 1）──
class FlowToStreamDefaultDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> payload_in; ch_in<ch_bool> valid_in;
         ch_out<ch_uint<8>> payload_out; ch_out<ch_bool> valid_out;
         ch_out<ch_bool> ready_out; ch_out<ch_bool> fire_out;)

    FlowToStreamDefaultDut(ch::Component *parent = nullptr,
                           const std::string &name = "flow_to_stream_default")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_flow<ch_uint<8>> flow;
        flow.payload <<= io().payload_in;
        flow.valid <<= io().valid_in;

        ch_stream<ch_uint<8>> st = flow.toStream();

        io().payload_out <<= st.payload;
        io().valid_out <<= st.valid;
        io().ready_out <<= st.ready;
        io().fire_out <<= st.fire();
    }
};

// ── DUT 3：Stream → Flow（fromStream，丢弃 ready）──
class StreamToFlowDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> payload_in; ch_in<ch_bool> valid_in;
         ch_in<ch_bool> ready_in; ch_out<ch_uint<8>> payload_out;
         ch_out<ch_bool> valid_out; ch_out<ch_bool> fire_out;)

    StreamToFlowDut(ch::Component *parent = nullptr,
                    const std::string &name = "stream_to_flow")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> st;
        st.payload <<= io().payload_in;
        st.valid <<= io().valid_in;
        st.ready <<= io().ready_in;

        ch_flow<ch_uint<8>> flow = ch_flow<ch_uint<8>>::fromStream(st);

        io().payload_out <<= flow.payload;
        io().valid_out <<= flow.valid;
        io().fire_out <<= flow.fire();
    }
};

} // namespace

// ── 1：toStream(ready) 显式 ready ──
// 输入表：(payload, valid, ready) → (payload_out, valid_out, ready_out, fire)
//   (0x12, 1, 0) → (0x12, 1, 0, 0)
//   (0x34, 1, 1) → (0x34, 1, 1, 1)
//   (0x56, 0, 0) → (0x56, 0, 0, 0)
DUAL_BACKEND_TEST_PAIR(
    FlowToStreamReadyDut,
    "FlowToStream - explicit ready drives stream.ready and fire",
    "[flow][stream][conversion][dual]",
    [&]() {
        auto &io = dev.instance().io();
        uint64_t payloads[3];
        uint64_t valids[3];
        uint64_t readys[3];
        uint64_t exp_fire[3];
        payloads[0] = 0x12;
        valids[0] = 1;
        readys[0] = 0;
        exp_fire[0] = 0;
        payloads[1] = 0x34;
        valids[1] = 1;
        readys[1] = 1;
        exp_fire[1] = 1;
        payloads[2] = 0x56;
        valids[2] = 0;
        readys[2] = 0;
        exp_fire[2] = 0;

        for (size_t i = 0; i < 3; ++i) {
            sim.set_input_value(io.payload_in, payloads[i]);
            sim.set_input_value(io.valid_in, valids[i]);
            sim.set_input_value(io.ready_in, readys[i]);
            sim.tick();

            REQUIRE(static_cast<uint64_t>(
                        sim.get_port_value(io.payload_out)) == payloads[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid_out)) ==
                    valids[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.ready_out)) ==
                    readys[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fire_out)) ==
                    exp_fire[i]);
        }
    });

// ── 2：toStream() 无参 —— ready 恒 1，fire ≡ valid ──
//   (0x7B, 1) → (0x7B, 1, ready=1, fire=1)
//   (0x22, 0) → (0x22, 0, ready=1, fire=0)
DUAL_BACKEND_TEST_PAIR(
    FlowToStreamDefaultDut,
    "FlowToStream - default toStream() ties ready to 1 and fire to valid",
    "[flow][stream][conversion][dual]",
    [&]() {
        auto &io = dev.instance().io();
        uint64_t payloads[2];
        uint64_t valids[2];
        payloads[0] = 0x7B;
        valids[0] = 1;
        payloads[1] = 0x22;
        valids[1] = 0;

        for (size_t i = 0; i < 2; ++i) {
            sim.set_input_value(io.payload_in, payloads[i]);
            sim.set_input_value(io.valid_in, valids[i]);
            sim.tick();

            REQUIRE(static_cast<uint64_t>(
                        sim.get_port_value(io.payload_out)) == payloads[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid_out)) ==
                    valids[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.ready_out)) ==
                    1u);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fire_out)) ==
                    valids[i]);
        }
    });

// ── 3：fromStream —— payload / valid 透传，ready 被丢弃（fire ≡ valid）──
//   (0x9A, 1, ready=0) → (0x9A, 1, fire=1)
//   (0xAB, 0, ready=1) → (0xAB, 0, fire=0)
DUAL_BACKEND_TEST_PAIR(
    StreamToFlowDut,
    "FlowFromStream - payload/valid preserved and ready dropped",
    "[flow][stream][conversion][dual]",
    [&]() {
        auto &io = dev.instance().io();
        uint64_t payloads[2];
        uint64_t valids[2];
        uint64_t readys[2];
        payloads[0] = 0x9A;
        valids[0] = 1;
        readys[0] = 0;
        payloads[1] = 0xAB;
        valids[1] = 0;
        readys[1] = 1;

        for (size_t i = 0; i < 2; ++i) {
            sim.set_input_value(io.payload_in, payloads[i]);
            sim.set_input_value(io.valid_in, valids[i]);
            sim.set_input_value(io.ready_in, readys[i]);
            sim.tick();

            REQUIRE(static_cast<uint64_t>(
                        sim.get_port_value(io.payload_out)) == payloads[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid_out)) ==
                    valids[i]);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fire_out)) ==
                    valids[i]);
        }
    });

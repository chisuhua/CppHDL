#include "bundle/flow_bundle.h"
#include "bundle/stream_bundle.h"
#include "catch_amalgamated.hpp"
#include "chlib/switch.h"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/bundle/bundle_protocol.h"
#include "core/bundle/bundle_traits.h"
#include "core/context.h"
#include "core/uint.h"
#include "simulator.h"
#include <memory>

using namespace ch::core;

// ============ 静态类型检查测试 ============

TEST_CASE("Flow - BasicCreation", "[flow][basic]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;

    // 验证字段存在性
    STATIC_REQUIRE(has_field_named_v<ch_flow<ch_uint<8>>,
                                     structural_string{"payload"}> == true);
    STATIC_REQUIRE(has_field_named_v<ch_flow<ch_uint<8>>,
                                     structural_string{"valid"}> == true);
}

TEST_CASE("Flow - NoReadySignal", "[flow][no_ready]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;

    // flow不应该有ready字段（与stream的区别）
    STATIC_REQUIRE(
        !has_field_named_v<ch_flow<ch_uint<8>>,
                          structural_string{"ready"}>);
}

TEST_CASE("Flow - FieldTypes", "[flow][types]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // 验证字段类型
    using PayloadType = get_field_type_t<ch_flow<ch_uint<16>>,
                                         structural_string{"payload"}>;
    using ValidType =
        get_field_type_t<ch_flow<ch_uint<16>>, structural_string{"valid"}>;

    STATIC_REQUIRE(std::is_same_v<PayloadType, ch_uint<16>>);
    STATIC_REQUIRE(std::is_same_v<ValidType, ch_bool>);
}

TEST_CASE("Flow - DirectionControl", "[flow][direction]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> master_flow;
    ch_flow<ch_uint<8>> slave_flow;

    master_flow.as_master();
    slave_flow.as_slave();

    REQUIRE(master_flow.get_role() == bundle_role::master);
    REQUIRE(slave_flow.get_role() == bundle_role::slave);
}

TEST_CASE("Flow - WidthCalculation", "[flow][width]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow8;
    ch_flow<ch_uint<16>> flow16;
    ch_flow<ch_uint<32>> flow32;

    // flow的总宽度 = payload宽度 + valid(1位)
    // 与stream不同，flow没有ready信号
    REQUIRE(flow8.width() == 9);   // 8 + 1
    REQUIRE(flow16.width() == 17);  // 16 + 1
    REQUIRE(flow32.width() == 33);  // 32 + 1
}

TEST_CASE("Flow - FieldCount", "[flow][fields]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // flow应该有2个字段：payload, valid
    // stream有3个字段：payload, valid, ready
    REQUIRE(bundle_field_count_v<ch_flow<ch_uint<8>>> == 2);
    REQUIRE(bundle_field_count_v<ch_flow<ch_uint<16>>> == 2);
    REQUIRE(bundle_field_count_v<ch_flow<ch_uint<32>>> == 2);
}

TEST_CASE("Flow - WidthDifference", "[flow][comparison]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;
    ch_stream<ch_uint<8>> stream;

    // flow比stream少1位（没有ready信号）
    REQUIRE(stream.width() == flow.width() + 1);
}

TEST_CASE("Flow - PayloadTypes", "[flow][payload_types]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // 测试不同宽度的payload
    ch_flow<ch_uint<8>> flow8;
    ch_flow<ch_uint<16>> flow16;
    ch_flow<ch_uint<32>> flow32;
    ch_flow<ch_uint<64>> flow64;

    REQUIRE(flow8.width() == 9);
    REQUIRE(flow16.width() == 17);
    REQUIRE(flow32.width() == 33);
    REQUIRE(flow64.width() == 65);
}

TEST_CASE("Flow - BundleBase", "[flow][bundle]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<16>> flow;

    // 验证角色转换
    flow.as_master();
    REQUIRE(flow.get_role() == bundle_role::master);
    
    ch_flow<ch_uint<16>> flow2;
    flow2.as_slave();
    REQUIRE(flow2.get_role() == bundle_role::slave);
}

TEST_CASE("Flow - PayloadAccessibility", "[flow][access]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<32>> flow;
    flow.as_master();

    // 在 component 上下文中，字段会被初始化
    // 这里验证字段存在且角色设置正确
    REQUIRE(flow.get_role() == bundle_role::master);
}

TEST_CASE("Flow - NoBackpressure", "[flow][no_backpressure]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // flow是无反压设计，没有ready信号
    ch_flow<ch_uint<8>> flow;

    // 确认flow没有fire()方法（它只在stream中存在）
    // 这通过编译时类型检查体现
    STATIC_REQUIRE(
        !has_field_named_v<ch_flow<ch_uint<8>>,
                          structural_string{"ready"}>);
}

TEST_CASE("Flow - SimpleTypes", "[flow][simple]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_bool> flow_bool;
    ch_flow<ch_uint<1>> flow_bit;

    // 最小的flow宽度应该是2（1位payload + 1位valid）
    REQUIRE(flow_bool.width() == 2);
    REQUIRE(flow_bit.width() == 2);
}

// ============ 仿真测试 ============

class SimpleFlowProducer : public ch::Component {
public:
    __io(ch_out<ch_flow<ch_uint<8>>> flow_out;)

    SimpleFlowProducer(ch::Component *parent = nullptr,
                       const std::string &name = "flow_producer")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
    }
};

TEST_CASE("Flow - ComponentCreation", "[flow][component]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());
    SimpleFlowProducer producer;
    REQUIRE(producer.name() == "flow_producer");
}

class FlowConsumer : public ch::Component {
public:
    __io(ch_in<ch_flow<ch_uint<8>>> flow_in;)

    FlowConsumer(ch::Component *parent = nullptr,
                 const std::string &name = "flow_consumer")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
    }
};

TEST_CASE("Flow - ConsumerCreation", "[flow][consumer]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());
    FlowConsumer consumer;
    REQUIRE(consumer.name() == "flow_consumer");
}

TEST_CASE("Flow - MasterSlaveSymmetry", "[flow][master_slave]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> master;
    ch_flow<ch_uint<8>> slave;

    master.as_master();
    slave.as_slave();

    // master和slave应该有相反的角色
    REQUIRE(master.get_role() != slave.get_role());
    REQUIRE(master.get_role() == bundle_role::master);
    REQUIRE(slave.get_role() == bundle_role::slave);
}

TEST_CASE("Flow - ComplexPayloadType", "[flow][complex_payload]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // 测试大宽度的payload
    ch_flow<ch_uint<128>> large_flow;

    REQUIRE(large_flow.width() == 129);  // 128 + 1

    // 验证payload类型正确
    using PayloadType =
        get_field_type_t<ch_flow<ch_uint<128>>,
                         structural_string{"payload"}>;
    STATIC_REQUIRE(std::is_same_v<PayloadType, ch_uint<128>>);
}

TEST_CASE("Flow - ValidSignalPropagation", "[flow][valid]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<16>> flow;

    // valid是ch_bool类型
    STATIC_REQUIRE(std::is_same_v<decltype(flow.valid), ch_bool>);
    
    // 验证字段存在
    STATIC_REQUIRE(has_field_named_v<ch_flow<ch_uint<16>>, structural_string{"valid"}>);
}

TEST_CASE("Flow - NoReady", "[flow][no_ready_field]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;
    ch_stream<ch_uint<8>> stream;

    // flow没有ready字段
    REQUIRE(bundle_field_count_v<ch_flow<ch_uint<8>>> == 2);
    
    // stream有ready字段
    REQUIRE(bundle_field_count_v<ch_stream<ch_uint<8>>> == 3);

    // 因此flow宽度比stream少1位
    REQUIRE(stream.width() - flow.width() == 1);
}

TEST_CASE("Flow - CombinationalOutput", "[flow][combinational]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    // flow是无反压接口，数据直接流动（组合逻辑）
    ch_flow<ch_uint<32>> flow;
    flow.as_master();

    // payload应该能直接传递（无需ready反压）
    REQUIRE(flow.payload.impl() != nullptr);
}

// ============ Flow ↔ Stream 转换（显式 ready / fromStream） ============

TEST_CASE("Flow - ToStreamWithExplicitReady", "[flow][conversion]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;
    flow.as_master();
    ch_bool ready(false);

    ch_stream<ch_uint<8>> st = flow.toStream(ready);

    // payload / valid 共享源 Flow 节点；ready 由调用方实参驱动
    REQUIRE(st.payload.impl() == flow.payload.impl());
    REQUIRE(st.valid.impl() == flow.valid.impl());
    REQUIRE(st.ready.impl() == ready.impl());
}

TEST_CASE("Flow - ToStreamDefaultReadyIsConstantTrue", "[flow][conversion]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_flow<ch_uint<8>> flow;
    flow.as_master();

    ch_stream<ch_uint<8>> st = flow.toStream();

    // 无参重载：payload / valid 共享源节点，ready 是一个非空常量节点
    REQUIRE(st.payload.impl() == flow.payload.impl());
    REQUIRE(st.valid.impl() == flow.valid.impl());
    REQUIRE(st.ready.impl() != nullptr);
}

TEST_CASE("Flow - FromStreamDropsReady", "[flow][conversion]") {
    auto ctx = std::make_unique<ch::core::context>("test_ctx");
    ch::core::ctx_swap ctx_guard(ctx.get());

    ch_stream<ch_uint<8>> stream;
    stream.as_master();

    ch_flow<ch_uint<8>> flow = ch_flow<ch_uint<8>>::fromStream(stream);

    // payload / valid 共享源 Stream 节点；ready 无对应字段（被丢弃）
    REQUIRE(flow.payload.impl() == stream.payload.impl());
    REQUIRE(flow.valid.impl() == stream.valid.impl());
    STATIC_REQUIRE(!has_field_named_v<decltype(flow), structural_string{"ready"}>);
}

TEST_CASE("Flow - ConversionReturnTypes", "[flow][conversion]") {
    STATIC_REQUIRE(std::is_same_v<
                   decltype(std::declval<ch_flow<ch_uint<8>>>().toStream()),
                   ch_stream<ch_uint<8>>>);
    STATIC_REQUIRE(std::is_same_v<
                   decltype(std::declval<ch_flow<ch_uint<8>>>().toStream(
                       std::declval<ch_bool>())),
                   ch_stream<ch_uint<8>>>);
    STATIC_REQUIRE(std::is_same_v<
                   decltype(ch_flow<ch_uint<8>>::fromStream(
                       std::declval<ch_stream<ch_uint<8>>>())),
                   ch_flow<ch_uint<8>>>);
}

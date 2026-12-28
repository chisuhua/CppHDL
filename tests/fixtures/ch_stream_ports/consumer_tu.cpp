// tests/fixtures/ch_stream_ports/consumer_tu.cpp
//
// Task 8 / V7：仓外可消费（真实嵌套装配）—— 仅用安装树 include 编译并运行。
//
// 用法（<prefix> = `cmake --install build --prefix <prefix>` 的落点；
//   <major> = 上游 build 的 LLVM 主版本，见 build/CMakeCache.txt 的 LLVM_DIR）：
//   c++ -std=c++23 -O2 -I<prefix>/include/cpp-hdl consumer_tu.cpp \
//       -L<prefix>/lib -lcpphdl -lLLVM-<major> -o consumer_tu
//   ./consumer_tu
//
// 长期载体：`scripts/verify_downstream_consumer.sh` 的 R7（同一单一 -I 口径，
//   链接 `libcpphdl.a` 并运行 ⇒ 断言 `RESULT: PASS`）。
//
// 判据：`#include "ch-stream.h"` + 在父 `Component::describe()` 内用
//       `ch::ch_module<ChStreamMux<4, ch_uint<8>>>` 接线 + 一次 RTL emit / 运行。

#include "ch-stream.h"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include <cstdint>
#include <cstdio>
#include <string>

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

class ConsumerTop : public ch::Component {
public:
    __io(
        ch_in<ch_uint<8>> in0_payload{"in0_payload"};
        ch_in<ch_bool> in0_valid{"in0_valid"};
        ch_out<ch_bool> in0_ready{"in0_ready"};
        ch_in<ch_uint<8>> in1_payload{"in1_payload"};
        ch_in<ch_bool> in1_valid{"in1_valid"};
        ch_out<ch_bool> in1_ready{"in1_ready"};
        ch_in<ch_uint<8>> in2_payload{"in2_payload"};
        ch_in<ch_bool> in2_valid{"in2_valid"};
        ch_out<ch_bool> in2_ready{"in2_ready"};
        ch_in<ch_uint<8>> in3_payload{"in3_payload"};
        ch_in<ch_bool> in3_valid{"in3_valid"};
        ch_out<ch_bool> in3_ready{"in3_ready"};
        ch_in<ch_uint<2>> select{"select"};
        ch_out<ch_uint<8>> out_payload{"out_payload"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_in<ch_bool> out_ready{"out_ready"};
    );

    ch::ch_module<ch::ch_stream_component::ChStreamMux<4, ch_uint<8>>> mux{"mux"};

    ConsumerTop(ch::Component *parent = nullptr,
                const std::string &name = "consumer_top")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        auto &m = mux.io().ports;
        m.in0_payload <<= io().in0_payload;
        m.in0_valid <<= io().in0_valid;
        io().in0_ready <<= m.in0_ready;
        m.in1_payload <<= io().in1_payload;
        m.in1_valid <<= io().in1_valid;
        io().in1_ready <<= m.in1_ready;
        m.in2_payload <<= io().in2_payload;
        m.in2_valid <<= io().in2_valid;
        io().in2_ready <<= m.in2_ready;
        m.in3_payload <<= io().in3_payload;
        m.in3_valid <<= io().in3_valid;
        io().in3_ready <<= m.in3_ready;
        m.select <<= io().select;
        io().out_payload <<= m.out_payload;
        io().out_valid <<= m.out_valid;
        m.out_ready <<= io().out_ready;
    }
};

int main() {
    ch::ch_device<ConsumerTop> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.in0_payload, 0x11);
    sim.set_input_value(io.in0_valid, 1);
    sim.set_input_value(io.in1_payload, 0x22);
    sim.set_input_value(io.in1_valid, 1);
    sim.set_input_value(io.in2_payload, 0x33);
    sim.set_input_value(io.in2_valid, 0);
    sim.set_input_value(io.in3_payload, 0x44);
    sim.set_input_value(io.in3_valid, 0);
    sim.set_input_value(io.out_ready, 1);
    sim.set_input_value(io.select, 1);
    sim.eval_combinational();

    const auto payload =
        static_cast<uint64_t>(sim.get_port_value(io.out_payload));
    const auto valid = static_cast<uint64_t>(sim.get_port_value(io.out_valid));
    const auto r1 = static_cast<uint64_t>(sim.get_port_value(io.in1_ready));
    if (payload != 0x22 || valid != 1 || r1 != 1) {
        std::printf("RESULT: FAIL payload=%llu valid=%llu r1=%llu\n",
                    static_cast<unsigned long long>(payload),
                    static_cast<unsigned long long>(valid),
                    static_cast<unsigned long long>(r1));
        return 1;
    }
    std::printf("RESULT: PASS\n");
    return 0;
}

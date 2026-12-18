// examples/interconnect/axi4_stream/tb_axi4_stream_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "axi4_stream_example_top.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

class Checker {
public:
    void check(bool ok, const char *what) {
        ++checks_;
        if (!ok) { ++fails_; std::cerr << "FAIL: " << what << "\n"; }
    }
    std::size_t checks() const { return checks_; }
    std::size_t fails() const { return fails_; }
private:
    std::size_t checks_ = 0;
    std::size_t fails_ = 0;
};

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<axi4_stream_example::Axi4StreamExampleTop>(
        nullptr, axi4_stream_example::kAxi4StreamRootName);
}

int run_verification() {
    using namespace ch;
    using namespace axi4_stream_example;
    Checker c;
    ch::ch_device<Axi4StreamExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.sink.tdata, 0);
    sim.set_input_value(io.sink.tvalid, 0);
    sim.set_input_value(io.sink.tlast, 0);
    sim.set_input_value(io.src.tready, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 协议独有：TLAST 末拍 + 反压（tready=0 时 tvalid 保持 / ready 传播）
    sim.set_input_value(io.sink.tdata, 0x1122'3344ull);
    sim.set_input_value(io.sink.tvalid, 1);
    sim.set_input_value(io.sink.tlast, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.src.tvalid)) == 1, "stream: src tvalid");
    c.check(u64(sim.get_port_value(io.src.tdata)) == 0x1122'3344ull, "stream: tdata passed");
    c.check(u64(sim.get_port_value(io.src.tlast)) == 1, "stream: TLAST passed");
    c.check(u64(sim.get_port_value(io.sink.tready)) == 0, "stream: backpressure ready=0");
    sim.tick();

    sim.set_input_value(io.src.tready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.sink.tready)) == 1, "stream: tready propagated");
    sim.tick();
    sim.set_input_value(io.sink.tvalid, 0);
    sim.set_input_value(io.sink.tlast, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.src.tvalid)) == 0, "stream: valid cleared");

    std::cout << "RESULT: checks=" << c.checks() << " fails=" << c.fails() << "\n";
    return c.fails() == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    for (int i = 1; i < argc; ++i) rest.emplace_back(argv[i]);
    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl"}, &mode_flags);
    if (!mode_flags.empty()) {
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, nullptr, &error)) {
            std::cerr << "FATAL: --emit-rtl " << error << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest, make_emit_design);
    }
    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

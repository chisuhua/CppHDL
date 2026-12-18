// examples/interconnect/tilelink_c/tb_tilelink_c_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
// ⚠️ 仅协议层接口示例（不含一致性引擎或链路层 credit/retry/CRC）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "tilelink_c_example_top.h"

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
    return std::make_unique<tilelink_c_example::TileLinkCExampleTop>(nullptr, tilelink_c_example::kTileLinkCRootName);
}

int run_verification() {
    using namespace ch;
    using namespace tilelink_c_example;
    Checker c;
    ch::ch_device<TileLinkCExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.a_opcode, 0); sim.set_input_value(io.m.a_param, 0);
    sim.set_input_value(io.m.a_size, 2); sim.set_input_value(io.m.a_source, 0);
    sim.set_input_value(io.m.a_address, 0); sim.set_input_value(io.m.a_mask, 0);
    sim.set_input_value(io.m.a_data, 0); sim.set_input_value(io.m.a_corrupt, 0);
    sim.set_input_value(io.m.a_valid, 0); sim.set_input_value(io.m.b_ready, 0);
    sim.set_input_value(io.m.c_opcode, 0); sim.set_input_value(io.m.c_param, 0);
    sim.set_input_value(io.m.c_source, 0); sim.set_input_value(io.m.c_address, 0);
    sim.set_input_value(io.m.c_data, 0); sim.set_input_value(io.m.c_corrupt, 0);
    sim.set_input_value(io.m.c_valid, 0); sim.set_input_value(io.m.d_ready, 0);
    sim.set_input_value(io.m.e_sink, 0); sim.set_input_value(io.m.e_valid, 0);
    sim.set_input_value(io.s.a_ready, 0); sim.set_input_value(io.s.b_opcode, 0);
    sim.set_input_value(io.s.b_param, 0); sim.set_input_value(io.s.b_size, 2);
    sim.set_input_value(io.s.b_source, 0); sim.set_input_value(io.s.b_address, 0);
    sim.set_input_value(io.s.b_mask, 0); sim.set_input_value(io.s.b_data, 0);
    sim.set_input_value(io.s.b_corrupt, 0); sim.set_input_value(io.s.b_valid, 0);
    sim.set_input_value(io.s.c_ready, 0); sim.set_input_value(io.s.d_opcode, 0);
    sim.set_input_value(io.s.d_param, 0); sim.set_input_value(io.s.d_size, 2);
    sim.set_input_value(io.s.d_source, 0); sim.set_input_value(io.s.d_sink, 0);
    sim.set_input_value(io.s.d_data, 0); sim.set_input_value(io.s.d_denied, 0);
    sim.set_input_value(io.s.d_corrupt, 0); sim.set_input_value(io.s.d_valid, 0);
    sim.set_input_value(io.s.e_ready, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 协议独有：A 通道 opcode 映射（Get=4）+ E 通道 opcode tie 0
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_source, 2);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.s.a_ready, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.a_ready)) == 1, "tl_c: A accepted");
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.a_valid)) == 1, "tl_c: slave A valid");
    c.check(u64(sim.get_port_value(io.s.a_opcode)) == 4, "tl_c: Get opcode mapped");
    c.check(u64(sim.get_port_value(io.s.a_address)) == 0x1000, "tl_c: address forwarded");
    sim.set_input_value(io.s.a_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.a_ready, 0);

    // 协议独有：表外 opcode 闭集拒收（C 通道 0 不在 4..7）⇒ opcode_err
    sim.set_input_value(io.m.c_opcode, 0);
    sim.set_input_value(io.m.c_valid, 1);
    sim.set_input_value(io.s.c_ready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.opcode_err)) == 1, "tl_c: out-of-set opcode rejected");
    c.check(u64(sim.get_port_value(io.s.c_valid)) == 0, "tl_c: rejected opcode not forwarded");
    sim.tick();
    sim.set_input_value(io.m.c_valid, 0);

    // 协议独有：正向阻塞时反向 D 通道独立推进
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.s.a_ready, 0);
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.a_valid)) == 1, "tl_c: forward blocked");
    sim.set_input_value(io.s.d_opcode, 1);
    sim.set_input_value(io.s.d_source, 1);
    sim.set_input_value(io.s.d_data, 0xBEEF);
    sim.set_input_value(io.s.d_valid, 1);
    sim.set_input_value(io.m.d_ready, 0);
    bool d_seen = false;
    for (int i = 0; i < 20 && !d_seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.d_valid)) == 1) {
            d_seen = true;
            c.check(u64(sim.get_port_value(io.m.d_data)) == 0xBEEF, "tl_c: reverse D progresses");
        } else {
            sim.tick();
        }
    }
    c.check(d_seen, "tl_c: reverse channel independent of blocked forward");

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

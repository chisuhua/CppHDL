// examples/interconnect/tilelink_uh/tb_tilelink_uh_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "tilelink_uh_example_top.h"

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
    return std::make_unique<tilelink_uh_example::TileLinkUhExampleTop>(nullptr, tilelink_uh_example::kTileLinkUhRootName);
}

int run_verification() {
    using namespace ch;
    using namespace tilelink_uh_example;
    Checker c;
    ch::ch_device<TileLinkUhExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.a_opcode, 0);
    sim.set_input_value(io.m.a_param, 0);
    sim.set_input_value(io.m.a_size, 2);
    sim.set_input_value(io.m.a_source, 0);
    sim.set_input_value(io.m.a_address, 0);
    sim.set_input_value(io.m.a_mask, 0);
    sim.set_input_value(io.m.a_data, 0);
    sim.set_input_value(io.m.a_corrupt, 0);
    sim.set_input_value(io.m.a_valid, 0);
    sim.set_input_value(io.m.d_ready, 0);
    sim.set_input_value(io.s.a_ready, 0);
    sim.set_input_value(io.s.d_opcode, 0);
    sim.set_input_value(io.s.d_param, 0);
    sim.set_input_value(io.s.d_size, 2);
    sim.set_input_value(io.s.d_source, 0);
    sim.set_input_value(io.s.d_data, 0);
    sim.set_input_value(io.s.d_denied, 0);
    sim.set_input_value(io.s.d_corrupt, 0);
    sim.set_input_value(io.s.d_valid, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 协议独有：多拍 Get（a_size=3 ⇒ len=1 ⇒ 2 拍）；a_size 换算
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_size, 3);
    sim.set_input_value(io.m.a_source, 4);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.m.d_ready, 1);
    sim.set_input_value(io.s.a_ready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.a_ready)) == 1, "tl_uh: A accepted");
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    bool s_a = false;
    for (int i = 0; i < 30 && !s_a; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.a_valid)) == 1) {
            s_a = true;
            c.check(u64(sim.get_port_value(io.s.a_opcode)) == 4, "tl_uh: Get opcode mapped");
            c.check(u64(sim.get_port_value(io.s.a_size)) == 3, "tl_uh: len=1 -> a_size=3");
        } else {
            sim.tick();
        }
    }
    c.check(s_a, "tl_uh: slave A observed");
    sim.tick();
    sim.set_input_value(io.s.d_opcode, 1);
    sim.set_input_value(io.s.d_source, 4);
    sim.set_input_value(io.s.d_denied, 0);
    sim.set_input_value(io.s.d_valid, 1);
    sim.set_input_value(io.s.d_data, 0x1111);
    int beats = 0;
    uint64_t d0 = 0, d1 = 0;
    for (int i = 0; i < 40 && beats < 2; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.d_valid)) == 1) {
            ++beats;
            if (beats == 1) d0 = u64(sim.get_port_value(io.m.d_data));
            else d1 = u64(sim.get_port_value(io.m.d_data));
            sim.tick();
            if (beats == 1) sim.set_input_value(io.s.d_data, 0x2222);
        } else {
            sim.tick();
        }
    }
    c.check(beats == 2, "tl_uh: 2 D beats for a_size=3");
    c.check(d0 == 0x1111 && d1 == 0x2222, "tl_uh: D data beats");
    sim.set_input_value(io.s.d_valid, 0);
    sim.set_input_value(io.m.d_ready, 0);
    sim.tick();

    // 协议独有：非对齐多拍 ⇒ d_denied
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_size, 3);
    sim.set_input_value(io.m.a_address, 0x1004);  // 8 字节访问未对齐
    sim.set_input_value(io.m.a_source, 6);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.m.d_ready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.a_ready)) == 1, "tl_uh: bad req consumed");
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    bool denied = false;
    for (int i = 0; i < 20 && !denied; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.d_valid)) == 1) {
            denied = true;
            c.check(u64(sim.get_port_value(io.m.d_denied)) == 1, "tl_uh: unaligned denied");
        } else {
            sim.tick();
        }
    }
    c.check(denied, "tl_uh: denied response");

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

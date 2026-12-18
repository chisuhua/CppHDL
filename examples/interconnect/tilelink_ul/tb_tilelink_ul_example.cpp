// examples/interconnect/tilelink_ul/tb_tilelink_ul_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "tilelink_ul_example_top.h"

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
    return std::make_unique<tilelink_ul_example::TileLinkUlExampleTop>(nullptr, tilelink_ul_example::kTileLinkUlRootName);
}

int run_verification() {
    using namespace ch;
    using namespace tilelink_ul_example;
    Checker c;
    ch::ch_device<TileLinkUlExampleTop> dev;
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

    // Get（TL opcode=4）→ canonical Get；a_mask 读方向生成
    sim.set_input_value(io.m.a_opcode, 4);
    sim.set_input_value(io.m.a_size, 2);
    sim.set_input_value(io.m.a_source, 3);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_valid, 1);
    sim.set_input_value(io.m.d_ready, 1);
    sim.set_input_value(io.s.a_ready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.a_ready)) == 1, "tl_ul: A accepted");
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    bool s_a = false;
    for (int i = 0; i < 30 && !s_a; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.a_valid)) == 1) {
            s_a = true;
            c.check(u64(sim.get_port_value(io.s.a_opcode)) == 4, "tl_ul: Get opcode mapped");
            c.check(u64(sim.get_port_value(io.s.a_source)) == 3, "tl_ul: source echoed");
            c.check(u64(sim.get_port_value(io.s.a_mask)) == 0xF, "tl_ul: read a_mask generated");
        } else {
            sim.tick();
        }
    }
    c.check(s_a, "tl_ul: slave A channel observed");
    sim.tick();
    sim.set_input_value(io.s.d_opcode, 1);
    sim.set_input_value(io.s.d_source, 3);
    sim.set_input_value(io.s.d_data, 0xCAFE);
    sim.set_input_value(io.s.d_denied, 0);
    sim.set_input_value(io.s.d_valid, 1);
    bool d_ok = false;
    for (int i = 0; i < 30 && !d_ok; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.d_valid)) == 1) {
            d_ok = true;
            c.check(u64(sim.get_port_value(io.m.d_opcode)) == 1, "tl_ul: AccessAckData");
            c.check(u64(sim.get_port_value(io.m.d_data)) == 0xCAFE, "tl_ul: data");
        } else {
            sim.tick();
        }
    }
    c.check(d_ok, "tl_ul: D response seen");
    sim.tick();
    sim.set_input_value(io.s.d_valid, 0);

    // 协议独有：表外 opcode（2=ArithmeticData）⇒ 闭集拒收 d_denied=1（不发 A 事务）
    sim.set_input_value(io.m.a_opcode, 2);
    sim.set_input_value(io.m.a_source, 5);
    sim.set_input_value(io.m.a_address, 0x1000);
    sim.set_input_value(io.m.a_valid, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.a_ready)) == 1, "tl_ul: bad opcode consumed");
    sim.tick();
    sim.set_input_value(io.m.a_valid, 0);
    bool denied = false, bus_clean = true;
    for (int i = 0; i < 20 && !denied; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.a_valid)) != 0) bus_clean = false;
        if (u64(sim.get_port_value(io.m.d_valid)) == 1) {
            denied = true;
            c.check(u64(sim.get_port_value(io.m.d_denied)) == 1, "tl_ul: d_denied on bad opcode");
        } else {
            sim.tick();
        }
    }
    c.check(denied, "tl_ul: bad opcode denied");
    c.check(bus_clean, "tl_ul: no bus transaction on bad opcode");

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

// examples/interconnect/avalon_mm/tb_avalon_mm_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "avalon_mm_example_top.h"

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
    return std::make_unique<avalon_mm_example::AvalonMmExampleTop>(nullptr, avalon_mm_example::kAvalonMmRootName);
}

int run_verification() {
    using namespace ch;
    using namespace avalon_mm_example;
    Checker c;
    ch::ch_device<AvalonMmExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.address, 0);
    sim.set_input_value(io.m.read, 0);
    sim.set_input_value(io.m.write, 0);
    sim.set_input_value(io.m.writedata, 0);
    sim.set_input_value(io.m.byteenable, 0);
    sim.set_input_value(io.s.readdata, 0);
    sim.set_input_value(io.s.readdatavalid, 0);
    sim.set_input_value(io.s.waitrequest, 0);
    sim.set_input_value(io.s.response, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 读：waitrequest=0 接受拍 → readdatavalid 响应
    sim.set_input_value(io.m.address, 0x1000);
    sim.set_input_value(io.m.read, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.waitrequest)) == 0, "avalon: read accepted");
    sim.tick();
    sim.set_input_value(io.m.read, 0);
    bool s_read = false;
    for (int i = 0; i < 40 && !s_read; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.read)) == 1) {
            s_read = true;
            c.check(u64(sim.get_port_value(io.s.address)) == 0x1000, "avalon: address");
        } else {
            sim.tick();
        }
    }
    c.check(s_read, "avalon: slave read issued");
    sim.tick();
    sim.set_input_value(io.s.readdatavalid, 1);
    sim.set_input_value(io.s.readdata, 0xCAFE);
    sim.set_input_value(io.s.response, 0);
    sim.tick();
    sim.set_input_value(io.s.readdatavalid, 0);
    bool rdv = false;
    for (int i = 0; i < 40 && !rdv; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.readdatavalid)) == 1) {
            rdv = true;
            c.check(u64(sim.get_port_value(io.m.readdata)) == 0xCAFE, "avalon: readdata");
            c.check(u64(sim.get_port_value(io.m.response)) == 0, "avalon: response okay");
        } else {
            sim.tick();
        }
    }
    c.check(rdv, "avalon: readdatavalid pulse");
    sim.tick();

    // 协议独有：写 waitrequest 反压 + byteenable → wstrb + response 映射
    sim.set_input_value(io.m.address, 0x1000);
    sim.set_input_value(io.m.writedata, 0x1234);
    sim.set_input_value(io.m.byteenable, 0x5);
    sim.set_input_value(io.m.write, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.waitrequest)) == 1, "avalon: write backpressured");
    sim.tick();
    bool s_write = false;
    for (int i = 0; i < 40 && !s_write; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.write)) == 1) {
            s_write = true;
            c.check(u64(sim.get_port_value(io.s.writedata)) == 0x1234, "avalon: writedata");
            c.check(u64(sim.get_port_value(io.s.byteenable)) == 0x5, "avalon: byteenable->wstrb");
        } else {
            sim.tick();
        }
    }
    c.check(s_write, "avalon: slave write issued");
    sim.set_input_value(io.s.response, 0);
    sim.tick();
    bool wr_done = false;
    for (int i = 0; i < 40 && !wr_done; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.waitrequest)) == 0) {
            wr_done = true;
            c.check(u64(sim.get_port_value(io.m.response)) == 0, "avalon: write response");
        } else {
            sim.tick();
        }
    }
    c.check(wr_done, "avalon: write completed on waitrequest deassert");
    sim.tick();
    sim.set_input_value(io.m.write, 0);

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

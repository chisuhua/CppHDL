// examples/interconnect/wishbone_classic/tb_wishbone_classic_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "wishbone_classic_example_top.h"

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
    return std::make_unique<wishbone_classic_example::WishboneClassicExampleTop>(
        nullptr, wishbone_classic_example::kWishboneClassicRootName);
}

int run_verification() {
    using namespace ch;
    using namespace wishbone_classic_example;
    Checker c;
    ch::ch_device<WishboneClassicExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.cyc, 0);
    sim.set_input_value(io.m.stb, 0);
    sim.set_input_value(io.m.we, 0);
    sim.set_input_value(io.m.adr, 0);
    sim.set_input_value(io.m.wdata, 0);
    sim.set_input_value(io.m.sel, 0);
    sim.set_input_value(io.s.rdata, 0);
    sim.set_input_value(io.s.ack, 0);
    sim.set_input_value(io.s.err, 0);
    sim.set_input_value(io.s.rty, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 读：ack + rdata
    sim.set_input_value(io.m.cyc, 1);
    sim.set_input_value(io.m.stb, 1);
    sim.set_input_value(io.m.we, 0);
    sim.set_input_value(io.m.adr, 0x1000);
    sim.set_input_value(io.m.sel, 0xF);
    bool seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.cyc)) == 1) {
            seen = true;
            c.check(u64(sim.get_port_value(io.s.adr)) == 0x1000, "read: adr forwarded");
            c.check(u64(sim.get_port_value(io.s.we)) == 0, "read: we=0");
            c.check(u64(sim.get_port_value(io.s.sel)) == 0xF, "read: sel->wstrb forwarded");
        } else {
            sim.tick();
        }
    }
    c.check(seen, "read: slave sees request");
    sim.set_input_value(io.s.ack, 1);
    sim.set_input_value(io.s.rdata, 0xCAFE);
    sim.tick();
    sim.set_input_value(io.s.ack, 0);
    sim.set_input_value(io.s.rdata, 0);
    bool ack_seen = false;
    for (int i = 0; i < 20 && !ack_seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.ack)) == 1) {
            ack_seen = true;
            c.check(u64(sim.get_port_value(io.m.rdata)) == 0xCAFE, "read: rdata");
        } else {
            sim.tick();
        }
    }
    c.check(ack_seen, "read: master ack");

    // 写：we=1 + wdata/sel
    sim.set_input_value(io.m.cyc, 1);
    sim.set_input_value(io.m.stb, 1);
    sim.set_input_value(io.m.we, 1);
    sim.set_input_value(io.m.adr, 0x1000);
    sim.set_input_value(io.m.wdata, 0x1234);
    sim.set_input_value(io.m.sel, 0x5);
    seen = false;
    for (int i = 0; i < 30 && !seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.cyc)) == 1) {
            seen = true;
            c.check(u64(sim.get_port_value(io.s.we)) == 1, "write: we=1");
            c.check(u64(sim.get_port_value(io.s.wdata)) == 0x1234, "write: wdata");
            c.check(u64(sim.get_port_value(io.s.sel)) == 0x5, "write: sel");
        } else {
            sim.tick();
        }
    }
    c.check(seen, "write: slave sees request");
    sim.set_input_value(io.s.ack, 1);
    sim.tick();
    sim.set_input_value(io.s.ack, 0);
    ack_seen = false;
    for (int i = 0; i < 20 && !ack_seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.ack)) == 1) ack_seen = true;
        else sim.tick();
    }
    c.check(ack_seen, "write: master ack");
    sim.set_input_value(io.m.cyc, 0);
    sim.set_input_value(io.m.stb, 0);
    sim.tick();
    sim.tick();

    // 协议独有：err 响应映射（ack=0, err=1）
    sim.set_input_value(io.m.cyc, 1);
    sim.set_input_value(io.m.stb, 1);
    sim.set_input_value(io.m.we, 0);
    sim.set_input_value(io.m.adr, 0x1000);
    bool seen2 = false;
    for (int i = 0; i < 30 && !seen2; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.cyc)) == 1) seen2 = true;
        else sim.tick();
    }
    c.check(seen2, "err: slave sees request");
    sim.set_input_value(io.s.err, 1);
    sim.tick();
    sim.set_input_value(io.s.err, 0);
    bool err_seen = false;
    for (int i = 0; i < 30 && !err_seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m.err)) == 1) {
            err_seen = true;
            c.check(u64(sim.get_port_value(io.m.ack)) == 0, "err: ack low on error");
        } else {
            sim.tick();
        }
    }
    c.check(err_seen, "err: WB err mapped to canonical SlaveErr and back");
    sim.set_input_value(io.m.cyc, 0);
    sim.set_input_value(io.m.stb, 0);
    sim.tick();
    sim.tick();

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

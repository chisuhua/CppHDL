// examples/interconnect/ahb_lite/tb_ahb_lite_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "ahb_lite_example_top.h"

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
    return std::make_unique<ahb_lite_example::AhbLiteExampleTop>(nullptr, ahb_lite_example::kAhbLiteRootName);
}

int run_verification() {
    using namespace ch;
    using namespace ahb_lite_example;
    Checker c;
    ch::ch_device<AhbLiteExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.haddr, 0);
    sim.set_input_value(io.m.htrans, 0);
    sim.set_input_value(io.m.hwrite, 0);
    sim.set_input_value(io.m.hsize, 2);
    sim.set_input_value(io.m.hburst, 0);
    sim.set_input_value(io.m.hprot, 0);
    sim.set_input_value(io.m.hwdata, 0);
    sim.set_input_value(io.s.hrdata, 0);
    sim.set_input_value(io.s.hready, 0);
    sim.set_input_value(io.s.hresp, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
    sim.set_input_value(io.s.hready, 1);
    sim.set_input_value(io.s.hrdata, 0xCAFE);
    sim.set_input_value(io.s.hresp, 0);

    // 两相读：地址相 → 数据相（hready 等待）
    sim.set_input_value(io.m.haddr, 0x1000);
    sim.set_input_value(io.m.htrans, 2);
    sim.set_input_value(io.m.hwrite, 0);
    sim.set_input_value(io.m.hsize, 2);
    sim.set_input_value(io.m.hburst, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.hready)) == 1, "ahb: address phase ready");
    sim.tick();
    sim.set_input_value(io.m.htrans, 0);
    bool s_addr = false, done = false, wait_seen = false;
    uint64_t data = 0;
    for (int i = 0; i < 50 && !done; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.htrans)) == 2) {
            s_addr = true;
            c.check(u64(sim.get_port_value(io.s.haddr)) == 0x1000, "ahb: haddr forwarded");
            c.check(u64(sim.get_port_value(io.s.hsize)) == 2, "ahb: hsize transferred");
        }
        if (u64(sim.get_port_value(io.m.hready)) == 0) wait_seen = true;
        if (u64(sim.get_port_value(io.m.hready)) == 1 &&
            u64(sim.get_port_value(io.m.hrdata)) != 0) {
            done = true;
            data = u64(sim.get_port_value(io.m.hrdata));
        } else {
            sim.tick();
        }
    }
    c.check(s_addr, "ahb: slave address phase observed");
    c.check(wait_seen, "ahb: hready wait state during data phase");
    c.check(done, "ahb: read completed");
    c.check(data == 0xCAFE, "ahb: hrdata returned");
    sim.tick();

    // 协议独有：非法 HBURST ⇒ ERROR（HRESP=1），不发总线事务
    sim.set_input_value(io.m.haddr, 0x1000);
    sim.set_input_value(io.m.htrans, 2);
    sim.set_input_value(io.m.hburst, 1);  // INCR（首期仅 SINGLE）
    sim.set_input_value(io.m.hsize, 2);
    sim.tick();
    sim.set_input_value(io.m.htrans, 0);
    bool err_seen = false, bus_clean = true;
    for (int i = 0; i < 20 && !err_seen; ++i) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.s.htrans)) != 0) bus_clean = false;
        if (u64(sim.get_port_value(io.m.hready)) == 1 &&
            u64(sim.get_port_value(io.m.hresp)) == 1) {
            err_seen = true;
        } else {
            sim.tick();
        }
    }
    c.check(err_seen, "ahb: illegal hburst -> ERROR response");
    c.check(bus_clean, "ahb: no bus transaction on illegal hburst");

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

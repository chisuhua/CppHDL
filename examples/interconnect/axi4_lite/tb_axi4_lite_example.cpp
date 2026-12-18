// examples/interconnect/axi4_lite/tb_axi4_lite_example.cpp
//
// 激励驱动（**含 main**）：默认 = C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式。
// 协议独有区分断言：`awsize/arsize` 转接（非硬编码 size=3）+ 窄传 SlaveErr。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "axi4_lite_example_top.h"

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
        if (!ok) {
            ++fails_;
            std::cerr << "FAIL: " << what << "\n";
        }
    }
    std::size_t checks() const { return checks_; }
    std::size_t fails() const { return fails_; }

private:
    std::size_t checks_ = 0;
    std::size_t fails_ = 0;
};

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<axi4_lite_example::Axi4LiteExampleTop>(
        nullptr, axi4_lite_example::kAxi4LiteRootName);
}

int run_verification() {
    using namespace ch;
    using namespace axi4_lite_example;
    Checker c;

    ch::ch_device<Axi4LiteExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.m.awaddr, 0);
    sim.set_input_value(io.m.awsize, 2);
    sim.set_input_value(io.m.awprot, 0);
    sim.set_input_value(io.m.awvalid, 0);
    sim.set_input_value(io.m.wdata, 0);
    sim.set_input_value(io.m.wstrb, 0);
    sim.set_input_value(io.m.wvalid, 0);
    sim.set_input_value(io.m.bready, 0);
    sim.set_input_value(io.m.araddr, 0);
    sim.set_input_value(io.m.arsize, 2);
    sim.set_input_value(io.m.arprot, 0);
    sim.set_input_value(io.m.arvalid, 0);
    sim.set_input_value(io.m.rready, 0);
    sim.set_input_value(io.s.awready, 0);
    sim.set_input_value(io.s.wready, 0);
    sim.set_input_value(io.s.bresp, 0);
    sim.set_input_value(io.s.bvalid, 0);
    sim.set_input_value(io.s.arready, 0);
    sim.set_input_value(io.s.rdata, 0);
    sim.set_input_value(io.s.rresp, 0);
    sim.set_input_value(io.s.rvalid, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // ── 1) 单拍读：arsize 转接 + prot 丢弃 ──
    sim.set_input_value(io.m.araddr, 0x1000);
    sim.set_input_value(io.m.arsize, 2);
    sim.set_input_value(io.m.arprot, 3);
    sim.set_input_value(io.m.arvalid, 1);
    sim.set_input_value(io.s.arready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.arvalid)) == 1, "read: slave sees arvalid");
    c.check(u64(sim.get_port_value(io.s.araddr)) == 0x1000, "read: addr forwarded");
    c.check(u64(sim.get_port_value(io.s.arsize)) == 2, "read: arsize transferred");
    c.check(u64(sim.get_port_value(io.s.arprot)) == 0, "read: arprot tie 0 on slave side");
    sim.tick();
    sim.set_input_value(io.m.arvalid, 0);
    sim.set_input_value(io.s.arready, 0);

    sim.set_input_value(io.m.rready, 1);
    sim.set_input_value(io.s.rvalid, 1);
    sim.set_input_value(io.s.rdata, 0xBEEF);
    sim.set_input_value(io.s.rresp, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.rvalid)) == 1, "read: master rvalid");
    c.check(u64(sim.get_port_value(io.m.rdata)) == 0xBEEF, "read: data");
    sim.tick();
    sim.set_input_value(io.s.rvalid, 0);
    sim.set_input_value(io.m.rready, 0);

    // ── 2) 单拍写（W 先于 AW 缓冲 + bresp）──
    sim.set_input_value(io.m.wdata, 0xDEAD);
    sim.set_input_value(io.m.wstrb, 0xF);
    sim.set_input_value(io.m.wvalid, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.wready)) == 1, "write: w skid push ready");
    c.check(u64(sim.get_port_value(io.s.wvalid)) == 0, "write: W not presented before AW");
    sim.tick();
    sim.set_input_value(io.m.wvalid, 0);
    sim.set_input_value(io.m.awaddr, 0x1000);
    sim.set_input_value(io.m.awsize, 2);
    sim.set_input_value(io.m.awvalid, 1);
    sim.set_input_value(io.s.awready, 1);
    sim.set_input_value(io.s.wready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.awvalid)) == 1, "write: slave sees awvalid");
    sim.tick();
    sim.set_input_value(io.m.awvalid, 0);
    sim.set_input_value(io.s.awready, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.wvalid)) == 1, "write: W released after AW");
    c.check(u64(sim.get_port_value(io.s.wdata)) == 0xDEAD, "write: wdata");
    sim.tick();
    sim.set_input_value(io.s.wready, 0);
    sim.set_input_value(io.m.bready, 1);
    sim.set_input_value(io.s.bvalid, 1);
    sim.set_input_value(io.s.bresp, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.bvalid)) == 1, "write: master bvalid");
    c.check(u64(sim.get_port_value(io.m.bresp)) == 0, "write: bresp okay");
    sim.tick();
    sim.set_input_value(io.s.bvalid, 0);
    sim.set_input_value(io.m.bready, 0);

    // ── 3) 协议独有：窄传（arsize=1 != log2(32/8)=2）⇒ SlaveErr ──
    sim.set_input_value(io.m.araddr, 0x1000);
    sim.set_input_value(io.m.arsize, 1);
    sim.set_input_value(io.m.arvalid, 1);
    sim.set_input_value(io.m.rready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.arready)) == 1, "narrow: locally consumed");
    c.check(u64(sim.get_port_value(io.s.arvalid)) == 0, "narrow: no bus transaction");
    sim.tick();
    sim.set_input_value(io.m.arvalid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.rvalid)) == 1, "narrow: SlaveErr beat");
    c.check(u64(sim.get_port_value(io.m.rresp)) == 2, "narrow: rresp SlaveErr");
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

// examples/interconnect/axi4_full/tb_axi4_full_example.cpp
//
// 激励驱动（**含 main**）：默认 = C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 `rtl_emit/cli.h` 三件套）。
// 协议独有区分断言：W-before-AW skid 缓存（不立即下发）+ AXI4 ID 回显。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "axi4_full_example_top.h"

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
    return std::make_unique<axi4_full_example::Axi4FullExampleTop>(
        nullptr, axi4_full_example::kAxi4FullRootName);
}

int run_verification() {
    using namespace ch;
    using namespace axi4_full_example;
    Checker c;

    ch::ch_device<Axi4FullExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    auto clear_all = [&]() {
        sim.set_input_value(io.m.awid, 0);
        sim.set_input_value(io.m.awaddr, 0);
        sim.set_input_value(io.m.awlen, 0);
        sim.set_input_value(io.m.awsize, 2);
        sim.set_input_value(io.m.awburst, 0);
        sim.set_input_value(io.m.awprot, 0);
        sim.set_input_value(io.m.awvalid, 0);
        sim.set_input_value(io.m.wdata, 0);
        sim.set_input_value(io.m.wstrb, 0);
        sim.set_input_value(io.m.wlast, 0);
        sim.set_input_value(io.m.wvalid, 0);
        sim.set_input_value(io.m.bready, 0);
        sim.set_input_value(io.m.arid, 0);
        sim.set_input_value(io.m.araddr, 0);
        sim.set_input_value(io.m.arlen, 0);
        sim.set_input_value(io.m.arsize, 2);
        sim.set_input_value(io.m.arburst, 0);
        sim.set_input_value(io.m.arprot, 0);
        sim.set_input_value(io.m.arvalid, 0);
        sim.set_input_value(io.m.rready, 0);
        sim.set_input_value(io.s.awready, 0);
        sim.set_input_value(io.s.wready, 0);
        sim.set_input_value(io.s.bid, 0);
        sim.set_input_value(io.s.bresp, 0);
        sim.set_input_value(io.s.bvalid, 0);
        sim.set_input_value(io.s.arready, 0);
        sim.set_input_value(io.s.rid, 0);
        sim.set_input_value(io.s.rdata, 0);
        sim.set_input_value(io.s.rresp, 0);
        sim.set_input_value(io.s.rlast, 0);
        sim.set_input_value(io.s.rvalid, 0);
    };
    clear_all();
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // ── 1) 单拍读 + ID 回显 + arprot 丢弃（slave 输出 tie 0）──
    sim.set_input_value(io.m.araddr, 0x1000);
    sim.set_input_value(io.m.arlen, 0);
    sim.set_input_value(io.m.arsize, 2);
    sim.set_input_value(io.m.arburst, 0);
    sim.set_input_value(io.m.arid, 5);
    sim.set_input_value(io.m.arprot, 3);
    sim.set_input_value(io.m.arvalid, 1);
    sim.set_input_value(io.s.arready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.arvalid)) == 1, "read: slave sees arvalid");
    c.check(u64(sim.get_port_value(io.s.araddr)) == 0x1000, "read: addr forwarded");
    c.check(u64(sim.get_port_value(io.s.arid)) == 5, "read: id forwarded");
    c.check(u64(sim.get_port_value(io.s.arprot)) == 0, "read: arprot tie 0 on slave side");
    c.check(u64(sim.get_port_value(io.m.arready)) == 1, "read: master arready");
    sim.tick();
    sim.set_input_value(io.m.arvalid, 0);
    sim.set_input_value(io.s.arready, 0);

    sim.set_input_value(io.m.rready, 1);
    sim.set_input_value(io.s.rvalid, 1);
    sim.set_input_value(io.s.rdata, 0xDEAD'BEEFull);
    sim.set_input_value(io.s.rresp, 0);
    sim.set_input_value(io.s.rid, 5);
    sim.set_input_value(io.s.rlast, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.rvalid)) == 1, "read: master rvalid");
    c.check(u64(sim.get_port_value(io.m.rdata)) == 0xDEAD'BEEFull, "read: data");
    c.check(u64(sim.get_port_value(io.m.rid)) == 5, "read: id echo");
    c.check(u64(sim.get_port_value(io.m.rlast)) == 1, "read: last");
    sim.tick();
    sim.set_input_value(io.s.rvalid, 0);
    sim.set_input_value(io.s.rlast, 0);
    sim.set_input_value(io.m.rready, 0);

    // ── 2) 协议独有：W-before-AW skid（W 先入缓冲、暂不下发）──
    sim.set_input_value(io.m.wdata, 0xCAFE'0001ull);
    sim.set_input_value(io.m.wstrb, 0xF);
    sim.set_input_value(io.m.wlast, 1);
    sim.set_input_value(io.m.wvalid, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.wready)) == 1, "w skid: push ready");
    c.check(u64(sim.get_port_value(io.s.wvalid)) == 0, "w skid: not presented before AW");
    sim.tick();
    sim.set_input_value(io.m.wvalid, 0);

    sim.set_input_value(io.m.awaddr, 0x1000);
    sim.set_input_value(io.m.awlen, 0);
    sim.set_input_value(io.m.awsize, 2);
    sim.set_input_value(io.m.awburst, 0);
    sim.set_input_value(io.m.awid, 3);
    sim.set_input_value(io.m.awvalid, 1);
    sim.set_input_value(io.s.awready, 1);
    sim.set_input_value(io.s.wready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.awvalid)) == 1, "write: slave sees awvalid");
    c.check(u64(sim.get_port_value(io.s.awid)) == 3, "write: awid forwarded");
    c.check(u64(sim.get_port_value(io.m.awready)) == 1, "write: master awready");
    sim.tick();
    sim.set_input_value(io.m.awvalid, 0);
    sim.set_input_value(io.s.awready, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.wvalid)) == 1, "w skid: released after AW");
    c.check(u64(sim.get_port_value(io.s.wdata)) == 0xCAFE'0001ull, "write: wdata");
    c.check(u64(sim.get_port_value(io.s.wlast)) == 1, "write: wlast");
    sim.tick();
    sim.set_input_value(io.s.wready, 0);

    sim.set_input_value(io.m.bready, 1);
    sim.set_input_value(io.s.bvalid, 1);
    sim.set_input_value(io.s.bresp, 0);
    sim.set_input_value(io.s.bid, 3);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.bvalid)) == 1, "write: master bvalid");
    c.check(u64(sim.get_port_value(io.m.bresp)) == 0, "write: bresp okay");
    c.check(u64(sim.get_port_value(io.m.bid)) == 3, "write: bid echo");
    sim.tick();
    sim.set_input_value(io.s.bvalid, 0);
    sim.set_input_value(io.m.bready, 0);

    // ── 3) 协议独有：运行期 WRAP(2) ⇒ SlaveErr（不发总线事务）──
    sim.set_input_value(io.m.araddr, 0x1000);
    sim.set_input_value(io.m.arlen, 0);
    sim.set_input_value(io.m.arsize, 2);
    sim.set_input_value(io.m.arburst, 2);  // WRAP
    sim.set_input_value(io.m.arid, 7);
    sim.set_input_value(io.m.arvalid, 1);
    sim.set_input_value(io.m.rready, 1);
    sim.set_input_value(io.s.arready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.arvalid)) == 0, "wrap: no bus transaction");
    c.check(u64(sim.get_port_value(io.m.arready)) == 1, "wrap: request consumed locally");
    sim.tick();
    sim.set_input_value(io.m.arvalid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.rvalid)) == 1, "wrap: local SlaveErr beat");
    c.check(u64(sim.get_port_value(io.m.rresp)) == 2, "wrap: rresp SlaveErr");
    c.check(u64(sim.get_port_value(io.m.rid)) == 7, "wrap: id echo");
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

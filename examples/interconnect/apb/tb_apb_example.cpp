// examples/interconnect/apb/tb_apb_example.cpp
//
// 激励驱动（**含 main**）：默认 = C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式。
// 协议独有区分断言：APB 两相（SETUP: psel=1/penable=0 → ACCESS: penable=1）+
// PSLVERR → SlaveErr → 回程 PSLVERR 的忠实映射。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "apb_example_top.h"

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
    return std::make_unique<apb_example::ApbExampleTop>(
        nullptr, apb_example::kApbRootName);
}

int run_verification() {
    using namespace ch;
    using namespace apb_example;
    Checker c;

    ch::ch_device<ApbExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.m.psel, 0);
    sim.set_input_value(io.m.penable, 0);
    sim.set_input_value(io.m.pwrite, 0);
    sim.set_input_value(io.m.paddr, 0);
    sim.set_input_value(io.m.pwdata, 0);
    sim.set_input_value(io.m.pstrb, 0);
    sim.set_input_value(io.s.prdata, 0);
    sim.set_input_value(io.s.pready, 0);
    sim.set_input_value(io.s.pslverr, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    auto run_read = [&](std::uint64_t prdata, int pslverr, bool want_err,
                        std::uint64_t want_data) {
        sim.set_input_value(io.s.pready, 1);
        sim.set_input_value(io.s.prdata, prdata);
        sim.set_input_value(io.s.pslverr, pslverr);
        // SETUP 拍（psel=1, penable=0）
        sim.set_input_value(io.m.psel, 1);
        sim.set_input_value(io.m.penable, 0);
        sim.set_input_value(io.m.pwrite, 0);
        sim.set_input_value(io.m.paddr, 0x1000);
        sim.tick();
        // ACCESS 拍（penable=1）
        sim.set_input_value(io.m.penable, 1);
        bool seen_setup = false, seen_access = false;
        bool got = false;
        uint64_t got_data = 0, got_err = 0;
        for (int i = 0; i < 40 && !got; ++i) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.s.psel)) == 1 &&
                u64(sim.get_port_value(io.s.penable)) == 0) {
                seen_setup = true;
            }
            if (u64(sim.get_port_value(io.s.psel)) == 1 &&
                u64(sim.get_port_value(io.s.penable)) == 1) {
                seen_access = true;
            }
            if (u64(sim.get_port_value(io.m.pready)) == 1) {
                got = true;
                got_data = u64(sim.get_port_value(io.m.prdata));
                got_err = u64(sim.get_port_value(io.m.pslverr));
            } else {
                sim.tick();
            }
        }
        c.check(got, "apb: read completed with pready");
        c.check(seen_setup, "apb: two-phase SETUP (psel=1/penable=0) observed");
        c.check(seen_access, "apb: two-phase ACCESS (penable=1) observed");
        c.check(got_data == want_data, "apb: prdata matches slave response");
        c.check(got_err == (want_err ? 1u : 0u), "apb: pslverr mapped faithfully");
        sim.tick();  // 完成（psel & penable）
        sim.set_input_value(io.m.psel, 0);
        sim.set_input_value(io.m.penable, 0);
        sim.tick();
    };

    run_read(0xCAFE, 0, false, 0xCAFE);
    // PSLVERR=1 → canonical SlaveErr → 回程 PSLVERR=1（协议独有区分断言）
    run_read(0x0BAD, 1, true, 0x0BAD);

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

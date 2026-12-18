// examples/interconnect/chi/tb_chi_example.cpp
// 激励驱动（含 main）：默认 C++ 侧验证（手推期望断言 · `RESULT: checks=N fails=0`）；
// `--emit-rtl --out <dir>` = RTL 发射模式（复用 rtl_emit/cli.h）。
// ⚠️ 仅协议层接口示例（不含一致性引擎或链路层 credit/retry/CRC）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "chi_example_top.h"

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
    return std::make_unique<chi_example::ChiExampleTop>(nullptr, chi_example::kChiRootName);
}

int run_verification() {
    using namespace ch;
    using namespace chi_example;
    Checker c;
    ch::ch_device<ChiExampleTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.req_opcode, 0); sim.set_input_value(io.m.req_txnid, 0);
    sim.set_input_value(io.m.req_srcid, 0); sim.set_input_value(io.m.req_tgtid, 0);
    sim.set_input_value(io.m.req_size, 0); sim.set_input_value(io.m.req_address, 0);
    sim.set_input_value(io.m.req_data, 0); sim.set_input_value(io.m.req_valid, 0);
    sim.set_input_value(io.m.snp_opcode, 0); sim.set_input_value(io.m.snp_txnid, 0);
    sim.set_input_value(io.m.snp_srcid, 0); sim.set_input_value(io.m.snp_tgtid, 0);
    sim.set_input_value(io.m.snp_size, 0); sim.set_input_value(io.m.snp_address, 0);
    sim.set_input_value(io.m.snp_data, 0); sim.set_input_value(io.m.snp_valid, 0);
    sim.set_input_value(io.m.rsp_ready, 0); sim.set_input_value(io.m.dat_ready, 0);
    sim.set_input_value(io.s.req_ready, 0); sim.set_input_value(io.s.snp_ready, 0);
    sim.set_input_value(io.s.rsp_opcode, 0); sim.set_input_value(io.s.rsp_txnid, 0);
    sim.set_input_value(io.s.rsp_srcid, 0); sim.set_input_value(io.s.rsp_tgtid, 0);
    sim.set_input_value(io.s.rsp_data, 0); sim.set_input_value(io.s.rsp_valid, 0);
    sim.set_input_value(io.s.dat_opcode, 0); sim.set_input_value(io.s.dat_txnid, 0);
    sim.set_input_value(io.s.dat_srcid, 0); sim.set_input_value(io.s.dat_tgtid, 0);
    sim.set_input_value(io.s.dat_size, 0); sim.set_input_value(io.s.dat_data, 0);
    sim.set_input_value(io.s.dat_valid, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 协议独有：REQ opcode 0x04 (ReadNoSnp) → canonical 0；dst = TgtID
    sim.set_input_value(io.m.req_opcode, 0x04);
    sim.set_input_value(io.m.req_txnid, 1);
    sim.set_input_value(io.m.req_srcid, 2);
    sim.set_input_value(io.m.req_tgtid, 3);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.req_ready)) == 1, "chi: REQ accepted");
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.req_valid)) == 1, "chi: slave REQ valid");
    c.check(u64(sim.get_port_value(io.s.req_opcode)) == 0x04, "chi: ReadNoSnp opcode mapped");
    c.check(u64(sim.get_port_value(io.s.req_tgtid)) == 3, "chi: dst=TgtID forwarded");
    sim.set_input_value(io.s.req_ready, 1);
    sim.tick();
    sim.set_input_value(io.s.req_ready, 0);

    // 协议独有：表外 opcode 闭集拒收 ⇒ opcode_err
    sim.set_input_value(io.m.req_opcode, 0x7F);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 1);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.m.opcode_err)) == 1, "chi: out-of-set opcode rejected");
    c.check(u64(sim.get_port_value(io.s.req_valid)) == 0, "chi: rejected opcode not forwarded");
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.tick();

    // 协议独有：REQ 正向阻塞时 DAT 反向独立推进
    sim.set_input_value(io.m.req_opcode, 0x04);
    sim.set_input_value(io.m.req_valid, 1);
    sim.set_input_value(io.s.req_ready, 0);
    sim.tick();
    sim.set_input_value(io.m.req_valid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.req_valid)) == 1, "chi: REQ blocked");
    sim.set_input_value(io.s.dat_opcode, 0x04);
    sim.set_input_value(io.s.dat_data, 0xBEEF);
    sim.set_input_value(io.s.dat_valid, 1);
    sim.set_input_value(io.m.dat_ready, 0);
    sim.tick();
    sim.set_input_value(io.s.dat_valid, 0);
    sim.eval_combinational();
    c.check(u64(sim.get_port_value(io.s.req_valid)) == 1, "chi: REQ still blocked");
    c.check(u64(sim.get_port_value(io.m.dat_valid)) == 1, "chi: reverse DAT progresses");
    c.check(u64(sim.get_port_value(io.m.dat_data)) == 0xBEEF, "chi: reverse DAT data");
    sim.set_input_value(io.m.dat_ready, 1);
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

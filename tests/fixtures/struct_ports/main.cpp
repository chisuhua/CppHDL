// fixture 编译/注册验证：例化 StructPortDut，读产物端口名，证明 D3 形态真实可行。
// 不进构建；手工编译运行（命令见 tests/fixtures/struct_ports/README.md）。
#include "struct_port_dut.h"
#include "device.h"
#include "core/context.h"
#include "codegen_verilog.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());  // 吞建图 INFO

    ch::ch_device<StructPortDut> dut;
    const char *out = "/tmp/opencode/struct_fixture.sv";
    ch::toVerilog(out, dut.context());

    std::cout.rdbuf(old);

    std::ifstream f(out);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string verilog = ss.str();

    // 断言：顶层端口表含 m0_awaddr / m1_awaddr（= 前缀 + 成员名）
    int ok = 0, fail = 0;
    auto expect = [&](const char *needle) {
        if (verilog.find(needle) != std::string::npos) {
            std::printf("  [ok]   contains %s\n", needle);
            ++ok;
        } else {
            std::printf("  [FAIL] missing %s\n", needle);
            ++fail;
        }
    };
    expect("top_m0_awaddr");
    expect("top_m0_awvalid");
    expect("top_m0_awready");
    expect("top_m1_awaddr");
    expect("top_m1_rdata");

    std::printf("RESULT: %s (ok=%d fail=%d)\n", fail == 0 ? "PASS" : "FAIL", ok, fail);
    return fail == 0 ? 0 : 1;
}

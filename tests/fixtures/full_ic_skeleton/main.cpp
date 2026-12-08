// P3 骨架验证 —— Full 端口结构体（D3）+ 引擎类模板（tie-off）+ 薄 wrapper 能编译 + 发 Verilog。
// 不进构建；手工编译。仅验证 **D3 端口面在 Full 协议下可行**（引擎 5 平面路由在后续阶段）。
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "codegen_verilog.h"
#include "axi4/stream_interconnect.h"
#include <array>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
using Ports = axi4::FullMasterPorts<32, 2, 64, 8>;
using SPorts = axi4::FullSlavePorts<32, 2, 64, 8>;
using Desc = axi4::FullWindowDesc<2>;

class FullIc2x2 : public ch::Component {
public:
    __io(Ports m0{"m0_"}; Ports m1{"m1_"}; SPorts s0{"s0_"}; SPorts s1{"s1_"};)
    FullIc2x2(ch::Component *p = nullptr, const std::string &n = "full_ic_2x2")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        std::array<Ports *, 2> ms = {&io().m0, &io().m1};
        std::array<SPorts *, 2> ss = {&io().s0, &io().s1};
        Desc desc{{axi4::AxiAddrWindow{0x0000, 0x1000},
                   axi4::AxiAddrWindow{0x1000, 0x1000}}};
        axi4::StreamInterconnectEngine<2, 2, Desc>::build(ms, ss, desc);
    }
};
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    ch::ch_device<FullIc2x2> dev;
    const char *out = "/tmp/opencode/full_ic_2x2.sv";
    ch::toVerilog(out, dev.context());
    std::cout.rdbuf(old);

    std::ifstream f(out);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string sv = ss.str();
    int fail = 0;
    auto need = [&](const char *s) {
        bool ok = sv.find(s) != std::string::npos;
        std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", s);
        if (!ok) ++fail;
    };
    // D3 端口名 = 前缀 + 成员名（master/slave 各 30 根）
    need("top_m0_awaddr");
    need("top_m0_awvalid");
    need("top_m0_awready");
    need("top_m0_wlast");
    need("top_m0_rlast");
    need("top_m1_bid");
    need("top_s0_awaddr");
    need("top_s0_rvalid");
    need("top_s1_wready");
    // 反面：不应有 wlen（AXI4 W 通道无此端口）
    bool no_wlen = sv.find("top_m0_wlen") == std::string::npos;
    std::printf("  [%s] 无 top_m0_wlen（AXI4 W 通道无 wlen）\n", no_wlen ? "ok" : "FAIL");
    if (!no_wlen) ++fail;
    std::printf("RESULT: %s (fail=%d)\n", fail == 0 ? "PASS" : "FAIL", fail);
    return fail == 0 ? 0 : 1;
}

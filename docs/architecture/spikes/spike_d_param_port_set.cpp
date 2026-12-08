// Spike D —— 端口集合能否**随模板参数 N 变化**（数量 + 命名）（复现 ADR-087 D3.1 订正）
//
// 被证伪的原断言：「__io 的成员个数无法随模板参数变化」。
// 本 spike 用 vector<unique_ptr<ch_in/ch_out>> + 循环命名 ⇒ 数量与端口名**都**随 N。
//
// D3 变体：vector<unique_ptr<ch_in>> 循环命名 ⇒ 产物端口名 p_in0/p_in1/p_in2（N=3）
// D4 变体：+ 双向 out + describe 循环驱动 ⇒ 仿真 out[i]==in[i]
// 不进构建；复现命令见同目录 README.md。解释器后端。

#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "codegen_verilog.h"
#include "simulator.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {
using namespace ch::core;

int g_fail = 0;
void check(bool ok, const char *what) {
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}
uint64_t rd(ch::Simulator &sim, ch::core::lnodeimpl *ln) {
    auto it = sim.data_map().find(ln->id());
    return it == sim.data_map().end() ? UINT64_MAX : static_cast<uint64_t>(it->second);
}

// 双向端口集合（数量 + 名字随 N）
template <unsigned N>
struct VecPorts {
    std::vector<std::unique_ptr<ch_in<ch_uint<8>>>> in;
    std::vector<std::unique_ptr<ch_out<ch_uint<8>>>> out;
    explicit VecPorts(const std::string &prefix) {
        for (unsigned i = 0; i < N; ++i) {
            in.push_back(std::make_unique<ch_in<ch_uint<8>>>(prefix + "in" + std::to_string(i)));
            out.push_back(std::make_unique<ch_out<ch_uint<8>>>(prefix + "out" + std::to_string(i)));
        }
    }
};

template <unsigned N>
class VecDut : public ch::Component {
public:
    __io(VecPorts<N> p{"p_"};)  // N 个 in/out，名字 p_in0../p_out0..
    VecDut(ch::Component *parent = nullptr, const std::string &name = "vec_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        for (unsigned i = 0; i < N; ++i) {
            *io().p.out[i] = ch_uint<8>(io().p.in[i]->impl());  // out[i] = in[i]
        }
    }
};

template <unsigned N>
bool port_table_has(const std::string &sv, const std::string &needle) {
    return sv.find(needle) != std::string::npos;
}
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::printf("Spike D: port set varies with N (D3 naming + D4 sim)\n");
    std::printf("=====================================================\n");

    // D3：N=3 ⇒ 产物端口名 p_in0/p_in1/p_in2（数量+名字随 N）
    {
        ch::ch_device<VecDut<3>> dev;
        const char *out = "/tmp/opencode/spike_d.sv";
        ch::toVerilog(out, dev.context());
        std::ifstream f(out);
        std::stringstream ss;
        ss << f.rdbuf();
        std::string sv = ss.str();
        check(port_table_has<3>(sv, "top_p_in0"), "D3 N=3 端口名 top_p_in0");
        check(port_table_has<3>(sv, "top_p_in1"), "D3 N=3 端口名 top_p_in1");
        check(port_table_has<3>(sv, "top_p_in2"), "D3 N=3 端口名 top_p_in2");
        check(port_table_has<3>(sv, "top_p_out2"), "D3 N=3 端口名 top_p_out2");
        check(!port_table_has<3>(sv, "top_p_in3"), "D3 N=3 不含 top_p_in3（数量随 N）");
    }

    // D4：仿真 out[i]==in[i]
    {
        ch::ch_device<VecDut<3>> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        for (unsigned i = 0; i < 3; ++i) {
            sim.set_input_value(*io.p.in[i], static_cast<uint64_t>(0x10u + i));
        }
        sim.tick(1);
        bool all_ok = true;
        for (unsigned i = 0; i < 3; ++i) {
            uint64_t got = rd(sim, io.p.out[i]->impl());
            if (got != static_cast<uint64_t>(0x10u + i)) all_ok = false;
        }
        check(all_ok, "D4 仿真 out[i]==in[i]（i=0..2：0x10/0x11/0x12）");
    }

    std::cout.rdbuf(old);
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

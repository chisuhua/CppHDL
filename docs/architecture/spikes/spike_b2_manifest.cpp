// Spike B2 —— 端口结构体形态下的 manifest / .verif 解析链（复现 ADR-087 D3.2 / Spike B2）
//
// 验证：build_rtl_manifest() 对结构体形态 DUT 的 cpp_member 口径 =
//   端口名去掉 owner 前缀（m0_awaddr ⇒ cpp_member "m0_awaddr"），**不是** C++ 访问路径 (io().m0.awaddr)。
//
// 复用 tests/fixtures/struct_ports/ 的 StructPortDut。不进构建；解释器后端。

#include "struct_port_dut.h"
#include "device.h"
#include "core/context.h"
#include "rtl_emit/manifest.h"
#include <cstdio>
#include <iostream>
#include <sstream>

namespace {
int g_fail = 0;
void check(bool ok, const char *what) {
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::printf("Spike B2: manifest cpp_member under struct-of-ports\n");
    std::printf("==================================================\n");
    {
        ch::ch_device<StructPortDut> dev;
        auto m = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());

        // 找 top_m0_awaddr 的条目
        bool found = false;
        std::string cpp;
        for (const auto &p : m.ports) {
            if (p.name == "top_m0_awaddr") {
                found = true;
                cpp = p.cpp_member;
            }
        }
        check(found, "B2a manifest 含 top_m0_awaddr");
        // cpp_member = 名字串去掉 owner 前缀 ⇒ "m0_awaddr"（不是 io().m0.awaddr）
        check(cpp == "m0_awaddr", "B2b cpp_member == m0_awaddr（非 C++ 访问路径）");
    }
    std::cout.rdbuf(old);
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}

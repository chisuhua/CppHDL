// T3.2b —— 73 位内部 payload 的双后端一致性（ADR-087 D2/D3）
//
// InterpreterBackend 与 VerilatorBackend 各跑一遍 WideTop：
// 输入 data(64)+ctrl(9) 经内部 {ctrl,data} 73 位打包 → 73 位 ch_reg → 拆回；
// 两后端输出 MUST 都等于输入（⇒ 互相一致）。
//
// 顶层端口 64+9 ≤64 ⇒ port_width_compatible_for_verilator 通过（Verilator 后端的端口上限）。
#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "device.h"
#include "simulator.h"
#include "core/context.h"
#include "dual_backend_fixture.h"
#include "fixtures/struct_73/hier_struct_73_dut.h"
#include <cstdint>

using struct73::WideTop;

namespace {
constexpr std::uint64_t kData = 0x1122334455667788ull;
constexpr std::uint64_t kCtrl = 0x155ull;  // 9 位：0b1_0101_0101
}  // namespace

DUAL_BACKEND_TEST_PAIR(WideTop, "struct73: 73-bit payload round-trip (dual backend)",
                       "[struct73][dual]",
    [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.m.data, kData);
    sim.set_input_value(io.m.ctrl, kCtrl);
    sim.tick(1);  // posedge 采样输入进 73 位 ch_reg，组合拆回
    REQUIRE(sim.get_value(io.m.o_data) == kData);
    REQUIRE(sim.get_value(io.m.o_ctrl) == kCtrl);

    // 第二笔：验证不是「恰好初值碰巧相等」
    const std::uint64_t data2 = 0xDEADBEEFCAFEF00Dull;
    const std::uint64_t ctrl2 = 0x0ABull;
    sim.set_input_value(io.m.data, data2);
    sim.set_input_value(io.m.ctrl, ctrl2);
    sim.tick(1);
    REQUIRE(sim.get_value(io.m.o_data) == data2);
    REQUIRE(sim.get_value(io.m.o_ctrl) == ctrl2);
});

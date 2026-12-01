// 测试：`axi4::TcmAxiPortMux` —— 共享 AXI4 从口的 2:1 **单事务串行** mux
//
// ## 判据来源
// - `docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md` §2.3（五条硬约束）
// - change `rv32i-full-soc-assembly-2026-12` 的 `design.md` §2 / §6（P1–P4）
//
// ## 手推期望值（**禁抄仿真输出**）
// 每条用例的拍序都写在用例上方，由 `design.md` §2.3 的 grant 迁移式推出：
//   `g1 = busy ? holder : pick_m1`
//   `pick_m1 = !busy & want_m1 & (prefer_m1 | !want_m0)`，`prefer_m1 = !last_m1`
//   初始 `last_m1 = 1` ⇒ **首笔优先 fetch（m0）**
//   `start = !busy & (AR 或 AW 握手)` · `done = busy & (R 末拍握手 或 B 握手)`
//
// ⚠️ 全部输入端口**每拍驱动**（未驱动读到未定义值 ⇒「碰巧通过」）。
// ⚠️ 读端口的时机：`set_input_value(...)` → `sim.eval_combinational()` → 读 → `sim.tick()`
//    ⚠️ MUST NOT 用 `sim.eval()`：它会**翻转时钟**再按新时钟选路径 ⇒ 时钟为 0 时翻到 1
//       ⇒ 走 `eval_sequential()` ⇒ 组合转发**不求值**（读到全 0）。
//    `eval_combinational()` 在两个后端都做「同步输入 → 求值 → 同步输出」⇒ 同拍组合值可读。

#include <catch_amalgamated.hpp>

#include <cstdint>

#include "ch.hpp"
#include "component.h"
#include "simulator.h"
#include "dual_backend_fixture.h"

using namespace ch::core;

#include "axi4/tcm_axi_port_mux.h"

namespace {

using Mux = axi4::TcmAxiPortMux<32, 32, 4>;

/// 把 mux 的全部输入置为「空闲」态（`rst_n` 由调用方决定）
template <typename Sim, typename Io>
void mux_idle(Sim& sim, Io& io, int rst_n) {
    // ---- m0（fetch · 只读）----
    sim.set_input_value(io.m0_ar_addr, 0);
    sim.set_input_value(io.m0_ar_id, 0);
    sim.set_input_value(io.m0_ar_len, 3);
    sim.set_input_value(io.m0_ar_size, 2);
    sim.set_input_value(io.m0_ar_burst, 1);
    sim.set_input_value(io.m0_ar_valid, 0);
    sim.set_input_value(io.m0_r_ready, 1);
    // ---- m1（DMA · 五通道）----
    sim.set_input_value(io.m1_aw_addr, 0);
    sim.set_input_value(io.m1_aw_id, 0);
    sim.set_input_value(io.m1_aw_len, 0);
    sim.set_input_value(io.m1_aw_size, 2);
    sim.set_input_value(io.m1_aw_burst, 1);
    sim.set_input_value(io.m1_aw_valid, 0);
    sim.set_input_value(io.m1_w_data, 0);
    sim.set_input_value(io.m1_w_strb, 0xF);
    sim.set_input_value(io.m1_w_last, 0);
    sim.set_input_value(io.m1_w_valid, 0);
    sim.set_input_value(io.m1_b_ready, 1);
    sim.set_input_value(io.m1_ar_addr, 0);
    sim.set_input_value(io.m1_ar_id, 0);
    sim.set_input_value(io.m1_ar_len, 0);
    sim.set_input_value(io.m1_ar_size, 2);
    sim.set_input_value(io.m1_ar_burst, 1);
    sim.set_input_value(io.m1_ar_valid, 0);
    sim.set_input_value(io.m1_r_ready, 1);
    // ---- s（共享侧 · 下游 slave 视角）----
    sim.set_input_value(io.s_aw_ready, 1);
    sim.set_input_value(io.s_w_ready, 1);
    sim.set_input_value(io.s_b_id, 0);
    sim.set_input_value(io.s_b_resp, 0);
    sim.set_input_value(io.s_b_valid, 0);
    sim.set_input_value(io.s_ar_ready, 1);
    sim.set_input_value(io.s_r_id, 0);
    sim.set_input_value(io.s_r_data, 0);
    sim.set_input_value(io.s_r_resp, 0);
    sim.set_input_value(io.s_r_last, 0);
    sim.set_input_value(io.s_r_valid, 0);
    // ---- 复位 ----
    sim.set_input_value(io.rst_n, rst_n);
}

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

}  // namespace

// ============================================================================
// P1：两侧同时请求 ⇒ 该拍恰好一个被转发；另一侧 ready 恒 0；完成后轮转
// ============================================================================
// 拍序（手推）：
//   t0  rst_n=0                          ⇒ busy=0 · holder=0 · last_m1=1（复位初值）
//   t1  m0_ar=0x80000000 · m1_ar=0x80000040（都 valid）
//        prefer_m1 = !last_m1 = 0 · want_m0=1 ⇒ pick_m1 = 0 ⇒ g0=1
//        ⇒ s_ar_valid=1 · s_ar_addr=0x80000000 · m0_ar_ready=1 · **m1_ar_ready=0**
//        ⇒ tick：start ⇒ busy=1 · holder=0
//   t2  m0 撤 AR · m1 仍请求
//        busy=1 ⇒ g1=holder=0 ⇒ s_ar_valid=0 · m1_ar_ready=0（**在途期不接第二笔**）
//   t3  共享侧回末拍：s_r_valid=1 · s_r_last=1 · s_r_data=0xAAAA0000 · m0_r_ready=1
//        ⇒ m0_r_valid=1 · **m1_r_valid=0** · s_r_ready=1
//        ⇒ tick：rd_done ⇒ busy=0 · last_m1=holder=0
//   t4  只剩 m1 请求 ⇒ prefer_m1 = !last_m1 = 1 ⇒ **m1 获得**（轮转生效）
DUAL_BACKEND_TEST_PAIR(
    Mux,
    "TcmAxiPortMux: P1 两侧同请求只放一个 + 完成后轮转给另一侧",
    "[axi4][mux][serial][dual]",
    [&]() {
        auto& io = dev.instance().io();

        mux_idle(sim, io, 0);
        sim.tick();  // t0：复位

        // t1：两侧同拍请求
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m0_ar_valid, 1);
        sim.set_input_value(io.m0_ar_addr, 0x80000000);
        sim.set_input_value(io.m1_ar_valid, 1);
        sim.set_input_value(io.m1_ar_addr, 0x80000040);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_ar_addr)) == 0x80000000);  // 首笔给 fetch
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 0);  // 未授予 ⇒ 不握手
        sim.tick();                                              // start ⇒ busy=1 · holder=0

        // t2：m0 撤请求，m1 仍请求 —— 在途期不得穿透
        sim.set_input_value(io.m0_ar_valid, 0);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 0);
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 0);
        sim.tick();

        // t3：读完成（末拍）
        mux_idle(sim, io, 1);
        sim.set_input_value(io.s_r_valid, 1);
        sim.set_input_value(io.s_r_last, 1);
        sim.set_input_value(io.s_r_data, 0xAAAA0000);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.m0_r_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_r_valid)) == 0);
        REQUIRE(u64(sim.get_port_value(io.m0_r_data)) == 0xAAAA0000);
        REQUIRE(u64(sim.get_port_value(io.s_r_ready)) == 1);
        sim.tick();  // rd_done ⇒ busy=0 · last_m1=0

        // t4：轮转 ⇒ 这次给 m1
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m1_ar_valid, 1);
        sim.set_input_value(io.m1_ar_addr, 0x80000040);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_ar_addr)) == 0x80000040);
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 0);
        sim.tick();
    });

// ============================================================================
// P2：未授予侧 **双向** mask（valid 不外泄 + ready 不回送）
// ============================================================================
// 拍序（手推）：
//   t1  只有 m1 请求 ⇒ g1=1（want_m0=0）⇒ s_ar_valid=1 · m1_ar_ready=1 · m0_ar_ready=0
//   t2  在途（holder=1）：m0 拉 ar_valid
//        ⇒ s_ar_valid=0（正向 mask）· m0_ar_ready=0（反向 mask）
//   t3  s_r_valid=1 · m1_r_ready=**0** · m0_r_ready=1
//        ⇒ s_r_ready 只取自授予侧 ⇒ **0**（若把未授予侧 ready 也或进来会变 1 ⇒ 幻影握手）
//   t4  m1_r_ready=1 ⇒ s_r_ready=1 · m1_r_valid=1 · m0_r_valid=0 ⇒ tick 完成 · last_m1=1
//   t5  m0 单独请求 ⇒ prefer_m1 = !1 = 0 ⇒ **m0 获得**（轮转）
DUAL_BACKEND_TEST_PAIR(
    Mux,
    "TcmAxiPortMux: P2 未授予侧 valid/ready 双向 mask",
    "[axi4][mux][serial][dual]",
    [&]() {
        auto& io = dev.instance().io();

        mux_idle(sim, io, 0);
        sim.tick();

        // t1：m1 单侧请求
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m1_ar_valid, 1);
        sim.set_input_value(io.m1_ar_addr, 0x80000040);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 0);
        sim.tick();  // busy=1 · holder=1

        // t2：m0 在途期拉请求 ⇒ 不穿透
        sim.set_input_value(io.m0_ar_valid, 1);
        sim.set_input_value(io.m0_ar_addr, 0x80000000);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 0);
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 0);
        sim.tick();

        // t3：共享侧有数据，但**授予侧**未 ready ⇒ 不得握手
        sim.set_input_value(io.m0_ar_valid, 0);
        sim.set_input_value(io.s_r_valid, 1);
        sim.set_input_value(io.s_r_last, 1);
        sim.set_input_value(io.s_r_data, 0x5A5A5A5A);
        sim.set_input_value(io.m1_r_ready, 0);
        sim.set_input_value(io.m0_r_ready, 1);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_r_ready)) == 0);
        REQUIRE(u64(sim.get_port_value(io.m0_r_valid)) == 0);  // 未授予侧收不到 R
        sim.tick();

        // t4：授予侧 ready ⇒ 握手并完成
        sim.set_input_value(io.m1_r_ready, 1);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_r_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_r_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_r_data)) == 0x5A5A5A5A);
        sim.tick();  // done ⇒ last_m1 = 1

        // t5：轮转 ⇒ m0
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m0_ar_valid, 1);
        sim.set_input_value(io.m0_ar_addr, 0x80000000);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 0);
        sim.tick();
    });

// ============================================================================
// P3：写方向 grant **持到 B 握手**（不得在 `w_last` 释放）—— 变异 M1 的靶子
// ============================================================================
// 拍序（手推）：
//   t1  m1_aw_valid=1（唯一请求）⇒ g1=1 ⇒ s_aw_valid=1 · m1_aw_ready=1
//        ⇒ tick：start ⇒ busy=1 · holder=1 · **wr_mode=1**
//   t2  W 末拍（w_last=1）· s_w_ready=1 · s_b_valid=0
//        ⇒ s_w_valid=1 · m1_w_ready=1（AXI 允许 W 在 AW 之后；B 尚未到）
//   t3  s_b_valid=1 · m1_b_ready=0 · m0 拉 ar_valid 想插队
//        ⇒ m1_b_valid=1 · s_b_ready=0 · **m0_ar_ready=0** · s_ar_valid=0
//        ⚠️ 用 `w_last` 当完成条件的实现会在 t2 就清 busy ⇒ 本拍 m0_ar_ready=1 ⇒ 红
//   t4  m1_b_ready=1 ⇒ s_b_ready=1 ⇒ tick：wr_done ⇒ busy=0 · last_m1=1
//   t5  m0 请求 ⇒ 轮转 ⇒ m0 获得
DUAL_BACKEND_TEST_PAIR(
    Mux,
    "TcmAxiPortMux: P3 写 grant 持到 B 握手（w_last 不是完成条件）",
    "[axi4][mux][serial][dual]",
    [&]() {
        auto& io = dev.instance().io();

        mux_idle(sim, io, 0);
        sim.tick();

        // t1：AW 握手
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m1_aw_valid, 1);
        sim.set_input_value(io.m1_aw_addr, 0x80000080);
        sim.set_input_value(io.m1_aw_len, 0);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_aw_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_aw_addr)) == 0x80000080);
        REQUIRE(u64(sim.get_port_value(io.m1_aw_ready)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 0);
        sim.tick();  // busy=1 · holder=1 · wr_mode=1

        // t2：W 末拍
        sim.set_input_value(io.m1_aw_valid, 0);
        sim.set_input_value(io.m1_w_valid, 1);
        sim.set_input_value(io.m1_w_last, 1);
        sim.set_input_value(io.m1_w_data, 0x11112222);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_w_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_w_last)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_w_data)) == 0x11112222);
        REQUIRE(u64(sim.get_port_value(io.m1_w_ready)) == 1);
        sim.tick();

        // t3：W 已发完、B 未握手 ⇒ grant MUST 仍持在 m1
        sim.set_input_value(io.m1_w_valid, 0);
        sim.set_input_value(io.m1_w_last, 0);
        sim.set_input_value(io.m1_b_ready, 0);
        sim.set_input_value(io.s_b_valid, 1);
        sim.set_input_value(io.s_b_id, 0);
        sim.set_input_value(io.m0_ar_valid, 1);
        sim.set_input_value(io.m0_ar_addr, 0x80000000);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.m1_b_valid)) == 1);
        REQUIRE(u64(sim.get_port_value(io.s_b_ready)) == 0);
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 0);
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 0);
        sim.tick();

        // t4：B 握手 ⇒ 完成
        sim.set_input_value(io.m1_b_ready, 1);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_b_ready)) == 1);
        sim.tick();  // wr_done ⇒ busy=0 · last_m1=1

        // t5：轮转 ⇒ m0
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m0_ar_valid, 1);
        sim.set_input_value(io.m0_ar_addr, 0x80000000);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.m0_ar_ready)) == 1);
        sim.tick();
    });

// ============================================================================
// P4：burst 在途期复位 ⇒ grant / 在途标志 / 写模式全部清零，释放后能重新工作
// ============================================================================
// 拍序（手推）：
//   t1  m1_aw_valid=1 ⇒ 握手 ⇒ busy=1 · holder=1 · wr_mode=1
//   t2  rst_n=0（一个时钟沿）⇒ busy=0 · holder=0 · wr_mode=0 · last_m1=1
//   t3  rst_n=1 · m1 拉 ar_valid + w_valid
//        ⇒ AR 被接受（m1_ar_ready=1）
//        ⇒ **s_w_valid=0**（wr_mode/busy 已清 ⇒ 残留的 W 不得穿透到共享侧）
DUAL_BACKEND_TEST_PAIR(
    Mux,
    "TcmAxiPortMux: P4 在途复位清零 grant/写模式",
    "[axi4][mux][serial][dual]",
    [&]() {
        auto& io = dev.instance().io();

        mux_idle(sim, io, 0);
        sim.tick();

        // t1：起一笔写（AW 握手，W 未发）
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m1_aw_valid, 1);
        sim.set_input_value(io.m1_aw_addr, 0x80000080);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.m1_aw_ready)) == 1);
        sim.tick();  // busy=1 · wr_mode=1

        // t2：中途复位
        mux_idle(sim, io, 0);
        sim.tick();

        // t3：复位释放后 —— 读请求能被接受，残留 W 不穿透
        mux_idle(sim, io, 1);
        sim.set_input_value(io.m1_ar_valid, 1);
        sim.set_input_value(io.m1_ar_addr, 0x80000040);
        sim.set_input_value(io.m1_w_valid, 1);
        sim.set_input_value(io.m1_w_last, 1);
        sim.eval_combinational();
        REQUIRE(u64(sim.get_port_value(io.s_w_valid)) == 0);   // 写模式已清
        REQUIRE(u64(sim.get_port_value(io.m1_ar_ready)) == 1);  // 可重新工作
        REQUIRE(u64(sim.get_port_value(io.s_ar_valid)) == 1);
        sim.tick();
    });

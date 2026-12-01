/**
 * @file test_full_fetch_backpressure.cpp
 * @brief `FullIfStage` 的**三态反压**判据（AC-4 / design.md §7.2 的 A4-1..A4-6）
 *
 * 判据源 = `openspec/changes/rv32i-full-fetch-bus-2026-11/design.md` §7.2（逐行对应）。
 * 每条用例的注释写明「期望值由哪张拍表推出」—— **禁从仿真输出反推**。
 *
 * 三态语义（design.md §4.2）：
 *   `fetch_stall & !hazard_stall` ⇒ 不装 + `valid` 清零 + PC 冻结 + 填 skid
 *   `fetch_stall & hazard_stall`  ⇒ 不装 + `valid` **保持** + PC 冻结 + 填 skid
 *   `flush` / `trap_flush`        ⇒ 不装 + kill + 重定向 + 清 skid（最高优先）
 *
 * ⚠️ `FullIfStage` 的 `instr_ready` = I-L1 的 `ready`（「该请求已被接受」，`data` = `ready`+1）
 *    ⇒ 本文件的 `instr_data` 表示「**当拍到达**的那条」（即上一拍被接受请求的响应）。
 * ⚠️ `rst` **高有效**（与共享件一致）⇒ 正常工作驱动 0。
 * ⚠️ 9 个输入端口**每拍全部驱动**（未驱动 = 未定义值）。
 */

#include "catch_amalgamated.hpp"
#include <cstdint>

#include "ch.hpp"
#include "device.h"
#include "simulator.h"
#include "cpu/pipeline/stages/full_if_stage.h"
#include "dual_backend_fixture.h"

namespace {

// 一拍：9 个输入端口全部显式驱动
template <typename Sim, typename Dev>
void ftick(Sim& sim, Dev& dev, bool rst, bool stall, bool flush, bool ready,
           std::uint32_t instr_data, bool branch_valid = false,
           std::uint32_t branch_target = 0, bool trap_flush = false,
           std::uint32_t trap_target = 0) {
    auto& io = dev.instance().io();
    sim.set_input_value(io.rst, rst);
    sim.set_input_value(io.stall, stall);
    sim.set_input_value(io.flush, flush);
    sim.set_input_value(io.instr_data, instr_data);
    sim.set_input_value(io.instr_ready, ready);
    sim.set_input_value(io.branch_valid, branch_valid);
    sim.set_input_value(io.branch_target, branch_target);
    sim.set_input_value(io.trap_flush, trap_flush);
    sim.set_input_value(io.trap_target, trap_target);
    sim.tick();
}

std::uint64_t u64(const auto& v) { return static_cast<std::uint64_t>(v); }

}  // namespace

// ----------------------------------------------------------------------------
// A4-1：`fetch_stall` 连续 N 拍 ⇒ PC 冻结 + `if_id_valid = 0`
// ----------------------------------------------------------------------------
// 期望来源：design.md §4.2 第 1 行 + §4.3 站点①⑤。
// 手推（skid 必须为**空**，否则排空会把 valid 抬起来 ⇒ 本用例的前置是 `advance_d1 = 0`）：
//   tick0 (rst=1, ready=0) : ready_d1 ← 0 ⇒ 后续 advance_d1 恒 0 ⇒ 不会填充 skid
//   tick1 (ready=0, stall=0): fetch_stall ⇒ pc_update_en=0、if_id_update_en=0
//   tick2/3 (同上)          : 仍冻结
//   ⇒ `io().pc` 保持 tick1 后的值不变；`valid` 恒 0（kill 来自 fetch_stall & !hazard）
DUAL_BACKEND_TEST_PAIR(
    riscv::FullIfStage,
    "FullIfStage - A4-1 fetch_stall holds PC and clears valid",
    "[pipeline][fetch][full][backpressure][dual]",
    [&]() {
        auto& io = dev.instance().io();

        ftick(sim, dev, true, false, false, false, 0x0u);
        ftick(sim, dev, false, false, false, false, 0x11111111u);
        const auto pc_after_first_stall = u64(sim.get_port_value(io.pc));

        ftick(sim, dev, false, false, false, false, 0x22222222u);
        ftick(sim, dev, false, false, false, false, 0x33333333u);

        REQUIRE(u64(sim.get_port_value(io.pc)) == pc_after_first_stall);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 0u);
    });

// ----------------------------------------------------------------------------
// A4-2：`fetch_stall & hazard_stall` 同拍 ⇒ `if_id_valid` **保持**
// ----------------------------------------------------------------------------
// 期望来源：design.md §4.2 第 2 行 + §4.3 站点④（**条件式** kill）。
// 手推：
//   tick1/2 (ready=1)      : tick2 后 valid=1（primed 在 tick1 沿后为 1）
//   tick3/4 (stall=1,ready=0): kill 集 = … | (fetch_stall & **!hazard_stall**) = 0 ⇒ valid **保持 1**
//   ⇒ 若实现写成无条件 kill ⇒ tick3 后 valid=0 ⇒ 红
DUAL_BACKEND_TEST_PAIR(
    riscv::FullIfStage,
    "FullIfStage - A4-2 fetch_stall with hazard keeps valid",
    "[pipeline][fetch][full][backpressure][dual]",
    [&]() {
        auto& io = dev.instance().io();

        ftick(sim, dev, true, false, false, true, 0x0u);
        ftick(sim, dev, false, false, false, true, 0x11111111u);
        ftick(sim, dev, false, false, false, true, 0x22222222u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

        ftick(sim, dev, false, true, false, false, 0x33333333u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);
        ftick(sim, dev, false, true, false, false, 0x44444444u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);
    });

// ----------------------------------------------------------------------------
// A4-3 / A4-4 / A4-5：miss 窗首拍填充 · 稳态不重复 · 排空拍 valid=1
// ----------------------------------------------------------------------------
// 期望来源：design.md §4.4（完整合取）+ §4.3 末段（排空独立 + 排空拍 valid）。
// 手推（`pc_reg` 初值 0x80000000；IF/ID 的 `pc` 落后 `pc_reg` 两拍）：
//   tick0 (rst=1, ready=1)     : ready_d1 ← 1
//   tick1 (ready=1)            : fetch_pc ← 0x80000000；IF/ID ← (…, 0x11111111)；valid=0（primed 沿前=0）
//   tick2 (ready=1)            : fetch_pc ← 0x80000004；IF/ID ← (0x80000000, 0x22222222)；valid=1
//   tick3 (**ready=0**)        : ★ miss 窗首拍 —— advance_d1(=ready_d1·¬stall_d1)=1
//                                ⇒ **填充 skid** ← (0x33333333, fetch_pc=0x80000004)
//                                ⇒ 同时 kill valid（fetch_stall & !hazard）
//   tick4 (**ready=0**)        : advance_d1 = ready_d1(tick3)=0 ⇒ **不填**；skid 非空 ⇒ **排空**
//                                ⇒ IF/ID ← (0x80000004, 0x33333333)、valid **置 1**
//   tick5 (**ready=0**)        : skid 空 ⇒ 不排空 ⇒ IF/ID 的数据 **保持**（A4-4：稳态 miss 不覆盖）；
//                                `valid` 按三态表第 1 行（`fetch_stall & !hazard_stall`）**清零**
//                                —— 该指令已在 tick4（`valid=1` 的那拍）被 ID 取走 ⇒ 后接气泡是正确语义
DUAL_BACKEND_TEST_PAIR(
    riscv::FullIfStage,
    "FullIfStage - A4-3/4/5 miss-window first cycle fills skid, steady state does not, drain sets valid",
    "[pipeline][fetch][full][backpressure][dual]",
    [&]() {
        auto& io = dev.instance().io();

        ftick(sim, dev, true, false, false, true, 0x0u);
        ftick(sim, dev, false, false, false, true, 0x11111111u);
        ftick(sim, dev, false, false, false, true, 0x22222222u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

        // ★ miss 窗首拍：这一拍到达的 0x33333333 必须被 skid 接住
        ftick(sim, dev, false, false, false, false, 0x33333333u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 0u);

        // 排空拍：IF/ID 装 skid（= tick3 那一对），valid 直接置 1
        ftick(sim, dev, false, false, false, false, 0x44444444u);
        REQUIRE(u64(sim.get_port_value(io.instruction)) == 0x33333333u);
        REQUIRE(u64(sim.get_port_value(io.pc)) == 0x80000004u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

        // 稳态 miss：skid 空 + advance_d1=0 ⇒ IF/ID 的数据**不**被本拍到达的 0x5555 覆盖；
        // `valid` 按三态表第 1 行清零（该指令已在上一拍被 ID 取走 ⇒ 后接气泡是正确的）
        ftick(sim, dev, false, false, false, false, 0x55555555u);
        REQUIRE(u64(sim.get_port_value(io.instruction)) == 0x33333333u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 0u);
    });

// ----------------------------------------------------------------------------
// A4-6：`flush` 与「请求被接受」同拍 ⇒ T 拍到达的指令 **MUST NOT** 进 IF/ID / skid
// ----------------------------------------------------------------------------
// 期望来源：design.md §5.2（flush 优先于 accept）+ §4.3 站点①③。
// 手推：
//   tick1 (ready=1)                 : fetch_pc ← 0x80000000
//   tick2 (ready=1, data=0x2222…)   : IF/ID ← (0x80000000, 0x22222222)；valid=1
//   tick3 (**flush=1**, ready=1, data=0x3333…) : if_id_update_en=0（flush）；
//                                     skid_fill_en 含 `!(flush|…)` ⇒ **不填充**
//   tick4 (flush=0, data=0x4444…)   : `flush_d1 = 1`（tick3 后）⇒ 仍不装、不填
//   ⇒ tick4 后 IF/ID 仍是 tick2 装的 0x22222222，且 `valid = 0`（kill 域含 flush / flush_d1）
DUAL_BACKEND_TEST_PAIR(
    riscv::FullIfStage,
    "FullIfStage - A4-6 flush on the accept cycle blocks the arriving instruction",
    "[pipeline][fetch][full][backpressure][dual]",
    [&]() {
        auto& io = dev.instance().io();

        ftick(sim, dev, true, false, false, true, 0x0u);
        ftick(sim, dev, false, false, false, true, 0x11111111u);
        ftick(sim, dev, false, false, false, true, 0x22222222u);
        REQUIRE(u64(sim.get_port_value(io.instruction)) == 0x22222222u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

        ftick(sim, dev, false, false, /*flush=*/true, true, 0x33333333u);
        ftick(sim, dev, false, false, false, true, 0x44444444u);

        REQUIRE(u64(sim.get_port_value(io.instruction)) == 0x22222222u);
        REQUIRE(u64(sim.get_port_value(io.valid)) == 0u);
    });

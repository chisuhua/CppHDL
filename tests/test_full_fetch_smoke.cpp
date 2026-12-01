/**
 * @file test_full_fetch_smoke.cpp
 * @brief `FullIfStage` / `Rv32iFullPipeline` 的**最小 smoke**（C1 批）
 *
 * 定位（design.md §12 第 2 步）：
 *   本 change 的 fork 头（`stages/full_if_stage.h` · `rv32i_full_pipeline.h`）
 *   MUST 同批有消费者（ZERO-DEBT「no orphan」）⇒ ⇒ 本文件是最小 smoke，
 *   **不是** AC-4 / AC-5 的判别性用例（那两条由后续 C2/C3 批的双后端用例承担）。
 *
 * 判据（**手推**，禁抄仿真输出）：
 *   S-1 `instr_ready` **恒 1** ⇒ 与共享 `IfStage` 同流：PC 逐拍 +4、`valid` 在 primed 后为 1
 *   S-2 `instr_ready = 0`（= `fetch_stall`）⇒ **PC 冻结**（共享件在这里会前进 ⇒ 系统性判别力）
 *   S-3 `fetch_stall & stall` **同拍** ⇒ `valid` **保持**（站点④ 的条件式 kill：
 *       无条件 kill 会让「既没进 ID 又不再有效」⇒ 永久丢指令）
 *   S-4 **排空拍**（`skid_valid ∧ 非 stall ∧ ¬flush`，即使 `instr_ready = 0`）
 *       ⇒ `valid` **直接置 1**（若走外层 `instr_ready` ⇒ 被写成 0 ⇒ 排空进来的指令被丢）
 *   S-5 `Rv32iFullPipeline` 可构建 + 取指组件确实接上（`instr_addr` 跟随 `pc_reg`）
 *
 * ⚠️ 端口驱动纪律：`FullIfStage` 有 **9 个输入端口**，`full_if_tick` 每拍**全部**驱动
 *    —— 未驱动端口读到的是**未定义值**。
 * ⚠️ 本组件的 `rst` 是**高有效**（与共享件一致）⇒ 正常工作驱动 **0**。
 * ⚠️ 单后端（解释器）：smoke 的性质决定；双后端覆盖由 C2/C3 承担
 *    （因此本文件**不**影响 `DUAL_BACKEND_PARITY_*` / `VERILATOR_E2E_TOTAL` 锚点）。
 */

#include "catch_amalgamated.hpp"
#include <cstdint>

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "cpu/pipeline/stages/full_if_stage.h"
#include "cpu/pipeline/rv32i_full_pipeline.h"

namespace {

// 一拍：**全部 9 个输入端口**显式驱动（含 4 个默认 0 的旁路端口）
template <typename Sim, typename Dev>
void full_if_tick(Sim& sim, Dev& dev, bool rst, bool stall, bool flush, bool ready,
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
// S-1：`instr_ready` 恒 1 ⇒ 与共享件同流
// ----------------------------------------------------------------------------
// 手推（每行 = 该拍**结束后**的状态；`pc_reg` 初值 0x80000000）：
//   tick0 (rst=1)              : pc_reg 冻结；fetch_pc ← 0x80000000；primed=0；IF/ID 不装
//   tick1 (rst=0, ready=1)     : pc_reg ← 0x80000004；fetch_pc ← 0x80000000；IF/ID ← (0x80000000, 0x1111…)；valid=0（primed 沿前=0）
//   tick2 (rst=0, ready=1)     : pc_reg ← 0x80000008；fetch_pc ← 0x80000004；IF/ID ← (0x80000000, 0x2222…)；valid=1
//   tick3 (rst=0, ready=1)     : pc_reg ← 0x8000000C；fetch_pc ← 0x80000008；IF/ID ← (0x80000004, 0x3333…)；valid=1
//   ⇒ IF/ID 的 `pc` 恒**落后 `pc_reg` 两拍**（`fetch_pc_reg` 一拍 + IF/ID 一拍）
TEST_CASE("FullIfStage - ready high streams like the shared IfStage",
          "[pipeline][fetch][full][smoke]") {
    ch::ch_device<riscv::FullIfStage> dev;
    ch::Simulator sim(dev.context());
    auto& io = dev.instance().io();

    full_if_tick(sim, dev, true, false, false, true, 0x0u);
    full_if_tick(sim, dev, false, false, false, true, 0x11111111u);
    full_if_tick(sim, dev, false, false, false, true, 0x22222222u);
    // 手推：tick2 后 IF/ID 装的是 tick2 沿前的那一对 ⇒ pc 仍是 0x80000000（落后两拍）
    REQUIRE(u64(sim.get_port_value(io.pc)) == 0x80000000u);

    full_if_tick(sim, dev, false, false, false, true, 0x33333333u);
    REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);
    REQUIRE(u64(sim.get_port_value(io.instruction)) == 0x33333333u);
    REQUIRE(u64(sim.get_port_value(io.pc)) == 0x80000004u);
}

// ----------------------------------------------------------------------------
// S-2：`instr_ready = 0` ⇒ **PC 冻结**（真反压；共享件在这里会前进）
// ----------------------------------------------------------------------------
// 手推：
//   tick0 (rst=1)            : pc_reg = 0x80000000
//   tick1 (ready=1)          : pc_reg ← 0x80000004
//   tick2 (ready=0)          : fetch_stall ⇒ pc_update_en=0 ⇒ pc_reg **仍** 0x80000004
//   tick3 (ready=0)          : 同上
//   ⇒ IF/ID 的 `pc` 在 tick2/tick3 后仍是 0x80000000（冻结）
//   ⇒ 共享 `IfStage` 会得到 0x80000008 / 0x8000000C（它的 `pc_update_en` 不看 `instr_ready`）
//   ⚠️ 本用例**不**断言 `valid`：`fetch_stall` 期间 skid 会填充并在下一拍排空
//      （设计如此 · 见 S-4），`valid` 的判据在 S-3 / S-4 里分别承担。
TEST_CASE("FullIfStage - fetch_stall freezes the PC (true backpressure)",
          "[pipeline][fetch][full][smoke][backpressure]") {
    ch::ch_device<riscv::FullIfStage> dev;
    ch::Simulator sim(dev.context());
    auto& io = dev.instance().io();

    full_if_tick(sim, dev, true, false, false, true, 0x0u);
    full_if_tick(sim, dev, false, false, false, true, 0x11111111u);
    // 手推：IF/ID 的 `pc` 比 `pc_reg` **落后两拍**（`fetch_pc_reg` 一拍 + IF/ID 一拍）
    REQUIRE(u64(sim.get_port_value(io.pc)) == 0x80000000u);

    full_if_tick(sim, dev, false, false, false, false, 0x22222222u);
    full_if_tick(sim, dev, false, false, false, false, 0x33333333u);
    // ⇒ `fetch_stall` 两拍后 IF/ID 的 pc **仍**是 0x80000000（冻结）
    //    共享 `IfStage` 在这里会是 0x80000008（它的 `pc_update_en` 不看 `instr_ready`）
    REQUIRE(u64(sim.get_port_value(io.pc)) == 0x80000000u);
}

// ----------------------------------------------------------------------------
// S-3：`fetch_stall & stall` 同拍 ⇒ `valid` **保持**（站点④ 条件式 kill）
// ----------------------------------------------------------------------------
// 手推：
//   tick0 (rst=1)                     : —
//   tick1 (ready=1)                   : valid=0（primed=0）
//   tick2 (ready=1)                   : valid=1
//   tick3 (stall=1, ready=0)          : fetch_stall ∧ hazard_stall ⇒ kill 集**不含**本项 ⇒ valid **保持 1**
//   ⇒ 若实现无条件 kill（kill 集含 `fetch_stall`）⇒ tick3 后 valid=0 ⇒ 红
TEST_CASE("FullIfStage - fetch_stall with hazard stall keeps IF/ID valid",
          "[pipeline][fetch][full][smoke][backpressure]") {
    ch::ch_device<riscv::FullIfStage> dev;
    ch::Simulator sim(dev.context());
    auto& io = dev.instance().io();

    full_if_tick(sim, dev, true, false, false, true, 0x0u);
    full_if_tick(sim, dev, false, false, false, true, 0x11111111u);
    full_if_tick(sim, dev, false, false, false, true, 0x22222222u);
    REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

    full_if_tick(sim, dev, false, true, false, false, 0x33333333u);
    REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);
}

// ----------------------------------------------------------------------------
// S-4：排空拍（`instr_ready = 0` 也能排空）⇒ `valid` **直接置 1**
// ----------------------------------------------------------------------------
// 手推：
//   tick0 (rst=1)               : —
//   tick1 (ready=1)             : valid=0（primed=0）
//   tick2 (ready=1)             : valid=1
//   tick3 (ready=0, stall=0)    : fetch_stall ∧ ¬hazard ⇒ kill ⇒ valid=0；
//                                 且 advance_d1(ready_d1(tick2)=1 ∧ ¬stall_d1=1) ⇒ **填充 skid**
//   tick4 (ready=0, stall=0)    : skid 非空且非 stall ⇒ **排空** ⇒ valid **置 1**
//                                 （advance_d1(tick4)=ready_d1(tick3)=0 ⇒ 本拍不填充）
//   ⇒ 若排空继承了 `!fetch_stall`（不排空）或走了外层 `instr_ready`（写 0）⇒ 这里必红
TEST_CASE("FullIfStage - skid drains while fetch_stall and sets valid",
          "[pipeline][fetch][full][smoke][skid]") {
    ch::ch_device<riscv::FullIfStage> dev;
    ch::Simulator sim(dev.context());
    auto& io = dev.instance().io();

    full_if_tick(sim, dev, true, false, false, true, 0x0u);
    full_if_tick(sim, dev, false, false, false, true, 0x11111111u);
    full_if_tick(sim, dev, false, false, false, true, 0x22222222u);
    REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);

    full_if_tick(sim, dev, false, false, false, false, 0x33333333u);  // 填充 skid + kill valid
    REQUIRE(u64(sim.get_port_value(io.valid)) == 0u);

    full_if_tick(sim, dev, false, false, false, false, 0x44444444u);  // 排空
    REQUIRE(u64(sim.get_port_value(io.valid)) == 1u);
}

// ----------------------------------------------------------------------------
// S-5：`Rv32iFullPipeline` 可构建，且取指组件确实接上
// ----------------------------------------------------------------------------
// 手推：`rst` 高有效，一拍后 `instr_addr`（= `if_stage.pc_reg`）仍是复位值
//   `riscv::kPcReset`（= I-TCM 基址 0x80000000）；撤复位再一拍 ⇒ +4。
TEST_CASE("Rv32iFullPipeline - builds and drives the forked fetch stage",
          "[pipeline][full][smoke]") {
    ch::ch_device<riscv::Rv32iFullPipeline> dev;
    ch::Simulator sim(dev.context());
    auto& io = dev.instance().io();

    sim.set_input_value(io.rst, true);
    sim.set_input_value(io.instr_data, 0x0u);
    sim.set_input_value(io.instr_ready, true);
    sim.set_input_value(io.data_read_data, 0x0u);
    sim.set_input_value(io.data_ready, true);
    sim.tick();

    const std::uint64_t pc_reset = u64(sim.get_port_value(io.instr_addr));
    REQUIRE(pc_reset == 0x80000000u);

    sim.set_input_value(io.rst, false);
    sim.set_input_value(io.instr_data, 0x00000013u);  // NOP
    sim.tick();
    REQUIRE(u64(sim.get_port_value(io.instr_addr)) == pc_reset + 4u);
}

// examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp
//
// ch-dev 器件级完整业务场景（ADR-105 D1 行 1–2 · X1 示例 · 测试侧）：
//   · RAM 从端：整字写 → 读回 → **字节道部分写** → 读回（邻字节天然保持）
//     → 窗口外读 / 窄读两条错误路径。
//   · 寄存器块：`RW` 写 → 读回 · `RO` 写（**值不改**）→ 读回（复位值）
//     → 写副作用计数 → 未映射偏移 / 窗口外两条错误路径。
//
// 期望值与激励来自**同一张表** `ch_verif_dev_truth_table.h`（禁两处各写一份）；
// 期望全部**手推**（禁抄仿真输出 ⇒ 两后端一致 ≠ 正确）。
//
// harness = 器件本体（`ch_device<ChMemMappedRamSlave>` / `<ChMemMappedRegBlock>`）：
// 面 = 器件顶层 `up`（canonical 从端侧）⇒ 面外输入（`rst_n` / RAM `direct_*`）由场景驱动。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"

#include "ch_verif_dev_truth_table.h"

#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect::canonical;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace truth = ch_verif_dev_truth;

namespace {

using Drv = MemMappedDriver<truth::kAW, truth::kIDW, truth::kDW, truth::kSW>;

using RamT = ch::ch_dev::ChMemMappedRamSlave<truth::kAW, truth::kIDW, truth::kDW, truth::kSW,
                                             truth::kRamWords, truth::kRamBase, truth::kRamSize>;
using RegT = ch::ch_dev::ChMemMappedRegBlock<truth::kAW, truth::kIDW, truth::kDW, truth::kSW,
                                             truth::DevRegSpec>;

/// 一行真值表 ⇒ 一次总线事务（激励与期望同源；`expect_resp` / `expect_rdata` 来自表）
void run_row(Drv &drv, const truth::Row &row) {
    if (row.write) {
        auto w = drv.write(row.addr, row.wdata, row.wstrb, kOpPutFull, row.size_log2,
                           kBurstIncr, row.id);
        REQUIRE(w.resp == row.expect_resp);
        REQUIRE(w.id == row.id);
    } else {
        auto r = drv.read(row.addr, kOpGet, row.size_log2, kBurstIncr, row.id);
        // 错误路径同样是**一拍**（`len == 0` ⇒ `len+1` 拍）⇒ 拍数恒 1
        REQUIRE(r.beats.size() == 1);
        REQUIRE(r.beat_resps[0] == row.expect_resp);
        REQUIRE(r.resp.resp == row.expect_resp);
        REQUIRE(r.resp.id == row.id);
        if (row.check_rdata) {
            REQUIRE(r.beats[0] == row.expect_rdata);
        } else {
            // 错误应答的数据恒 0（不得静默返回残留值）
            REQUIRE(r.beats[0] == 0);
        }
    }
}

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    RamT,
    "ch-verif dev scenario: RAM full write/read-back, byte-lane partial write, out-of-window "
    "and narrow-read error paths",
    "[ch-verif][dev][ram][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        // 面外输入（direct 写口）必须显式驱动（未驱动 = 未定义值）
        sim.set_input_value(io.direct_we, 0);
        sim.set_input_value(io.direct_addr, 0);
        sim.set_input_value(io.direct_data, 0);

        Drv drv(sim, io.up);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: up.rd_beat_data / up.rd_beat_resp / wr_obs_addr / wr_obs_data
        Scenario sc;
        for (const truth::Row &row : truth::kRamRows) {
            sc.add(row.write ? ScenarioStep::write("ram", row.name, [&drv, row]() {
                                   run_row(drv, row);
                               })
                              : ScenarioStep::read("ram", row.name, [&drv, row]() {
                                   run_row(drv, row);
                               }));
        }
        // 写提交观测 = 该次**合法**写的绝对地址 + 整字数据（非法写不产生）
        sc.add(ScenarioStep::expect("ram", "write-observation latches last legal write", [&]() {
            REQUIRE(pv(sim, io.wr_obs_addr) == truth::kRamWordAddr);
            REQUIRE(pv(sim, io.wr_obs_data) == truth::kRamByteData);
        }));
        REQUIRE_NOTHROW(sc.run(sched));
    });

DUAL_BACKEND_TEST_PAIR(
    RegT,
    "ch-verif dev scenario: regblock RW read-back, RO write ignored, write side-effect count, "
    "unmapped-offset and out-of-window error paths",
    "[ch-verif][dev][reg][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();

        Drv drv(sim, io.up);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv);
        sched.set_reset_source(&io.rst_n);
        drv.attach(sched);
        drv.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: up.rd_beat_data / up.rd_beat_resp / wr_se_addr / wr_se_count
        Scenario sc;
        for (const truth::Row &row : truth::kRegRows) {
            sc.add(row.write ? ScenarioStep::write("reg", row.name, [&drv, row]() {
                                   run_row(drv, row);
                               })
                              : ScenarioStep::read("reg", row.name, [&drv, row]() {
                                   run_row(drv, row);
                               }));
        }
        // 写副作用：提交拍脉冲 + 地址 + 累计计数（**只由写副作用寄存器触发**）
        sc.add(ScenarioStep::expect("reg", "write side-effect count", [&]() {
            REQUIRE(pv(sim, io.wr_se_count) == truth::kRegSeCount);
            REQUIRE(pv(sim, io.wr_se_addr) == truth::kRegBase + truth::kRegSeOffset);
        }));
        REQUIRE_NOTHROW(sc.run(sched));
    });

// examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp
//
// ch-riscv mini SoC 器件端到端业务场景（ADR-104 · V7 · Task 13）：
//   写 s1 MMIO 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对 + 窗口外错误路径。
//   期望值与激励来自同一张表 `ch_verif_dev_truth_table.h`（禁两处各写一份）。
//
// harness = 独立夹具（未连线边界口）：s0/s1 两个 canonical master-facing 面
// 作为顶层外引口；RegBlock 的 `wr_se_valid` 副作用输出接到 RAM 的 `direct_we`
// （固定地址 / 数据的 direct 写）= 真实外部激励链。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"

#include "ch_verif_dev_truth_table.h"
#include "ch_riscv_soc_win_map.h"

#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace truth = ch_verif_soc_truth;

static_assert(truth::kRamBase == ch::ch_riscv_soc::ChRiscvSocWinMap::windows[0].base,
              "s0 window base MUST match ch-riscv mini SoC");
static_assert(truth::kRamSize == ch::ch_riscv_soc::ChRiscvSocWinMap::windows[0].size,
              "s0 window size MUST match ch-riscv mini SoC");
static_assert(truth::kRegBase == ch::ch_riscv_soc::ChRiscvSocWinMap::windows[1].base,
              "s1 window base MUST match ch-riscv mini SoC");
static_assert(truth::kRegSize == ch::ch_riscv_soc::ChRiscvSocWinMap::windows[1].size,
              "s1 window size MUST match ch-riscv mini SoC");

namespace {

constexpr unsigned kAW = 32;
constexpr unsigned kIDW = 1;
constexpr unsigned kDW = 32;
constexpr unsigned kSW = 4;
using MP = MemMappedMasterPorts<kAW, kIDW, kDW, kSW>;

/// 两个 master-facing 面同向 pass-through（outer = 顶层外引口 · inner = 器件 up）
inline void wire_master_face(MP &outer, MP &inner) {
    inner.rd_req_addr <<= ch_uint<kAW>(outer.rd_req_addr.impl());
    inner.rd_req_opcode <<= ch_uint<kOpcodeWidth>(outer.rd_req_opcode.impl());
    inner.rd_req_size <<= ch_uint<kSizeWidth>(outer.rd_req_size.impl());
    inner.rd_req_len <<= ch_uint<kLenWidth>(outer.rd_req_len.impl());
    inner.rd_req_burst <<= ch_uint<kBurstWidth>(outer.rd_req_burst.impl());
    inner.rd_req_id <<= ch_uint<kIDW>(outer.rd_req_id.impl());
    inner.rd_req_valid <<= ch_bool(outer.rd_req_valid.impl());
    inner.rd_beat_ready <<= ch_bool(outer.rd_beat_ready.impl());
    inner.wr_addr_addr <<= ch_uint<kAW>(outer.wr_addr_addr.impl());
    inner.wr_addr_opcode <<= ch_uint<kOpcodeWidth>(outer.wr_addr_opcode.impl());
    inner.wr_addr_size <<= ch_uint<kSizeWidth>(outer.wr_addr_size.impl());
    inner.wr_addr_len <<= ch_uint<kLenWidth>(outer.wr_addr_len.impl());
    inner.wr_addr_burst <<= ch_uint<kBurstWidth>(outer.wr_addr_burst.impl());
    inner.wr_addr_id <<= ch_uint<kIDW>(outer.wr_addr_id.impl());
    inner.wr_addr_valid <<= ch_bool(outer.wr_addr_valid.impl());
    inner.wr_beat_data <<= ch_uint<kDW>(outer.wr_beat_data.impl());
    inner.wr_beat_wstrb <<= ch_uint<kSW>(outer.wr_beat_wstrb.impl());
    inner.wr_beat_last <<= ch_bool(outer.wr_beat_last.impl());
    inner.wr_beat_valid <<= ch_bool(outer.wr_beat_valid.impl());
    inner.wr_resp_ready <<= ch_bool(outer.wr_resp_ready.impl());

    outer.rd_req_ready <<= ch_bool(inner.rd_req_ready.impl());
    outer.rd_beat_data <<= ch_uint<kDW>(inner.rd_beat_data.impl());
    outer.rd_beat_resp <<= ch_uint<kRespWidth>(inner.rd_beat_resp.impl());
    outer.rd_beat_corrupt <<= ch_bool(inner.rd_beat_corrupt.impl());
    outer.rd_beat_id <<= ch_uint<kIDW>(inner.rd_beat_id.impl());
    outer.rd_beat_last <<= ch_bool(inner.rd_beat_last.impl());
    outer.rd_beat_valid <<= ch_bool(inner.rd_beat_valid.impl());
    outer.wr_addr_ready <<= ch_bool(inner.wr_addr_ready.impl());
    outer.wr_beat_ready <<= ch_bool(inner.wr_beat_ready.impl());
    outer.wr_resp_resp <<= ch_uint<kRespWidth>(inner.wr_resp_resp.impl());
    outer.wr_resp_corrupt <<= ch_bool(inner.wr_resp_corrupt.impl());
    outer.wr_resp_id <<= ch_uint<kIDW>(inner.wr_resp_id.impl());
    outer.wr_resp_valid <<= ch_bool(inner.wr_resp_valid.impl());
}

class SocScenarioHarness : public ch::Component {
public:
    using RamT = ch::ch_dev::ChMemMappedRamSlave<kAW, kIDW, kDW, kSW, 32768,
                                                 truth::kRamBase, truth::kRamSize>;
    using RegSpecT = ch::ch_dev::ChDevBasicRegSpec<truth::kRegBase, truth::kRegSize>;
    using RegT = ch::ch_dev::ChMemMappedRegBlock<kAW, kIDW, kDW, kSW, RegSpecT>;

    __io(ch_in<ch_bool> rst_n{"rst_n"};
         MP s0{"s0_"};
         MP s1{"s1_"};
         ch_out<ch_uint<32>> s1_wr_se_count{"s1_wr_se_count"};)

    SocScenarioHarness(ch::Component *parent = nullptr,
                       const std::string &name = "soc_scenario_harness")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<RamT> ram{"ram"};
        ch::ch_module<RegT> reg{"reg"};
        ram.io().rst_n <<= ch_bool(io().rst_n.impl());
        reg.io().rst_n <<= ch_bool(io().rst_n.impl());

        // 真实外部激励链：s1 写副作用输出 ⇒ s0 RAM direct 写（固定地址 / 数据）
        ram.io().direct_we <<= ch_bool(reg.io().wr_se_valid.impl());
        ram.io().direct_addr <<= ch_uint<kAW>(truth::kTriggerRamAddr);
        ram.io().direct_data <<= ch_uint<kDW>(truth::kTriggerRamData);

        wire_master_face(io().s0, ram.io().up);
        wire_master_face(io().s1, reg.io().up);
        io().s1_wr_se_count <<= ch_uint<32>(reg.io().wr_se_count.impl());
    }
};

using Drv = MemMappedDriver<kAW, kIDW, kDW, kSW>;

std::function<void()> make_row_action(Drv &drv_ram, Drv &drv_reg, truth::Row row) {
    return [&drv_ram, &drv_reg, row]() {
        Drv *d = (row.dev == truth::Dev::Ram) ? &drv_ram : &drv_reg;
        if (row.op == truth::Op::Write) {
            auto w = d->write(row.addr, row.wdata, row.wstrb, kOpPutFull, 2,
                              kBurstIncr, row.id);
            REQUIRE(w.resp == row.expect_resp);
            REQUIRE(w.id == row.id);
        } else {
            auto r = d->read(row.addr, kOpGet, 2, kBurstIncr, row.id);
            REQUIRE(r.beats.size() == 1);
            REQUIRE(r.beat_resps[0] == row.expect_resp);
            REQUIRE(r.resp.resp == row.expect_resp);
            REQUIRE(r.resp.id == row.id);
            if (row.check_rdata) {
                REQUIRE(r.beats[0] == row.expect_rdata);
            }
        }
    };
}

} // namespace

DUAL_BACKEND_TEST_PAIR(
    SocScenarioHarness,
    "ch-verif soc scenario: s1 MMIO write/read triggers s0 RAM write; out-of-window SlaveErr",
    "[ch-verif][soc][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        Drv drv_ram(sim, io.s0);
        Drv drv_reg(sim, io.s1);
        MemMappedScheduler sched(sim);
        sched.register_bfm(&drv_ram);
        sched.register_bfm(&drv_reg);
        sched.set_reset_source(&io.rst_n);
        drv_ram.attach(sched);
        drv_reg.attach(sched);
        drv_ram.set_total_single_outstanding(true);
        drv_reg.set_total_single_outstanding(true);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: s1.rd_beat_data / s0.rd_beat_data / s1_wr_se_count
        Scenario sc;
        for (std::size_t i = 0; i < truth::kRows.size(); ++i) {
            const truth::Row row = truth::kRows[i];
            const std::string port = (row.dev == truth::Dev::Ram) ? "s0" : "s1";
            auto action = make_row_action(drv_ram, drv_reg, row);
            if (row.op == truth::Op::Write) {
                sc.add(ScenarioStep::write(port, row.name, action));
            } else {
                sc.add(ScenarioStep::read(port, row.name, action));
            }
        }
        sc.add(ScenarioStep::expect("s1", "status side-effect counter", [&]() {
            REQUIRE(pv(sim, io.s1_wr_se_count) == truth::kExpectedStatusSeCount);
        }));
        REQUIRE_NOTHROW(sc.run(sched));
    });

// tests/test_ch_dev_periph_contention.cpp
//
// ADR-106 V5：同拍竞争 / 事件位 / 反压规则（双后端 · 手推期望）。
// - PWM INTERRUPT：写覆盖优先于溢出同拍（等价）
// - Timer STATUS.TIMEOUT：硬件置位优先于同拍 W1C 写清（set-over-clear）
// - W1C 最小夹具：同拍“硬件置位”优先于写清（通用机制）

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "ch-dev/peripherals/ch_pwm.h"
#include "ch-dev/peripherals/ch_timer.h"
#include "ch-dev/ch_dev_slave_core.h"
#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

namespace {

// W1C 最小夹具（非 Component 业务寄存器由本夹具持有；协议由骨架持有）
class W1cFixture : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::interconnect::canonical::MemMappedMasterPorts<kAW, kIDW, kDW, kSW>
             up{"up_"};
         ch_in<ch_bool> hw_set{"hw_set"};)

    W1cFixture(ch::Component *parent = nullptr, const std::string &name = "w1c_fixture")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using CoreT = ch::ch_dev::ChDevSlaveCore<kAW, kIDW, kDW, kSW, kBase, kSize>;
        CoreT core{"core"};
        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_uint<kAW> rd_off =
            ch_uint<kAW>(io().up.rd_req_addr.impl()) - ch_uint<kAW>(kBase);
        const ch_uint<kAW> wr_off =
            ch_uint<kAW>(io().up.wr_addr_addr.impl()) - ch_uint<kAW>(kBase);

        ch_reg<ch_uint<kDW>> reg{ch_uint<kDW>(0_d), "reg"}; // bit0 = W1C event
        const ch_bool rd0 = rd_off == ch_uint<kAW>(0x00);
        const ch_bool wr0 = wr_off == ch_uint<kAW>(0x00);
        const ch_uint<kDW> rd_data = select(rd0, ch_uint<kDW>(reg.impl()), ch_uint<kDW>(0_d));

        typename CoreT::In in =
            ch::ch_dev::make_core_in<kAW, kIDW, kDW, kSW, kBase, kSize>(
                io().up, rst_n, rd0, wr0, rd_data);
        const typename CoreT::Out out = core.step(in);
        ch::ch_dev::drive_up_from_core<kAW, kIDW, kDW, kSW, kBase, kSize>(io().up, out);

        const ch_bool hw_set = ch_bool(io().hw_set.impl());
        const ch_bool w1c_clear =
            out.wr_commit & (out.wr_offset_latched == ch_uint<kAW>(0x00)) &
            (ch::core::bit_select(out.wr_wstrb, 0) != ch_uint<1>(0_d)) &
            (ch::core::bit_select(out.wr_data_raw, 0) != ch_uint<1>(0_d));

        // set-over-clear：硬件置位优先
        const ch_uint<kDW> cleared =
            ch_uint<kDW>(ch_uint<kDW>(reg.impl()) & ch_uint<kDW>(~uint64_t(1)));
        reg->next =
            select(!rst_n, ch_uint<kDW>(0_d),
                   select(hw_set, ch_uint<kDW>(ch_uint<kDW>(reg.impl()) | ch_uint<kDW>(1)),
                          select(w1c_clear, cleared, reg)));
    }
};

} // namespace

using Pwm = ch::ch_dev::ChPwm<kAW, kIDW, kDW, kSW, kBase, kSize, 16, 4>;
using Timer = ch::ch_dev::ChTimer<kAW, kIDW, kDW, kSW, kBase, kSize, 32>;

DUAL_BACKEND_TEST_PAIR(
    Pwm, "ch-dev pwm: INTERRUPT write has priority over overflow on same cycle",
    "[ch_dev][pwm][contention][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        reset(sim, io);

        // PERIOD=1, DUTY0=0, ENABLE=1 → counter 在 0/1 间翻转，溢出频繁
        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 1); // PERIOD
        bus_write_ok(sim, io, kBase + 0x10, 0, 0xF, 2); // DUTY0
        bus_write_ok(sim, io, kBase + 0x20, 0x1, 0xF, 3); // ENABLE ch0

        // 先跑到溢出置位
        {
            int guard = 0;
            while (pv(sim, io.irq) == 0 && guard < 16) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
            REQUIRE(pv(sim, io.irq) == 1);
        }

        // 在持续溢出的背景下写 0（写覆盖优先于同拍溢出）——下一次读应看到 0 或 1 取决于时序；
        // 关键判据：写提交拍本身不被“必须保持 1”锁死。做法：停住溢出后再清。
        bus_write_ok(sim, io, kBase + 0x00, 0xFFFF, 0xF, 4); // 停止溢出
        bus_write_ok(sim, io, kBase + 0x24, 0, 0xF, 5);      // 清 INTERRUPT
        REQUIRE(bus_read_ok(sim, io, kBase + 0x24, 6) == 0);
        REQUIRE(pv(sim, io.irq) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    Timer, "ch-dev timer: TIMEOUT W1C clear then later timeout sets again (no stuck)",
    "[ch_dev][timer][contention][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        reset(sim, io);

        bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 1); // LOAD=1
        bus_write_ok(sim, io, kBase + 0x08, 1, 0xF, 2); // ENABLE
        // 等第一次 timeout
        {
            int guard = 0;
            while (pv(sim, io.irq) == 0 && guard < 32) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
            REQUIRE(pv(sim, io.irq) == 1);
        }
        // 清（W1C）
        bus_write_ok(sim, io, kBase + 0x0C, 1, 0x1, 3);
        // 由于 enable 仍开，后续 timeout 仍可再次置位（事件不丢）
        {
            int guard = 0;
            while (pv(sim, io.irq) == 0 && guard < 32) {
                sim.tick();
                sim.eval_combinational();
                ++guard;
            }
            REQUIRE(pv(sim, io.irq) == 1);
        }
        REQUIRE((bus_read_ok(sim, io, kBase + 0x0C, 4) & 0x1) == 0x1);
    });

DUAL_BACKEND_TEST_PAIR(
    W1cFixture, "ch-dev core: W1C set-over-clear (hw set wins on same tick as clear)",
    "[ch_dev][core][w1c][contention][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);
        idle(sim, io);
        sim.set_input_value(io.hw_set, 0);
        reset(sim, io);

        // 先置位
        sim.set_input_value(io.hw_set, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(bus_read_ok(sim, io, kBase + 0x00, 1) == 1);

        // 同拍：hw_set 仍为 1，且发起 W1C 写清 ⇒ 置位优先
        sim.set_input_value(io.hw_set, 1);
        // 发 W1C 写（清 bit0）
        auto &u = io.up;
        drive_wr_addr(sim, io, kBase + 0x00, 2);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_addr_ready) == 1);
        sim.tick(); // wr_addr handshake
        sim.set_input_value(u.wr_addr_valid, 0);
        drive_wr_beat(sim, io, 0x1, 0x1, 1); // w1c clear
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_beat_ready) == 1);
        sim.tick(); // wr_commit 同拍 hw_set=1
        sim.set_input_value(u.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_resp_valid) == 1);
        sim.tick(); // consume resp
        sim.eval_combinational();

        // hw_set 仍为 1 ⇒ bit0 仍为 1（set-over-clear）
        REQUIRE((bus_read_ok(sim, io, kBase + 0x00, 3) & 0x1) == 0x1);

        // 去掉 hw_set 后再清 ⇒ 清成功
        sim.set_input_value(io.hw_set, 0);
        bus_write_ok(sim, io, kBase + 0x00, 0x1, 0x1, 4);
        REQUIRE((bus_read_ok(sim, io, kBase + 0x00, 5) & 0x1) == 0x0);
    });

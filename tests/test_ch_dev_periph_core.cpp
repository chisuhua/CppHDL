// tests/test_ch_dev_periph_core.cpp
//
// V3 骨架判据：共享 canonical 从端骨架 `ChDevSlaveCore` 的值通道 / 读快照 /
// 写提交一次性 / 错误格式 / 保持 / 排空 / 地址锁存判别（双后端 · 手推期望）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"
#include "ch-dev/ch_dev_slave_core.h"

#include "test_ch_dev_periph_common.h"

using namespace ch_test_periph;

namespace {

constexpr uint64_t kOff0 = 0x00;
constexpr uint64_t kOff1 = 0x04;
constexpr uint64_t kOffCnt = 0x08;

class CoreTestIp : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::interconnect::canonical::MemMappedMasterPorts<kAW, kIDW, kDW, kSW>
             up{"up_"};)

    CoreTestIp(ch::Component *parent = nullptr, const std::string &name = "core_test_ip")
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

        ch_reg<ch_uint<kDW>> r0{ch_uint<kDW>(0_d), "r0"};
        ch_reg<ch_uint<kDW>> r1{ch_uint<kDW>(0_d), "r1"};
        ch_reg<ch_uint<kDW>> cnt{ch_uint<kDW>(0_d), "cnt"};

        const ch_bool rd0 = rd_off == ch_uint<kAW>(kOff0);
        const ch_bool rd1 = rd_off == ch_uint<kAW>(kOff1);
        const ch_bool rdc = rd_off == ch_uint<kAW>(kOffCnt);
        ch_uint<kDW> rd_data =
            select(rd0, ch_uint<kDW>(r0.impl()),
                   select(rd1, ch_uint<kDW>(r1.impl()),
                          select(rdc, ch_uint<kDW>(cnt.impl()), ch_uint<kDW>(0_d))));
        const ch_bool rd_hit = rd0 | rd1 | rdc;
        const ch_bool wr_hit = (wr_off == ch_uint<kAW>(kOff0)) |
                               (wr_off == ch_uint<kAW>(kOff1)) |
                               (wr_off == ch_uint<kAW>(kOffCnt));

        typename CoreT::In in =
            ch::ch_dev::make_core_in<kAW, kIDW, kDW, kSW, kBase, kSize>(
                io().up, rst_n, rd_hit, wr_hit, rd_data);
        const typename CoreT::Out out = core.step(in);
        ch::ch_dev::drive_up_from_core<kAW, kIDW, kDW, kSW, kBase, kSize>(io().up,
                                                                          out);

        const ch_bool wc = out.wr_commit;
        const ch_uint<kAW> wo = out.wr_offset_latched;
        {
            const ch_uint<kDW> cur = ch_uint<kDW>(r0.impl());
            const ch_uint<kDW> nv =
                ch::ch_dev::merge_bytes<kDW>(cur, out.wr_data_raw, out.wr_byte_mask);
            r0->next = select(!rst_n, ch_uint<kDW>(0_d),
                              select(wc & (wo == ch_uint<kAW>(kOff0)), nv, cur));
        }
        {
            const ch_uint<kDW> cur = ch_uint<kDW>(r1.impl());
            const ch_uint<kDW> nv =
                ch::ch_dev::merge_bytes<kDW>(cur, out.wr_data_raw, out.wr_byte_mask);
            r1->next = select(!rst_n, ch_uint<kDW>(0_d),
                              select(wc & (wo == ch_uint<kAW>(kOff1)), nv, cur));
        }
        {
            const ch_uint<kDW> cur = ch_uint<kDW>(cnt.impl());
            const ch_bool inc = wc & (wo == ch_uint<kAW>(kOff0));
            cnt->next = select(!rst_n, ch_uint<kDW>(0_d),
                               select(inc, ch_uint<kDW>(cur + ch_uint<kDW>(1_d)), cur));
        }
    }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp, "ch-dev core: legal read/write roundtrip with id echo",
    "[ch_dev][core][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        bus_write_ok(sim, io, kBase + kOff0, 0x1234ABCDull, 0xF, 3);
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 7) == 0x1234ABCDull);
        // wstrb 字节道合并（仅 byte0）：0x1234ABCD → 0x1234AB55
        bus_write_ok(sim, io, kBase + kOff0, 0x00000055ull, 0x1, 1);
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 2) == 0x1234AB55ull);
    });

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp, "ch-dev core: window-out / unaligned / unmapped ⇒ SlaveErr (no alias)",
    "[ch_dev][core][error][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        bus_write_ok(sim, io, kBase + kOff0, 0xDEADBEEFull, 0xF, 0);

        // 窗口外（WindowBase + WindowSize）⇒ SlaveErr，且不别名到 r0
        bus_read_err(sim, io, kBase + kSize, 5, 0);
        // 未对齐 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x02, 6, 0);
        // 窗口内未命中偏移 ⇒ SlaveErr
        bus_read_err(sim, io, kBase + 0x10, 8, 0);
        // 坏 size / 坏 len / 坏 burst / 坏 opcode ⇒ SlaveErr
        {
            auto &u = io.up;
            drive_rd_req(sim, io, kBase + kOff0, 9, kOpGet, 1, 0);
            sim.eval_combinational();
            sim.tick();
            sim.set_input_value(u.rd_req_valid, 0);
            sim.eval_combinational();
            REQUIRE(pv(sim, u.rd_beat_valid) == 1);
            REQUIRE(pv(sim, u.rd_beat_resp) == kRespSlaveErr);
            sim.tick();
            sim.eval_combinational();
        }
        // r0 未被别名写坏
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 3) == 0xDEADBEEFull);
    });

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp, "ch-dev core: illegal write drains wr_beat to last then SlaveErr",
    "[ch_dev][core][error][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        bus_write_ok(sim, io, kBase + kOff0, 0x11111111ull, 0xF, 0);
        // 非法写（未命中偏移）· 3 拍写（len=2）⇒ 排空到 last 后 SlaveErr，不产生副作用
        bus_write_err(sim, io, kBase + 0x10, 0x5, 2);
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 1) == 0x11111111ull);
        // 计数器（合法写次数）仍 = 1
        REQUIRE(bus_read_ok(sim, io, kBase + kOffCnt, 2) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp,
    "ch-dev core: wr_commit fires exactly once regardless of wr_resp backpressure",
    "[ch_dev][core][commit][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        auto &u = io.up;
        // wr_resp_ready = 0（反压 3 拍）
        sim.set_input_value(u.wr_resp_ready, 0);
        drive_wr_addr(sim, io, kBase + kOff0, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(u.wr_addr_valid, 0);
        drive_wr_beat(sim, io, 0x0BADF00Dull, 0xF, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(u.wr_beat_valid, 0);
        // 反压 3 拍：wr_resp_valid 保持 1，payload 保持
        for (int i = 0; i < 3; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, u.wr_resp_valid) == 1);
            REQUIRE(pv(sim, u.wr_resp_resp) == kRespOkay);
            REQUIRE(pv(sim, u.wr_resp_id) == 1);
            sim.tick();
        }
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_resp_valid) == 1);
        sim.set_input_value(u.wr_resp_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_resp_valid) == 0);
        // 计数器 == 1（wr_commit 恰好 1 次）
        REQUIRE(bus_read_ok(sim, io, kBase + kOffCnt, 2) == 1);
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 3) == 0x0BADF00Dull);
    });

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp,
    "ch-dev core: wr_addr latched (live address change after handshake has no effect)",
    "[ch_dev][core][latch][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        auto &u = io.up;
        bus_write_ok(sim, io, kBase + kOff1, 0x22222222ull, 0xF, 0);
        // wr_addr = A (0x00) 握手后把活地址改成 B (0x04)
        drive_wr_addr(sim, io, kBase + kOff0, 4);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(u.wr_addr_valid, 0);
        sim.set_input_value(u.wr_addr_addr, kBase + kOff1); // 活地址改成 B
        drive_wr_beat(sim, io, 0x33333333ull, 0xF, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(u.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_resp_valid) == 1);
        REQUIRE(pv(sim, u.wr_resp_resp) == kRespOkay);
        sim.tick();
        sim.eval_combinational();
        // 写只落锁存地址 A（r0），B（r1）不变
        REQUIRE(bus_read_ok(sim, io, kBase + kOff0, 1) == 0x33333333ull);
        REQUIRE(bus_read_ok(sim, io, kBase + kOff1, 2) == 0x22222222ull);
    });

DUAL_BACKEND_TEST_PAIR(
    CoreTestIp,
    "ch-dev core: read response payload held constant under rd_beat backpressure",
    "[ch_dev][core][backpressure][dual]", [&]() {
        auto &io = dev.instance().io();
        idle(sim, io);
        reset(sim, io);
        auto &u = io.up;
        bus_write_ok(sim, io, kBase + kOff0, 0x5A5A5A5Aull, 0xF, 0);
        sim.set_input_value(u.rd_beat_ready, 0);
        drive_rd_req(sim, io, kBase + kOff0, 6);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.rd_req_ready) == 1);
        sim.tick();
        sim.set_input_value(u.rd_req_valid, 0);
        for (int i = 0; i < 3; ++i) {
            sim.eval_combinational();
            REQUIRE(pv(sim, u.rd_beat_valid) == 1);
            REQUIRE(pv(sim, u.rd_beat_data) == 0x5A5A5A5Aull);
            REQUIRE(pv(sim, u.rd_beat_resp) == kRespOkay);
            REQUIRE(pv(sim, u.rd_beat_id) == 6);
            REQUIRE(pv(sim, u.rd_beat_last) == 1);
            sim.tick();
        }
        sim.set_input_value(u.rd_beat_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, u.rd_beat_valid) == 0);
    });

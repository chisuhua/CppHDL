// tests/test_interconnect_mem_mapped.cpp
//
// P0b-2：`pilot_mem`（合成 MemMapped 协议，**非 AXI4**）判据 —— A2a 行为面。
// 覆盖：映射读写/多拍、W-before-AW skid（手推表 §1）、tie burst（=INCR）可观测、
// DECERR（未映射 / 运行期不支持 opcode，手推表 §2）、corrupt 转接、id 回显、无在途清 0。
// 期望值手推（见 `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "device.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/proto/pilot_mem/pilot_mem_adapter.h"
#include "interconnect/proto/pilot_mem/pilot_mem_ports.h"
#include "simulator.h"

#include <array>
#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

struct MapOne {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using PMP = PilotMemMasterPorts<32, 4, 32, 4>;
using PSP = PilotMemSlavePorts<32, 4, 32, 4>;
using PMAdapter = PilotMemAdapter<32, 4, 32, 4>;
using MSig = MemMappedMasterSignals<32, 4, 32, 4>;
using SSig = MemMappedSlaveSignals<32, 4, 32, 4>;

template <unsigned W_DEPTH = 1>
class PilotMemDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; PMP m0{"m0_"}; PSP s0{"s0_"};)
    PilotMemDut(ch::Component *parent = nullptr, const std::string &name = "pilot_mem_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MSig ms;
        SSig ss;
        // W skid 需在 core build 前建立（其 pop 驱动 core 输入字段）
        typename PMAdapter::template WSkid<W_DEPTH> wskid(io().m0, ch_bool(io().rst_n.impl()));
        PMAdapter::master_in(io().m0, ms);
        wskid.drive_core_in(ms);
        PMAdapter::slave_in(io().s0, ss);
        std::array<MSig *, 1> ma = {&ms};
        std::array<SSig *, 1> sa = {&ss};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(
            ma, sa, MapOne{}, ch_bool(io().rst_n.impl()));
        PMAdapter::master_out(io().m0, ms);
        PMAdapter::slave_out(io().s0, ss);
        wskid.connect_core_ready(io().m0, ms);
    }
};

inline void clear_m(ch::Simulator &sim, PMP &p) {
    sim.set_input_value(p.rd_cmd_addr, 0);
    sim.set_input_value(p.rd_cmd_op, 0);
    sim.set_input_value(p.rd_cmd_size, 2);
    sim.set_input_value(p.rd_cmd_len, 0);
    sim.set_input_value(p.rd_cmd_tag, 0);
    sim.set_input_value(p.rd_cmd_valid, 0);
    sim.set_input_value(p.rd_rsp_ready, 0);
    sim.set_input_value(p.wr_cmd_addr, 0);
    sim.set_input_value(p.wr_cmd_op, 1);
    sim.set_input_value(p.wr_cmd_size, 2);
    sim.set_input_value(p.wr_cmd_len, 0);
    sim.set_input_value(p.wr_cmd_tag, 0);
    sim.set_input_value(p.wr_cmd_valid, 0);
    sim.set_input_value(p.wr_dat_data, 0);
    sim.set_input_value(p.wr_dat_strobe, 0);
    sim.set_input_value(p.wr_dat_eob, 0);
    sim.set_input_value(p.wr_dat_valid, 0);
    sim.set_input_value(p.wr_rsp_ready, 0);
}

inline void clear_s(ch::Simulator &sim, PSP &p) {
    sim.set_input_value(p.rd_cmd_ready, 0);
    sim.set_input_value(p.rd_rsp_data, 0);
    sim.set_input_value(p.rd_rsp_status, 0);
    sim.set_input_value(p.rd_rsp_tag, 0);
    sim.set_input_value(p.rd_rsp_bad, 0);
    sim.set_input_value(p.rd_rsp_eob, 0);
    sim.set_input_value(p.rd_rsp_valid, 0);
    sim.set_input_value(p.wr_cmd_ready, 0);
    sim.set_input_value(p.wr_dat_ready, 0);
    sim.set_input_value(p.wr_rsp_status, 0);
    sim.set_input_value(p.wr_rsp_tag, 0);
    sim.set_input_value(p.wr_rsp_bad, 0);
    sim.set_input_value(p.wr_rsp_valid, 0);
}

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT, typename DutT>
inline void init_dut(SimT &sim, DutT &dev) {
    auto &io = dev.instance().io();
    clear_m(sim, io.m0);
    clear_s(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
}

} // namespace

TEST_CASE("pilot_mem - read path mapped (id/status/corrupt/eob) + tie burst",
          "[interconnect][pilot_mem][mem_mapped]") {
    ch::ch_device<PilotMemDut<1>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    // 读命令：addr 0x1000, op=Get(0), len=1 (2 beats), tag=5
    sim.set_input_value(io.m0.rd_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.rd_cmd_op, 0);
    sim.set_input_value(io.m0.rd_cmd_size, 2);
    sim.set_input_value(io.m0.rd_cmd_len, 1);
    sim.set_input_value(io.m0.rd_cmd_tag, 5);
    sim.set_input_value(io.m0.rd_cmd_valid, 1);
    sim.set_input_value(io.s0.rd_cmd_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_cmd_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_cmd_addr) == 0x1000);
    REQUIRE(pv(sim, io.s0.rd_cmd_op) == 0);
    REQUIRE(pv(sim, io.s0.rd_cmd_len) == 1);
    REQUIRE(pv(sim, io.s0.rd_cmd_tag) == 5);
    // tie：协议 master 无 burst 概念 ⇒ canonical burst = INCR(0) ⇒ 观测 slave kind=0
    REQUIRE(pv(sim, io.s0.rd_cmd_kind) == 0);
    REQUIRE(pv(sim, io.m0.rd_cmd_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.rd_cmd_valid, 0);
    sim.set_input_value(io.s0.rd_cmd_ready, 0);

    // slave 回 2 拍：第一拍 corrupt=1（bad 转接），eob=0；第二拍 eob=1
    sim.set_input_value(io.m0.rd_rsp_ready, 1);
    sim.set_input_value(io.s0.rd_rsp_valid, 1);
    sim.set_input_value(io.s0.rd_rsp_data, 0xAA);
    sim.set_input_value(io.s0.rd_rsp_status, 0);
    sim.set_input_value(io.s0.rd_rsp_tag, 5);
    sim.set_input_value(io.s0.rd_rsp_bad, 1);
    sim.set_input_value(io.s0.rd_rsp_eob, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_data) == 0xAA);
    REQUIRE(pv(sim, io.m0.rd_rsp_status) == 0);
    REQUIRE(pv(sim, io.m0.rd_rsp_tag) == 5);
    REQUIRE(pv(sim, io.m0.rd_rsp_bad) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 0);
    sim.tick();

    sim.set_input_value(io.s0.rd_rsp_data, 0xBB);
    sim.set_input_value(io.s0.rd_rsp_bad, 0);
    sim.set_input_value(io.s0.rd_rsp_eob, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_data) == 0xBB);
    REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 1);
    sim.tick();

    // 完成后 M 侧响应清 0
    sim.set_input_value(io.s0.rd_rsp_valid, 0);
    sim.set_input_value(io.s0.rd_rsp_eob, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 0);
    REQUIRE(pv(sim, io.m0.rd_rsp_data) == 0);
    REQUIRE(pv(sim, io.m0.rd_rsp_tag) == 0);
}

TEST_CASE("pilot_mem - W-before-AW skid depth 1 table",
          "[interconnect][pilot_mem][mem_mapped][w_skid]") {
    ch::ch_device<PilotMemDut<1>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    const uint64_t W0 = 0xA0A0'0001ull;
    const uint64_t W1 = 0xB1B1'0002ull;

    // 拍 1：W0 先到，skid 空 ⇒ wr_dat_ready=1；slave 未见 wr_dat_valid
    sim.set_input_value(io.m0.wr_dat_valid, 1);
    sim.set_input_value(io.m0.wr_dat_data, W0);
    sim.set_input_value(io.m0.wr_dat_strobe, 0xF);
    sim.set_input_value(io.m0.wr_dat_eob, 1);
    sim.set_input_value(io.s0.wr_cmd_ready, 1);
    sim.set_input_value(io.s0.wr_dat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    REQUIRE(pv(sim, io.m0.wr_cmd_ready) == 0);
    sim.tick();

    // 拍 2：缓冲满 ⇒ 反压 W1；C0 未到 ⇒ slave 仍无 wr_dat_valid
    sim.set_input_value(io.m0.wr_dat_data, W1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 0);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    // 拍 3：写命令 C0 到达 ⇒ 接受；字段透传
    sim.set_input_value(io.m0.wr_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.wr_cmd_op, 1);  // PutFull
    sim.set_input_value(io.m0.wr_cmd_size, 2);
    sim.set_input_value(io.m0.wr_cmd_len, 0);
    sim.set_input_value(io.m0.wr_cmd_tag, 3);
    sim.set_input_value(io.m0.wr_cmd_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_cmd_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_cmd_addr) == 0x1000);
    REQUIRE(pv(sim, io.s0.wr_cmd_tag) == 3);
    // tie burst = INCR ⇒ slave kind = 0
    REQUIRE(pv(sim, io.s0.wr_cmd_kind) == 0);
    REQUIRE(pv(sim, io.m0.wr_cmd_ready) == 1);
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 0);
    sim.tick();

    // 拍 4：AW 已接受 ⇒ W0 按序释放到 core/slave（data=W0）
    sim.set_input_value(io.m0.wr_cmd_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_data) == W0);
    REQUIRE(pv(sim, io.s0.wr_dat_strobe) == 0xF);
    REQUIRE(pv(sim, io.s0.wr_dat_eob) == 1);
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 0);  // 同拍 push 不提前（FIFO 满）
    sim.tick();

    // 拍 5：skid 空 ⇒ M 可推 W1；slave 无 W
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    // 拍 6：W1 释放到 slave，保持顺序（不重排）
    sim.set_input_value(io.m0.wr_dat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_data) == W1);
    REQUIRE(pv(sim, io.s0.wr_dat_eob) == 1);
    sim.tick();

    // 拍 7：写响应回传（id 回显）
    sim.set_input_value(io.s0.wr_dat_ready, 0);
    sim.set_input_value(io.s0.wr_rsp_valid, 1);
    sim.set_input_value(io.s0.wr_rsp_status, 0);
    sim.set_input_value(io.s0.wr_rsp_tag, 3);
    sim.set_input_value(io.s0.wr_rsp_bad, 0);
    sim.set_input_value(io.m0.wr_rsp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_rsp_status) == 0);
    REQUIRE(pv(sim, io.m0.wr_rsp_tag) == 3);
    sim.tick();
    sim.set_input_value(io.s0.wr_rsp_valid, 0);
    sim.set_input_value(io.m0.wr_rsp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 0);
    REQUIRE(pv(sim, io.m0.wr_rsp_tag) == 0);
}

TEST_CASE("pilot_mem - narrow transfer size + non-default wstrb pass-through",
          "[interconnect][pilot_mem][mem_mapped][narrow]") {
    ch::ch_device<PilotMemDut<1>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    // 读：size=1（2 字节窄传输）透传到 slave
    sim.set_input_value(io.m0.rd_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.rd_cmd_op, 0);
    sim.set_input_value(io.m0.rd_cmd_size, 1);
    sim.set_input_value(io.m0.rd_cmd_len, 0);
    sim.set_input_value(io.m0.rd_cmd_tag, 6);
    sim.set_input_value(io.m0.rd_cmd_valid, 1);
    sim.set_input_value(io.s0.rd_cmd_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_cmd_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_cmd_size) == 1);
    REQUIRE(pv(sim, io.m0.rd_cmd_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.rd_cmd_valid, 0);
    // 完成该读（单拍）
    sim.set_input_value(io.m0.rd_rsp_ready, 1);
    sim.set_input_value(io.s0.rd_rsp_valid, 1);
    sim.set_input_value(io.s0.rd_rsp_tag, 6);
    sim.set_input_value(io.s0.rd_rsp_eob, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    sim.tick();
    sim.set_input_value(io.s0.rd_rsp_valid, 0);
    sim.set_input_value(io.s0.rd_rsp_eob, 0);
    sim.set_input_value(io.m0.rd_rsp_ready, 0);

    // 写：size=0（1 字节）+ 非默认 strobe=0x3 经 W skid 透传
    sim.set_input_value(io.m0.wr_dat_valid, 1);
    sim.set_input_value(io.m0.wr_dat_data, 0xAB);
    sim.set_input_value(io.m0.wr_dat_strobe, 0x3);
    sim.set_input_value(io.m0.wr_dat_eob, 1);
    sim.set_input_value(io.s0.wr_cmd_ready, 1);
    sim.set_input_value(io.s0.wr_dat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    sim.set_input_value(io.m0.wr_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.wr_cmd_op, 1);
    sim.set_input_value(io.m0.wr_cmd_size, 0);
    sim.set_input_value(io.m0.wr_cmd_len, 0);
    sim.set_input_value(io.m0.wr_cmd_tag, 7);
    sim.set_input_value(io.m0.wr_cmd_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_cmd_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_cmd_size) == 0);
    REQUIRE(pv(sim, io.m0.wr_cmd_ready) == 1);
    sim.tick();

    sim.set_input_value(io.m0.wr_cmd_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_data) == 0xAB);
    REQUIRE(pv(sim, io.s0.wr_dat_strobe) == 0x3);
    REQUIRE(pv(sim, io.s0.wr_dat_eob) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_dat_valid, 0);

    // 写响应完成
    sim.set_input_value(io.s0.wr_rsp_valid, 1);
    sim.set_input_value(io.s0.wr_rsp_tag, 7);
    sim.set_input_value(io.m0.wr_rsp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_rsp_tag) == 7);
    sim.tick();
    sim.set_input_value(io.s0.wr_rsp_valid, 0);
    sim.set_input_value(io.m0.wr_rsp_ready, 0);
}

TEST_CASE("pilot_mem - W-before-AW skid depth 2 (configurable) full backpressure + order",
          "[interconnect][pilot_mem][mem_mapped][w_skid]") {
    ch::ch_device<PilotMemDut<2>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    const uint64_t W0 = 0xC0C0'0001ull;
    const uint64_t W1 = 0xD1D1'0002ull;

    // 深度 2：W0 入缓冲后仍可接收 W1
    sim.set_input_value(io.m0.wr_dat_valid, 1);
    sim.set_input_value(io.m0.wr_dat_data, W0);
    sim.set_input_value(io.m0.wr_dat_strobe, 0x1);
    sim.set_input_value(io.m0.wr_dat_eob, 0);
    sim.set_input_value(io.s0.wr_cmd_ready, 1);
    sim.set_input_value(io.s0.wr_dat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    // W1 入缓冲（第 2 拍）⇒ 接受时 ready=1；此沿后缓冲满
    sim.set_input_value(io.m0.wr_dat_data, W1);
    sim.set_input_value(io.m0.wr_dat_strobe, 0x2);
    sim.set_input_value(io.m0.wr_dat_eob, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    // 满 ⇒ 反压（无写命令时 slave 仍看不到 wr_dat_valid）
    sim.set_input_value(io.m0.wr_dat_data, 0xEEEE);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 0);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();

    // 写命令到达 ⇒ 接受
    sim.set_input_value(io.m0.wr_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.wr_cmd_op, 1);
    sim.set_input_value(io.m0.wr_cmd_size, 2);
    sim.set_input_value(io.m0.wr_cmd_len, 1);
    sim.set_input_value(io.m0.wr_cmd_tag, 4);
    sim.set_input_value(io.m0.wr_cmd_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_cmd_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_cmd_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_cmd_valid, 0);

    // W0 先释放（FIFO 序），strobe 透传
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_data) == W0);
    REQUIRE(pv(sim, io.s0.wr_dat_strobe) == 0x1);
    REQUIRE(pv(sim, io.s0.wr_dat_eob) == 0);
    sim.tick();

    // W1 后释放（末拍）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_data) == W1);
    REQUIRE(pv(sim, io.s0.wr_dat_strobe) == 0x2);
    REQUIRE(pv(sim, io.s0.wr_dat_eob) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_dat_valid, 0);

    // 写响应完成
    sim.set_input_value(io.s0.wr_rsp_valid, 1);
    sim.set_input_value(io.s0.wr_rsp_tag, 4);
    sim.set_input_value(io.m0.wr_rsp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 1);
    sim.tick();
    sim.set_input_value(io.s0.wr_rsp_valid, 0);
    sim.set_input_value(io.m0.wr_rsp_ready, 0);
}

TEST_CASE("pilot_mem - DECERR read/write (unmapped + unsupported opcode)",
          "[interconnect][pilot_mem][mem_mapped][decerr]") {
    ch::ch_device<PilotMemDut<1>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    // ── 读未映射 0x4000（len=1 ⇒ 2 拍）──
    sim.set_input_value(io.m0.rd_cmd_addr, 0x4000);
    sim.set_input_value(io.m0.rd_cmd_op, 0);
    sim.set_input_value(io.m0.rd_cmd_len, 1);
    sim.set_input_value(io.m0.rd_cmd_tag, 7);
    sim.set_input_value(io.m0.rd_cmd_valid, 1);
    sim.set_input_value(io.s0.rd_cmd_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_cmd_ready) == 1);  // error accept
    REQUIRE(pv(sim, io.s0.rd_cmd_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.rd_cmd_valid, 0);
    sim.set_input_value(io.m0.rd_rsp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_status) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.rd_rsp_tag) == 7);
    REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 0);

    // ── 运行期不支持 opcode（6=保留）走 DECERR（映射地址 0x1000）──
    sim.set_input_value(io.m0.rd_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.rd_cmd_op, 6);
    sim.set_input_value(io.m0.rd_cmd_len, 0);
    sim.set_input_value(io.m0.rd_cmd_tag, 8);
    sim.set_input_value(io.m0.rd_cmd_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_cmd_ready) == 1);
    REQUIRE(pv(sim, io.s0.rd_cmd_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.rd_cmd_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_rsp_status) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.rd_rsp_eob) == 1);
    sim.tick();

    // ── 写未映射 0x2000：收 W 后保持型 wr_rsp=DecErr（id=9）──
    sim.set_input_value(io.m0.wr_cmd_addr, 0x2000);
    sim.set_input_value(io.m0.wr_cmd_op, 1);
    sim.set_input_value(io.m0.wr_cmd_len, 0);
    sim.set_input_value(io.m0.wr_cmd_tag, 9);
    sim.set_input_value(io.m0.wr_cmd_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_cmd_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_cmd_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.wr_cmd_valid, 0);

    sim.set_input_value(io.m0.wr_dat_valid, 1);
    sim.set_input_value(io.m0.wr_dat_data, 0x1234);
    sim.set_input_value(io.m0.wr_dat_strobe, 0xF);
    sim.set_input_value(io.m0.wr_dat_eob, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();
    // W 先入 L2 skid（满）；下一拍才由 core 的 wr_beat_ready 取走
    sim.set_input_value(io.m0.wr_dat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 0);
    sim.tick();
    sim.set_input_value(io.m0.wr_rsp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_rsp_status) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.wr_rsp_tag) == 9);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 1);  // 保持型
    sim.set_input_value(io.m0.wr_rsp_ready, 1);
    sim.eval_combinational();
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_rsp_valid) == 0);
}

TEST_CASE("pilot_mem - W skid reset flush drops buffered beat",
          "[interconnect][pilot_mem][w_skid][reset]") {
    ch::ch_device<PilotMemDut<1>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_dut(sim, dev);

    // W 先于 AW 进入 skid（尚未释放）
    sim.set_input_value(io.m0.wr_dat_valid, 1);
    sim.set_input_value(io.m0.wr_dat_data, 0xBAD0);
    sim.set_input_value(io.m0.wr_dat_strobe, 0xF);
    sim.set_input_value(io.m0.wr_dat_eob, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_dat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_dat_valid, 0);

    // 复位清空 skid（ADR-094 D3 / §6.2 G2：去 flush 变异必红）
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 复位后首笔写：发 AW，不推新 W ⇒ slave 不应看到旧 W 拍
    sim.set_input_value(io.m0.wr_cmd_addr, 0x1000);
    sim.set_input_value(io.m0.wr_cmd_op, 1);
    sim.set_input_value(io.m0.wr_cmd_size, 2);
    sim.set_input_value(io.m0.wr_cmd_len, 0);
    sim.set_input_value(io.m0.wr_cmd_tag, 1);
    sim.set_input_value(io.m0.wr_cmd_valid, 1);
    sim.set_input_value(io.s0.wr_cmd_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_cmd_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
    sim.tick();
    sim.set_input_value(io.m0.wr_cmd_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_dat_valid) == 0);
}

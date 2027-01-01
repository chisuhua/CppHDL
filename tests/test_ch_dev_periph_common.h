// tests/test_ch_dev_periph_common.h
//
// ch-dev 外设 IP 判据共用助手（canonical 从端 `up` 面驱动 / 读 / 写 / 复位）。
// 手推期望（禁抄仿真输出）；核心判据走 `DUAL_BACKEND_TEST_PAIR`（interpreter + verilator）。
// ⚠ 测试注释不写带 `rst_n` 的组件类名（verify_rst_n_wiring 文本判据口径）。

#pragma once

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"

#include <cstdint>

namespace ch_test_periph {

using namespace ch::core;
using namespace ch::interconnect::canonical;

inline constexpr unsigned kAW = 32;
inline constexpr unsigned kIDW = 4;
inline constexpr unsigned kDW = 32;
inline constexpr unsigned kSW = 4;
inline constexpr uint64_t kBase = 0x1000'0000ull;
inline constexpr unsigned kSize = 0x1000;

template <typename PortT>
uint64_t pv(ch::Simulator &sim, PortT &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

/// 通用空闲驱动（把 up 输入面全部拉确定值 · rst_n = 1）
template <typename IoT>
void idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.up.rd_req_addr, 0);
    sim.set_input_value(io.up.rd_req_opcode, kOpGet);
    sim.set_input_value(io.up.rd_req_size, 2);
    sim.set_input_value(io.up.rd_req_len, 0);
    sim.set_input_value(io.up.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.up.rd_req_id, 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.set_input_value(io.up.wr_addr_addr, 0);
    sim.set_input_value(io.up.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.up.wr_addr_size, 2);
    sim.set_input_value(io.up.wr_addr_len, 0);
    sim.set_input_value(io.up.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.up.wr_addr_id, 0);
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.wr_beat_data, 0);
    sim.set_input_value(io.up.wr_beat_wstrb, 0);
    sim.set_input_value(io.up.wr_beat_last, 1);
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.set_input_value(io.up.wr_resp_ready, 1);
}

/// 复位（file-scope helper ⇒ rst_n 护栏的 per-TEST-CASE 判据认可）
template <typename IoT>
void reset(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
}

template <typename IoT>
void drive_rd_req(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                  uint64_t opcode = kOpGet, uint64_t size = 2,
                  uint64_t len = 0, uint64_t burst = kBurstIncr) {
    auto &u = io.up;
    sim.set_input_value(u.rd_req_addr, addr);
    sim.set_input_value(u.rd_req_opcode, opcode);
    sim.set_input_value(u.rd_req_size, size);
    sim.set_input_value(u.rd_req_len, len);
    sim.set_input_value(u.rd_req_burst, burst);
    sim.set_input_value(u.rd_req_id, id);
    sim.set_input_value(u.rd_req_valid, 1);
}

template <typename IoT>
void drive_wr_addr(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                   uint64_t opcode = kOpPutFull, uint64_t size = 2,
                   uint64_t len = 0, uint64_t burst = kBurstIncr) {
    auto &u = io.up;
    sim.set_input_value(u.wr_addr_addr, addr);
    sim.set_input_value(u.wr_addr_opcode, opcode);
    sim.set_input_value(u.wr_addr_size, size);
    sim.set_input_value(u.wr_addr_len, len);
    sim.set_input_value(u.wr_addr_burst, burst);
    sim.set_input_value(u.wr_addr_id, id);
    sim.set_input_value(u.wr_addr_valid, 1);
}

template <typename IoT>
void drive_wr_beat(ch::Simulator &sim, IoT &io, uint64_t data, uint64_t strb,
                   uint64_t last) {
    auto &u = io.up;
    sim.set_input_value(u.wr_beat_data, data);
    sim.set_input_value(u.wr_beat_wstrb, strb);
    sim.set_input_value(u.wr_beat_last, last);
    sim.set_input_value(u.wr_beat_valid, 1);
}

/// 合法单拍读：返回数据；断言 1 beat + Okay + id 回显 + last=1
template <typename IoT>
uint64_t bus_read_ok(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id) {
    auto &u = io.up;
    drive_rd_req(sim, io, addr, id);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(u.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.rd_beat_valid) == 1);
    REQUIRE(pv(sim, u.rd_beat_resp) == kRespOkay);
    REQUIRE(pv(sim, u.rd_beat_corrupt) == 0);
    REQUIRE(pv(sim, u.rd_beat_id) == id);
    REQUIRE(pv(sim, u.rd_beat_last) == 1);
    const uint64_t data = pv(sim, u.rd_beat_data);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, u.rd_beat_valid) == 0);
    return data;
}

/// 合法写（wr_addr → wr_beat(last=1) → 消费 Okay 应答）
template <typename IoT>
void bus_write_ok(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t data,
                  uint64_t strb, uint64_t id = 0,
                  uint64_t opcode = kOpPutFull) {
    auto &u = io.up;
    drive_wr_addr(sim, io, addr, id, opcode);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(u.wr_addr_valid, 0);
    drive_wr_beat(sim, io, data, strb, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(u.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_resp_valid) == 1);
    REQUIRE(pv(sim, u.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, u.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, u.wr_resp_id) == id);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_resp_valid) == 0);
}

/// 合法单拍读（不检查 data，仅核对协议面）—— 错误路径用
template <typename IoT>
void bus_read_err(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                  uint64_t len = 0) {
    auto &u = io.up;
    drive_rd_req(sim, io, addr, id, kOpGet, 2, len);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(u.rd_req_valid, 0);
    for (uint64_t k = 0; k <= len; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, u.rd_beat_valid) == 1);
        REQUIRE(pv(sim, u.rd_beat_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, u.rd_beat_corrupt) == 0);
        REQUIRE(pv(sim, u.rd_beat_id) == id);
        REQUIRE(pv(sim, u.rd_beat_data) == 0);
        REQUIRE(pv(sim, u.rd_beat_last) == (k == len ? 1 : 0));
        sim.tick();
        sim.eval_combinational();
    }
    REQUIRE(pv(sim, u.rd_beat_valid) == 0);
}

/// 非法写（wr_addr 非法 ⇒ 排空 wr_beat 至 last ⇒ 保持型 SlaveErr）
template <typename IoT>
void bus_write_err(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                   uint64_t len = 0) {
    auto &u = io.up;
    drive_wr_addr(sim, io, addr, id, kOpPutFull, 2, len);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(u.wr_addr_valid, 0);
    for (uint64_t k = 0; k <= len; ++k) {
        drive_wr_beat(sim, io, 0, 0xF, (k == len) ? 1 : 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, u.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(u.wr_beat_valid, 0);
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_resp_valid) == 1);
    REQUIRE(pv(sim, u.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, u.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, u.wr_resp_id) == id);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, u.wr_resp_valid) == 0);
}

} // namespace ch_test_periph

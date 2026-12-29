// tests/test_ch_dev.cpp
//
// ADR-099 D4 · change `ch-riscv-soc-product-shape-2026-12` · A2/A3 组件级判据：
//   `ChMemMappedRamSlave`（4 字节银行 / 无 RMW / 读 1 拍 / 写沿上提交 / direct 写口 /
//   wr_obs 写观测 / 合计单 outstanding / 显式 SlaveErr 分层 / 复位边界）+
//   `ChMemMappedRegBlock`（RegSpec 驱动 / RO·RW·W1C / 保留位 / 副作用时点）。
//
// 手推期望（权威 = design.md §3/§4/§5）：
//   · 存储：4 字节银行（bank i = 每字第 i 字节 · 小端）；字行 = addr[AW-1:2]
//   · 读：`sread` 1 拍 ⇒ 接受请求的下一拍 `rd_beat_valid=1`（1 beat · last=1 · id 回显）
//   · 写：合法数据拍 handshake 沿上按 `wstrb` 写银行；`wstrb==0` 不改数据仍 `Okay` 且产生 wr_obs
//   · direct 写：绝对字节地址 · 4B 对齐 · 不受 rst_n 影响 · 不产生 wr_obs
//   · 错误分层：窗口外/未对齐/非法 size·len·burst·opcode ⇒ SlaveErr（读 len+1 拍 · 写排空至 last）
//   · RegBlock：RO 写不变 · W1C 写 1 清/写 0 保持 · 保留位读 0 · 副作用脉冲 + 累计计数
//
// ⚠️ 期望值全部手推（禁抄仿真输出）。核心判据走 `DUAL_BACKEND_TEST_PAIR`（interpreter + verilator）。
// ⚠️ 测试注释不写带 `rst_n` 的组件类名（verify_rst_n_wiring 文本判据口径）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"

#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/window_desc.h"

#include <array>
#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;

namespace {

constexpr unsigned kAW = 32;
constexpr unsigned kIDW = 4;
constexpr unsigned kDW = 32;
constexpr unsigned kSW = 4;

constexpr uint64_t kRamBase = 0x8000'0000ull;
constexpr unsigned kRamWords = 16;                    // 16 words = 64 bytes
constexpr unsigned kRamSize = kRamWords * (kDW / 8);  // 64

using Ram = ch::ch_dev::ChMemMappedRamSlave<kAW, kIDW, kDW, kSW, kRamWords,
                                            kRamBase, kRamSize>;

constexpr uint64_t kRegBase = 0x1000'0000ull;
constexpr unsigned kRegSize = 0x1000;

using RegAccess = ch::ch_dev::RegAccess;
template <unsigned OFFSET, unsigned WIDTH, uint64_t RESET, RegAccess ACCESS,
          bool RSE = false, bool WSE = false>
using RegEnt = ch::ch_dev::RegEntry<OFFSET, WIDTH, RESET, ACCESS, RSE, WSE>;

// FullRegSpec：RW / RO / W1C / 读副作用 / 写副作用 / 8-bit 宽（保留位读 0）
using FullRegSpec = ch::ch_dev::ChRegSpec<
    kRegBase, kRegSize,
    RegEnt<0x00, 32, 0x11111111ull, RegAccess::RW>,
    RegEnt<0x04, 32, 0x00000005ull, RegAccess::RO>,
    RegEnt<0x08, 32, 0x0000000Full, RegAccess::W1C>,
    RegEnt<0x0C, 32, 0x00000000ull, RegAccess::RW, true, false>,
    RegEnt<0x10, 32, 0x00000000ull, RegAccess::RW, false, true>,
    RegEnt<0x14, 8, 0x000000FFull, RegAccess::RW>>;

using FullReg = ch::ch_dev::ChMemMappedRegBlock<kAW, kIDW, kDW, kSW, FullRegSpec>;

// BasicRegSpec：四个 32-bit 可读写寄存器（src_addr/dst_addr/length/status）
using BasicRegSpec = ch::ch_dev::ChDevBasicRegSpec<kRegBase, kRegSize>;
using BasicReg = ch::ch_dev::ChMemMappedRegBlock<kAW, kIDW, kDW, kSW, BasicRegSpec>;

template <typename PortT>
uint64_t pv(ch::Simulator &sim, PortT &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

/// 通用空闲驱动（把 up 输入面全部拉确定值 · rst_n = 1）
template <typename IoT> void dev_idle(ch::Simulator &sim, IoT &io) {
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

template <typename IoT> void ram_idle(ch::Simulator &sim, IoT &io) {
    dev_idle(sim, io);
    sim.set_input_value(io.direct_we, 0);
    sim.set_input_value(io.direct_addr, 0);
    sim.set_input_value(io.direct_data, 0);
}

/// 复位（file-scope helper ⇒ rst_n 护栏的 per-TEST-CASE 判据认可）
template <typename IoT> void dev_reset(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
}

// ── 通用请求助手（up 面）────────────────────────────────────────────────

template <typename IoT>
void drive_rd_req(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                  uint64_t opcode = kOpGet, uint64_t size = 2, uint64_t len = 0,
                  uint64_t burst = kBurstIncr) {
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

/// direct 写单拍脉冲
template <typename IoT>
void direct_write(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t data) {
    sim.set_input_value(io.direct_addr, addr);
    sim.set_input_value(io.direct_data, data);
    sim.set_input_value(io.direct_we, 1);
    sim.tick();
    sim.set_input_value(io.direct_we, 0);
    sim.eval_combinational();
}

// ── Core + RAM slave 装配 harness（A2 错误分层：不支持 opcode ⇒ Core DecErr）──

struct RamMap {
    static constexpr RoutedWindowDesc windows[1] = {{kRamBase, kRamSize, 0u}};
};

class RamCoreHarness : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         MemMappedMasterPorts<kAW, kIDW, kDW, kSW> m0{"m0_"};
         ch_out<ch_uint<32>> dev_rd_req_count{"dev_rd_req_count"};
         ch_out<ch_uint<32>> dev_wr_addr_count{"dev_wr_addr_count"};)

    RamCoreHarness(ch::Component *parent = nullptr,
                   const std::string &name = "ram_core_harness")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using MSig = MemMappedMasterSignals<kAW, kIDW, kDW, kSW>;
        using SSig = MemMappedSlaveSignals<kAW, kIDW, kDW, kSW>;

        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // 先实例化设备（其输出节点可供 core build 引用）
        ch::ch_module<Ram> dev{"dev"};
        dev.io().rst_n <<= io().rst_n;
        dev.io().direct_we <<= ch_bool(false);
        dev.io().direct_addr <<= ch_uint<kAW>(0_d);
        dev.io().direct_data <<= ch_uint<kDW>(0_d);

        MSig ms;
        SSig ss;
        mem_mapped_master_in(io().m0, ms);

        // 设备输出 → core 消费的 slave 响应信号
        ss.rd_req_ready = ch_bool(dev.io().up.rd_req_ready.impl());
        ss.rd_beat_data = ch_uint<kDW>(dev.io().up.rd_beat_data.impl());
        ss.rd_beat_resp = ch_uint<kRespWidth>(dev.io().up.rd_beat_resp.impl());
        ss.rd_beat_corrupt = ch_bool(dev.io().up.rd_beat_corrupt.impl());
        ss.rd_beat_id = ch_uint<kIDW>(dev.io().up.rd_beat_id.impl());
        ss.rd_beat_last = ch_bool(dev.io().up.rd_beat_last.impl());
        ss.rd_beat_valid = ch_bool(dev.io().up.rd_beat_valid.impl());
        ss.wr_addr_ready = ch_bool(dev.io().up.wr_addr_ready.impl());
        ss.wr_beat_ready = ch_bool(dev.io().up.wr_beat_ready.impl());
        ss.wr_resp_resp = ch_uint<kRespWidth>(dev.io().up.wr_resp_resp.impl());
        ss.wr_resp_corrupt = ch_bool(dev.io().up.wr_resp_corrupt.impl());
        ss.wr_resp_id = ch_uint<kIDW>(dev.io().up.wr_resp_id.impl());
        ss.wr_resp_valid = ch_bool(dev.io().up.wr_resp_valid.impl());

        std::array<MSig *, 1> ma = {&ms};
        std::array<SSig *, 1> sa = {&ss};
        MemMappedCore<1, 1, kAW, kIDW, kDW, kSW, RamMap>::build(ma, sa, RamMap{},
                                                                 rst_n);

        // core 产出的请求 → 设备输入
        dev.io().up.rd_req_addr <<= ch_uint<kAW>(ss.rd_req_addr.impl());
        dev.io().up.rd_req_opcode <<=
            ch_uint<kOpcodeWidth>(ss.rd_req_opcode.impl());
        dev.io().up.rd_req_size <<= ch_uint<kSizeWidth>(ss.rd_req_size.impl());
        dev.io().up.rd_req_len <<= ch_uint<kLenWidth>(ss.rd_req_len.impl());
        dev.io().up.rd_req_burst <<= ch_uint<kBurstWidth>(ss.rd_req_burst.impl());
        dev.io().up.rd_req_id <<= ch_uint<kIDW>(ss.rd_req_id.impl());
        dev.io().up.rd_req_valid <<= ch_bool(ss.rd_req_valid.impl());
        dev.io().up.rd_beat_ready <<= ch_bool(ss.rd_beat_ready.impl());
        dev.io().up.wr_addr_addr <<= ch_uint<kAW>(ss.wr_addr_addr.impl());
        dev.io().up.wr_addr_opcode <<=
            ch_uint<kOpcodeWidth>(ss.wr_addr_opcode.impl());
        dev.io().up.wr_addr_size <<= ch_uint<kSizeWidth>(ss.wr_addr_size.impl());
        dev.io().up.wr_addr_len <<= ch_uint<kLenWidth>(ss.wr_addr_len.impl());
        dev.io().up.wr_addr_burst <<= ch_uint<kBurstWidth>(ss.wr_addr_burst.impl());
        dev.io().up.wr_addr_id <<= ch_uint<kIDW>(ss.wr_addr_id.impl());
        dev.io().up.wr_addr_valid <<= ch_bool(ss.wr_addr_valid.impl());
        dev.io().up.wr_beat_data <<= ch_uint<kDW>(ss.wr_beat_data.impl());
        dev.io().up.wr_beat_wstrb <<= ch_uint<kSW>(ss.wr_beat_wstrb.impl());
        dev.io().up.wr_beat_last <<= ch_bool(ss.wr_beat_last.impl());
        dev.io().up.wr_beat_valid <<= ch_bool(ss.wr_beat_valid.impl());
        dev.io().up.wr_resp_ready <<= ch_bool(ss.wr_resp_ready.impl());

        // 设备侧请求 / 提交计数（可观测信号 = 设备 up 面 handshake）
        ch_reg<ch_uint<32>> c_rd{ch_uint<32>(0_d), "c_rd"};
        ch_reg<ch_uint<32>> c_wr{ch_uint<32>(0_d), "c_wr"};
        const ch_bool rd_hs =
            ch_bool(ss.rd_req_valid.impl()) & ch_bool(ss.rd_req_ready.impl());
        const ch_bool wr_hs =
            ch_bool(ss.wr_addr_valid.impl()) & ch_bool(ss.wr_addr_ready.impl());
        c_rd->next = select(!rst_n, ch_uint<32>(0_d),
                            select(rd_hs, ch_uint<32>(c_rd + ch_uint<32>(1_d)), c_rd));
        c_wr->next = select(!rst_n, ch_uint<32>(0_d),
                            select(wr_hs, ch_uint<32>(c_wr + ch_uint<32>(1_d)), c_wr));
        io().dev_rd_req_count <<= c_rd;
        io().dev_wr_addr_count <<= c_wr;

        mem_mapped_master_out(io().m0, ms);
    }
};

// 合法单拍读/写用于 harness（MasterPorts 测试台驱动）
template <typename IoT>
uint64_t h_read(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                uint64_t opcode = kOpGet) {
    auto &u = io.m0;
    sim.set_input_value(u.rd_req_addr, addr);
    sim.set_input_value(u.rd_req_opcode, opcode);
    sim.set_input_value(u.rd_req_size, 2);
    sim.set_input_value(u.rd_req_len, 0);
    sim.set_input_value(u.rd_req_burst, kBurstIncr);
    sim.set_input_value(u.rd_req_id, id);
    sim.set_input_value(u.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, u.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(u.rd_req_valid, 0);
    uint64_t data = 0;
    for (int i = 0; i < 8; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.rd_beat_valid) == 1) {
            REQUIRE(pv(sim, u.rd_beat_last) == 1);
            data = pv(sim, u.rd_beat_data);
            REQUIRE(pv(sim, u.rd_beat_id) == id);
            sim.tick();  // 消费应答（回到 idle）
            sim.eval_combinational();
            break;
        }
        sim.tick();
    }
    return data;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────
// A2: ChMemMappedRamSlave
// ─────────────────────────────────────────────────────────────────────────

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: read 1 beat latency, write commits on edge, id echo",
    "[ch-dev][ram][read][write][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // 写：0x8000_0008 ← 0xA1B2C3D4（整字）
    bus_write_ok(sim, io, kRamBase + 8, 0xA1B2C3D4ull, 0xF, 3);
    // 读：1 拍（接受后下一拍给出 1 beat）
    const uint64_t v = bus_read_ok(sim, io, kRamBase + 8, 7);
    REQUIRE(v == 0xA1B2C3D4ull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: wstrb partial write preserves neighbor bytes",
    "[ch-dev][ram][wstrb][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 0, 0xAABBCCDDull, 0xF, 0);
    // 仅写字节 0 与 字节 2（wstrb = 0b0101）：0xAA BB CC DD → 0xAA 22 CC 44
    bus_write_ok(sim, io, kRamBase + 0, 0x11223344ull, 0x5, 1);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 0, 2) == 0xAA22CC44ull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: wstrb==0 keeps data, responds Okay, still produces wr_obs",
    "[ch-dev][ram][wstrb][wr_obs][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 4, 0x55667788ull, 0xF, 0);

    // wstrb == 0 的合法写：手动走拍以便观测 wr_obs 脉冲
    drive_wr_addr(sim, io, kRamBase + 4, 5);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0xFFFFFFFFull, 0x0, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    // 提交拍脉冲：wstrb==0 仍产生 wr_obs
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 1);
    REQUIRE(pv(sim, io.wr_obs_addr) == kRamBase + 4);
    REQUIRE(pv(sim, io.wr_obs_data) == 0xFFFFFFFFull);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 5);
    sim.tick();  // 消费 wr_resp
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);

    // 存储内容不变
    REQUIRE(bus_read_ok(sim, io, kRamBase + 4, 6) == 0x55667788ull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: direct write visible to bus and produces no wr_obs",
    "[ch-dev][ram][direct][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    direct_write(sim, io, kRamBase + 12, 0x0BADF00Dull);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 12, 9) == 0x0BADF00Dull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: direct write works during reset; out-of-window/unaligned "
         "direct write has no effect",
    "[ch-dev][ram][direct][reset][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // 基线写入 0x00000000 区域
    bus_write_ok(sim, io, kRamBase + 16, 0x12345678ull, 0xF, 0);

    // rst_n = 0 期间 direct 写窗口内对齐地址 ⇒ 释放复位后可读到
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    direct_write(sim, io, kRamBase + 16, 0xCAFEBABEull);  // tick 内写
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(bus_read_ok(sim, io, kRamBase + 16, 1) == 0xCAFEBABEull);

    // 窗口外 direct 写（别名地址）⇒ 无效果
    direct_write(sim, io, kRamBase + kRamSize + 4, 0xDEADBEEFull);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 16, 2) == 0xCAFEBABEull);

    // 未对齐 direct 写 ⇒ 无效果
    direct_write(sim, io, kRamBase + 17, 0xFFFF0000ull);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 16, 3) == 0xCAFEBABEull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: wr_obs on commit; illegal write produces no wr_obs",
    "[ch-dev][ram][wr_obs][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // 合法写：提交拍观测（绝对地址 + 数据）
    drive_wr_addr(sim, io, kRamBase + 20, 11);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x89ABCDEFull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 1);
    REQUIRE(pv(sim, io.wr_obs_addr) == kRamBase + 20);
    REQUIRE(pv(sim, io.wr_obs_data) == 0x89ABCDEFull);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);

    // 非法写（len != 0）⇒ 排空 beat 后 SlaveErr，且不产生 wr_obs
    drive_wr_addr(sim, io, kRamBase + 24, 12, kOpPutFull, 2, 1, kBurstIncr);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x11111111ull, 0xF, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    // 排空到 last
    drive_wr_beat(sim, io, 0x22222222ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 12);
    sim.tick();
    sim.eval_combinational();
    // 非法写不得改动存储内容
    REQUIRE(bus_read_ok(sim, io, kRamBase + 24, 13) == 0ull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: normal response holds valid+payload under backpressure",
    "[ch-dev][ram][backpressure][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 28, 0x76543210ull, 0xF, 0);

    // 读反压：rd_beat_ready = 0 保持 ≥2 拍
    sim.set_input_value(io.up.rd_beat_ready, 0);
    drive_rd_req(sim, io, kRamBase + 28, 4);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    for (int i = 0; i < 2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_data) == 0x76543210ull);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespOkay);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 4);
        REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
        sim.tick();
    }
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // 写应答反压：wr_resp_ready = 0 保持 ≥2 拍
    sim.set_input_value(io.up.wr_resp_ready, 0);
    drive_wr_addr(sim, io, kRamBase + 32, 6);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x01020304ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    for (int i = 0; i < 2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
        REQUIRE(pv(sim, io.up.wr_resp_id) == 6);
        sim.tick();
    }
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: single outstanding blocks other direction and second "
         "request; ready recovers",
    "[ch-dev][ram][outstanding][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 36, 0x22222222ull, 0xF, 0);

    // (a) I 读在途 ⇒ D 写 ready=0 · 同方向第二笔 ready=0
    sim.set_input_value(io.up.rd_beat_ready, 0);
    drive_rd_req(sim, io, kRamBase + 36, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);

    drive_wr_addr(sim, io, kRamBase + 40, 2);
    drive_rd_req(sim, io, kRamBase + 40, 3);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    sim.set_input_value(io.up.rd_req_valid, 0);
    // 完成读
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);

    // (b) D 写在途 ⇒ I 读 ready=0
    drive_wr_addr(sim, io, kRamBase + 40, 4);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_rd_req(sim, io, kRamBase + 36, 5);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    // 完成写
    drive_wr_beat(sim, io, 0x33333333ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: illegal read produces len+1 SlaveErr beats with last and "
         "id echo",
    "[ch-dev][ram][error][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // size=1（窄读）· len=2 ⇒ 3 拍 SlaveErr
    drive_rd_req(sim, io, kRamBase + 0, 9, kOpGet, /*size=*/1, /*len=*/2,
                 kBurstIncr);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    for (uint64_t k = 0; k < 3; ++k) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_data) == 0ull);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
        REQUIRE(pv(sim, io.up.rd_beat_last) == (k == 2 ? 1u : 0u));
        sim.tick();
    }
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);

    // 未对齐（窗口内 · 4B 对齐失败）⇒ 1 拍 SlaveErr
    drive_rd_req(sim, io, kRamBase + 1, 10);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 10);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    sim.tick();
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: illegal write drains wr_beat to last then held SlaveErr "
         "with id echo",
    "[ch-dev][ram][error][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // 非法写（burst != INCR）⇒ 排空 2 拍（last 在第二拍）
    drive_wr_addr(sim, io, kRamBase + 0, 13, kOpPutFull, 2, 0, /*burst=*/2);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0xAAAAAAA1ull, 0xF, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    drive_wr_beat(sim, io, 0xAAAAAAA2ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    // 保持型 SlaveErr（ready=0 保持 2 拍）
    sim.set_input_value(io.up.wr_resp_ready, 0);
    for (int i = 0; i < 2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.wr_resp_id) == 13);
        sim.tick();
    }
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    // 错误写不得改动存储
    REQUIRE(bus_read_ok(sim, io, kRamBase + 0, 14) == 0ull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: out-of-window alias request fails explicitly and does "
         "not alias in-window words",
    "[ch-dev][ram][window][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 0, 0x0000AAAAull, 0xF, 0);
    bus_write_ok(sim, io, kRamBase + 8, 0x0000BBBBull, 0xF, 0);

    // 1) 紧邻窗口外：base + size + 4
    const uint64_t out1 = kRamBase + kRamSize + 4;
    // 2) 低位截断后会落回窗口内（低位 [5:2] = 0 ⇒ 别名 word0）
    const uint64_t out2 = 0x4000'0000ull;

    for (uint64_t addr : {out1, out2}) {
        // 读 ⇒ SlaveErr 1 拍，不得读到窗口内数据
        drive_rd_req(sim, io, addr, 3);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.rd_req_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.rd_beat_data) == 0ull);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 3);
        REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
        sim.tick();

        // 写 ⇒ SlaveErr，不产生 wr_obs，不改窗口内存储
        drive_wr_addr(sim, io, addr, 4);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_addr_valid, 0);
        drive_wr_beat(sim, io, 0xDEADBEEFull, 0xF, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.wr_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.wr_obs_valid) == 0);
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
        REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
        REQUIRE(pv(sim, io.up.wr_resp_id) == 4);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    }
    // 窗口内数据未被别名写破坏
    REQUIRE(bus_read_ok(sim, io, kRamBase + 0, 5) == 0x0000AAAAull);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 8, 6) == 0x0000BBBBull);
});

DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: reset clears control state and keeps byte banks",
    "[ch-dev][ram][reset][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    bus_write_ok(sim, io, kRamBase + 44, 0xC0FFEE01ull, 0xF, 0);

    // 读在途（ready=0 保持 rd_beat_valid=1）→ 复位 ⇒ rd_beat_valid=0
    sim.set_input_value(io.up.rd_beat_ready, 0);
    drive_rd_req(sim, io, kRamBase + 44, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    sim.set_input_value(io.rst_n, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    sim.tick();
    sim.set_input_value(io.up.rd_beat_ready, 1);

    // 写应答在途（ready=0 保持 wr_resp_valid=1）→ 复位 ⇒ wr_resp_valid=0
    sim.set_input_value(io.up.wr_resp_ready, 0);
    drive_wr_addr(sim, io, kRamBase + 48, 2);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);  // 仍在复位
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x11112222ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    sim.set_input_value(io.rst_n, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.tick();
    sim.eval_combinational();

    // 4 个字节银行内容保持
    REQUIRE(bus_read_ok(sim, io, kRamBase + 44, 3) == 0xC0FFEE01ull);
});

DUAL_BACKEND_TEST_PAIR(
    RamCoreHarness,
    "ch-dev ram via core: unsupported opcode -> core DecErr, device request/"
    "commit counters unchanged",
    "[ch-dev][ram][core][dec_err][dual]", [&]() {
    auto &io = dev.instance().io();
    // 驱动 harness 端口（m0 = MemMappedMasterPorts · TB 作 master）
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.m0.rd_req_addr, 0);
    sim.set_input_value(io.m0.rd_req_opcode, kOpGet);
    sim.set_input_value(io.m0.rd_req_size, 2);
    sim.set_input_value(io.m0.rd_req_len, 0);
    sim.set_input_value(io.m0.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.m0.rd_req_id, 0);
    sim.set_input_value(io.m0.rd_req_valid, 0);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.set_input_value(io.m0.wr_addr_addr, 0);
    sim.set_input_value(io.m0.wr_addr_opcode, kOpPutFull);
    sim.set_input_value(io.m0.wr_addr_size, 2);
    sim.set_input_value(io.m0.wr_addr_len, 0);
    sim.set_input_value(io.m0.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.m0.wr_addr_id, 0);
    sim.set_input_value(io.m0.wr_addr_valid, 0);
    sim.set_input_value(io.m0.wr_beat_data, 0);
    sim.set_input_value(io.m0.wr_beat_wstrb, 0);
    sim.set_input_value(io.m0.wr_beat_last, 1);
    sim.set_input_value(io.m0.wr_beat_valid, 0);
    sim.set_input_value(io.m0.wr_resp_ready, 1);
    // 复位
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.dev_rd_req_count) == 0);
    REQUIRE(pv(sim, io.dev_wr_addr_count) == 0);

    // 先做一笔合法读 ⇒ 设备计数 +1（证明计数器本身可观测）
    const uint64_t data = h_read(sim, io, kRamBase + 0, 1, kOpGet);
    (void)data;
    sim.eval_combinational();
    REQUIRE(pv(sim, io.dev_rd_req_count) == 1);

    // 不支持 opcode（kOpHint = 3）⇒ Core 回 DecErr，设备侧请求计数不变
    const uint64_t cnt_before = pv(sim, io.dev_rd_req_count);
    sim.set_input_value(io.m0.rd_req_addr, kRamBase + 0);
    sim.set_input_value(io.m0.rd_req_opcode, kOpHint);
    sim.set_input_value(io.m0.rd_req_size, 2);
    sim.set_input_value(io.m0.rd_req_len, 0);
    sim.set_input_value(io.m0.rd_req_burst, kBurstIncr);
    sim.set_input_value(io.m0.rd_req_id, 5);
    sim.set_input_value(io.m0.rd_req_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_resp) == kRespDecErr);
    REQUIRE(pv(sim, io.m0.rd_beat_id) == 5);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.dev_rd_req_count) == cnt_before);

    // 不支持的写 opcode（kOpHint = 3，不在默认掩码内）⇒ Core 回 DecErr，设备写计数不变
    sim.set_input_value(io.m0.wr_addr_addr, kRamBase + 0);
    sim.set_input_value(io.m0.wr_addr_opcode, kOpHint);
    sim.set_input_value(io.m0.wr_addr_size, 2);
    sim.set_input_value(io.m0.wr_addr_len, 0);
    sim.set_input_value(io.m0.wr_addr_burst, kBurstIncr);
    sim.set_input_value(io.m0.wr_addr_id, 6);
    sim.set_input_value(io.m0.wr_addr_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_addr_valid, 0);
    sim.set_input_value(io.m0.wr_beat_data, 0x12345678ull);
    sim.set_input_value(io.m0.wr_beat_wstrb, 0xF);
    sim.set_input_value(io.m0.wr_beat_last, 1);
    sim.set_input_value(io.m0.wr_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.m0.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_resp_resp) == kRespDecErr);
    REQUIRE(pv(sim, io.m0.wr_resp_id) == 6);
    REQUIRE(pv(sim, io.dev_wr_addr_count) == 0);
});

// ─────────────────────────────────────────────────────────────────────────
// A3: ChMemMappedRegBlock
// ─────────────────────────────────────────────────────────────────────────

DUAL_BACKEND_TEST_PAIR(
    FullReg, "ch-dev regblock: offset mapping, reset values, RW/RO/W1C and "
             "reserved bits",
    "[ch-dev][regblock][access][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 复位值
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 1) == 0x11111111ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x04, 1) == 0x00000005ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x08, 1) == 0x0000000Full);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x14, 1) == 0x000000FFull);

    // RW
    bus_write_ok(sim, io, kRegBase + 0x00, 0xAABBCCDDull, 0xF, 2);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 2) == 0xAABBCCDDull);

    // RO 写 ⇒ 值不变且仍 Okay
    bus_write_ok(sim, io, kRegBase + 0x04, 0xDEADBEEFull, 0xF, 3);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x04, 3) == 0x00000005ull);

    // W1C：写 1 清位、写 0 保持（0x0F → 写 0x0A → 0x05）
    bus_write_ok(sim, io, kRegBase + 0x08, 0x0000000Aull, 0xF, 4);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x08, 4) == 0x00000005ull);
    bus_write_ok(sim, io, kRegBase + 0x08, 0x00000000ull, 0xF, 4);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x08, 4) == 0x00000005ull);

    // 保留位写 ⇒ 忽略、读 ⇒ 0（8-bit 宽寄存器写全 1 只留低 8 位）
    bus_write_ok(sim, io, kRegBase + 0x14, 0xFFFFFFFFull, 0xF, 5);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x14, 5) == 0x000000FFull);

    // RW 字节道：写 0x11223344 后以 wstrb=0b0101（仅字节 0 与 2）写 0xAA0000BB
    // ⇒ byte0=BB byte1=33(原) byte2=00 byte3=11(原) ⇒ 0x110033BB
    bus_write_ok(sim, io, kRegBase + 0x00, 0x11223344ull, 0xF, 6);
    bus_write_ok(sim, io, kRegBase + 0x00, 0xAA0000BBull, 0x5, 6);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 6) == 0x110033BBull);
});

DUAL_BACKEND_TEST_PAIR(
    FullReg, "ch-dev regblock: illegal offset / out-of-window / unaligned -> "
             "SlaveErr",
    "[ch-dev][regblock][error][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 非法偏移（窗口内 0x18 无寄存器）读 ⇒ 1 拍 SlaveErr + id 回显
    drive_rd_req(sim, io, kRegBase + 0x18, 7);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 7);
    REQUIRE(pv(sim, io.up.rd_beat_last) == 1);
    sim.tick();

    // 非法偏移写 ⇒ 排空 beat 后 SlaveErr
    drive_wr_addr(sim, io, kRegBase + 0x18, 8);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x12345678ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.wr_resp_id) == 8);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 0);

    // 窗口外读 ⇒ SlaveErr
    drive_rd_req(sim, io, 0x2000'0000ull, 9);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 9);
    sim.tick();

    // 未对齐读 ⇒ SlaveErr
    drive_rd_req(sim, io, kRegBase + 0x01, 10);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.up.rd_beat_id) == 10);
    sim.tick();
});

DUAL_BACKEND_TEST_PAIR(
    FullReg, "ch-dev regblock: read side effect triggers at handshake, repeats "
             "each read, not during reset",
    "[ch-dev][regblock][se][read][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 首次读带读副作用的 0x0C：在手势成功拍触发（count 1）· 脉冲单拍
    drive_rd_req(sim, io, kRegBase + 0x0C, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.rd_se_valid) == 1);
    REQUIRE(pv(sim, io.rd_se_addr) == kRegBase + 0x0C);
    REQUIRE(pv(sim, io.rd_se_count) == 1);
    sim.tick();  // 消费 beat
    sim.eval_combinational();
    REQUIRE(pv(sim, io.rd_se_valid) == 0);
    REQUIRE(pv(sim, io.rd_se_count) == 1);

    // 重复读 ⇒ 再触发一次（count 2）
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x0C, 2) == 0ull);
    // bus_read_ok 内部 ticks 会推进到脉冲已清；count 累计到 2
    REQUIRE(pv(sim, io.rd_se_count) == 2);

    // 读无副作用寄存器 ⇒ count 不变
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 3) == 0x11111111ull);
    REQUIRE(pv(sim, io.rd_se_count) == 2);

    // rst_n = 0 期间发读请求 ⇒ 不触发（count 保持）
    sim.set_input_value(io.rst_n, 0);
    drive_rd_req(sim, io, kRegBase + 0x0C, 4);
    for (int i = 0; i < 2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        sim.tick();
    }
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.up.rd_req_valid, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.rd_se_count) == 0);  // 复位清副作用计数
});

DUAL_BACKEND_TEST_PAIR(
    FullReg, "ch-dev regblock: write side effect at commit; wstrb==0 does not "
             "trigger",
    "[ch-dev][regblock][se][write][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 写副作用寄存器 0x10（wstrb != 0）⇒ 提交拍触发
    drive_wr_addr(sim, io, kRegBase + 0x10, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0x12345678ull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_se_valid) == 1);
    REQUIRE(pv(sim, io.wr_se_addr) == kRegBase + 0x10);
    REQUIRE(pv(sim, io.wr_se_count) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespOkay);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_se_valid) == 0);

    // wstrb == 0 的写 ⇒ 不触发写副作用
    bus_write_ok(sim, io, kRegBase + 0x10, 0xFFFFFFFFull, 0x0, 2);
    REQUIRE(pv(sim, io.wr_se_count) == 1);

    // 写非副作用寄存器 ⇒ 不触发
    bus_write_ok(sim, io, kRegBase + 0x00, 0x01020304ull, 0xF, 3);
    REQUIRE(pv(sim, io.wr_se_count) == 1);

    // 非法写（绝对偏移）⇒ 不触发
    drive_wr_addr(sim, io, kRegBase + 0x18, 4);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0xFFFFFFFFull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.wr_se_count) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    sim.tick();
});

DUAL_BACKEND_TEST_PAIR(
    BasicReg, "ch-dev regblock: basic spec src_addr/dst_addr/length/status "
              "read-write + status write-side-effect count",
    "[ch-dev][regblock][basic][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 四个 32-bit 可读写寄存器（reset = 0）
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 1) == 0ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x04, 1) == 0ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x08, 1) == 0ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x0C, 1) == 0ull);

    bus_write_ok(sim, io, kRegBase + 0x00, 0x8000'0000ull, 0xF, 2);
    bus_write_ok(sim, io, kRegBase + 0x04, 0x8000'1000ull, 0xF, 2);
    bus_write_ok(sim, io, kRegBase + 0x08, 0x0000'0040ull, 0xF, 2);
    bus_write_ok(sim, io, kRegBase + 0x0C, 0x0000'0001ull, 0xF, 2);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x00, 2) == 0x8000'0000ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x04, 2) == 0x8000'1000ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x08, 2) == 0x0000'0040ull);
    REQUIRE(bus_read_ok(sim, io, kRegBase + 0x0C, 2) == 0x0000'0001ull);
    // status（0x0C）带写副作用 ⇒ 一次合法写计数 +1；其余三个寄存器写不触发
    REQUIRE(pv(sim, io.wr_se_count) == 1);
});

DUAL_BACKEND_TEST_PAIR(
    FullReg, "ch-dev regblock: response backpressure hold and single outstanding",
    "[ch-dev][regblock][backpressure][outstanding][dual]", [&]() {
    auto &io = dev.instance().io();
    dev_idle(sim, io);
    dev_reset(sim, io);

    // 读反压：rd_beat_ready=0 保持
    sim.set_input_value(io.up.rd_beat_ready, 0);
    drive_rd_req(sim, io, kRegBase + 0x00, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.rd_req_valid, 0);
    for (int i = 0; i < 2; ++i) {
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_data) == 0x11111111ull);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 1);
        // 在途时另一方向/同方向 ready=0
        REQUIRE(pv(sim, io.up.rd_req_ready) == 0);
        REQUIRE(pv(sim, io.up.wr_addr_ready) == 0);
        sim.tick();
    }
    sim.set_input_value(io.up.rd_beat_ready, 1);
    sim.eval_combinational();
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
});

// ── 复核补齐（2026-12-24）：未对齐**总线写** ⇒ SlaveErr 且 MUST NOT 产生 wr_obs ──
// AC A3「未对齐不触发」在写观测侧的直接断言（读向/direct 向原已有负例；
// 本用例堵住「错误路径不提交 ⇒ 无观测」这条此前只靠隐含链的格子）。
DUAL_BACKEND_TEST_PAIR(
    Ram, "ch-dev ram: unaligned bus write -> SlaveErr with no wr_obs and no commit",
    "[ch-dev][ram][error][dual]", [&]() {
    auto &io = dev.instance().io();
    ram_idle(sim, io);
    dev_reset(sim, io);

    // 窗口内未对齐写（4B 对齐失败）⇒ 错误分层：排空至 last + SlaveErr
    drive_wr_addr(sim, io, kRamBase + 1, 7, kOpPutFull, 2, 0, /*burst=*/0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    sim.tick();
    sim.set_input_value(io.up.wr_addr_valid, 0);
    drive_wr_beat(sim, io, 0xFEEDF00Dull, 0xF, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(io.up.wr_beat_valid, 0);
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);  // 提交拍亦无观测（错误写不提交）
    sim.set_input_value(io.up.wr_resp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.up.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_resp) == kRespSlaveErr);
    REQUIRE(pv(sim, io.wr_obs_valid) == 0);
    sim.tick();
    // 存储未改动：相邻两银行均不受未对齐写影响
    REQUIRE(bus_read_ok(sim, io, kRamBase + 0, 8) == 0ull);
    REQUIRE(bus_read_ok(sim, io, kRamBase + 4, 9) == 0ull);
});

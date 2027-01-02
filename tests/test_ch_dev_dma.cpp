// tests/test_ch_dev_dma.cpp
//
// V7 挂接/装配级判据 + `down↔MSig` cross-view helper 接线 smoke（ADR-107 D2 / V7）。
// 手推期望；双后端 `DUAL_BACKEND_TEST_PAIR`。
// ⚠ 测试注释不写带 `rst_n` 的组件类名（用「DMA 本体」角色名）。

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "test_ch_dev_dma_common.h"
#include "codegen_verilog.h"
#include "ch-dev/ch_dev_slave_core.h"
#include "interconnect/core/mem_mapped_core.h"
#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "rtl_emit/manifest.h"
#include "external_tool_helpers.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace ch_test_dma;
using namespace ch::interconnect::canonical;

namespace {

using SP = ch::interconnect::canonical::MemMappedSlavePorts<kAW, kIDW, kDW, kSW>;
using MS = ch::interconnect::canonical::MemMappedMasterSignals<kAW, kIDW, kDW, kSW>;

// `down↔MSig` 接线 smoke DUT：`down` 请求字段 ⇒ MSig 输入面；MSig 应答 ⇒ `down` 输入面。
class DmaWiringSmoke : public ch::Component {
public:
    __io(SP down{"down_"};
         ch_out<ch_uint<kAW>> o_req_addr{"o_req_addr"};
         ch_out<ch_bool> o_req_valid{"o_req_valid"};
         ch_out<ch_bool> o_ready{"o_ready"};
         ch_out<ch_uint<kDW>> o_beat_data{"o_beat_data"};
         ch_out<ch_bool> o_beat_valid{"o_beat_valid"};
         ch_out<ch_uint<kIDW>> o_resp_id{"o_resp_id"};)

    DmaWiringSmoke(ch::Component *parent = nullptr,
                   const std::string &name = "dma_wiring_smoke")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 请求面（DUT 侧 master 发出）驱动常量
        io().down.rd_req_addr <<= ch_uint<kAW>(0x1234u);
        io().down.rd_req_opcode <<= ch_uint<kOpcodeWidth>(kOpGet);
        io().down.rd_req_size <<= ch_uint<kSizeWidth>(2_d);
        io().down.rd_req_len <<= ch_uint<kLenWidth>(0_d);
        io().down.rd_req_burst <<= ch_uint<kBurstWidth>(kBurstIncr);
        io().down.rd_req_id <<= ch_uint<kIDW>(3_d);
        io().down.rd_req_valid <<= ch_bool(true);
        io().down.rd_beat_ready <<= ch_bool(true);
        io().down.wr_addr_addr <<= ch_uint<kAW>(0x2000u);
        io().down.wr_addr_opcode <<= ch_uint<kOpcodeWidth>(kOpPutFull);
        io().down.wr_addr_size <<= ch_uint<kSizeWidth>(2_d);
        io().down.wr_addr_len <<= ch_uint<kLenWidth>(0_d);
        io().down.wr_addr_burst <<= ch_uint<kBurstWidth>(kBurstIncr);
        io().down.wr_addr_id <<= ch_uint<kIDW>(0_d);
        io().down.wr_addr_valid <<= ch_bool(true);
        io().down.wr_beat_data <<= ch_uint<kDW>(0xBEEFu);
        io().down.wr_beat_wstrb <<= ch_uint<kSW>(0xFu);
        io().down.wr_beat_last <<= ch_bool(true);
        io().down.wr_beat_valid <<= ch_bool(true);
        io().down.wr_resp_ready <<= ch_bool(true);

        MS m;
        ch::ch_dev::read_msig_from_down<kAW, kIDW, kDW, kSW>(m, io().down);
        io().o_req_addr <<= ch_uint<kAW>(m.rd_req_addr.impl());
        io().o_req_valid <<= ch_bool(m.rd_req_valid.impl());

        m.rd_req_ready = ch_bool(true);
        m.rd_beat_data = ch_uint<kDW>(0xCAFEu);
        m.rd_beat_resp = ch_uint<kRespWidth>(kRespOkay);
        m.rd_beat_corrupt = ch_bool(false);
        m.rd_beat_id = ch_uint<kIDW>(2_d);
        m.rd_beat_last = ch_bool(true);
        m.rd_beat_valid = ch_bool(true);
        m.wr_addr_ready = ch_bool(true);
        m.wr_beat_ready = ch_bool(true);
        m.wr_resp_resp = ch_uint<kRespWidth>(kRespOkay);
        m.wr_resp_corrupt = ch_bool(false);
        m.wr_resp_id = ch_uint<kIDW>(0_d);
        m.wr_resp_valid = ch_bool(true);
        ch::ch_dev::drive_down_from_msig<kAW, kIDW, kDW, kSW>(io().down, m);

        io().o_ready <<= ch_bool(io().down.rd_req_ready.impl());
        io().o_beat_data <<= ch_uint<kDW>(io().down.rd_beat_data.impl());
        io().o_beat_valid <<= ch_bool(io().down.rd_beat_valid.impl());
        io().o_resp_id <<= ch_uint<kIDW>(io().down.rd_beat_id.impl());
    }
};

} // namespace

DUAL_BACKEND_TEST_PAIR(
    DmaWiringSmoke, "ch-dev dma: down<->MSig cross-view helper field mapping smoke",
    "[ch_dev][dma][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.eval_combinational();
        // 请求面：down 输出 ⇒ MSig
        REQUIRE(pv(sim, io.o_req_addr) == 0x1234ull);
        REQUIRE(pv(sim, io.o_req_valid) == 1);
        // 应答面：MSig ⇒ down 输入（经 down.rd_req_ready / rd_beat_* 回读）
        REQUIRE(pv(sim, io.o_ready) == 1);
        REQUIRE(pv(sim, io.o_beat_data) == 0xCAFEull);
        REQUIRE(pv(sim, io.o_beat_valid) == 1);
        REQUIRE(pv(sim, io.o_resp_id) == 2);
    });

namespace {

using ch::interconnect::RoutedWindowDesc;
using ObsPair = std::pair<uint64_t, uint64_t>;
using ObsVec = std::vector<ObsPair>;

constexpr uint64_t kSrcWin = 0x1000'0000ull;
constexpr uint64_t kDstWin = 0x2000'0000ull;
constexpr uint64_t kUnrouted = 0x3000'0000ull;

struct DmaMap2 {
    static constexpr RoutedWindowDesc windows[2] = {
        {kSrcWin, 0x1000, 0u},
        {kDstWin, 0x1000, 1u},
    };
};
struct DmaMap1 {
    static constexpr RoutedWindowDesc windows[1] = {
        {kBase, kSize, 0u},
    };
};
} // namespace

// ── V7 装配级 · Core 拓扑（down 经 down↔MSig helper 挂 Core + 两个 RAM 从端；
//    up 经 Core 分层 SlaveErr vs DecErr）────────────────────────────────────
using SrcRam = ch::ch_dev::ChMemMappedRamSlave<kAW, kIDW, kDW, kSW, 1024, kSrcWin, 0x1000>;
using DstRam = ch::ch_dev::ChMemMappedRamSlave<kAW, kIDW, kDW, kSW, 1024, kDstWin, 0x1000>;

class DmaCoreHarness : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::interconnect::canonical::MemMappedMasterPorts<kAW, kIDW, kDW, kSW> up{"up_"};
         ch_in<ch_bool> direct_we{"direct_we"};
         ch_in<ch_uint<kAW>> direct_addr{"direct_addr"};
         ch_in<ch_uint<kDW>> direct_data{"direct_data"};
         ch_out<ch_bool> wr_obs_valid{"wr_obs_valid"};
         ch_out<ch_uint<kAW>> wr_obs_addr{"wr_obs_addr"};
         ch_out<ch_uint<kDW>> wr_obs_data{"wr_obs_data"};
         ch_out<ch_bool> irq{"irq"};)

    DmaCoreHarness(ch::Component *parent = nullptr,
                   const std::string &name = "dma_core_harness")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using MSig = ch::interconnect::canonical::MemMappedMasterSignals<kAW, kIDW, kDW, kSW>;
        using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<kAW, kIDW, kDW, kSW>;
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        ch::ch_module<Dma> dma{"dma"};
        ch::ch_module<SrcRam> src_ram{"src_ram"};
        ch::ch_module<DstRam> dst_ram{"dst_ram"};
        dma.io().rst_n <<= io().rst_n;
        src_ram.io().rst_n <<= io().rst_n;
        dst_ram.io().rst_n <<= io().rst_n;

        src_ram.io().direct_we <<= io().direct_we;
        src_ram.io().direct_addr <<= io().direct_addr;
        src_ram.io().direct_data <<= io().direct_data;
        dst_ram.io().direct_we <<= ch_bool(false);
        dst_ram.io().direct_addr <<= ch_uint<kAW>(0_d);
        dst_ram.io().direct_data <<= ch_uint<kDW>(0_d);

        io().wr_obs_valid <<= dst_ram.io().wr_obs_valid;
        io().wr_obs_addr <<= dst_ram.io().wr_obs_addr;
        io().wr_obs_data <<= dst_ram.io().wr_obs_data;
        io().irq <<= dma.io().irq;

        // up 路径：外部 up → core_up → DMA.up
        MSig ms_up;
        mem_mapped_master_in(io().up, ms_up);
        SSig ss_up;
        ch::ch_dev::read_ssig_from_up(ss_up, dma.io().up);
        std::array<MSig *, 1> up_ma = {&ms_up};
        std::array<SSig *, 1> up_sa = {&ss_up};
        ch::interconnect::MemMappedCore<1, 1, kAW, kIDW, kDW, kSW, DmaMap1>::build(
            up_ma, up_sa, DmaMap1{}, rst_n);
        ch::ch_dev::drive_up_from_ssig(ss_up, dma.io().up);
        mem_mapped_master_out(io().up, ms_up);

        // down 路径：DMA.down → down↔MSig helper → core_down → 两个 RAM 从端
        MSig ms_down;
        ch::ch_dev::read_msig_from_down<kAW, kIDW, kDW, kSW>(ms_down, dma.io().down);
        SSig ss_src, ss_dst;
        ch::ch_dev::read_ssig_from_up(ss_src, src_ram.io().up);
        ch::ch_dev::read_ssig_from_up(ss_dst, dst_ram.io().up);
        std::array<MSig *, 1> down_ma = {&ms_down};
        std::array<SSig *, 2> down_sa = {&ss_src, &ss_dst};
        ch::interconnect::MemMappedCore<1, 2, kAW, kIDW, kDW, kSW, DmaMap2>::build(
            down_ma, down_sa, DmaMap2{}, rst_n);
        ch::ch_dev::drive_down_from_msig(dma.io().down, ms_down);
        ch::ch_dev::drive_up_from_ssig(ss_src, src_ram.io().up);
        ch::ch_dev::drive_up_from_ssig(ss_dst, dst_ram.io().up);
    }
};

namespace {

template <typename IoT>
void core_harness_init(ch::Simulator &sim, IoT &io) {
    ch_test_periph::idle(sim, io);
    sim.set_input_value(io.direct_we, 0);
    sim.set_input_value(io.direct_addr, 0);
    sim.set_input_value(io.direct_data, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    sim.eval_combinational();
}

template <typename IoT>
void direct_write(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t data) {
    sim.set_input_value(io.direct_addr, addr);
    sim.set_input_value(io.direct_data, data);
    sim.set_input_value(io.direct_we, 1);
    sim.tick();
    sim.set_input_value(io.direct_we, 0);
    sim.eval_combinational();
}

} // namespace

// Core 链路（up 经 Core）响应有寄存延迟 ⇒ 用轮询式读写助手（tolerant timing）
template <typename IoT>
void core_wr(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t data,
             uint64_t strb, uint64_t id) {
    auto &u = io.up;
    ch_test_periph::drive_wr_addr(sim, io, addr, id);
    for (int i = 0; i < 50; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.wr_addr_ready) == 1) break;
        sim.tick();
    }
    REQUIRE(pv(sim, u.wr_addr_ready) == 1);
    sim.tick();
    sim.set_input_value(u.wr_addr_valid, 0);
    ch_test_periph::drive_wr_beat(sim, io, data, strb, 1);
    for (int i = 0; i < 50; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.wr_beat_ready) == 1) break;
        sim.tick();
    }
    REQUIRE(pv(sim, u.wr_beat_ready) == 1);
    sim.tick();
    sim.set_input_value(u.wr_beat_valid, 0);
    bool seen = false;
    for (int i = 0; i < 100; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.wr_resp_valid) == 1) {
            seen = true;
            break;
        }
        sim.tick();
    }
    REQUIRE(seen);
    REQUIRE(pv(sim, u.wr_resp_resp) == kRespOkay);
    REQUIRE(pv(sim, u.wr_resp_corrupt) == 0);
    REQUIRE(pv(sim, u.wr_resp_id) == id);
    for (int i = 0; i < 20; ++i) {
        sim.tick();
        sim.eval_combinational();
        if (pv(sim, u.wr_resp_valid) == 0) break;
    }
    REQUIRE(pv(sim, u.wr_resp_valid) == 0);
}

template <typename IoT>
uint64_t core_rd_raw(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                     uint64_t *resp_out) {
    auto &u = io.up;
    ch_test_periph::drive_rd_req(sim, io, addr, id);
    for (int i = 0; i < 50; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.rd_req_ready) == 1) break;
        sim.tick();
    }
    REQUIRE(pv(sim, u.rd_req_ready) == 1);
    sim.tick();
    sim.set_input_value(u.rd_req_valid, 0);
    bool seen = false;
    uint64_t data = 0;
    for (int i = 0; i < 100; ++i) {
        sim.eval_combinational();
        if (pv(sim, u.rd_beat_valid) == 1) {
            seen = true;
            if (resp_out) *resp_out = pv(sim, u.rd_beat_resp);
            REQUIRE(pv(sim, u.rd_beat_id) == id);
            data = pv(sim, u.rd_beat_data);
            break;
        }
        sim.tick();
    }
    REQUIRE(seen);
    for (int i = 0; i < 20; ++i) {
        sim.tick();
        sim.eval_combinational();
        if (pv(sim, u.rd_beat_valid) == 0) break;
    }
    REQUIRE(pv(sim, u.rd_beat_valid) == 0);
    return data;
}

template <typename IoT>
uint64_t core_rd_ok(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id) {
    uint64_t resp = 0xdeadbeef;
    const auto d = core_rd_raw(sim, io, addr, id, &resp);
    REQUIRE(resp == kRespOkay);
    return d;
}

template <typename IoT>
void core_rd_err(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t id,
                 uint64_t expect_resp) {
    uint64_t resp = 0;
    core_rd_raw(sim, io, addr, id, &resp);
    REQUIRE(resp == expect_resp);
}


DUAL_BACKEND_TEST_PAIR(
    DmaCoreHarness,
    "ch-dev dma assembly: core topology copies src->dst via core + two RAM slaves",
    "[ch_dev][dma][assembly][dual]", [&]() {
        auto &io = dev.instance().io();
        core_harness_init(sim, io);

        direct_write(sim, io, kSrcWin + 0, 0xDEADBEEFu);
        direct_write(sim, io, kSrcWin + 4, 0xCAFEBABEu);

        core_wr(sim, io, kBase + 0x08, kSrcWin, 0xF, 0xB);
        core_wr(sim, io, kBase + 0x0C, kDstWin, 0xF, 0xC);
        core_wr(sim, io, kBase + 0x10, 8, 0xF, 0xD);
        core_wr(sim, io, kBase + 0x00, 1, 0xF, 0xE);

        ObsVec obs;
        for (int i = 0; i < 400; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.wr_obs_valid) == 1) {
                obs.emplace_back(pv(sim, io.wr_obs_addr), pv(sim, io.wr_obs_data));
            }
            sim.tick();
        }
        sim.eval_combinational();
        REQUIRE(obs.size() == 2);
        REQUIRE(obs[0].first == kDstWin + 0);
        REQUIRE(obs[0].second == 0xDEADBEEFull);
        REQUIRE(obs[1].first == kDstWin + 4);
        REQUIRE(obs[1].second == 0xCAFEBABEull);
        REQUIRE(core_rd_ok(sim, io, kBase + 0x04, 0x1) == (kStDone | kStIrq));
        REQUIRE(pv(sim, io.irq) == 1);

        // up 经 Core 的分层：窗口内未命中偏移 ⇒ SlaveErr；未路由窗口 ⇒ DecErr
        core_rd_err(sim, io, kBase + 0x14, 0x2, kRespSlaveErr);
        ch_test_periph::drive_rd_req(sim, io, 0x5000'0000ull, 0x3);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_req_ready) == 1);
        sim.tick();
        sim.set_input_value(io.up.rd_req_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.up.rd_beat_valid) == 1);
        REQUIRE(pv(sim, io.up.rd_beat_resp) == kRespDecErr);
        REQUIRE(pv(sim, io.up.rd_beat_id) == 0x3);
        sim.tick();
        sim.eval_combinational();
    });

DUAL_BACKEND_TEST_PAIR(
    DmaCoreHarness,
    "ch-dev dma assembly: route miss on down yields DecErr -> STATUS.error; shared rst_n recovery",
    "[ch_dev][dma][assembly][dual]", [&]() {
        auto &io = dev.instance().io();
        core_harness_init(sim, io);
        direct_write(sim, io, kSrcWin + 0, 0x12345678u);

        // 目标未路由 ⇒ core_down 对 down 回 DecErr ⇒ DMA 按错误收尾
        core_wr(sim, io, kBase + 0x08, kSrcWin, 0xF, 1);
        core_wr(sim, io, kBase + 0x0C, kUnrouted, 0xF, 2);
        core_wr(sim, io, kBase + 0x10, 4, 0xF, 3);
        core_wr(sim, io, kBase + 0x00, 1, 0xF, 4);
        for (int i = 0; i < 300; ++i) sim.tick();
        sim.eval_combinational();
        REQUIRE(core_rd_ok(sim, io, kBase + 0x04, 5) == (kStError | kStIrq));

        // 共享 rst_n 中途复位 → 新搬运正常完成（无死锁）
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        sim.eval_combinational();
        core_wr(sim, io, kBase + 0x08, kSrcWin, 0xF, 6);
        core_wr(sim, io, kBase + 0x0C, kDstWin, 0xF, 7);
        core_wr(sim, io, kBase + 0x10, 4, 0xF, 8);
        core_wr(sim, io, kBase + 0x00, 1, 0xF, 9);
        for (int i = 0; i < 400; ++i) sim.tick();
        sim.eval_combinational();
        REQUIRE(core_rd_ok(sim, io, kBase + 0x04, 10) == (kStDone | kStIrq));
    });

// ── V7 装配级 · 直连拓扑（down 逐字段 <<= 直连 RAM 从端 · up 直连 master 接口）──
using DirectRam =
    ch::ch_dev::ChMemMappedRamSlave<kAW, kIDW, kDW, kSW, 1024, kSrcWin, 0x1000>;

class DmaDirectTopo : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::interconnect::canonical::MemMappedMasterPorts<kAW, kIDW, kDW, kSW> up{"up_"};
         ch_in<ch_bool> direct_we{"direct_we"};
         ch_in<ch_uint<kAW>> direct_addr{"direct_addr"};
         ch_in<ch_uint<kDW>> direct_data{"direct_data"};
         ch_out<ch_bool> wr_obs_valid{"wr_obs_valid"};
         ch_out<ch_uint<kAW>> wr_obs_addr{"wr_obs_addr"};
         ch_out<ch_uint<kDW>> wr_obs_data{"wr_obs_data"};
         ch_out<ch_bool> irq{"irq"};)

    DmaDirectTopo(ch::Component *parent = nullptr,
                  const std::string &name = "dma_direct_topo")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using MSig = ch::interconnect::canonical::MemMappedMasterSignals<kAW, kIDW, kDW, kSW>;
        using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<kAW, kIDW, kDW, kSW>;

        ch::ch_module<Dma> dma{"dma"};
        ch::ch_module<DirectRam> ram{"ram"};
        dma.io().rst_n <<= io().rst_n;
        ram.io().rst_n <<= io().rst_n;
        ram.io().direct_we <<= io().direct_we;
        ram.io().direct_addr <<= io().direct_addr;
        ram.io().direct_data <<= io().direct_data;
        io().wr_obs_valid <<= ram.io().wr_obs_valid;
        io().wr_obs_addr <<= ram.io().wr_obs_addr;
        io().wr_obs_data <<= ram.io().wr_obs_data;
        io().irq <<= dma.io().irq;

        // up 直连（ports → ss → DMA.up · 不经 Core）
        MSig ms_up;
        mem_mapped_master_in(io().up, ms_up);
        SSig ss_up;
        ss_up.rd_req_addr = ms_up.rd_req_addr;
        ss_up.rd_req_opcode = ms_up.rd_req_opcode;
        ss_up.rd_req_size = ms_up.rd_req_size;
        ss_up.rd_req_len = ms_up.rd_req_len;
        ss_up.rd_req_burst = ms_up.rd_req_burst;
        ss_up.rd_req_id = ms_up.rd_req_id;
        ss_up.rd_req_valid = ms_up.rd_req_valid;
        ss_up.wr_addr_addr = ms_up.wr_addr_addr;
        ss_up.wr_addr_opcode = ms_up.wr_addr_opcode;
        ss_up.wr_addr_size = ms_up.wr_addr_size;
        ss_up.wr_addr_len = ms_up.wr_addr_len;
        ss_up.wr_addr_burst = ms_up.wr_addr_burst;
        ss_up.wr_addr_id = ms_up.wr_addr_id;
        ss_up.wr_addr_valid = ms_up.wr_addr_valid;
        ss_up.wr_beat_data = ms_up.wr_beat_data;
        ss_up.wr_beat_wstrb = ms_up.wr_beat_wstrb;
        ss_up.wr_beat_last = ms_up.wr_beat_last;
        ss_up.wr_beat_valid = ms_up.wr_beat_valid;
        ss_up.rd_beat_ready = ms_up.rd_beat_ready;
        ss_up.wr_resp_ready = ms_up.wr_resp_ready;
        ch::ch_dev::drive_up_from_ssig(ss_up, dma.io().up);
        ch::ch_dev::read_ssig_from_up(ss_up, dma.io().up);
        ms_up.rd_req_ready = ss_up.rd_req_ready;
        ms_up.rd_beat_data = ss_up.rd_beat_data;
        ms_up.rd_beat_resp = ss_up.rd_beat_resp;
        ms_up.rd_beat_corrupt = ss_up.rd_beat_corrupt;
        ms_up.rd_beat_id = ss_up.rd_beat_id;
        ms_up.rd_beat_last = ss_up.rd_beat_last;
        ms_up.rd_beat_valid = ss_up.rd_beat_valid;
        ms_up.wr_addr_ready = ss_up.wr_addr_ready;
        ms_up.wr_beat_ready = ss_up.wr_beat_ready;
        ms_up.wr_resp_resp = ss_up.wr_resp_resp;
        ms_up.wr_resp_corrupt = ss_up.wr_resp_corrupt;
        ms_up.wr_resp_id = ss_up.wr_resp_id;
        ms_up.wr_resp_valid = ss_up.wr_resp_valid;
        mem_mapped_master_out(io().up, ms_up);

        // down 直连 RAM 从端（逐字段 <<= · 不新增库 helper）
        ram.io().up.rd_req_addr <<= dma.io().down.rd_req_addr;
        ram.io().up.rd_req_opcode <<= dma.io().down.rd_req_opcode;
        ram.io().up.rd_req_size <<= dma.io().down.rd_req_size;
        ram.io().up.rd_req_len <<= dma.io().down.rd_req_len;
        ram.io().up.rd_req_burst <<= dma.io().down.rd_req_burst;
        ram.io().up.rd_req_id <<= dma.io().down.rd_req_id;
        ram.io().up.rd_req_valid <<= dma.io().down.rd_req_valid;
        ram.io().up.rd_beat_ready <<= dma.io().down.rd_beat_ready;
        dma.io().down.rd_req_ready <<= ram.io().up.rd_req_ready;
        dma.io().down.rd_beat_data <<= ram.io().up.rd_beat_data;
        dma.io().down.rd_beat_resp <<= ram.io().up.rd_beat_resp;
        dma.io().down.rd_beat_corrupt <<= ram.io().up.rd_beat_corrupt;
        dma.io().down.rd_beat_id <<= ram.io().up.rd_beat_id;
        dma.io().down.rd_beat_last <<= ram.io().up.rd_beat_last;
        dma.io().down.rd_beat_valid <<= ram.io().up.rd_beat_valid;
        ram.io().up.wr_addr_addr <<= dma.io().down.wr_addr_addr;
        ram.io().up.wr_addr_opcode <<= dma.io().down.wr_addr_opcode;
        ram.io().up.wr_addr_size <<= dma.io().down.wr_addr_size;
        ram.io().up.wr_addr_len <<= dma.io().down.wr_addr_len;
        ram.io().up.wr_addr_burst <<= dma.io().down.wr_addr_burst;
        ram.io().up.wr_addr_id <<= dma.io().down.wr_addr_id;
        ram.io().up.wr_addr_valid <<= dma.io().down.wr_addr_valid;
        dma.io().down.wr_addr_ready <<= ram.io().up.wr_addr_ready;
        ram.io().up.wr_beat_data <<= dma.io().down.wr_beat_data;
        ram.io().up.wr_beat_wstrb <<= dma.io().down.wr_beat_wstrb;
        ram.io().up.wr_beat_last <<= dma.io().down.wr_beat_last;
        ram.io().up.wr_beat_valid <<= dma.io().down.wr_beat_valid;
        dma.io().down.wr_beat_ready <<= ram.io().up.wr_beat_ready;
        ram.io().up.wr_resp_ready <<= dma.io().down.wr_resp_ready;
        dma.io().down.wr_resp_resp <<= ram.io().up.wr_resp_resp;
        dma.io().down.wr_resp_corrupt <<= ram.io().up.wr_resp_corrupt;
        dma.io().down.wr_resp_id <<= ram.io().up.wr_resp_id;
        dma.io().down.wr_resp_valid <<= ram.io().up.wr_resp_valid;
    }
};

DUAL_BACKEND_TEST_PAIR(
    DmaDirectTopo,
    "ch-dev dma assembly: direct topology down wired field-by-field to one RAM slave",
    "[ch_dev][dma][assembly][dual]", [&]() {
        auto &io = dev.instance().io();
        core_harness_init(sim, io);
        direct_write(sim, io, kSrcWin + 0, 0x0BADF00Du);
        direct_write(sim, io, kSrcWin + 4, 0x13579BDFu);

        ch_test_periph::bus_write_ok(sim, io, kBase + 0x08, kSrcWin + 0, 0xF, 1);
        ch_test_periph::bus_write_ok(sim, io, kBase + 0x0C, kSrcWin + 0x100, 0xF, 2);
        ch_test_periph::bus_write_ok(sim, io, kBase + 0x10, 8, 0xF, 3);
        ch_test_periph::bus_write_ok(sim, io, kBase + 0x00, 1, 0xF, 4);

        ObsVec obs;
        for (int i = 0; i < 300; ++i) {
            sim.eval_combinational();
            if (pv(sim, io.wr_obs_valid) == 1) {
                obs.emplace_back(pv(sim, io.wr_obs_addr), pv(sim, io.wr_obs_data));
            }
            sim.tick();
        }
        sim.eval_combinational();
        REQUIRE(obs.size() == 2);
        REQUIRE(obs[0].first == kSrcWin + 0x100);
        REQUIRE(obs[0].second == 0x0BADF00Dull);
        REQUIRE(obs[1].first == kSrcWin + 0x104);
        REQUIRE(obs[1].second == 0x13579BDFull);
        REQUIRE(ch_test_periph::bus_read_ok(sim, io, kBase + 0x04, 5) == (kStDone | kStIrq));

        // 窗口外 ⇒ SlaveErr（直连 up 不经 Core）
        ch_test_periph::bus_read_err(sim, io, kBase + kSize, 0x6, 0);
    });

TEST_CASE("ch-dev dma assembly: toVerilog + verilator lint (no WIDTHEXPAND/WIDTHTRUNC)",
          "[ch_dev][dma][assembly][emit]") {
    ch::ch_device<Dma> dev;
    const auto manifest = ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
    REQUIRE(!manifest.port_table.empty());
    for (const auto &pp : manifest.port_table) {
        INFO("top port: " << pp.name << " width=" << pp.width << " role=" << pp.role);
        REQUIRE(pp.width <= 64);
    }
    const std::string dir = "/tmp/opencode";
    std::filesystem::create_directories(dir);
    const std::string vpath = dir + "/ch_dev_dma_top.v";
    ch::toVerilog(vpath, dev.instance());
    REQUIRE(std::filesystem::exists(vpath));
    if (ch_test::tool_available("verilator")) {
        const auto r = ch_test::run_tool(
            "verilator --lint-only --top-module top " + vpath + " 2>&1");
        INFO(r.stdout_out);
        REQUIRE(r.exit_code == 0);
        REQUIRE(r.stdout_out.find("%Error") == std::string::npos);
        REQUIRE(r.stdout_out.find("WIDTHEXPAND") == std::string::npos);
        REQUIRE(r.stdout_out.find("WIDTHTRUNC") == std::string::npos);
    } else {
        WARN("verilator not in PATH — skip lint half");
    }
}

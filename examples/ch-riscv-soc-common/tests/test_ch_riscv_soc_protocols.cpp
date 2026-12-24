// examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp
//
// `ch-riscv-soc-common` 的组件级判据（change `ch-riscv-mini-soc-2026-12`）。
// 根 tests **不得** include examples（C3）⇒ 本文件住 examples 侧。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include "ch_soc_direct_path.h"
#include "ch_riscv_soc_core.h"
#include "ch_riscv_soc_axi4_lite_wrapper.h"
#include "ch_riscv_soc_apb_wrapper.h"
#include "../../tests/dual_backend_fixture.h"

#include <type_traits>

#include <cstdint>

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::interconnect::canonical::MemMappedMasterPorts;
using ch::interconnect::canonical::MemMappedSlavePorts;

namespace {

// 接缝 DUT：`up` = 从端侧（请求入 / 应答出）· `down` = 主端侧（请求出 / 应答入）。
using Seam = ch::ch_riscv_soc::ChSocDirectPath<32, 1, 32, 4>;

} // namespace

TEST_CASE("ChSocDirectPath 逐字段透传请求面", "[ch-riscv-soc][seam]") {
    ch::ch_device<Seam> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.up.rd_req_addr, 0x80001234u);
    sim.set_input_value(io.up.rd_req_opcode, 0u);
    sim.set_input_value(io.up.rd_req_size, 2u);
    sim.set_input_value(io.up.rd_req_len, 0u);
    sim.set_input_value(io.up.rd_req_burst, 1u);
    sim.set_input_value(io.up.rd_req_id, 0u);
    sim.set_input_value(io.up.rd_req_valid, 1u);
    sim.set_input_value(io.up.rd_beat_ready, 1u);
    sim.set_input_value(io.up.wr_addr_addr, 0x80005678u);
    sim.set_input_value(io.up.wr_addr_valid, 1u);
    sim.set_input_value(io.up.wr_beat_data, 0xA5A51234u);
    sim.set_input_value(io.up.wr_beat_wstrb, 0xFu);
    sim.set_input_value(io.up.wr_beat_last, 1u);
    sim.set_input_value(io.up.wr_beat_valid, 1u);
    sim.tick();

    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_addr)) == 0x80001234u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_size)) == 2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_valid)) == 1u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_addr_addr)) == 0x80005678u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_data)) == 0xA5A51234u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_wstrb)) == 0xFu);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_valid)) == 1u);
}

TEST_CASE("共享 SoC core 装配后三窗口可路由", "[ch-riscv-soc][core]") {
    using Seam = ch::ch_riscv_soc::ChSocDirectPath<32, 1, 32, 4>;
    using Core = ch::ch_riscv_soc::ChRiscvSocCore<Seam, Seam>;
    ch::ch_device<Core> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // s2 外部从端输入面全部拉确定空闲值
    auto s2_idle = [&]() {
        sim.set_input_value(io.s2.rd_req_ready, 0u);
        sim.set_input_value(io.s2.rd_beat_data, 0u);
        sim.set_input_value(io.s2.rd_beat_resp, 0u);
        sim.set_input_value(io.s2.rd_beat_corrupt, 0u);
        sim.set_input_value(io.s2.rd_beat_id, 0u);
        sim.set_input_value(io.s2.rd_beat_last, 0u);
        sim.set_input_value(io.s2.rd_beat_valid, 0u);
        sim.set_input_value(io.s2.wr_addr_ready, 0u);
        sim.set_input_value(io.s2.wr_beat_ready, 0u);
        sim.set_input_value(io.s2.wr_resp_resp, 0u);
        sim.set_input_value(io.s2.wr_resp_corrupt, 0u);
        sim.set_input_value(io.s2.wr_resp_id, 0u);
        sim.set_input_value(io.s2.wr_resp_valid, 0u);
    };
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    s2_idle();
    sim.tick();

    // 复位期经根 prog_* 装载 4 条手推指令（s0 片上 RAM 路径）
    auto load_word = [&](uint32_t addr, uint32_t word) {
        sim.set_input_value(io.prog_addr, addr);
        sim.set_input_value(io.prog_data, word);
        sim.set_input_value(io.prog_we, 1u);
        sim.tick();
    };
    load_word(0x8000'0000u, 0x0000'0013u);  // addi x0, x0, 0
    load_word(0x8000'0004u, 0x4000'0337u);  // lui  x6, 0x40000  (x6 = 0x40000000)
    load_word(0x8000'0008u, 0x0550'0293u);  // addi x5, x0, 0x55
    load_word(0x8000'000cu, 0x0053'2023u);  // sw   x5, 0(x6)     (命中 s2 窗口)
    load_word(0x8000'0010u, 0x0000'006fu);  // jal  x0, 0         (停机自环)
    sim.set_input_value(io.prog_we, 0u);

    // 释放复位并运行：s0 取指/访存成功 ⇒ 退休计数上升；sw 落入 s2 窗口
    sim.set_input_value(io.rst_n, 1u);
    bool saw_s2_write = false;
    for (int i = 0; i < 400; ++i) {
        sim.tick();
        if (static_cast<uint64_t>(sim.get_port_value(io.s2.wr_addr_valid)) != 0u &&
            static_cast<uint64_t>(sim.get_port_value(io.s2.wr_addr_addr)) ==
                0x4000'0000u) {
            saw_s2_write = true;
        }
    }
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_retire_count)) > 0u);
    REQUIRE(saw_s2_write);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_fetch_err)) == 0u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_data_err)) == 0u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_opcode_err)) == 0u);
}

namespace {

template <typename IoT> void idle_core_side(ch::Simulator &sim, IoT &io) {
    auto &c = io.core_side;
    sim.set_input_value(c.rd_req_addr, 0u);
    sim.set_input_value(c.rd_req_opcode, 0u);
    sim.set_input_value(c.rd_req_size, 2u);
    sim.set_input_value(c.rd_req_len, 0u);
    sim.set_input_value(c.rd_req_burst, 0u);
    sim.set_input_value(c.rd_req_id, 0u);
    sim.set_input_value(c.rd_req_valid, 0u);
    sim.set_input_value(c.rd_beat_ready, 1u);
    sim.set_input_value(c.wr_addr_addr, 0u);
    sim.set_input_value(c.wr_addr_opcode, 1u);
    sim.set_input_value(c.wr_addr_size, 2u);
    sim.set_input_value(c.wr_addr_len, 0u);
    sim.set_input_value(c.wr_addr_burst, 0u);
    sim.set_input_value(c.wr_addr_id, 0u);
    sim.set_input_value(c.wr_addr_valid, 0u);
    sim.set_input_value(c.wr_beat_data, 0u);
    sim.set_input_value(c.wr_beat_wstrb, 0u);
    sim.set_input_value(c.wr_beat_last, 1u);
    sim.set_input_value(c.wr_beat_valid, 0u);
    sim.set_input_value(c.wr_resp_ready, 1u);
}

template <typename IoT> void idle_axi_slave(ch::Simulator &sim, IoT &io) {
    auto &a = io.axi;
    sim.set_input_value(a.awready, 1u);
    sim.set_input_value(a.wready, 1u);
    sim.set_input_value(a.bresp, 0u);
    sim.set_input_value(a.bvalid, 0u);
    sim.set_input_value(a.arready, 1u);
    sim.set_input_value(a.rdata, 0u);
    sim.set_input_value(a.rresp, 0u);
    sim.set_input_value(a.rvalid, 0u);
}

template <typename IoT> void idle_apb_slave(ch::Simulator &sim, IoT &io) {
    auto &a = io.apb;
    sim.set_input_value(a.prdata, 0u);
    sim.set_input_value(a.pready, 0u);
    sim.set_input_value(a.pslverr, 0u);
}

} // namespace

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper,
                       "AXI4-Lite 薄 wrapper 单次写请求透传",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_axi_slave(sim, io);

    // canonical 侧发起一笔写（PutFull · size=2 · len=0 · INCR）
    sim.set_input_value(io.core_side.wr_addr_addr, 0x4000'0010u);
    sim.set_input_value(io.core_side.wr_addr_opcode, 1u);  // PutFull
    sim.set_input_value(io.core_side.wr_addr_size, 2u);
    sim.set_input_value(io.core_side.wr_addr_len, 0u);
    sim.set_input_value(io.core_side.wr_addr_burst, 0u);  // INCR
    sim.set_input_value(io.core_side.wr_addr_valid, 1u);
    sim.tick();

    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.awvalid)) == 1u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.awaddr)) == 0x4000'0010u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.awsize)) == 2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.awprot)) == 0u);
});

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper,
                       "AXI4-Lite 薄 wrapper 字节写保留 wstrb 与邻字节",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_axi_slave(sim, io);

    // 写 1 字节（wstrb = 0b0010 ⇒ 覆盖字节道 1）
    sim.set_input_value(io.core_side.wr_addr_addr, 0x4000'0004u);
    sim.set_input_value(io.core_side.wr_addr_opcode, 2u);  // PutPartial
    sim.set_input_value(io.core_side.wr_addr_size, 2u);
    sim.set_input_value(io.core_side.wr_addr_len, 0u);
    sim.set_input_value(io.core_side.wr_addr_burst, 0u);
    sim.set_input_value(io.core_side.wr_addr_valid, 1u);
    sim.set_input_value(io.core_side.wr_beat_data, 0x0000'1200u);
    sim.set_input_value(io.core_side.wr_beat_wstrb, 0x2u);
    sim.set_input_value(io.core_side.wr_beat_last, 1u);
    sim.set_input_value(io.core_side.wr_beat_valid, 1u);
    sim.tick();

    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.wstrb)) == 0x2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.wdata)) == 0x0000'1200u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.awaddr)) == 0x4000'0004u);
});

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocApbWrapper,
                       "APB 薄 wrapper 单次读经 SETUP/ACCESS 返回数据",
                       "[ch-riscv-soc][apb][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_apb_slave(sim, io);

    sim.set_input_value(io.core_side.rd_req_addr, 0x4000'0024u);
    sim.set_input_value(io.core_side.rd_req_opcode, 0u);  // Get
    sim.set_input_value(io.core_side.rd_req_size, 2u);
    sim.set_input_value(io.core_side.rd_req_len, 0u);
    sim.set_input_value(io.core_side.rd_req_burst, 0u);
    sim.set_input_value(io.core_side.rd_req_valid, 1u);

    bool saw_setup = false;
    bool saw_access = false;
    bool got_data = false;
    for (int i = 0; i < 40 && !got_data; ++i) {
        sim.tick();
        const uint64_t psel = static_cast<uint64_t>(sim.get_port_value(io.apb.psel));
        const uint64_t penable = static_cast<uint64_t>(sim.get_port_value(io.apb.penable));
        if (psel == 1u && penable == 0u) {
            saw_setup = true;
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.apb.paddr)) == 0x4000'0024u);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.apb.pwrite)) == 0u);
        }
        if (psel == 1u && penable == 1u) {
            saw_access = true;
            sim.set_input_value(io.apb.pready, 1u);
            sim.set_input_value(io.apb.prdata, 0xAABB'CCDDu);
            sim.set_input_value(io.apb.pslverr, 0u);
        }
        if (static_cast<uint64_t>(sim.get_port_value(io.core_side.rd_beat_valid)) == 1u) {
            got_data = true;
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.core_side.rd_beat_data)) ==
                    0xAABB'CCDDu);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.core_side.rd_beat_resp)) == 0u);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.core_side.rd_beat_last)) == 1u);
        }
    }
    REQUIRE(saw_setup);
    REQUIRE(saw_access);
    REQUIRE(got_data);
});

namespace {

/// 最小外部从端字节存贮模型（按 strobe 合并字节 · 供字节写读回判据使用）
struct ExternalByteMem {
    uint32_t value = 0;
    void write_word(uint32_t data, uint32_t strb) {
        for (int lane = 0; lane < 4; ++lane) {
            if ((strb >> lane) & 1u) {
                const uint32_t mask = 0xFFu << (8 * lane);
                value = (value & ~mask) | (data & mask);
            }
        }
    }
};

template <typename SimT, typename PortT>
uint64_t pv(SimT &sim, const PortT &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

} // namespace

// ── A2 规格补齐：单次读 + 字节/半字写读回 + 相邻字节保持（双后端）──────────

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper,
                       "AXI4-Lite 薄 wrapper 单次读与响应回传",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_axi_slave(sim, io);

    // canonical 侧发起一笔读（Get · size=2 · len=0）
    sim.set_input_value(io.core_side.rd_req_addr, 0x4000'0024u);
    sim.set_input_value(io.core_side.rd_req_opcode, 0u);
    sim.set_input_value(io.core_side.rd_req_size, 2u);
    sim.set_input_value(io.core_side.rd_req_len, 0u);
    sim.set_input_value(io.core_side.rd_req_burst, 0u);
    sim.set_input_value(io.core_side.rd_req_valid, 1u);
    sim.tick();

    REQUIRE(pv(sim, io.axi.arvalid) == 1u);
    REQUIRE(pv(sim, io.axi.araddr) == 0x4000'0024u);
    REQUIRE(pv(sim, io.axi.arsize) == 2u);

    // 外部从端返回 R 通道
    sim.set_input_value(io.core_side.rd_req_valid, 0u);
    sim.set_input_value(io.axi.rvalid, 1u);
    sim.set_input_value(io.axi.rdata, 0xAABB'CCDDu);
    sim.set_input_value(io.axi.rresp, 0u);
    sim.tick();

    REQUIRE(pv(sim, io.core_side.rd_beat_valid) == 1u);
    REQUIRE(pv(sim, io.core_side.rd_beat_data) == 0xAABB'CCDDu);
    REQUIRE(pv(sim, io.core_side.rd_beat_resp) == 0u);
});

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper,
                       "AXI4-Lite 薄 wrapper 字节/半字写读回保持邻字节",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_axi_slave(sim, io);

    ExternalByteMem mem;

    auto write_word = [&](uint32_t addr, uint32_t data, uint32_t wstrb) {
        sim.set_input_value(io.core_side.wr_addr_addr, addr);
        sim.set_input_value(io.core_side.wr_addr_opcode, (wstrb == 0xFu) ? 1u : 2u);
        sim.set_input_value(io.core_side.wr_addr_size, 2u);
        sim.set_input_value(io.core_side.wr_addr_len, 0u);
        sim.set_input_value(io.core_side.wr_addr_burst, 0u);
        sim.set_input_value(io.core_side.wr_addr_valid, 1u);
        sim.set_input_value(io.core_side.wr_beat_data, data);
        sim.set_input_value(io.core_side.wr_beat_wstrb, wstrb);
        sim.set_input_value(io.core_side.wr_beat_last, 1u);
        sim.set_input_value(io.core_side.wr_beat_valid, 1u);
        sim.tick();

        REQUIRE(pv(sim, io.axi.awvalid) == 1u);
        REQUIRE(pv(sim, io.axi.awaddr) == addr);
        REQUIRE(pv(sim, io.axi.wvalid) == 1u);
        REQUIRE(pv(sim, io.axi.wdata) == data);
        REQUIRE(pv(sim, io.axi.wstrb) == wstrb);
        mem.write_word(static_cast<uint32_t>(pv(sim, io.axi.wdata)),
                       static_cast<uint32_t>(pv(sim, io.axi.wstrb)));

        sim.set_input_value(io.core_side.wr_addr_valid, 0u);
        sim.set_input_value(io.core_side.wr_beat_valid, 0u);
        sim.set_input_value(io.axi.bvalid, 1u);
        sim.set_input_value(io.axi.bresp, 0u);
        sim.tick();
        REQUIRE(pv(sim, io.core_side.wr_resp_valid) == 1u);
        sim.set_input_value(io.axi.bvalid, 0u);
    };

    auto read_word = [&](uint32_t addr) -> uint32_t {
        sim.set_input_value(io.core_side.rd_req_addr, addr);
        sim.set_input_value(io.core_side.rd_req_opcode, 0u);
        sim.set_input_value(io.core_side.rd_req_size, 2u);
        sim.set_input_value(io.core_side.rd_req_len, 0u);
        sim.set_input_value(io.core_side.rd_req_burst, 0u);
        sim.set_input_value(io.core_side.rd_req_valid, 1u);
        sim.tick();
        REQUIRE(pv(sim, io.axi.arvalid) == 1u);
        REQUIRE(pv(sim, io.axi.araddr) == addr);

        sim.set_input_value(io.core_side.rd_req_valid, 0u);
        sim.set_input_value(io.axi.rvalid, 1u);
        sim.set_input_value(io.axi.rdata, mem.value);
        sim.set_input_value(io.axi.rresp, 0u);
        sim.tick();
        REQUIRE(pv(sim, io.core_side.rd_beat_valid) == 1u);
        const uint32_t got =
            static_cast<uint32_t>(pv(sim, io.core_side.rd_beat_data));
        sim.set_input_value(io.axi.rvalid, 0u);
        return got;
    };

    // 整字 0x11223344 → SB 0xAB @ lane1 ⇒ 0x1122AB44 → SH 0xCDEF @ lane2/3 ⇒ 0xCDEFAB44
    write_word(0x4000'0000u, 0x1122'3344u, 0xFu);
    REQUIRE(mem.value == 0x1122'3344u);
    write_word(0x4000'0000u, 0x0000'AB00u, 0x2u);
    REQUIRE(mem.value == 0x1122'AB44u);
    REQUIRE(read_word(0x4000'0000u) == 0x1122'AB44u);
    write_word(0x4000'0000u, 0xCDEF'0000u, 0xCu);
    REQUIRE(mem.value == 0xCDEF'AB44u);
    REQUIRE(read_word(0x4000'0000u) == 0xCDEF'AB44u);
});

DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocApbWrapper,
                       "APB 薄 wrapper 单次写与字节读回保持邻字节",
                       "[ch-riscv-soc][apb][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_apb_slave(sim, io);

    ExternalByteMem mem;

    auto apb_write = [&](uint32_t addr, uint32_t data, uint32_t strb) {
        sim.set_input_value(io.core_side.wr_addr_addr, addr);
        sim.set_input_value(io.core_side.wr_addr_opcode, 1u);
        sim.set_input_value(io.core_side.wr_addr_size, 2u);
        sim.set_input_value(io.core_side.wr_addr_len, 0u);
        sim.set_input_value(io.core_side.wr_addr_burst, 0u);
        sim.set_input_value(io.core_side.wr_addr_valid, 1u);
        sim.set_input_value(io.core_side.wr_beat_data, data);
        sim.set_input_value(io.core_side.wr_beat_wstrb, strb);
        sim.set_input_value(io.core_side.wr_beat_last, 1u);
        sim.set_input_value(io.core_side.wr_beat_valid, 1u);
        sim.set_input_value(io.apb.pready, 0u);

        bool saw_setup = false;
        bool saw_access = false;
        bool done = false;
        for (int i = 0; i < 40 && !done; ++i) {
            sim.tick();
            const uint64_t psel = pv(sim, io.apb.psel);
            const uint64_t penable = pv(sim, io.apb.penable);
            if (psel == 1u && penable == 0u) {
                saw_setup = true;
                REQUIRE(pv(sim, io.apb.pwrite) == 1u);
                REQUIRE(pv(sim, io.apb.paddr) == addr);
                REQUIRE(pv(sim, io.apb.pwdata) == data);
                REQUIRE(pv(sim, io.apb.pstrb) == strb);
                sim.set_input_value(io.core_side.wr_addr_valid, 0u);
                sim.set_input_value(io.core_side.wr_beat_valid, 0u);
            } else if (psel == 1u && penable == 1u) {
                saw_access = true;
                REQUIRE(pv(sim, io.apb.pwrite) == 1u);
                REQUIRE(pv(sim, io.apb.paddr) == addr);
                REQUIRE(pv(sim, io.apb.pwdata) == data);
                REQUIRE(pv(sim, io.apb.pstrb) == strb);
                mem.write_word(data, strb);
                sim.set_input_value(io.apb.pready, 1u);
            }
            if (pv(sim, io.core_side.wr_resp_valid) == 1u) {
                REQUIRE(pv(sim, io.core_side.wr_resp_resp) == 0u);
                done = true;
            }
        }
        REQUIRE(saw_setup);
        REQUIRE(saw_access);
        REQUIRE(done);
        sim.set_input_value(io.apb.pready, 0u);
        sim.tick();  // RET_WR → IDLE
    };

    auto apb_read = [&](uint32_t addr) -> uint32_t {
        sim.set_input_value(io.core_side.rd_req_addr, addr);
        sim.set_input_value(io.core_side.rd_req_opcode, 0u);
        sim.set_input_value(io.core_side.rd_req_size, 2u);
        sim.set_input_value(io.core_side.rd_req_len, 0u);
        sim.set_input_value(io.core_side.rd_req_burst, 0u);
        sim.set_input_value(io.core_side.rd_req_valid, 1u);
        sim.set_input_value(io.apb.pready, 0u);

        bool saw_access = false;
        bool done = false;
        uint32_t got = 0;
        for (int i = 0; i < 40 && !done; ++i) {
            sim.tick();
            const uint64_t psel = pv(sim, io.apb.psel);
            const uint64_t penable = pv(sim, io.apb.penable);
            if (psel == 1u && penable == 0u) {
                REQUIRE(pv(sim, io.apb.pwrite) == 0u);
                REQUIRE(pv(sim, io.apb.paddr) == addr);
                sim.set_input_value(io.core_side.rd_req_valid, 0u);
            } else if (psel == 1u && penable == 1u) {
                saw_access = true;
                REQUIRE(pv(sim, io.apb.pwrite) == 0u);
                REQUIRE(pv(sim, io.apb.paddr) == addr);
                sim.set_input_value(io.apb.pready, 1u);
                sim.set_input_value(io.apb.prdata, mem.value);
                sim.set_input_value(io.apb.pslverr, 0u);
            }
            if (pv(sim, io.core_side.rd_beat_valid) == 1u) {
                REQUIRE(pv(sim, io.core_side.rd_beat_resp) == 0u);
                got = static_cast<uint32_t>(pv(sim, io.core_side.rd_beat_data));
                done = true;
            }
        }
        REQUIRE(saw_access);
        REQUIRE(done);
        sim.set_input_value(io.apb.pready, 0u);
        sim.tick();  // RET_RD → IDLE
        return got;
    };

    // 整字 0x11223344 → SB 0xAB @ lane1 ⇒ 0x1122AB44 → SH 0xCDEF @ lane2/3 ⇒ 0xCDEFAB44
    apb_write(0x4000'0000u, 0x1122'3344u, 0xFu);
    REQUIRE(mem.value == 0x1122'3344u);
    apb_write(0x4000'0000u, 0x0000'AB00u, 0x2u);
    REQUIRE(mem.value == 0x1122'AB44u);
    REQUIRE(apb_read(0x4000'0000u) == 0x1122'AB44u);
    apb_write(0x4000'0000u, 0xCDEF'0000u, 0xCu);
    REQUIRE(mem.value == 0xCDEF'AB44u);
    REQUIRE(apb_read(0x4000'0000u) == 0xCDEF'AB44u);
});

// ── IDW=1 无 ID 路径 · tag 回绕判据（A2 规格括注补齐 · 2026-12-24 复核）──────────
//
// IDW=1 ⇒ 核侧 tag 计数器每两笔回绕（req id 图案 1→0→1）。AXI4-Lite 协议侧无 ID ⇒
// wrapper 应答面 `rd_beat_id` / `wr_resp_id` MUST 恒 0 且逐笔数据/响应各归其主
// —— 这正是桥侧「回填锁存 CPU tag（不取下游 id）」在回绕下无串扰的前提。
DUAL_BACKEND_TEST_PAIR(ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper,
                       "AXI4-Lite 薄 wrapper tag 回绕连发三读两写 id 恒 0 无串扰",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    idle_core_side(sim, io);
    idle_axi_slave(sim, io);

    // 三笔连发读：req id 走 mod-2 回绕图案 1 → 0 → 1，每笔 rdata 互异
    //（⚠️ 体内不得用花括号逗号初始化 —— 预处理按顶层逗号切 macro 实参）
    for (int t = 0; t < 3; ++t) {
        const uint32_t req_id = (t == 1) ? 0u : 1u;  // 1 → 0 → 1
        const uint32_t rdata_word = 0x1111'1111u * static_cast<uint32_t>(t + 1);
        sim.set_input_value(io.core_side.rd_req_addr, 0x4000'0040u + 4u * static_cast<uint32_t>(t));
        sim.set_input_value(io.core_side.rd_req_opcode, 0u);  // Get
        sim.set_input_value(io.core_side.rd_req_size, 2u);
        sim.set_input_value(io.core_side.rd_req_len, 0u);
        sim.set_input_value(io.core_side.rd_req_burst, 0u);
        sim.set_input_value(io.core_side.rd_req_id, req_id);
        sim.set_input_value(io.core_side.rd_req_valid, 1u);
        sim.tick();
        sim.set_input_value(io.core_side.rd_req_valid, 0u);

        sim.set_input_value(io.axi.rvalid, 1u);
        sim.set_input_value(io.axi.rdata, rdata_word);
        sim.tick();
        REQUIRE(pv(sim, io.core_side.rd_beat_valid) == 1u);
        // 应答 id 恒 0（协议侧无 ID ⇒ 不得透传 req id 或任何计数器值）
        REQUIRE(pv(sim, io.core_side.rd_beat_id) == 0u);
        // 数据逐笔各归其主（回绕图案下第 3 笔与第 1 笔 req id 同值仍无串扰）
        REQUIRE(pv(sim, io.core_side.rd_beat_data) == rdata_word);
        REQUIRE(pv(sim, io.core_side.rd_beat_resp) == 0u);
        REQUIRE(pv(sim, io.core_side.rd_beat_last) == 1u);
        sim.set_input_value(io.axi.rvalid, 0u);
        sim.tick();
    }

    // 两笔连发写：req id 回绕 1 → 0，B 响应 id 恒 0
    for (int t = 0; t < 2; ++t) {
        const uint32_t wreq_id = (t == 0) ? 1u : 0u;  // 1 → 0
        sim.set_input_value(io.core_side.wr_addr_addr, 0x4000'0080u + 4u * static_cast<uint32_t>(t));
        sim.set_input_value(io.core_side.wr_addr_opcode, 1u);  // PutFull
        sim.set_input_value(io.core_side.wr_addr_size, 2u);
        sim.set_input_value(io.core_side.wr_addr_len, 0u);
        sim.set_input_value(io.core_side.wr_addr_burst, 0u);
        sim.set_input_value(io.core_side.wr_addr_id, wreq_id);
        sim.set_input_value(io.core_side.wr_addr_valid, 1u);
        sim.set_input_value(io.core_side.wr_beat_data, 0xDEAD'0000u + static_cast<uint32_t>(t));
        sim.set_input_value(io.core_side.wr_beat_wstrb, 0xFu);
        sim.set_input_value(io.core_side.wr_beat_last, 1u);
        sim.set_input_value(io.core_side.wr_beat_valid, 1u);
        sim.tick();
        sim.set_input_value(io.core_side.wr_addr_valid, 0u);
        sim.set_input_value(io.core_side.wr_beat_valid, 0u);

        sim.set_input_value(io.axi.bvalid, 1u);
        sim.tick();
        REQUIRE(pv(sim, io.core_side.wr_resp_valid) == 1u);
        REQUIRE(pv(sim, io.core_side.wr_resp_id) == 0u);
        REQUIRE(pv(sim, io.core_side.wr_resp_resp) == 0u);
        sim.set_input_value(io.axi.bvalid, 0u);
        sim.tick();
    }
});

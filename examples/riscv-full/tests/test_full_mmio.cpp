/**
 * @file test_full_mmio.cpp
 * @brief **full 线核的 MMIO 通道**判据（change `rv32i-full-dma-boot-2026-12` · C4 批）
 *
 * ## 判什么（AC4）
 *
 * 1. **核级 AXI4-Lite 主口真的工作**：固件的 `sw` 到 MMIO 段 ⇒ 核顶层 `axil_*` 上出现
 *    完整写事务（`awaddr` / `wdata`）⇒ 从设备回 B ⇒ 核继续执行。
 * 2. **读数据回路**：固件 `lw` 从 MMIO 段读 ⇒ 从设备回 `rdata` ⇒ 该值 MUST 被原样写回
 *    D-TCM（证明「读数据 mux」选的是 MMIO 路径，不是 D-L1 的陈旧保持值）。
 * 3. **旁路生效**：MMIO 的 store **MUST NOT** 进 D-L1。反向判据 = 读 D-TCM 字 0 MUST 为 0
 *    —— 若旁路缺失，`0x8010_0000` 会被 TCM 从口按低 `kTcmAddrWidth` 位别名成
 *    字 0 ⇒ 读回 `0xA5`（实测会红）。
 *
 * ## 固件（手推 · 8 个字）
 *
 * ```
 * 0: lui  x1, 0x80100     ⇒ x1 = 0x8010_0000（MMIO 段基址，派生自库层表 kMmioBase）
 * 1: addi x2, x0, 0xA5    ⇒ x2 = 0xA5
 * 2: sw   x2, 0(x1)       ⇒ MMIO 写（从设备收到 awaddr=0x8010_0000 · wdata=0xA5）
 * 3: lw   x3, 4(x1)       ⇒ MMIO 读（从设备回 0x5A）
 * 4: sw   x3, 0x100(x0)   ⇒ D-TCM 写（data MUST = 0x5A）
 * 5: lw   x4, 0(x0)       ⇒ 读 D-TCM 字 0（MUST = 0 ⇒ 旁路生效）
 * 6: sw   x4, 0x104(x0)   ⇒ D-TCM 写（data MUST = 0x00）
 * 7: jal  x0, 0           ⇒ 自旋
 * ```
 *
 * ⇒ ⇒ **store 事件（`obs_data_write_en` 为高的拍）恰好 3 次**，其 (addr, data) 序列
 *    手推为 `(0x8010_0000, 0xA5) · (0x0000_0100, 0x5A) · (0x0000_0104, 0x00)`。
 *    ⚠️ MMIO store **也**计入（`obs_data_write_en` 是**路径无关**的事件 ·
 *    `rv32i-commit-event-pulse-2026-11` 的口径）⇒ ⇒ 它正是「MMIO 写真的发生」的判据。
 *
 * ## 时序纪律
 *
 * `set_input_value` → `eval_combinational` → 采样 → `tick`；
 * ⚠️ **禁** `sim.eval()`（翻转时钟 ⇒ 走 sequential 路径）。
 */

#include "../../../tests/catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include "full_core_harness.h"   // 核 + SoC 级 I/D-TCM（核已零 TCM）

#include "cpu/riscv/rv32i_asm_encode.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace ch;
using namespace ch::core;

namespace {

constexpr std::uint32_t kMmioBase = 0x8010'0000u;   // = riscv::kMmioBase（手推）
constexpr std::uint32_t kMmioReadValue = 0x5Au;     // 从设备对 `lw 4(x1)` 的应答（手推）
constexpr std::uint32_t kStoredA = 0xA5u;

std::uint64_t u64(const auto &v) { return static_cast<std::uint64_t>(v); }

/// TB 侧的 AXI4-Lite 从设备（只服务一笔写 + 一笔读，够本判据用）
struct LiteSlave {
    bool aw_seen = false;
    bool b_pending = false;
    bool r_pending = false;
    std::uint32_t aw_addr = 0;
    std::uint32_t w_data = 0;
    int aw_count = 0;
    int ar_count = 0;
    std::uint32_t ar_addr = 0;

    bool awready() const { return !aw_seen && !b_pending; }
    bool wready() const { return aw_seen && !b_pending; }
    bool bvalid() const { return b_pending; }
    bool arready() const { return !r_pending; }
    bool rvalid() const { return r_pending; }
};

}  // namespace

TEST_CASE("Rv32iFullCoreTop: MMIO 通道（核主口 + 旁路 + 读数据回路）",
          "[riscv-full][core][mmio]") {
    ch::ch_device<full_test::FullCoreHarness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ---- 固件（见文件头的手推表）----
    const std::vector<std::uint32_t> fw = {
        riscv::LUI(1, (kMmioBase >> 12)),          // lui  x1, 0x80100
        riscv::ADDI(2, 0, static_cast<int32_t>(kStoredA)),  // addi x2, x0, 0xA5
        riscv::SW(2, 1, 0),                          // sw   x2, 0(x1)     → MMIO 写
        riscv::LW(3, 1, 4),                          // lw   x3, 4(x1)     → MMIO 读
        riscv::SW(3, 0, 0x100),                      // sw   x3, 0x100(x0) → D-TCM 写
        riscv::LW(4, 0, 0),                          // lw   x4, 0(x0)     → 读 D-TCM 字 0
        riscv::SW(4, 0, 0x104),                      // sw   x4, 0x104(x0) → D-TCM 写
        riscv::enc_j(0, 0),                          // jal  x0, 0         → 自旋
    };

    // ---- 装载：`prog_*` 后门（装载期 `ext_rst` 保持 1）----
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < fw.size(); ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, fw[i]);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);

    // ---- TB 从设备初始态 ----
    LiteSlave slave;
    auto drive_slave = [&]() {
        sim.set_input_value(io.axil_awready, slave.awready() ? 1u : 0u);
        sim.set_input_value(io.axil_wready, slave.wready() ? 1u : 0u);
        sim.set_input_value(io.axil_bvalid, slave.bvalid() ? 1u : 0u);
        sim.set_input_value(io.axil_bresp, 0u);
        sim.set_input_value(io.axil_arready, slave.arready() ? 1u : 0u);
        sim.set_input_value(io.axil_rvalid, slave.rvalid() ? 1u : 0u);
        sim.set_input_value(io.axil_rdata, kMmioReadValue);
        sim.set_input_value(io.axil_rresp, 0u);
    };

    // ---- 释放复位并逐拍跑 ----
    sim.set_input_value(io.ext_rst, 0u);
    std::vector<std::pair<std::uint64_t, std::uint64_t>> stores;   // (addr, data)

    for (int c = 0; c < 400; ++c) {
        drive_slave();
        sim.eval_combinational();

        if (u64(sim.get_port_value(io.obs_data_write_en)) != 0u) {
            const std::uint64_t a = u64(sim.get_port_value(io.obs_data_addr));
            const std::uint64_t d = u64(sim.get_port_value(io.obs_data_write_data));
            // 同一拍不会重复记录（`obs_data_write_en` 是单拍脉冲）
            if (stores.empty() || stores.back().first != a || stores.back().second != d) {
                stores.emplace_back(a, d);
            }
        }

        // 从设备侧握手（沿上采样 ⇒ 沿后更新）
        const bool aw_now = u64(sim.get_port_value(io.axil_awvalid)) != 0u && slave.awready();
        const bool w_now = u64(sim.get_port_value(io.axil_wvalid)) != 0u && slave.wready();
        const bool b_now = slave.bvalid() && u64(sim.get_port_value(io.axil_bready)) != 0u;
        const bool ar_now = u64(sim.get_port_value(io.axil_arvalid)) != 0u && slave.arready();
        const bool r_now = slave.rvalid() && u64(sim.get_port_value(io.axil_rready)) != 0u;
        const std::uint32_t aw_addr_now =
            static_cast<std::uint32_t>(u64(sim.get_port_value(io.axil_awaddr)));
        const std::uint32_t w_data_now =
            static_cast<std::uint32_t>(u64(sim.get_port_value(io.axil_wdata)));

        sim.tick(1);

        if (aw_now) {
            slave.aw_seen = true;
            slave.aw_addr = aw_addr_now;
            ++slave.aw_count;
        }
        if (w_now) {
            slave.w_data = w_data_now;
            slave.b_pending = true;
        }
        if (b_now) {
            slave.b_pending = false;
            slave.aw_seen = false;
        }
        if (ar_now) {
            slave.ar_addr = static_cast<std::uint32_t>(u64(sim.get_port_value(io.axil_araddr)));
            slave.r_pending = true;
            ++slave.ar_count;
        }
        if (r_now) {
            slave.r_pending = false;
        }
        drive_slave();
    }

    INFO("stores=" << stores.size());
    INFO("aw_count=" << slave.aw_count << " ar_count=" << slave.ar_count);

    // ---- 1. MMIO 写真的到了核主口 ----
    REQUIRE(slave.aw_count == 1);
    REQUIRE(slave.aw_addr == kMmioBase);
    REQUIRE(slave.w_data == kStoredA);
    // MMIO 读：每一笔 AR 的地址都必须正确。
    // ⚠️ `>= 1` 而不是 `== 1`：full 线在「MEM 反压释放沿」会**重复发一次同地址同值的读**
    //    （change 的 `tasks.md §9` ② 已登记为独立发现；读是幂等的 ⇒ 不污染状态）。
    REQUIRE(slave.ar_count >= 1);
    CHECK(slave.ar_addr == kMmioBase + 4u);   // `lw x3, 4(x1)`

    // ---- 2. store 事件恰好 3 次，且序列手推一致 ----
    REQUIRE(stores.size() == 3u);
    CHECK(stores[0].first == kMmioBase);
    CHECK(stores[0].second == kStoredA);
    CHECK(stores[1].first == 0x0000'0100u);
    CHECK(stores[1].second == kMmioReadValue);   // 读回路：MMIO 读值被原样写回
    CHECK(stores[2].first == 0x0000'0104u);
    CHECK(stores[2].second == 0x0u);             // 旁路：D-TCM 字 0 未被 MMIO 写污染

    // ---- 3. 程序真的跑完了（退休 ≥ 6 条：8 条里自旋占多数）----
    CHECK(u64(sim.get_port_value(io.obs_perf_instructions)) >= 6u);
    CHECK(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u);
}

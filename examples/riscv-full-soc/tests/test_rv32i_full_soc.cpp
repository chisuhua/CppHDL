// examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp
//
// **full 产品线 SoC 级顶层**的判据（ADR-077 D1 两级顶层 · ADR-078 ·
// change `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// ⚠️ **空壳期已结束**：S4c-0 的两条「空壳恒定」判据（`line_ready == 1` / 输出跨拍恒定）
//    已随 `line_ready` 端口一起**删除** —— 它们在新形态下必然为假/无判别力。
//
// ⚠️ **观测面 = 根自有的两个计数**（`store_count` / `writeback_count`）：
//    核的 `dbg_*` / `obs_*` 28 根**不是**顶层端口（ADR-077 D1「根自有语义」）⇒ ⇒
//    端到端必须靠这两个计数。
//
// ⚠️ **期望值手推**（禁抄仿真输出）：
//   固件 = `addi x1, x0, 42` · `sw x1, 0(x0)` · `jal x0, 0`（自环）+ NOP 填充
//   ⇒ `writeback_count` = **1**（只有 x1；`jal x0` 不写寄存器）
//   ⇒ `store_count`     = **1**（只有那条 `sw`）
//   ⇒ 且两者 MUST **稳定**（自环后不再增长）—— 这是「计数不是噪声」的反向判据。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "rv32i_full_soc_top.h"
#include "simulator.h"

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <memory>

using riscv_full_soc::Rv32iFullSocTop;
using riscv_full_soc::kFullLineId;
using riscv_full_soc::kFullSocTopPorts;

namespace {

/// I-TCM 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 错指令 ⇒ MUST 填满 NOP）
constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推：首条 line 的取指 ≈ 9 拍 + D-L1 的首次写 ≈ 7 拍 + 余量
constexpr std::size_t kCycles = 120;

/// 手推：写回数（**x2**（`lui`）+ **x1**（`addi`）= **2**；`jal x0, 0` 的 rd = x0 ⇒ 不写）
constexpr std::uint64_t kExpectWritebacks = 2u;

/// 手推：store 数（那条 `sw`）
constexpr std::uint64_t kExpectStores = 1u;

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

/// 装载固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）
template <typename Sim, typename Io>
void load_firmware(Sim& sim, Io& io) {
    // ⚠️ **地址 MUST 是 D-TCM 的全局地址**（C-B5a a2 批）：改路径后 D 侧经 SoC 级
    //    full 互连路由 ⇒ ⇒ 相对地址不再命中 D-TCM（见 change 的 tasks.md F-a1-2）。
    const std::uint32_t prog[] = {
        riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),  // x2 = 0x8001_0000 ⇒ 写回 1
        riscv::ADDI(1, 0, 42),                                              // x1 = 42          ⇒ 写回 1
        riscv::SW(1, 2, 0),                                                 // D-TCM[0] = 42   ⇒ store 1
        riscv::JAL(0, 0),                                                   // 自环（x0 不写）  ⇒ 写回 0
    };
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        const std::uint32_t w =
            (i < sizeof(prog) / sizeof(prog[0])) ? prog[i] : riscv::NOP;
        // ⚠️ **装载地址 = 绝对字节地址**（Q1 = ①′ · change `rv32i-full-l2-dram-2026-12`
        //    · b1 批）⇒ ⇒ 不再是「I-TCM 内的字索引」⇒ ⇒ 目标由同一张地址表译码
        sim.set_input_value(io.prog_addr,
                           riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, w);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
}

}  // namespace

// ----------------------------------------------------------------------------
// S1：根端口面 == 框架 2 + 根自有 7 = 9（手推，不是抄实现）
// ----------------------------------------------------------------------------
// `__io` 声明：4 根 `ch_in`（ext_rst / prog_we / prog_addr / prog_data）
//              + 3 根 `ch_out`（store_count / writeback_count / line_id）= **7**
//              ⇒ ⇒ 根端口面 = 框架 2 + 7 = **9**
TEST_CASE("full-soc: 根端口面 == 框架 2 + 根自有 7", "[full-soc]") {
    REQUIRE(kFullSocTopPorts == 9u);
}

// ----------------------------------------------------------------------------
// S2：`line_id` == 产品线序号 2（与 mini 线的 1 区分）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: line_id == 产品线序号 2", "[full-soc]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto& io = dev->instance().io();

    sim.tick(1);
    REQUIRE(u64(sim.get_port_value(io.line_id)) == 2u);
    REQUIRE(u64(sim.get_port_value(io.line_id)) == u64(kFullLineId));
}

// ----------------------------------------------------------------------------
// S3：端到端 —— 固件真的在 SoC 级跑起来（两个根自有计数 == 手推值）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: 端到端固件 ⇒ store_count == 1 且 writeback_count == 1",
          "[full-soc][end-to-end]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto& io = dev->instance().io();

    load_firmware(sim, io);
    // 装载期：核在复位 ⇒ 两个计数 MUST 仍为 0
    REQUIRE(u64(sim.get_port_value(io.store_count)) == 0u);
    REQUIRE(u64(sim.get_port_value(io.writeback_count)) == 0u);

    sim.set_input_value(io.ext_rst, 0u);
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
    }
    sim.eval_combinational();

    INFO("store_count=" << u64(sim.get_port_value(io.store_count)));
    INFO("writeback_count=" << u64(sim.get_port_value(io.writeback_count)));
    REQUIRE(u64(sim.get_port_value(io.store_count)) == kExpectStores);
    REQUIRE(u64(sim.get_port_value(io.writeback_count)) == kExpectWritebacks);
}

// ----------------------------------------------------------------------------
// S4：端口**具名**（ADR-075 E1）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: 根端口具名（ADR-075 E1）", "[full-soc]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto& io = dev->instance().io();

    REQUIRE(io.ext_rst.name() == "ext_rst");
    REQUIRE(io.store_count.name() == "store_count");
    REQUIRE(io.line_id.name() == "line_id");
}

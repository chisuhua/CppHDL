/**
 * @file test_rv32i_full_core.cpp
 * @brief **full 线核顶层**的端到端 smoke（change `rv32i-full-soc-assembly-2026-12` · C2 批）
 *
 * ## 定位
 *
 * `examples/riscv-full/src/rv32i_full_core_top.h`（full 线核 IP 顶层）在 C2 批落地
 * ⇒ ⇒ 它 MUST 同批有**消费者**（ZERO-DEBT「no orphan」）⇒ ⇒ 本文件是那条消费者的
 * **最小端到端判据**：装载固件 ⇒ 释放复位 ⇒ 让核跑 ⇒ 断言**取指链路真的通**。
 *
 * ## 它覆盖的链路（full 线与 mini 线的**唯一结构性差异**）
 *
 * ```
 * 流水线(FullIfStage) → I-L1 → 核内共口 mux(m0) → 核内 AXI4 从口(I) → I-TCM
 * ```
 *
 * ⚠️ **本文件只驱动核顶层的 `ext_rst`**：核内共口 mux 与 I 侧从口的低有效 `rst_n`
 *    由核顶层**自己**用 `!ext_rst` 驱动（同一表达式 ⇒ 同窗口复位 · ADR-084 §2.2）
 *    ⇒ ⇒ 本文件**不**直接实例化那两个组件（故亦无它们的 `rst_n` 可驱动）。
 *
 * ⚠️ mini 线是「流水线 → TCM 直连」⇒ ⇒ 本文件断言的每一项在 mini 线**不适用**
 * ⇒ ⇒ **判别力来源 = 「I-L1 + mux + AXI 从口」这条链任一环坏掉 ⇒ 取不到 NOP**。
 *
 * ## 期望值**手推**（禁抄仿真输出）
 *
 * · 固件 = **64 个 NOP**（`riscv::NOP` = `0x0000_0013` = `addi x0, x0, 0`）
 *   ⇒ 写进 I-TCM 的**字** 0..63 ⇒ 字节地址 `0x8000_0000` 起。
 * · PC 初值 = `0x8000_0000`（`FullIfStage` 的 `pc_reg` 复位值 · 与 mini 同）
 *   ⇒ 取指地址 = `0x8000_0000 + 4k`（`k < 64` ⇒ 全在已装载区）。
 * · I-L1 的 AR = **line 基址**（`addr & ~0xF`）+ 4 beat（`ar_len = 3`）
 *   ⇒ 从口逐 beat 读 TCM 字 0/1/2/3 ⇒ ⇒ **ID 级看到的必然是 NOP**。
 * · 一次 line miss 的取指延迟 ≈ 1（AR）+ 4（beat）+ 2（fill / data 相位）≈ 7 拍
 *   ⇒ 40 拍内至少 2 次 line miss ⇒ 仍有 **≥ 8** 拍 ID 级有效、**≥ 8** 条指令退休
 *     （实测参考：40 拍退休 28 条 ⇒ 下界取 8 留足余量）。
 * ⇒ ⇒ **承重断言 = 「每个 `dbg_id_valid = 1` 的拍，`dbg_id_instr` MUST == NOP」**：
 *   取指链任一环坏掉 ⇒ 拿到的是 **0x0000_0000**（TCM 初值）⇒ ⇒ 断言红。
 *
 * ## 时序纪律
 *
 * `set_input_value` → `eval_combinational`（**算本拍组合**）→ 采样 → `tick`。
 * ⚠️ **禁** `sim.eval()`（它会翻转时钟 ⇒ 走 `eval_sequential` ⇒ 组合不求值）。
 */

#include "../../../tests/catch_amalgamated.hpp"

#include "ch.hpp"
#include "simulator.h"
#include "full_core_harness.h"   // 核 + SoC 级 I/D-TCM（核已零 TCM · C-B5a a1 批）

#include "cpu/riscv/rv32i_asm_encode.h"

#include <cstddef>
#include <cstdint>

using namespace ch;
using namespace ch::core;

namespace {

/// **I-TCM 装载字数**（G1 纪律：I-TCM 初值 0 ⇒ 未知/错指令 ⇒ MUST 填满 NOP）
constexpr std::size_t kFillWords = 64;

/// **观测窗口**（拍）—— 见文件头的手推（40 拍 ≥ 2 次 line miss + 稳态流）
constexpr std::size_t kCycles = 40;

/// PC 初值（`FullIfStage` 的 `pc_reg` 复位值 · 与 mini 线同）
constexpr std::uint64_t kPcBase = 0x80000000ull;

/// 装载区上界（**字**）—— 取指地址 / ID 级 PC MUST 落在 [kPcBase, kPcLimit)
constexpr std::uint64_t kPcLimit = kPcBase + 4ull * kFillWords;

/// ID 级有效的**下界拍数**（手推：40 − 2 次 line miss × ~7 拍 − 余量）
constexpr std::size_t kMinValidCycles = 8;

/// 退休指令数的**下界**（手推同上；实测参考 28 ⇒ 下界取 8）
constexpr std::uint64_t kMinRetired = 8;

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

}  // namespace

// ----------------------------------------------------------------------------
// F-1：端到端取指 —— 装载 NOP ⇒ 释放复位 ⇒ 核真的取到 NOP 并退休指令
// ----------------------------------------------------------------------------
// 手推：
//   · 装载期（ext_rst=1）：I-L1 的 `req` 被复位屏蔽 ⇒ **不发 AR** ⇒ I-TCM 只被固件写
//     ⇒ 性能计数器 MUST 仍为 0（核在复位）
//   · 释放复位后：I-L1 对 `0x8000_0000` 发 4-beat AR ⇒ 从口读 TCM 字 0..3 ⇒ fill
//     ⇒ `ready` ⇒ `data`（= `ready` + 1）⇒ ID 级拿到 **NOP**
//   · 跨 line（`0x8000_0010` 起）⇒ 再发一次 AR ⇒ 仍取到 NOP（装载区全 NOP）
TEST_CASE("Rv32iFullCoreTop: 端到端取指（I-L1 + 共口 mux + AXI 从口 → I-TCM）",
          "[riscv-full][core][fetch][smoke]") {
    ch::ch_device<full_test::FullCoreHarness> dev;
    Simulator sim(dev.context());
    auto& io = dev.instance().io();

    // ---- 装载固件（64 个 NOP · 装载期 `ext_rst` 保持 1）----
    // 核的 8 根 AXI4-Lite 输入显式 tie 0（C4 批新增 ⇒ 本测试的固件不做 MMIO 访问）
    sim.set_input_value(io.axil_awready, 0u);
    sim.set_input_value(io.axil_wready, 0u);
    sim.set_input_value(io.axil_bresp, 0u);
    sim.set_input_value(io.axil_bvalid, 0u);
    sim.set_input_value(io.axil_arready, 0u);
    sim.set_input_value(io.axil_rdata, 0u);
    sim.set_input_value(io.axil_rresp, 0u);
    sim.set_input_value(io.axil_rvalid, 0u);
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, riscv::NOP);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);

    // ---- 装载期：核在复位 ⇒ 性能计数器 MUST 不被污染 ----
    REQUIRE(u64(sim.get_port_value(io.obs_perf_instructions)) == 0u);

    // ---- 释放复位并逐拍观测 ----
    sim.set_input_value(io.ext_rst, 0u);
    std::size_t valid_cycles = 0;
    bool all_nop = true;
    bool pc_in_range = true;
    bool fetch_in_range = true;

    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();

        const bool id_valid = u64(sim.get_port_value(io.dbg_id_valid)) != 0u;
        const std::uint64_t id_pc = u64(sim.get_port_value(io.dbg_id_pc));
        const std::uint64_t faddr = u64(sim.get_port_value(io.obs_instr_addr));

        if (faddr < kPcBase || faddr >= kPcLimit) fetch_in_range = false;
        if (id_valid) {
            ++valid_cycles;
            if (u64(sim.get_port_value(io.dbg_id_instr)) != riscv::NOP) all_nop = false;
            if (id_pc < kPcBase || id_pc >= kPcLimit) pc_in_range = false;
        }
        sim.tick(1);
    }

    INFO("valid_cycles=" << valid_cycles);
    INFO("retired=" << u64(sim.get_port_value(io.obs_perf_instructions)));

    // ---- 承重：取指链真的送来了装载的 NOP（不是 TCM 初值 0x0）----
    REQUIRE(valid_cycles >= kMinValidCycles);
    REQUIRE(all_nop);
    // ---- 地址面：取指与 ID 级 PC 都停在装载区内 ----
    REQUIRE(fetch_in_range);
    REQUIRE(pc_in_range);
    // ---- 退休面：真的执行了指令（不是「取到但进不了流水线」）----
    REQUIRE(u64(sim.get_port_value(io.obs_perf_instructions)) >= kMinRetired);
    // ---- 无非法指令（装载区全是 NOP ⇒ 若取指串了 line，理由位会非 0）----
    REQUIRE(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u);
}

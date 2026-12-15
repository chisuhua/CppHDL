// examples/riscv-full/tb_rv32i_full_core.cpp
//
// **riscv-full 产品线 · IP 级（核复合体）产品单元**（ADR-077 D1 · ADR-078）
//
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-core
//
// | 角色 | 载体 | 说明 |
// |---|---|---|
// | 设计定义 | `src/rv32i_full_core_top.h` | `Rv32iFullCoreTop` · **无 `main`** · 零 TCM |
// | 激励驱动 / 发射入口 | 本文件 | `main` · 验证模式 / 发射模式 |
// | 独立 Verilog TB | `tb_rv32i_full_core.sv` | 手写 · 两形态共用 |
//
// ## 模式
//
// · **默认**（无参）= **验证模式**：解释器路径（`FullCoreHarness` 最小 TCM 装配）跑 64 个 NOP
//   ⇒ **7** 条手推判据 ⇒ 打印 `RESULT: checks=7 fails=0`
// · **`--emit-rtl --out <dir>`** = **扁平** RTL 产物（发射器 = TB 自身 · 根 = `Rv32iFullCoreTop`）
// · **`--emit-rtl --hierarchical --out <dir>`** = **层次化**产物
//   ⇒ ⇒ 两形态的顶层端口表同源（同一个 `make_flat_module_view`）⇒ **同一份独立 TB** 可吃两形态
//
// ## 期望值出处
//
// `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-core` ⇒ ⇒ **手推**
// （RV32I ISA 语义 + PC 复位值 `0x8000_0000` + I-L1 16 B line = 4 beat）。
// ⚠️ 「两后端一致」不是正确性证据（根 `AGENTS.md` ANTI-PATTERNS）⇒ 两侧期望值各自手推。
//
// ## 时序纪律
//
// `set_input_value` → `eval_combinational`（算本拍组合）→ 采样 → `tick`。
// ⚠️ 禁 `sim.eval()`（它会翻转时钟 ⇒ 走 `eval_sequential` ⇒ 组合不求值）。

#include "ch.hpp"
#include "device.h"
#include "simulator.h"
#include "rv32i_full_core_top.h"
#include "full_core_harness.h"   // test-only 最小 TCM 装配（核零 TCM）
#include "rtl_emit/cli.h"

#include "cpu/riscv/rv32i_asm_encode.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;

namespace {

/// 判据计数器（协议：失败进 stderr · 结论行进 stdout · 与仓内 `RESULT:` 协议一致）
class Checker {
public:
    void check(bool ok, const char *what) {
        ++checks_;
        if (!ok) {
            ++fails_;
            std::cerr << "CHECK FAIL: " << what << "\n";
        }
    }
    std::size_t checks() const { return checks_; }
    std::size_t fails() const { return fails_; }

private:
    std::size_t checks_ = 0;
    std::size_t fails_ = 0;
};

constexpr std::size_t kFillWords = 64;
constexpr std::size_t kCycles = 40;
constexpr std::uint64_t kPcBase = 0x80000000ull;
constexpr std::uint64_t kPcLimit = kPcBase + 4ull * kFillWords;
constexpr std::size_t kMinValidCycles = 8;
constexpr std::uint64_t kMinRetired = 8;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

int run_verification() {
    ch::ch_device<full_test::FullCoreHarness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ---- 显式驱动全部核级输入（未驱动输入读未定义值）----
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

    Checker ck;

    // C1：装载期核在复位 ⇒ 性能计数器保持 0
    ck.check(u64(sim.get_port_value(io.obs_perf_instructions)) == 0u,
             "C1 装载期退休计数 == 0（复位屏蔽）");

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

    // C2：ID 级有效拍数达到下界（取指链通）
    ck.check(valid_cycles >= kMinValidCycles, "C2 ID 级有效拍数 >= 8");
    // C3：每个有效拍的指令 == NOP（取指链送来的不是 TCM 初值 0）
    ck.check(all_nop, "C3 每个有效拍 dbg_id_instr == NOP");
    // C4：取指地址始终落在装载区
    ck.check(fetch_in_range, "C4 obs_instr_addr 落在装载区");
    // C5：ID 级 PC 始终落在装载区
    ck.check(pc_in_range, "C5 dbg_id_pc 落在装载区");
    // C6：退休计数达到下界
    ck.check(u64(sim.get_port_value(io.obs_perf_instructions)) >= kMinRetired,
             "C6 退休指令数 >= 8");
    // C7：无非法指令（串 line/未知 opcode ⇒ 非法理由非 0）
    ck.check(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u,
             "C7 dbg_illegal_reason == 0");

    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}

/// 发射模式的 design factory（发射器 = TB 自身 · 根 = `Rv32iFullCoreTop`）
std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<riscv_full::Rv32iFullCoreTop>(nullptr, "top");
}

}  // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    rest.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) {
        rest.emplace_back(argv[i]);
    }

    // ⚠️ `--hierarchical` 不剥离 ⇒ 透传给 run_emit_cli（库层 CLI 的既有选项）
    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl"}, &mode_flags);
    const bool want_emit =
        std::find(mode_flags.begin(), mode_flags.end(), "--emit-rtl") != mode_flags.end();

    if (want_emit) {
        // 发射模式 fail-closed：`--out` 缺失 / 取值形态非法 ⇒ exit 2
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, nullptr, &error)) {
            std::cerr << "FATAL: 发射模式（--emit-rtl）" << error
                      << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest, make_emit_design);
    }

    // 验证模式 fail-closed：收到任何未知参数 ⇒ exit 2
    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

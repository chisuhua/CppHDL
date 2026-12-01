// examples/riscv-full-soc/tb_riscv_full_soc.cpp
//
// **full 产品线的 SoC 级产品单元**（ADR-077 D1 两级顶层 · ADR-078 ·
// change `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// ⚠️ **本批仍不发 RTL**（full 线的 RTL 产物面是 C5 批）⇒ ⇒ 本文件**不是**发射入口
//   ⇒ ⇒ 它在 `.rddf/checks/examples-rtl-sim-exclusions.tsv` 的**落选登记**里
//   （理由 = 无 RTL 产物 · 归位条件 = C5 批接入 `--emit-rtl`）。
//
// ⚠️ **观测面 = 根自有的两个计数**（核的 28 根 `obs_*` / `dbg_*` **不是**顶层端口 ·
//   ADR-077 D1「根自有语义」）⇒ ⇒ 产品单元的三条判据全部落在这两个计数 + `line_id`。
//
// ⚠️ **期望值手推**（禁抄仿真输出）：
//   固件 = `addi x1, x0, 42` · `sw x1, 0(x0)` · `jal x0, 0`（自环）+ NOP 填充
//   ⇒ `writeback_count` = **1**（只有 x1）· `store_count` = **1**（只有那条 `sw`）

#include "ch.hpp"
#include "device.h"
#include "rv32i_full_soc_top.h"
#include "simulator.h"

#include "cpu/riscv/rv32i_asm_encode.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>

namespace {

/// 判据计数器（失败进 stderr · 结论行进 stdout · 与仓内 `RESULT:` 协议一致）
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

/// I-TCM 装载字数（G1 纪律）
constexpr std::size_t kFillWords = 64;
/// 观测窗口（拍）—— 手推：取指 ≈ 9 拍 + D-L1 首次写 ≈ 7 拍 + 余量
constexpr std::size_t kCycles = 120;

} // namespace

int main() {
    using namespace ch;
    Checker ck;

    auto dev = std::make_unique<ch_device<riscv_full_soc::Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();

    // ── 装载固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）──
    const std::uint32_t prog[] = {
        riscv::ADDI(1, 0, 42),   // x1 = 42     ⇒ 写回 1
        riscv::SW(1, 0, 0),      // mem[0] = x1 ⇒ store 1
        riscv::JAL(0, 0),        // 自环（x0 不写）
    };
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data,
                            (i < sizeof(prog) / sizeof(prog[0])) ? prog[i]
                                                                  : riscv::NOP);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);

    // ── A1：装载期两个计数 MUST 仍为 0（核在复位 ⇒ 计数器不被污染）──
    ck.check(static_cast<std::uint64_t>(sim.get_port_value(io.store_count)) == 0u,
             "A1 装载期 store_count == 0");
    ck.check(static_cast<std::uint64_t>(sim.get_port_value(io.writeback_count)) == 0u,
             "A1b 装载期 writeback_count == 0");

    // ── 释放复位并运行 ──
    sim.set_input_value(io.ext_rst, 0u);
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
    }
    sim.eval_combinational();

    const std::uint64_t stores =
        static_cast<std::uint64_t>(sim.get_port_value(io.store_count));
    const std::uint64_t wbs =
        static_cast<std::uint64_t>(sim.get_port_value(io.writeback_count));

    // ── A2：手推 store 数 == 1 ──
    ck.check(stores == 1u, "A2 store_count == 1（只有那条 sw）");
    // ── A3：手推写回数 == 1（只有 x1）──
    ck.check(wbs == 1u, "A3 writeback_count == 1（只有 x1；jal x0 不写）");
    // ── A4：产品线身份 == 2 ──
    ck.check(static_cast<std::uint64_t>(sim.get_port_value(io.line_id)) ==
                 static_cast<std::uint64_t>(riscv_full_soc::kFullLineId),
             "A4 line_id == 2（full 线的稳定标识）");

    std::cout << "SOC-FIRMWARE-TRACE: store_count=" << stores
              << " writeback_count=" << wbs << "\n";
    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}

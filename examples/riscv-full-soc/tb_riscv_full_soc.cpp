// examples/riscv-full-soc/tb_riscv_full_soc.cpp
//
// **full 产品线的 SoC 级产品单元**（ADR-077 D1 两级顶层 · ADR-078 ·
// change `rv32i-full-soc-assembly-2026-12` · C3 批 + **C5 批（产物面）**）
//
// ## 三角色（同型）
//
// | 角色 | 载体 | 说明 |
// |---|---|---|
// | 设计定义 | `src/rv32i_full_soc_top.h` | `Rv32iFullSocTop` · **无 `main`** |
// | **激励驱动** | **本文件** | `main` · 装载程序 → 驱动 → 断言 → 结论行 |
// | 激励源 | `tb_riscv_full_soc.sv` | **手写** · Verilog 侧独立 TB |
//
// ## 一种**验证模式** + 两种**发射形态**（C5 批）
//
// · **默认**（无参）= **验证模式**：解释器路径跑 3 字小程序 ⇒ **8** 条手推判据
//   ⇒ 打印 `RESULT: checks=8 fails=0`（协议行 · 十进制 · 单行 · 无 ANSI）
// · **`--emit-rtl --out <dir>`** = **扁平** RTL 产物（发射器 = TB 自身）
// · **`--emit-rtl --hierarchical --out <dir>`** = **层次化**产物
//   ⇒ ⇒ `--hierarchical` 是**库层 CLI 的既有选项**（`rtl_emit::CliOptions::hierarchical`）
//   ⇒ ⇒ 两形态的**顶层端口表同源**（同一个 `make_flat_module_view`）⇒ ⇒ **同一份独立 TB**
//     可同时吃两种产物（顶层 module 名同为 `top`）
//
// ## 期望值出处
//
// `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc`
// ⇒ ⇒ **手推**（RV32I ISA 语义 + `SocTraceCounter` 的饱和计数语义）
// ⇒ ⇒ **禁**从仿真输出转录（那会把实现的缺陷固化成期望）。
//
// ⚠️ **「两后端一致」不是正确性证据**（根 `AGENTS.md` §ANTI-PATTERNS）：解释器与
//   Verilog codegen 由**同一份 C++** 生成 ⇒ ⇒ 同构缺陷两后端一致地错 ⇒ ⇒
//   两侧期望值 MUST **各自手推**（本文件与 `.sv` TB 各自独立写死同一组字面量）。
//
// ⚠️ **硬件值 MUST NOT 参与 C++ 控制流**（根 `AGENTS.md` §ANTI-PATTERNS）：
//   本文件**只读**端口值（`sim.get_port_value`）⇒ ⇒ 判据是**运行期**观测，
//   不参与**建图期**求值 ⇒ ⇒ 与该禁令无冲突。

#include "ch.hpp"
#include "device.h"
#include "rv32i_full_soc_top.h"
#include "simulator.h"

#include "cpu/riscv/rv32i_asm_encode.h"
#include "rtl_emit/cli.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

/// I-TCM 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 错指令 ⇒ MUST 填满 NOP）
constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推：首条 line 的取指 ≈ 9 拍 + D-L1 的首次写 ≈ 7 拍 + 余量
constexpr std::size_t kCycles = 200;

/// 尾段基准拍（手推：自环 `jal x0,0` 之后不再有事件 ⇒ 尾段计数 == 终值）
constexpr std::size_t kTailCycle = 160;

/// 手推：写回数（x1）—— `jal x0, 0` 的 `rd = x0` ⇒ **不写寄存器**
/// 手推：写回数（**x2**（`lui`）+ **x1**（`addi`）= **2**；`jal x0, 0` 的 rd = x0 ⇒ 不写）
constexpr std::uint64_t kExpectWritebacks = 2u;

/// 手推：store 数（那条 `sw`）
constexpr std::uint64_t kExpectStores = 1u;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

/// 装载固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）
///
/// @return 装载**全程**两计数是否始终为 0（`ext_rst` 接反 ⇒ 装载被当指令执行 ⇒ 红）
template <typename Sim, typename Io>
bool load_firmware(Sim &sim, Io &io) {
    // ⚠️ **地址 MUST 是 D-TCM 的全局地址**（C-B5a a2 批 · change
    //    `rv32i-full-interconnect-2026-12`）：改路径后 D 侧经 **SoC 级 full 互连**
    //    路由 ⇒ ⇒ 互连按**全局地址**选窗口 ⇒ ⇒ 相对地址（`0(x0)`）**不再**落到 D-TCM
    //    （旧形态靠 TCM 从口的 12 位局部解码**别名**命中 ⇒ 现已不成立 ⇒ 地址 0
    //    **未映射** ⇒ 互连自应答 DECERR ⇒ 那条 store 会**落空**）。
    // ⇒ ⇒ 这里显式装 D-TCM 段基址 ⇒ store **真的**写进 D-TCM。
    // ⇒ ⇒ 副作用（**正向**）：写回数 1 → 2 ⇒ ⇒ `store_count`(1) 与
    //    `writeback_count`(2) **不再相等** ⇒ ⇒ 「事件源接反 ⇒ 观测值不变 ⇒
    //    判据恒绿」这个结构性盲区**被消除**（期望源 §「小程序」的备注同步更新）。
    const std::uint32_t prog[] = {
        riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),  // x2 = 0x8001_0000 ⇒ 写回 1
        riscv::ADDI(1, 0, 42),                                              // x1 = 42          ⇒ 写回 1
        riscv::SW(1, 2, 0),                                                 // D-TCM[0] = 42   ⇒ store 1
        riscv::JAL(0, 0),                                                   // 自环（x0 不写）  ⇒ 写回 0
    };
    bool clean = true;
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        const std::uint32_t w =
            (i < sizeof(prog) / sizeof(prog[0])) ? prog[i] : riscv::NOP;
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, w);
        sim.tick(1);
        if (u64(sim.get_port_value(io.store_count)) != 0u ||
            u64(sim.get_port_value(io.writeback_count)) != 0u) {
            clean = false;
        }
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    return clean;
}

/// **验证模式**（解释器路径）—— 与 `.sv` TB **同 8 条判据**（各自独立手推）
int run_verification() {
    Checker ck;

    auto dev = std::make_unique<ch::ch_device<riscv_full_soc::Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();

    const bool load_clean = load_firmware(sim, io);

    // ── C1 / C2：装载期两计数 MUST 仍为 0（核在复位 ⇒ 计数器不被污染）──
    ck.check(u64(sim.get_port_value(io.store_count)) == 0u,
             "C1 装载期 store_count == 0");
    ck.check(u64(sim.get_port_value(io.writeback_count)) == 0u,
             "C2 装载期 writeback_count == 0");

    // ── 释放复位并运行 ──
    sim.set_input_value(io.ext_rst, 0u);
    std::uint64_t prev_store = 0;
    std::uint64_t prev_wb = 0;
    bool monotonic_ok = true;
    std::uint64_t tail_store = 0;
    std::uint64_t tail_wb = 0;
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
        const std::uint64_t st = u64(sim.get_port_value(io.store_count));
        const std::uint64_t wb = u64(sim.get_port_value(io.writeback_count));
        if (st < prev_store || wb < prev_wb) monotonic_ok = false;
        prev_store = st;
        prev_wb = wb;
        if (c == kTailCycle) {
            tail_store = st;
            tail_wb = wb;
        }
    }
    sim.eval_combinational();

    const std::uint64_t stores = u64(sim.get_port_value(io.store_count));
    const std::uint64_t wbs = u64(sim.get_port_value(io.writeback_count));

    // ── C3：装载期**全程**两计数保持 0（聚合；`ext_rst` 接反 ⇒ 装载被当指令执行 ⇒ 红）──
    ck.check(load_clean, "C3 装载期两计数全程保持 0（释放复位后的事件不来自装载）");

    // ── C4 / C5：手推终值 ──
    ck.check(stores == kExpectStores, "C4 store_count == 1（只有那条 sw）");
    ck.check(wbs == kExpectWritebacks,
             "C5 writeback_count == 1（只有 x1；jal x0 不写）");

    // ── C6：两计数单调不减（饱和计数器只增）──
    ck.check(monotonic_ok, "C6 两计数单调不减");

    // ── C7：尾段不再增长（自环 `jal x0,0` ⇒ 无后续事件）──
    ck.check(stores == tail_store && wbs == tail_wb, "C7 尾段计数不再增长");

    // ── C8：产品线身份 == 2 ──
    ck.check(u64(sim.get_port_value(io.line_id)) ==
                 static_cast<std::uint64_t>(riscv_full_soc::kFullLineId),
             "C8 line_id == 2（full 线的稳定标识）");

    std::cout << "SOC-FIRMWARE-TRACE: store_count=" << stores
              << " writeback_count=" << wbs << "\n";
    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}

/// **发射模式**的 design factory（发射器 = TB 自身 · C5 批）
///
/// ⚠️ **固件不进端口**：走 `prog_*` 装载（与解释器路径同一条链路）⇒ ⇒ 顶层端口表
///   与解释器路径**逐字相同** ⇒ ⇒ 同一份独立 TB 可直接吃该产物。
std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<riscv_full_soc::Rv32iFullSocTop>(nullptr, "top");
}

}  // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    rest.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) {
        rest.emplace_back(argv[i]);
    }

    // ── 模式判定：**位置无关**剥离模式标记（其余 argv 原序保留）──
    // ⚠️ `--hierarchical` **不剥离** ⇒ ⇒ 它是**库层 CLI 的既有选项**
    //    （`rtl_emit::CliOptions::hierarchical`）⇒ ⇒ 透传给 `run_emit_cli`。
    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl"}, &mode_flags);
    const bool want_emit =
        std::find(mode_flags.begin(), mode_flags.end(), "--emit-rtl") != mode_flags.end();

    if (want_emit) {
        // ── 发射模式 fail-closed：`--out` 缺失 / 取值形态非法 ⇒ exit 2 ──
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, nullptr, &error)) {
            std::cerr << "FATAL: 发射模式（--emit-rtl）" << error
                      << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest, make_emit_design);
    }

    // ── 验证模式 fail-closed：收到**任何**未知参数 ⇒ exit 2 ──
    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }

    return run_verification();
}

// examples/stream-riscv-mini/tb_stream_riscv_mini.cpp
//
// **StreamRiscvMiniTop 的激励驱动**（ADR-088 · change stream-interface-hw-and-soc-2026-12 · b6.5-①）
//
// 模式（与 legacy `tb_rv32i_soc.cpp` 同型 · A9=V9）：
//   · 默认（无参）= C++ 侧验证 ⇒ 协议行 `RESULT: checks=8 fails=0`
//   · `--emit-rtl --out <dir>` = 扁平产物（发射入口 = TB 自身）
//   · `--emit-rtl --hierarchical --out <dir>` = 层次化产物（两形态共用同一独立 SV TB）
//   · `--emit-rtl --firmware-init --out <dir>` = 带固件初值的扁平产物
//     （⚠️ **mini 线特有**：`--firmware-init` 是 mini 线为「独立 SV TB 无装载通路」而设；
//      本变体的 SV TB **自带 `prog_*` 装载序列** ⇒ ⇒ 该模式**不删**（与 legacy mini 同型），
//      但它**不是**判据面 ⇒ 判据仍在默认模式 + SV TB。）
//
// ⚠️ **本变体是 IP 级**（不是 SoC 级）⇒ ⇒ 端口面 = **53** = 框架 2 + 核自有 **51**
//   （与 legacy `Rv32iCoreTop` **逐字同集** · 判据 = `test_stream_riscv_mini` 的 N1 +
//    `verify_no_duplicate_rv32i_headers.sh` 的 riscv-mini C6 快照）。
//   ⇒ ⇒ 本 TB **不是** SoC 级 TB ⇒ **无** `line_id` / `store_count` / `writeback_count` 端口
//     （那三根是 full 线的 `StreamFullSocTop` 专属）⇒ ⇒ 本 TB 的判据面 = **行为等式**
//     （与 legacy mini 的 24 条**不同族**：legacy 判「抓指/写回/访存/退休」，
//     本变体判「**同程序下两 top 终值逐条相等**」⇒ 差分面在 ctest 侧
//     `tests/test_stream_riscv_mini.cpp` 的 N2/N3）。
//
// ⚠️ 期望值全部**手推**（下表），禁从仿真转录；两后端一致 ≠ 正确。
#include "ch.hpp"
#include "device.h"
#include "simulator.h"

#include "stream_riscv_mini_top.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "rtl_emit/cli.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

/// 判据计数器（协议：结论行进 stdout · 失败详情进 stderr）
class Checker {
public:
    void check(bool ok, const char *what) {
        ++checks_;
        if (!ok) {
            ++fails_;
            std::cerr << "FAIL: " << what << "\n";
        }
    }
    std::size_t checks() const { return checks_; }
    std::size_t fails() const { return fails_; }

private:
    std::size_t checks_ = 0;
    std::size_t fails_ = 0;
};

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

// ── 手推语料（15 字 · 与 ctest 侧 `tests/test_stream_riscv_mini.cpp` 的 kProgFull **同族**）──
//
// 手推（ISA 语义）：
//   · 字 0/1 = `lui x2, <kDtcm.base>>12` + `lui x3, <kSentinel>>12`
//   · 字 2   = `addi x3, x3, <kSentinel&0xFFF>` ⇒ x3 = **kSentinel**
//   · 字 3   = `sw x3, 0(x2)` ⇒ 写 D-TCM（地址 = kDtcm.base）
//   · 字 4/5 = `addi x9, x0, 0` + `lw x4, 0(x2)` ⇒ x4 = kSentinel
//   · 字 6   = `bne x4, x3, +8` ⇒ **不跳转**（x4 == x3）⇒ 顺序执行
//   · 字 7   = `addi x5, x0, 1` ⇒ x5 = 1
//   · 字 8/9 = `lui x6, ...` + `addi x6, x6, ...` ⇒ x6 = **kSentinel2**
//   · 字 10  = `sw x6, 4(x2)` ⇒ 写 D-TCM（地址 = kDtcm.base + 4）
//   · 字 11/12 = `addi x7, x0, 0` + `lw x8, 4(x2)` ⇒ x8 = kSentinel2
//   · 字 13  = `bne x8, x6, +8` ⇒ **不跳转**（x8 == x6）
//   · 字 14  = `addi x10, x0, 1` ⇒ **末次写回 = x10 = 1**
//   · 字 15  = `jal x0, 0` ⇒ 自环（停机）
//
// ⇒ ⇒ **末次有效写回 = data 1 · rd 10**（= ctest 侧 N2 的手推期望，同源）。
constexpr std::size_t kWords = 15;
constexpr std::uint32_t kSentinel = 0xDEADB5A5u;
constexpr std::uint32_t kSentinel2 = 0x00001234u;
/// **自环 pc**（手推）：`jal x0, 0` 在**字 15** ⇒ pc = `0x8000_0000 + 15*4` = `0x8000_003C`
///   （pc 基址 = `kPcReset` = `kItcm.base` = `0x8000_0000` · `rv32i_mem_map.h:68`）
constexpr std::uint64_t kJalPc = 0x8000003Cull;
constexpr std::uint32_t kProg[kWords + 1] = {
    riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),
    riscv::LUI(3, kSentinel >> 12),
    riscv::ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu)),
    riscv::SW(3, 2, 0),
    riscv::ADDI(9, 0, 0),
    riscv::LW(4, 2, 0),
    riscv::BNE(4, 3, 8),
    riscv::ADDI(5, 0, 1),
    riscv::LUI(6, kSentinel2 >> 12),
    riscv::ADDI(6, 6, static_cast<std::int32_t>(kSentinel2 & 0xFFFu)),
    riscv::SW(6, 2, 4),
    riscv::ADDI(7, 0, 0),
    riscv::LW(8, 2, 4),
    riscv::BNE(8, 6, 8),
    riscv::ADDI(10, 0, 1),
    riscv::JAL(0, 0),
};

/// 固件镜像（64 字 · 尾部 NOP 填充 —— G1 纪律：TCM 尾部读 0 = 未知 opcode ⇒ 必填 NOP）
std::vector<std::uint32_t> firmware() {
    std::vector<std::uint32_t> v(64, riscv::NOP);
    for (std::size_t i = 0; i <= kWords; ++i) v[i] = kProg[i];
    return v;
}

/// 装载 + 运行 + 采集终值（**与 ctest 侧 `run_top` 同语义** ⇒ 两侧期望同源）
struct Term {
    std::uint64_t wb_data = 0;
    std::uint64_t wb_rd = 0;
    std::uint64_t wb_events = 0;
    bool stable = false;
    /// **稳定窗口内**观测到的取指 pc 集合（手推：自环 = {jal 自身, 其后继} 两点）
    std::set<std::uint64_t> fetch_pcs;
    /// 自环 pc 处取到的**指令字**（手推：jal x0,0 = `enc_j(0,0)` = `(0<<7)|0x6F`）
    std::uint64_t ins_at_selfloop = 0;
};

Term run_verification_top() {
    ch::ch_device<StreamRiscvMiniTop> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    const auto fw = firmware();
    for (std::size_t i = 0; i < fw.size(); ++i) {
        // ⚠️ mini 线 `prog_addr` = **字索引**（`tb_rv32i_soc.cpp:388` 同型）
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, fw[i]);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.tick(1);
    sim.set_input_value(io.ext_rst, 0u);
    constexpr std::size_t kRun = 800;
    Term t;
    bool seen_last = false;
    int stable_seen = 0;
    for (std::size_t c = 0; c < kRun; ++c) {
        sim.tick(1);
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            t.wb_data = u64(sim.get_port_value(io.dbg_wb_write_data));
            t.wb_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            ++t.wb_events;
            seen_last = true;
            stable_seen = 0;
        } else if (seen_last) {
            ++stable_seen;
            if (stable_seen >= 200) { t.stable = true; break; }
        }
    }
    // ⚠️ **稳定窗口**（自环已建立）内采集取指面 ⇒ ⇒ 只含自环的两条指令
    //    ⇒ ⇒ 不含启动期的顺序取指序列（那会把集合撑大 ⇒ 判据失真）。
    for (int c = 0; c < 40; ++c) {
        sim.tick(1);
        if (u64(sim.get_port_value(io.dbg_id_valid)) == 1u) {
            const std::uint64_t pc = u64(sim.get_port_value(io.dbg_id_pc));
            t.fetch_pcs.insert(pc);
            if (pc == kJalPc) {
                t.ins_at_selfloop = u64(sim.get_port_value(io.dbg_id_instr));
            }
        }
    }
    return t;
}

/// 默认模式（= C++ 侧验证）：**8 条**行为等式判据（手推 · 与 legacy mini 的 24 条**不同族**）
///
/// ⚠️ 判据选的是**协议不变量**（不是逐拍）—— 本变体 D 侧多了引擎仲裁 ⇒ 拍数与 legacy 不同
/// ⇒ ⇒ 逐拍等式**结构性不成立**（设计 §5 已写明：差分 = 终值 + 稳定 + 超时）。
///
/// ⚠️ **自环 pc 的口径（实测钉死 · 2026-12-11）**：
///   · `jal x0, 0` 的目标 = `pc + imm` = **该 jal 自身地址** ⇒ 自环 pc = 字 15 ⇒
///     `0x8000_0000 + 15*4` = **`0x8000_003C`**；
///   · 但 ID 级 pc（`dbg_id_pc`）是**当前正在译码那条指令**的地址 ⇒ jal 发出时**在途**的
///     顺序取指（字 16 = `0x8000_0040` = NOP 填充）也会被观测到 ⇒ ⇒ **稳定窗口内的取指 pc
///     集合 = {0x8000_003C, 0x8000_0040} 两点交替**（⚠️ **不是**单一终值 ⇒ 断言单值会假红）。
int run_verification() {
    Checker ck;
    const Term t = run_verification_top();

    // M1 写回事件**确实发生**（观测到 ≥1 次 ⇒ 非「一条都没跑」）
    ck.check(t.wb_events >= 1u, "M1 a write-back event was observed");
    // M2 末次写回 **rd == 10**（手推：字 14 = `addi x10, x0, 1`；其后的 jal 写 rd=x0 ⇒ 不计）
    ck.check(t.wb_rd == 10u, "M2 last write-back rd == 10");
    // M3 末次写回 **data == 1**（手推：`addi x10, x0, 1` ⇒ x10 = 1）
    ck.check(t.wb_data == 1u, "M3 last write-back data == 1");
    // M4 进入自环（连续 200 拍无新写回 ⇒ 已停机）
    ck.check(t.stable, "M4 settled into the self-loop");
    // M5 **自环取指 pc 集合** == {jal 自身地址, 其后继地址}（手推 · 见上方口径说明）
    //    ⚠️ 判别力：若 jal 目标算成 `pc+4` ⇒ 集合 = {0x40, 0x44} ⇒ **红**。
    ck.check(t.fetch_pcs.size() == 2u && t.fetch_pcs.count(kJalPc) == 1u &&
                 t.fetch_pcs.count(kJalPc + 4u) == 1u,
             "M5 fetch-pc set == {0x8000003C (jal), 0x80000040 (successor)}");
    // M6 集合恰为 **2** 个点（未跑飞 ⇒ 若继续顺序执行会 >2）
    ck.check(t.fetch_pcs.size() == 2u, "M6 fetch-pc set has exactly 2 members");
    // M7 自环 pc 处取到的指令字 == `enc_j(0,0)` = `(0<<7)|0x6F` = **0x0000006F**
    //    （手推自编码器 `enc_j` · `rv32i_asm_encode.h:89` ⇒ 非抄仿真）
    ck.check(t.ins_at_selfloop == 0x0000006Full,
             "M7 instruction at the self-loop pc == 0x0000006F (jal x0,0)");
    // M8 取指 pc 全部落在 I-TCM 窗口（`0x8000_0000` .. `0x8000_0FFF` · 4 KiB）
    bool in_window = !t.fetch_pcs.empty();
    for (const auto pc : t.fetch_pcs) {
        if (pc < 0x80000000ull || pc >= 0x80001000ull) in_window = false;
    }
    ck.check(in_window, "M8 all fetch pcs inside the I-TCM window");

    std::cout << "STREAM-MINI-TRACE: wb_rd=" << t.wb_rd << " wb_data=" << t.wb_data
              << " wb_events=" << t.wb_events
              << " fetch_pcs=" << t.fetch_pcs.size() << "\n";
    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}

/// 发射模式的 design factory（**顶层实例名 = `top`** ⇒ 产物顶层 module 名 = `top`
/// ⇒ 与 full 线的 `tb_stream_full_soc` 同型 ⇒ SV TB 形态可复用）。
std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<StreamRiscvMiniTop>(nullptr, "top");
}

/// 带固件初值的 design factory（**固件不进端口** ⇒ 走构造参数 ⇒ `ch_mem::init_data`
/// ⇒ ⇒ 产物自带 `initial` ⇒ ⇒ **顶层端口表与基线产物逐字相同**（零端口变更））。
std::unique_ptr<ch::Component> make_emit_design_fw_init(ch::core::context *) {
    const auto fw = firmware();
    return std::make_unique<StreamRiscvMiniTop>(nullptr, "top", fw, std::vector<std::uint32_t>{});
}

}  // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    rest.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) rest.emplace_back(argv[i]);

    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl", "--firmware-init"}, &mode_flags);
    const bool want_emit =
        std::find(mode_flags.begin(), mode_flags.end(), "--emit-rtl") != mode_flags.end();
    const bool want_fw_init =
        std::find(mode_flags.begin(), mode_flags.end(), "--firmware-init") != mode_flags.end();

    if (want_emit) {
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, nullptr, &error)) {
            std::cerr << "FATAL: 发射模式（--emit-rtl）" << error
                      << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest,
                                          want_fw_init ? make_emit_design_fw_init : make_emit_design);
    }

    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

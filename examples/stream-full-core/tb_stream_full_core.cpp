// examples/stream-full-core/tb_stream_full_core.cpp
//
// **StreamFullCoreTop 的激励驱动**（ADR-090 · change `stream-full-core-ip-form-2026-12`）
//
// 模式（三模式 · A5=V5）：
//   · 默认（无参）= C++ 侧验证 ⇒ 协议行 `RESULT: checks=11 fails=0`
//   · `--emit-rtl --out <dir>` = 扁平产物（发射入口 = TB 自身）
//   · `--emit-rtl --hierarchical --out <dir>` = 层次化产物（两形态共用同一独立 SV TB）
//   ⚠️ **无 `--firmware-init`**（三模式定案：SV TB 自带 `prog_*` 字索引装载序列）。
//
// ⚠️ 期望值全部**手推**（下表），禁从仿真转录；两后端一致 ≠ 正确。
// ⚠️ `prog_addr` = **字索引**（低 `kTcmAddrWidth` 位 · 与 SoC 级绝对字节地址不同）。
// ⚠️ 核级无 MMIO 从设备 ⇒ `axil_*` 8 输入显式 tie 0 且程序 MUST NOT 访问 MMIO；
//    无 DMA 时 `dma_*` 11 输入显式 tie 0。
#include "ch.hpp"
#include "device.h"
#include "simulator.h"

#include "stream_full_core_top.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "rtl_emit/cli.h"
#include "stream_full_core_corpus.h"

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

/// 手推口径（`program_dtcm_roundtrip` · 15 字 + 64 字 NOP 填充）：
///   w0  LUI  x2, 0x80010       ⇒ x2 = 0x8001_0000（kDtcm.base）
///   w1  LUI  x3, 0xDEADB       ⇒ x3 = 0xDEAD_B000
///   w2  ADDI x3, x3, 0x5A5     ⇒ x3 = 0xDEAD_B5A5（kSentinel）
///   w3  SW   x3, 0(x2)         ⇒ store 事件 #1（地址 = kDtcm.base · 数据 = kSentinel）
///   w4..w9  NOP ×6             ⇒ 延时下界（禁紧邻 store 后 load）
///   w10 LW   x4, 0(x2)         ⇒ x4 = kSentinel（读回判据）
///   w11 SW   x4, 4(x2)         ⇒ store 事件 #2（kDtcm.base+4 · 首笔 B 未消费则第二次写被堵）
///   w12 ADDI x10, x0, 42       ⇒ 末次有效写回 rd = 10 · data = 42
///   w13 JAL  x0, 0             ⇒ 自环 pc = 0x8000_0000 + 13*4 = 0x8000_0034
/// 退休指令数下界 = 字 0..13 全执行一次 = **14**（jal 之后不计）。
constexpr std::uint64_t kPcBase = 0x80000000ull;
constexpr std::uint64_t kItcmLimit = 0x80001000ull;
constexpr std::uint64_t kSelfLoopPc = 0x80000034ull;
constexpr std::uint64_t kSelfLoopInstr = 0x0000006Full;  // jal x0, 0
constexpr std::size_t kMinRetired = 14;

struct Term {
    std::uint64_t last_wb_data = 0;
    std::uint64_t last_wb_rd = 0;
    std::uint64_t wb_events = 0;
    bool stable = false;
    bool store_seen = false;
    bool store_value_ok = true;
    std::uint64_t store_events = 0;
    bool saw_wb_x4_ok = false;   // 读回判据：写回事件 rd=4 data=kSentinel
    bool illegal_ever = false;
    bool axil_active_ever = false;
    bool load_time_clean = true;
    bool fetch_in_window = true;
    std::uint64_t first_fetch_pc = 0;
    bool first_fetch_seen = false;
    std::set<std::uint64_t> stable_pcs;
    std::uint64_t ins_at_selfloop = 0;
};

Term run_verification_top() {
    auto dev = std::make_unique<ch::ch_device<stream_full_core::StreamFullCoreTop>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();

    // ── 静态输入边界（A3：AXIL 8 输入 + DMA 11 输入显式 tie 0）──
    sim.set_input_value(io.axil_awready, 0u);
    sim.set_input_value(io.axil_wready, 0u);
    sim.set_input_value(io.axil_bresp, 0u);
    sim.set_input_value(io.axil_bvalid, 0u);
    sim.set_input_value(io.axil_arready, 0u);
    sim.set_input_value(io.axil_rdata, 0u);
    sim.set_input_value(io.axil_rresp, 0u);
    sim.set_input_value(io.axil_rvalid, 0u);
    sim.set_input_value(io.dma_aw_addr, 0u);
    sim.set_input_value(io.dma_aw_id, 0u);
    sim.set_input_value(io.dma_aw_len, 0u);
    sim.set_input_value(io.dma_aw_size, 0u);
    sim.set_input_value(io.dma_aw_burst, 0u);
    sim.set_input_value(io.dma_aw_valid, 0u);
    sim.set_input_value(io.dma_w_data, 0u);
    sim.set_input_value(io.dma_w_strb, 0u);
    sim.set_input_value(io.dma_w_last, 0u);
    sim.set_input_value(io.dma_w_valid, 0u);
    sim.set_input_value(io.dma_b_ready, 0u);

    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    sim.tick(1);

    Term t;
    // ── 装载（I-TCM · 字索引 · ext_rst=1 期间）──
    const auto fw = stream_full_core_test::program_dtcm_roundtrip();
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < fw.size(); ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, fw[i]);
        sim.tick(1);
        if (u64(sim.get_port_value(io.obs_perf_instructions)) != 0u ||
            u64(sim.get_port_value(io.dbg_wb_write_en)) != 0u)
            t.load_time_clean = false;
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.tick(1);
    sim.set_input_value(io.ext_rst, 0u);

    constexpr std::size_t kRun = 600;
    int stable_seen = 0;
    bool seen_last = false;
    for (std::size_t c = 0; c < kRun; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dbg_id_valid)) == 1u) {
            const auto pc = u64(sim.get_port_value(io.dbg_id_pc));
            if (!t.first_fetch_seen) {
                t.first_fetch_seen = true;
                t.first_fetch_pc = pc;
            }
            if (pc < kPcBase || pc >= kItcmLimit) t.fetch_in_window = false;
        }
        if (u64(sim.get_port_value(io.dbg_illegal_reason)) != 0u) t.illegal_ever = true;
        if (u64(sim.get_port_value(io.axil_awvalid)) != 0u ||
            u64(sim.get_port_value(io.axil_wvalid)) != 0u ||
            u64(sim.get_port_value(io.axil_arvalid)) != 0u)
            t.axil_active_ever = true;
        if (u64(sim.get_port_value(io.obs_data_write_en)) == 1u) {
            t.store_seen = true;
            ++t.store_events;
            const auto a = u64(sim.get_port_value(io.obs_data_addr));
            if ((a != riscv::kDtcm.base && a != riscv::kDtcm.base + 4ull) ||
                u64(sim.get_port_value(io.obs_data_write_data)) !=
                    stream_full_core_test::kSentinel)
                t.store_value_ok = false;
        }
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            t.last_wb_data = u64(sim.get_port_value(io.dbg_wb_write_data));
            t.last_wb_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            if (t.last_wb_rd == 4u &&
                t.last_wb_data == stream_full_core_test::kSentinel)
                t.saw_wb_x4_ok = true;
            ++t.wb_events;
            seen_last = true;
            stable_seen = 0;
        } else if (seen_last) {
            ++stable_seen;
            if (stable_seen >= 60) {
                t.stable = true;
                break;
            }
        }
        sim.tick(1);
    }

    // ── 稳定窗口（自环已建立）：采集取指 pc 集合 / 自环指令字 ──
    for (int c = 0; c < 40; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dbg_id_valid)) == 1u) {
            const auto pc = u64(sim.get_port_value(io.dbg_id_pc));
            t.stable_pcs.insert(pc);
            if (pc == kSelfLoopPc)
                t.ins_at_selfloop = u64(sim.get_port_value(io.dbg_id_instr));
        }
        sim.tick(1);
    }
    return t;
}

/// 默认模式（= C++ 侧验证）：11 条手推判据（与 SV TB 各自独立手推 · 同值）
int run_verification() {
    Checker ck;
    const Term t = run_verification_top();

    // C1 装载期核在复位 ⇒ 退休计数 / 写回事件保持 0
    ck.check(t.load_time_clean, "C1 load-time perf_instructions==0 and wb_write_en==0");
    // C2 首次 ID 有效 pc == 0x8000_0000（PC 复位值 = kItcm.base）
    ck.check(t.first_fetch_seen && t.first_fetch_pc == kPcBase,
             "C2 first dbg_id_pc == 0x80000000");
    // C3 store 事件**恰 2 次**且落点/数据 == 手推（kDtcm.base / +4 · kSentinel）
    ck.check(t.store_seen && t.store_events == 2u && t.store_value_ok,
             "C3 exactly two store events at kDtcm.base/base+4 with data kSentinel");
    // C3b 读回判据：写回 rd=4 data=kSentinel（store 落盘 + load 读回整链）
    ck.check(t.saw_wb_x4_ok, "C3b write-back rd=4 data=kSentinel (load read-back)");
    // C4 写回事件确实发生
    ck.check(t.wb_events >= 1u, "C4 a write-back event was observed");
    // C5 末次有效写回 rd == 10（手推：w11 addi x10, x0, 42）
    ck.check(t.last_wb_rd == 10u, "C5 last write-back rd == 10");
    // C6 末次有效写回 data == 42（手推值）
    ck.check(t.last_wb_data == 42u, "C6 last write-back data == 42");
    // C7 进入自环（连续 200 拍无新写回）
    ck.check(t.stable, "C7 settled into the self-loop");
    // C8 稳定窗口取指 pc 集合 == {self-loop pc, 后继 pc}（手推 0x30 / 0x34）
    ck.check(t.stable_pcs.size() == 2u && t.stable_pcs.count(kSelfLoopPc) == 1u &&
                 t.stable_pcs.count(kSelfLoopPc + 4u) == 1u,
             "C8 stable fetch-pc set == {0x80000034, 0x80000038}");
    // C9 自环 pc 处指令字 == jal x0, 0 = 0x0000006F（手推编码）
    ck.check(t.ins_at_selfloop == kSelfLoopInstr,
             "C9 instruction at self-loop pc == 0x0000006F");
    // C10 全程 dbg_illegal_reason == 0 + 取指 pc 全在 I-TCM 窗口
    ck.check(!t.illegal_ever && t.fetch_in_window,
             "C10 dbg_illegal_reason==0 and fetch pc inside I-TCM window");
    // C11 axil 3 个请求输出恒不活跃（程序无 MMIO 访问 · 逐拍检查）
    ck.check(!t.axil_active_ever,
             "C11 axil_awvalid/wvalid/arvalid active never (no MMIO in program)");

    std::cout << "FULL-CORE-TRACE: wb_rd=" << t.last_wb_rd << " wb_data=" << t.last_wb_data
              << " wb_events=" << t.wb_events << " store_events=" << t.store_events
              << " stable_pcs=" << t.stable_pcs.size() << "\n";
    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}

/// 发射模式的 design factory（**顶层实例名 = `top`** ⇒ 产物顶层 module 名 = `top`）
std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<stream_full_core::StreamFullCoreTop>(nullptr, "top");
}

}  // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    rest.reserve(static_cast<std::size_t>(argc > 0 ? argc - 1 : 0));
    for (int i = 1; i < argc; ++i) rest.emplace_back(argv[i]);

    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl"}, &mode_flags);
    const bool want_emit =
        std::find(mode_flags.begin(), mode_flags.end(), "--emit-rtl") != mode_flags.end();

    if (want_emit) {
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, nullptr, &error)) {
            std::cerr << "FATAL: 发射模式（--emit-rtl）" << error
                      << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest, make_emit_design);
    }

    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

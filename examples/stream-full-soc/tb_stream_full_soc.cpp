// examples/stream-full-soc/tb_stream_full_soc.cpp
//
// **StreamFullSocTop 的激励驱动**（ADR-088 · change stream-interface-hw-and-soc-2026-12 · b4）
//
// 模式（与 legacy `tb_riscv_full_soc.cpp` 同型 · A6=V6）：
//   · 默认（无参）= C++ 侧验证 ⇒ 协议行 `RESULT: checks=16 fails=0`
//   · `--emit-rtl --out <dir>` = 扁平产物（发射入口 = TB 自身）
//   · `--emit-rtl --hierarchical --out <dir>` = 层次化产物（两形态共用同一独立 SV TB）
//
// 语料 = **共享单一真相**（A2/D5）：
//   · P0 = legacy `full_soc_program.h`（`-I ../riscv-full-soc/tests` 直接 include · 不复制）
//   · P2/P3 语料的判据在 ctest 侧（tests/test_stream_full_diff.cpp ·
//     tests/test_stream_full_decerr.cpp）⇒ 本 TB 与 legacy 协议逐条同构（8 条等式）
//
// ⚠️ 期望值全部**手推**（下表），禁从仿真转录；两后端一致 ≠ 正确。
// ⚠️ line_id = **3**（legacy==2 不动；Δ 登记见 golden manifest）。
#include "ch.hpp"
#include "device.h"
#include "simulator.h"

#include "stream_full_soc_top.h"
#include "full_soc_program.h"      // legacy 语料（共享 include · 不复制）
#include "rtl_emit/cli.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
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

/// 装载固件（`ext_rst` 保持 1 ⇒ 装载不进执行域；I4 契约：装载 MUST 在释放前）
int run_verification() {
    Checker ck;
    constexpr std::size_t kFill = riscv_full_soc::e2e::kFillWords;

    // 与 legacy 侧协议同构（interp_checks == min_checks == 8 · E4 等式判据）：
    // C1/C2 复位后计数==0 · C3 装载全程 clean · C4 store==2 · C5 写回==9 ·
    // C6 单调 · C7 尾段稳定 · C8 line_id==3（唯一故意差异 = 身份值）。
    // P2/P3 语料判据在 test_stream_full_diff / test_stream_full_decerr（ctest 侧）。
    auto dev = std::make_unique<ch::ch_device<stream_full_soc::StreamFullSocTop>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();

    sim.set_input_value(io.ext_rst, 1u);
    ck.check(u64(sim.get_port_value(io.store_count)) == 0u, "C1 reset store_count == 0");
    ck.check(u64(sim.get_port_value(io.writeback_count)) == 0u, "C2 reset writeback_count == 0");

    bool load_clean = true;
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFill; ++i) {
        sim.set_input_value(io.prog_addr,
                            riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, riscv_full_soc::e2e::word(i));
        sim.tick(1);
        if (u64(sim.get_port_value(io.store_count)) != 0u ||
            u64(sim.get_port_value(io.writeback_count)) != 0u)
            load_clean = false;
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.ext_rst, 0u);

    bool monotonic = true;
    std::uint64_t prev_s = 0, prev_w = 0, tail_s = 0, tail_w = 0;
    for (std::size_t c = 0; c < riscv_full_soc::e2e::kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
        const auto st = u64(sim.get_port_value(io.store_count));
        const auto wb = u64(sim.get_port_value(io.writeback_count));
        if (st < prev_s || wb < prev_w) monotonic = false;
        prev_s = st;
        prev_w = wb;
        if (c == riscv_full_soc::e2e::kTailCycle) {
            tail_s = st;
            tail_w = wb;
        }
    }
    sim.eval_combinational();

    const auto stores = u64(sim.get_port_value(io.store_count));
    const auto wbs = u64(sim.get_port_value(io.writeback_count));
    ck.check(load_clean, "C3 load-time counters stay 0");
    ck.check(stores == riscv_full_soc::e2e::kExpectStores, "C4 store_count == 2");
    ck.check(wbs == riscv_full_soc::e2e::kExpectWritebacks, "C5 writeback_count == 9");
    ck.check(monotonic, "C6 counters monotonic");
    ck.check(stores == tail_s && wbs == tail_w, "C7 tail stable");
    ck.check(u64(sim.get_port_value(io.line_id)) == stream_full_soc::kStreamFullSocLineId,
             "C8 line_id == 3 (stream line identity)");

    std::cout << "SOC-FIRMWARE-TRACE: store_count=" << stores
              << " writeback_count=" << wbs << "\n";
    std::cout << "RESULT: checks=" << ck.checks() << " fails=" << ck.fails() << "\n";
    return ck.fails() == 0 ? 0 : 1;
}
std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<stream_full_soc::StreamFullSocTop>(nullptr, "top");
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

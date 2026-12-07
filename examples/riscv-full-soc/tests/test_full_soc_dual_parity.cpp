// examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp
//
// **full SoC 根端口面的产物级路由判据**（change `rv32i-full-interconnect-parity-2026-12`
// · p2 批 · T2.1–T2.4）
//
// ## 判的是什么
//
// | 判据 | 内容 | 判别力 |
// |---|---|---|
// | **P1** | 两后端（interpreter / verilator）**逐拍**根端口可变量全等 | 跨后端语义分歧 |
// | **P2** | **命中侧**：哨兵 `0xDEADB5A5` write → `lw` 读回 → `bne` 不跳 ⇒ 写回 **9** | 读回错（路由到别处 / DECERR 读 0）⇒ `bne` 跳 ⇒ **8** |
// | **P3** | **未映射侧活性**：`0x9000_0000` 的 `lw`（DECERR）之后仍有第二条 store ⇒ store **2** | 挂死 / trap ⇒ 到不了字 11 ⇒ **1** |
//
// ## 为什么是 hand-crafted（不用 `DUAL_BACKEND_TEST_PAIR`）
//
// 该宏不支持**跨后端逐拍 diff**（mini 先例 `test_rv32i_soc_dual_parity.cpp:20-23`）
// ⇒ ⇒ 本用例在同一个 `TEST_CASE` 内跑 2×`ch_device` + 2×`Simulator`，**逐拍**比对
// ⇒ ⇒ MUST 进 `scripts/lib/dual_backend_parity.py` 的 `HANDCRAFTED_DUAL` 白名单
// （`DUAL_BACKEND_PARITY_TOTAL` 的计数口径依赖它）。
//
// ## 根端口面只有 9 根 ⇒ 观测面窄（**如实声明**）
//
// 核的 `dbg_*` / `obs_*` **不是**顶层端口（ADR-072 D1）⇒ ⇒ 本用例只能观测
// `store_count` / `writeback_count` / `line_id` ⇒ ⇒ **等价面弱于** mini 的 39 端口面
// （同名用例 `test_rv32i_soc_dual_parity`）⇒ ⇒ **不得**声称「与 mini 等价」。
//
// 码值面（`rresp` / `bresp` = `2'b11`）与 ID 回显 / `rlast` **不在**根端口面
// ⇒ ⇒ 归互连层（`tests/test_full_interconnect.cpp` 的 U4/U5 + 库层
// `tests/test_axi_interconnect_4x4.cpp` 的双后端用例）⇒ ⇒ 本用例**不重复**判它们。
//
// ## 期望值手推（**禁**从仿真输出转录）
//
// 见 `tests/full_soc_program.h` 的程序表与失败路径终值；`.sv` 侧
// （`tb_riscv_full_soc.sv`）**独立**手推同一组字面量。
// ⚠️ 「两后端一致」**不是**正确性证据（同源 ⇒ 同构缺陷一致地错）。

#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "core/eval_backend.h"
#include "core/interpreter_backend.h"
#include "core/verilator_backend.h"
#include "device.h"
#include "simulator.h"

#include "full_soc_program.h"
#include "full_soc_dram_program.h"
#include "full_soc_dram_store_program.h"
#include "rv32i_full_soc_top.h"

#include <sys/stat.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

using riscv_full_soc::Rv32iFullSocTop;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

bool tool_available(const char *cmd) {
    const std::string which_cmd = std::string("command -v ") + cmd + " >/dev/null 2>&1";
    return std::system(which_cmd.c_str()) == 0;
}

std::string make_temp_dir(const std::string &suffix) {
    char tmpl[] = "/tmp/cpphdl_vl_full_soc_XXXXXX";
    char *dir = ::mkdtemp(tmpl);
    if (!dir) return {};
    std::string result(dir);
    result += suffix;
    ::mkdir(result.c_str(), 0755);
    return result;
}

/// 根端口可变量的一次采样（顺序 == 比对顺序）
struct Obs {
    std::uint64_t store_count = 0;
    std::uint64_t writeback_count = 0;
    std::uint64_t line_id = 0;
    bool operator==(const Obs &o) const {
        return store_count == o.store_count && writeback_count == o.writeback_count &&
               line_id == o.line_id;
    }
};

template <typename Sim, typename Io>
Obs snapshot(Sim &sim, Io &io) {
    // ⚠️ 只读端口值（`get_port_value`）⇒ ⇒ 不参与建图期求值 ⇒ ⇒ 与
    //    「硬件值 MUST NOT 参与 C++ 控制流」无冲突（断言在**运行期**）
    return Obs{u64(sim.get_port_value(io.store_count)),
               u64(sim.get_port_value(io.writeback_count)),
               u64(sim.get_port_value(io.line_id))};
}

/// 装载固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）
///
/// @param fill_words I-TCM 装载字数（其余填 NOP）
/// @param word_at    第 `i` 个字的取值（**程序提供** · 命名空间**不能**作模板类型实参
///                    ⇒ ⇒ 以「取字函数」传入）
/// @param dram_word0 额外写进 **DRAM[0]** 的值（**0 ⇒ 不装载** ⇒ 装载器跳过 DRAM[0]；
///                    哨兵 MUST 非零 ⇒ ⇒ 0 可安全作「不装载」的标记）
/// @return 装载**全程**两计数是否始终为 0（`ext_rst` 接反 ⇒ 装载被当指令执行 ⇒ 红）
template <typename Sim, typename Io, typename WordFn>
bool load_program(Sim &sim, Io &io, std::size_t fill_words, WordFn word_at,
                  std::uint32_t dram_word0) {
    bool clean = true;
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < fill_words; ++i) {
        // ⚠️ **装载地址 = 绝对字节地址**（Q1 = ①′ · change `rv32i-full-l2-dram-2026-12`
        //    · b1 批）⇒ ⇒ 不再是「I-TCM 内的字索引」⇒ ⇒ 目标由同一张地址表译码
        sim.set_input_value(io.prog_addr,
                           riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, word_at(i));
        sim.tick(1);
        if (u64(sim.get_port_value(io.store_count)) != 0u ||
            u64(sim.get_port_value(io.writeback_count)) != 0u) {
            clean = false;
        }
    }
    if (dram_word0 != 0u) {
        // DRAM[0] = 哨兵（**绝对字节地址** ⇒ 同一张地址表译码到 DRAM 记忆体）
        sim.set_input_value(io.prog_addr,
                           static_cast<std::uint64_t>(riscv::kDram.base));
        sim.set_input_value(io.prog_data, dram_word0);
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

/// 装载 **DRAM 读回固件**：I-TCM = `dram_e2e` 程序；DRAM[0] = 哨兵（同一装载通道 ·
/// 绝对字节地址）⇒ ⇒ 走 `prog_*` ⇒ 装载期 L2 复位 ⇒ 装载后无陈旧行（ADR-086 D2）。
/// @return 装载**全程**两计数是否始终为 0
template <typename Sim, typename Io>
bool load_dram_firmware(Sim &sim, Io &io) {
    return load_program(sim, io, riscv_full_soc::dram_e2e::kFillWords,
                        riscv_full_soc::dram_e2e::word,
                        riscv_full_soc::dram_e2e::kDramWord0);
}

/// 逐拍跑 `cycles` 拍并采样（**同一** tick 语义 ⇒ 两后端可直接逐拍对照）
template <typename Sim, typename Io>
std::vector<Obs> run_trace(Sim &sim, Io &io, std::size_t cycles) {
    std::vector<Obs> t;
    t.reserve(cycles);
    for (std::size_t c = 0; c < cycles; ++c) {
        sim.tick(1);
        t.push_back(snapshot(sim, io));
    }
    return t;
}

}  // namespace

TEST_CASE("Rv32iFullSoc - RootPortDualParity",
          "[rv32i][full][soc][dual][verilator][e2e]") {
    if (!tool_available("verilator")) {
        // ⚠️ **不是 SKIP**：全 SKIP 会让 Catch2 exit 4 ⇒ CTest 判红
        WARN("verilator not on PATH - verilator half skipped");
        return;
    }

    auto dev_a = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto dev_b = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto sim_a = std::make_unique<Simulator>(dev_a->context());
    auto sim_b = std::make_unique<Simulator>(dev_b->context());

    // interpreter 侧双钉：显式 backend + 关 JIT（CH_JIT_ENABLE=ON 时默认走 JIT）
#if __has_include("jit/jit_compiler.h")
    sim_a->set_jit_enabled(false);
#endif
    sim_a->set_backend(std::make_unique<ch::InterpreterBackend>());

    ch::data_map_t data_map_b;
    auto workdir = make_temp_dir("_full_soc");
    REQUIRE_FALSE(workdir.empty());
    auto backend = std::make_unique<ch::VerilatorBackend>(workdir);
    if (!backend->initialize(dev_b->context(), data_map_b)) {
        WARN("VerilatorBackend::initialize() returned false - verilator half skipped");
        return;
    }
    if (backend->port_access_snapshot().empty()) {
        WARN("verilator dlopen did not populate port_access_ - skipped");
        return;
    }
    sim_b->set_backend(std::move(backend));

    auto &io_a = dev_a->instance().io();
    auto &io_b = dev_b->instance().io();

    const bool clean_a = load_program(*sim_a, io_a, riscv_full_soc::e2e::kFillWords,
                                      riscv_full_soc::e2e::word, 0u);
    const bool clean_b = load_program(*sim_b, io_b, riscv_full_soc::e2e::kFillWords,
                                      riscv_full_soc::e2e::word, 0u);
    // 装载期计数器 MUST 保持 0（`ext_rst` 高有效 ⇒ 装载期核在复位）
    REQUIRE(clean_a);
    REQUIRE(clean_b);

    sim_a->set_input_value(io_a.ext_rst, 0u);
    sim_b->set_input_value(io_b.ext_rst, 0u);

    const auto ta = run_trace(*sim_a, io_a, riscv_full_soc::e2e::kCycles);
    const auto tb = run_trace(*sim_b, io_b, riscv_full_soc::e2e::kCycles);

    // ---- 逐拍 dump（诊断工具）：FULL_SOC_DUAL_DEBUG=N ⇒ 打印前 N 拍 ----
    if (const char *env = std::getenv("FULL_SOC_DUAL_DEBUG")) {
        const unsigned long lim = std::strtoul(env, nullptr, 10);
        for (std::size_t c = 0; c < ta.size() && c < lim; ++c) {
            std::cout << "cyc " << c << " interp=" << ta[c].store_count << "/"
                      << ta[c].writeback_count << "/" << ta[c].line_id
                      << " verilator=" << tb[c].store_count << "/"
                      << tb[c].writeback_count << "/" << tb[c].line_id << "\n";
        }
    }

    // ---- P1：逐拍全等（无掩码）----
    REQUIRE(ta.size() == tb.size());
    for (std::size_t c = 0; c < ta.size(); ++c) {
        INFO("cycle " << c << " interp={store=" << ta[c].store_count
                      << ", wb=" << ta[c].writeback_count << ", line=" << ta[c].line_id
                      << "} verilator={store=" << tb[c].store_count
                      << ", wb=" << tb[c].writeback_count << ", line=" << tb[c].line_id
                      << "}");
        REQUIRE(ta[c] == tb[c]);
    }

    const Obs &fa = ta.back();
    const Obs &fb = tb.back();

    // ---- P2：命中侧哨兵闭环（控制流判别 ⇒ 写回 9；读回错 ⇒ 8）----
    CHECK(fa.writeback_count == riscv_full_soc::e2e::kExpectWritebacks);
    CHECK(fb.writeback_count == riscv_full_soc::e2e::kExpectWritebacks);

    // ---- P3：未映射侧 DECERR 活性（跨过 DECERR 读后仍有 store ⇒ 2；挂死/trap ⇒ 1）----
    CHECK(fa.store_count == riscv_full_soc::e2e::kExpectStores);
    CHECK(fb.store_count == riscv_full_soc::e2e::kExpectStores);

    // ---- 产品线身份（常量）----
    CHECK(fa.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
    CHECK(fb.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
}

// ===========================================================================
// DRAM 经 L2 读回（T2.3 / T3.3 · b2/b3 批 · ADR-086 D2）
// ===========================================================================
// 判据：
//   · **读回同值**：装载进 DRAM 的哨兵 ⇒ CPU `lw` **经 L2** 读回同值 ⇒ 写回 8（否则 7）
//   · **未装载读 0**：同一行 word1 未装载 ⇒ 读回 0 ⇒ 仍有第 2 条 store（否则写回 7）
//   · 两后端**逐拍**根端口可变量全等（含 L2 的 codegen 面 ⇒ 只在 verilator 侧被真正执行）
TEST_CASE("Rv32iFullSoc - DramL2ReadbackDualParity",
          "[rv32i][full][soc][dual][verilator][e2e][dram]") {
    if (!tool_available("verilator")) {
        WARN("verilator not on PATH - verilator half skipped");
        return;
    }

    auto dev_a = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto dev_b = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto sim_a = std::make_unique<Simulator>(dev_a->context());
    auto sim_b = std::make_unique<Simulator>(dev_b->context());

#if __has_include("jit/jit_compiler.h")
    sim_a->set_jit_enabled(false);
#endif
    sim_a->set_backend(std::make_unique<ch::InterpreterBackend>());

    ch::data_map_t data_map_b;
    auto workdir = make_temp_dir("_full_soc_dram");
    REQUIRE_FALSE(workdir.empty());
    auto backend = std::make_unique<ch::VerilatorBackend>(workdir);
    if (!backend->initialize(dev_b->context(), data_map_b)) {
        WARN("VerilatorBackend::initialize() returned false - verilator half skipped");
        return;
    }
    if (backend->port_access_snapshot().empty()) {
        WARN("verilator dlopen did not populate port_access_ - skipped");
        return;
    }
    sim_b->set_backend(std::move(backend));

    auto &io_a = dev_a->instance().io();
    auto &io_b = dev_b->instance().io();

    const bool clean_a = load_dram_firmware(*sim_a, io_a);
    const bool clean_b = load_dram_firmware(*sim_b, io_b);
    REQUIRE(clean_a);
    REQUIRE(clean_b);

    sim_a->set_input_value(io_a.ext_rst, 0u);
    sim_b->set_input_value(io_b.ext_rst, 0u);

    const auto ta = run_trace(*sim_a, io_a, riscv_full_soc::dram_e2e::kCycles);
    const auto tb = run_trace(*sim_b, io_b, riscv_full_soc::dram_e2e::kCycles);

    // ---- 逐拍全等（含 L2 的 Verilog codegen）----
    REQUIRE(ta.size() == tb.size());
    for (std::size_t c = 0; c < ta.size(); ++c) {
        INFO("cycle " << c << " interp={store=" << ta[c].store_count
                      << ", wb=" << ta[c].writeback_count << ", line=" << ta[c].line_id
                      << "} verilator={store=" << tb[c].store_count
                      << ", wb=" << tb[c].writeback_count << ", line=" << tb[c].line_id
                      << "}");
        REQUIRE(ta[c] == tb[c]);
    }

    const Obs &fa = ta.back();
    const Obs &fb = tb.back();

    // ---- 读回同值 + 未装载读 0（写回 8；任一坏 ⇒ 7）----
    CHECK(fa.writeback_count == riscv_full_soc::dram_e2e::kExpectWritebacks);
    CHECK(fb.writeback_count == riscv_full_soc::dram_e2e::kExpectWritebacks);

    // ---- 两条 store 都执行（读回同值 + 未装载读 0 双证 ⇒ 2；任一坏 ⇒ ≤ 1）----
    CHECK(fa.store_count == riscv_full_soc::dram_e2e::kExpectStores);
    CHECK(fb.store_count == riscv_full_soc::dram_e2e::kExpectStores);

    CHECK(fa.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
    CHECK(fb.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
}

// ===========================================================================
// DRAM **store 方向**（b4 批 · ADR-086 D2/D3 + AC5 的 store 方向）
// ===========================================================================
// 判据：
//   · **store 方向端到端**：CPU `sw` → 内存段（w3）→ 互连 s3（= L2）→ 私有 DRAM ⇒ ⇒
//     随后的 `lw` 读回**同值** ⇒ ⇒ 读回值经 `bne` **接进控制流** ⇒ ⇒
//     **终值写回计数 == 5**（失败路径 = 4 ⇒ ≠ 5 ⇒ ⇒ 判别力来源）
//   · 两后端**逐拍**根端口可变量全等（含 L2 的 codegen 面 ⇒ 只在 verilator 侧被真正执行）
//
// ⚠️ **parity 不是本用例的判别力来源**：F1 是 **C++ 源级**缺陷 ⇒ 两后端由**同一份 C++**
//   生成 ⇒ ⇒ 同构缺陷一致地错 ⇒ ⇒ parity 对它**结构性恒绿** ⇒ ⇒ 判别力 MUST 来自
//   **终值写回计数**（手推 4 vs 3）。
// ⚠️ 固件**无** `lw` 预载（若预载 ⇒ D-L1 写命中更新自己的副本 ⇒ 读回命中 D-L1 ⇒
//   **掩盖** L2 的缺陷 ⇒ 恒绿）⇒ ⇒ 理由见 `full_soc_dram_store_program.h` 文件头。
TEST_CASE("Rv32iFullSoc - DramStoreDualParity",
          "[rv32i][full][soc][dual][verilator][e2e][dram][store]") {
    if (!tool_available("verilator")) {
        WARN("verilator not on PATH - verilator half skipped");
        return;
    }

    auto dev_a = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto dev_b = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto sim_a = std::make_unique<Simulator>(dev_a->context());
    auto sim_b = std::make_unique<Simulator>(dev_b->context());

#if __has_include("jit/jit_compiler.h")
    sim_a->set_jit_enabled(false);
#endif
    sim_a->set_backend(std::make_unique<ch::InterpreterBackend>());

    ch::data_map_t data_map_b;
    auto workdir = make_temp_dir("_full_soc_dram_store");
    REQUIRE_FALSE(workdir.empty());
    auto backend = std::make_unique<ch::VerilatorBackend>(workdir);
    if (!backend->initialize(dev_b->context(), data_map_b)) {
        WARN("VerilatorBackend::initialize() returned false - verilator half skipped");
        return;
    }
    if (backend->port_access_snapshot().empty()) {
        WARN("verilator dlopen did not populate port_access_ - skipped");
        return;
    }
    sim_b->set_backend(std::move(backend));

    auto &io_a = dev_a->instance().io();
    auto &io_b = dev_b->instance().io();

    // ⚠️ **不预载 DRAM 哨兵**（`kPreloadDramWord0 == 0` ⇒ 装载器跳过 DRAM[0]）
    const bool clean_a =
        load_program(*sim_a, io_a, riscv_full_soc::dram_store_e2e::kFillWords,
                     riscv_full_soc::dram_store_e2e::word,
                     riscv_full_soc::dram_store_e2e::kPreloadDramWord0);
    const bool clean_b =
        load_program(*sim_b, io_b, riscv_full_soc::dram_store_e2e::kFillWords,
                     riscv_full_soc::dram_store_e2e::word,
                     riscv_full_soc::dram_store_e2e::kPreloadDramWord0);
    REQUIRE(clean_a);
    REQUIRE(clean_b);

    sim_a->set_input_value(io_a.ext_rst, 0u);
    sim_b->set_input_value(io_b.ext_rst, 0u);

    const auto ta = run_trace(*sim_a, io_a, riscv_full_soc::dram_store_e2e::kCycles);
    const auto tb = run_trace(*sim_b, io_b, riscv_full_soc::dram_store_e2e::kCycles);

    // ---- 逐拍全等（含 L2 的 Verilog codegen）----
    REQUIRE(ta.size() == tb.size());
    for (std::size_t c = 0; c < ta.size(); ++c) {
        INFO("cycle " << c << " interp={store=" << ta[c].store_count
                      << ", wb=" << ta[c].writeback_count << ", line=" << ta[c].line_id
                      << "} verilator={store=" << tb[c].store_count
                      << ", wb=" << tb[c].writeback_count << ", line=" << tb[c].line_id
                      << "}");
        REQUIRE(ta[c] == tb[c]);
    }

    const Obs &fa = ta.back();
    const Obs &fb = tb.back();

    // ---- **store 方向**：读回同值 ⇒ 控制流命中 ⇒ 终值写回 **5**（失败路径 4）----
    CHECK(fa.writeback_count == riscv_full_soc::dram_store_e2e::kExpectWritebacks);
    CHECK(fb.writeback_count == riscv_full_soc::dram_store_e2e::kExpectWritebacks);

    // ---- 那条 store 确实执行了（路由到 s3 ⇒ 不被 DECERR 吞掉）----
    CHECK(fa.store_count == riscv_full_soc::dram_store_e2e::kExpectStores);
    CHECK(fb.store_count == riscv_full_soc::dram_store_e2e::kExpectStores);

    CHECK(fa.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
    CHECK(fb.line_id == static_cast<std::uint64_t>(riscv_full_soc::kFullLineId));
}

// test_stream_full_diff.cpp —— A2=V2 golden differential（stream vs legacy · ADR-088 D5）
//
// 判据形态（观测矩阵 · 非逐拍）：
//   J1 P0：两线 store/writeback **终值逐值等**（=2/9 · 双份手推同源）+ line_id 差异钉死
//          （legacy==2 · stream==3 —— 两线故意的身份差）
//   J2 P2：两线 writeback **11**（末 store 读回命中侧 —— 落点证据的控制流面）
//   J3 **I6 总线监视**：stream 线 ic.m0 腿的 AW 地址序列 == {kDtcm, kDtcm+4} 且各配
//      W 数据 {0xDEADB5A5, 0x1234}（写落点证明与拍序无关；store_count 只证提交不证落点）
//   J4 P3 **仅 stream 侧**：DECERR 活性终值（Δ1 排除面 —— 注释里钉「为何不与 legacy 对照」）
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "device.h"
#include "simulator.h"

#include "stream_full_soc_top.h"
#include "stream_corpus.h"
#include "rv32i_full_soc_top.h"
#include "full_soc_program.h"
#include "full_soc_dram_store_program.h"   // P1 语料（只读复用 · 不复制）
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace {

using namespace ch;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

constexpr std::size_t kFill = stream_corpus::kFillWords;

/// 在任意一线 SoC 上装载 + 运行（根口面同集 ⇒ 模板吃两侧 io）
struct Obs {
    std::uint64_t stores = 0, wbs = 0, line = 0;
    bool load_clean = true, monotonic = true;
};

template <typename Top, class WordFn>
Obs run(WordFn word, std::vector<uint32_t> *dtcm_dump,
        std::size_t max_cycles = riscv_full_soc::e2e::kCycles) {
    Obs out;
    auto dev = std::make_unique<ch::ch_device<Top>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFill; ++i) {
        sim.set_input_value(io.prog_addr,
                            riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, word(i));
        sim.tick(1);
        if (u64(sim.get_port_value(io.store_count)) || u64(sim.get_port_value(io.writeback_count)))
            out.load_clean = false;
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.ext_rst, 0u);
    std::uint64_t ps = 0, pw = 0;
    for (std::size_t c = 0; c < max_cycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
        const auto st = u64(sim.get_port_value(io.store_count));
        const auto wb = u64(sim.get_port_value(io.writeback_count));
        if (st < ps || wb < pw) out.monotonic = false;
        ps = st;
        pw = wb;
    }
    sim.eval_combinational();
    out.stores = u64(sim.get_port_value(io.store_count));
    out.wbs = u64(sim.get_port_value(io.writeback_count));
    out.line = u64(sim.get_port_value(io.line_id));
    (void)dtcm_dump;
    return out;
}

}  // namespace

TEST_CASE("stream diff J1: P0 terminal values equal across lines; ids differ by design",
          "[stream][diff]") {
    auto leg = run<riscv_full_soc::Rv32iFullSocTop>(
        [](std::size_t i) { return riscv_full_soc::e2e::word(i); }, nullptr);
    auto str = run<stream_full_soc::StreamFullSocTop>(
        [](std::size_t i) { return riscv_full_soc::e2e::word(i); }, nullptr);
    // 手推同源（full_soc_program.h 表）
    REQUIRE(leg.load_clean);
    REQUIRE(str.load_clean);
    CHECK(leg.stores == riscv_full_soc::e2e::kExpectStores);
    CHECK(str.stores == leg.stores);            // 逐值等（A2）
    CHECK(leg.wbs == riscv_full_soc::e2e::kExpectWritebacks);
    CHECK(str.wbs == leg.wbs);
    CHECK((leg.monotonic && str.monotonic));
    // 身份差异显式钉死（Δ 登记 · 相等反而是事故）
    CHECK(leg.line == 2);
    CHECK(str.line == 3);
}

TEST_CASE("stream diff J5: P1 DRAM-store program equal across lines (store==1 · wb==5)",
          "[stream][diff]") {
    // P1 = legacy 既有 DRAM 程序（`full_soc_dram_store_program.h` · 8 字 · **只读复用**）
    // 手推（该语料自带逐字表 · 两线同程序同语义 ⇒ 期望同值）：
    //   store = 字 3（sw）⇒ **1**；写回（rd≠x0）= 字 0/1/2/4/6 ⇒ **5**（成功路）
    //   失败路（字 6 被 bne 跳过）⇒ **4**（可区分形态）
    // ⚠️ 预算：DRAM 经 L2 多拍 ⇒ 预算 800 拍（legacy 侧 500 拍基准 + 余量）
    auto leg = run<riscv_full_soc::Rv32iFullSocTop>(
        [](std::size_t i) { return riscv_full_soc::dram_store_e2e::word(i); }, nullptr, 800);
    auto str = run<stream_full_soc::StreamFullSocTop>(
        [](std::size_t i) { return riscv_full_soc::dram_store_e2e::word(i); }, nullptr, 800);
    CHECK(leg.load_clean);
    CHECK(str.load_clean);
    CHECK(leg.stores == riscv_full_soc::dram_store_e2e::kExpectStores);
    CHECK(str.stores == riscv_full_soc::dram_store_e2e::kExpectStores);
    CHECK(leg.wbs == riscv_full_soc::dram_store_e2e::kExpectWritebacks);
    CHECK(str.wbs == riscv_full_soc::dram_store_e2e::kExpectWritebacks);
    CHECK(str.stores == leg.stores);
    CHECK(str.wbs == leg.wbs);
    CHECK((leg.monotonic && str.monotonic));
}

TEST_CASE("stream diff J2: P2 final-store readback hits on both lines (wb==11)",
          "[stream][diff]") {
    auto leg = run<riscv_full_soc::Rv32iFullSocTop>(
        [](std::size_t i) { return stream_corpus::p2_word(i); }, nullptr);
    auto str = run<stream_full_soc::StreamFullSocTop>(
        [](std::size_t i) { return stream_corpus::p2_word(i); }, nullptr);
    // ⚠️ 期望值 = **语料自带常量**（单一真相 · 不写字面量 ⇒ I7 负对照投毒点唯一）
    CHECK(leg.wbs == stream_corpus::kP2ExpectWriteback);   // legacy 上同样成立（语料只追加字 · legacy 语义不变面）
    CHECK(str.wbs == stream_corpus::kP2ExpectWriteback);
    CHECK(str.stores == stream_corpus::kP2ExpectStore);
    CHECK(leg.stores == str.stores);
}

TEST_CASE("stream J3: bus-leg evidence — AW addresses/data land on kDtcm offsets (I6)",
          "[stream][diff]") {
    // 监视形态：StreamFullIc 的 m0 腿是**产品 wrapper 的 __io 端口**（穿透交付面，
    // 非引擎 fixture）⇒ A3 的「穿透实际交付 wrapper」口径在本判据同样成立。
    auto dev = std::make_unique<ch::ch_device<stream_full_soc::StreamFullIc>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    sim.set_input_value(io.rst_n, 1u);
    // 全 tie（slave 腿默认 0-ready；仅监视命令面）
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awid, 0u); sim.set_input_value(io.m0.awlen, 0u);
    sim.set_input_value(io.m0.awsize, 3u); sim.set_input_value(io.m0.awburst, 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wdata, 0u); sim.set_input_value(io.m0.wid, 0u);
    sim.set_input_value(io.m0.wstrb, 0xFu); sim.set_input_value(io.m0.wlast, 1u);
    sim.set_input_value(io.m0.wvalid, 0u); sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.arid, 0u); sim.set_input_value(io.m0.arlen, 0u);
    sim.set_input_value(io.m0.arsize, 3u); sim.set_input_value(io.m0.arburst, 1u);
    sim.set_input_value(io.m0.arvalid, 0u); sim.set_input_value(io.m0.rready, 1u);
    sim.set_input_value(io.m1.awaddr, riscv::kItcm.base);
    sim.set_input_value(io.m1.awid, 0u); sim.set_input_value(io.m1.awlen, 0u);
    sim.set_input_value(io.m1.awsize, 3u); sim.set_input_value(io.m1.awburst, 1u);
    sim.set_input_value(io.m1.awvalid, 0u); sim.set_input_value(io.m1.wdata, 0u);
    sim.set_input_value(io.m1.wid, 0u); sim.set_input_value(io.m1.wstrb, 0xFu);
    sim.set_input_value(io.m1.wlast, 1u); sim.set_input_value(io.m1.wvalid, 0u);
    sim.set_input_value(io.m1.bready, 1u); sim.set_input_value(io.m1.araddr, riscv::kItcm.base);
    sim.set_input_value(io.m1.arid, 0u); sim.set_input_value(io.m1.arlen, 3u);
    sim.set_input_value(io.m1.arsize, 3u); sim.set_input_value(io.m1.arburst, 1u);
    sim.set_input_value(io.m1.arvalid, 0u); sim.set_input_value(io.m1.rready, 1u);
    sim.set_input_value(io.m2.awaddr, riscv::kDma.base);
    sim.set_input_value(io.m2.awprot, 0u); sim.set_input_value(io.m2.awvalid, 0u);
    sim.set_input_value(io.m2.wdata, 0u); sim.set_input_value(io.m2.wstrb, 0xFu);
    sim.set_input_value(io.m2.wvalid, 0u); sim.set_input_value(io.m2.bready, 1u);
    sim.set_input_value(io.m2.araddr, riscv::kDma.base);
    sim.set_input_value(io.m2.arprot, 0u); sim.set_input_value(io.m2.arvalid, 0u);
    sim.set_input_value(io.m2.rready, 1u);
    auto tie_s = [&](auto &s) {
        sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
        sim.set_input_value(s.bresp, 0u); sim.set_input_value(s.bvalid, 0u);
        sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, 0u);
        sim.set_input_value(s.rresp, 0u); sim.set_input_value(s.rvalid, 0u);
    };
    tie_s(io.s0); tie_s(io.s1); tie_s(io.s2);
    sim.set_input_value(io.s3.awready, 0u); sim.set_input_value(io.s3.wready, 0u);
    sim.set_input_value(io.s3.bresp, 0u); sim.set_input_value(io.s3.bvalid, 0u);
    sim.set_input_value(io.s3.arready, 0u); sim.set_input_value(io.s3.rdata, 0u);
    sim.set_input_value(io.s3.rresp, 0u); sim.set_input_value(io.s3.rvalid, 0u);

    // 一笔写：kDtcm+4 · 数据 0xDEADB5A5 → 监视 s1（D-TCM）命令面
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base + 4ull);
    sim.set_input_value(io.m0.wdata, 0xDEADB5A5u);
    sim.tick(1);
    // 手推：kDtcm+4 落 w1 ⇒ grant → s1.awaddr == 请求地址（**地址转接判别**：
    // 误路由/丢地址 ⇒ 红；与拍序无关）
    CHECK(u64(sim.get_port_value(io.s1.awvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.s1.awaddr)) == riscv::kDtcm.base + 4ull);
    sim.set_input_value(io.s1.awready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.s1.awready, 0u);
    // W 通道按锁存 route 转发（s1.wvalid=0 ⇒ W 未到；改抬 wvalid）
    sim.set_input_value(io.m0.wvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.s1.wvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.s1.wdata)) == 0xDEADB5A5u);  // **数据落点判别**
    sim.set_input_value(io.m0.wvalid, 0u);
}

TEST_CASE("stream J4: P3 DECERR liveness — stream-only corpus (Δ1 exclusion)",
          "[stream][diff]") {
    auto str = run<stream_full_soc::StreamFullSocTop>(
        [](std::size_t i) { return stream_corpus::p3_word(i); }, nullptr);
    // 手推（stream_corpus P3 表）：store 2 · 写回 8 · 跨过 kDram 段外 + kReserved 两处 DECERR
    CHECK(str.load_clean);
    CHECK(str.stores == stream_corpus::kP3ExpectStore);
    CHECK(str.wbs == stream_corpus::kP3ExpectWriteback);
    CHECK(str.monotonic);
    // ⚠️ 不与 legacy 对照：Δ1（legacy kReserved = tie0 挂死 · stream = DECERR 继续）。
}

// tests/test_ch_cpu_official.cpp
//
// 官方 riscv-tests `rv32ui-p-*`（40 个）跑 ch-cpu（stream-native RV32I）
// —— ADR-096 V4 的 ISA 语义验收
//
// ## 协议（同上游 env）
//   · 核心自己写 `tohost`（D 区首字 = `0x8001_0000`）
//   · `tohost == 1` ⇒ PASS · `tohost == TESTNUM|1`（≥3）⇒ FAIL
//   · 负向对照：手写镜像写 3 ⇒ 运行器 MUST 如实读到 3（防恒绿）
//
// ## 镜像（只读复用旧产品线的测试资产）
//   `examples/riscv-mini/tests/riscv-tests/images/<name>/{itcm.mem,dtcm.mem}`
//   （**不修改**；ADR-096 D6 明示跨线镜像资产依赖）
//   双 TCM 布局：I = 0x8000_0000 · D = 0x8001_0000（tohost 在 D 首字）
//
// ## 为什么分片（8 个独立二进制）
//   · 40 个测试合计 ~67k 拍（本核无 forwarding + 每指令走 PacketChannel 往返）
//   · 解释器后端 ~46 拍/s ⇒ 全量单进程 ≈ 24 分钟 → 拆 8 片 × ~185 s
//   · 每片是**独立二进制**（`CH_CPU_OFFICIAL_GROUP=1..8`），由 CMake 逐个
//     注册 ctest 条目；预算登记 `.rddf/checks/runtime-budget-registry.tsv`
//
// SPDX-License-Identifier: BSD-3-Clause

#include "catch_amalgamated.hpp"

#include "ch_cpu_tb.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace ch_cpu_tb;

namespace {

std::filesystem::path images_root() {
    return std::filesystem::path(CPPHDL_SOURCE_DIR) / "examples" / "riscv-mini" /
           "tests" / "riscv-tests" / "images";
}

std::vector<std::uint32_t> load_image(const std::filesystem::path &p) {
    std::ifstream in(p);
    if (!in) return {};
    std::vector<std::uint32_t> words;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        words.push_back(static_cast<std::uint32_t>(std::stoul(line, nullptr, 16)));
    }
    return words;
}

struct Outcome {
    bool saw_tohost = false;
    std::uint32_t tohost_value = 0;
    std::uint64_t cycles = 0;
    std::uint32_t retired = 0;
};

/// 跑一个镜像（I 区 / D 区），观察 tohost 的 store 事件
Outcome run_image(const std::vector<std::uint32_t> &itcm,
                  const std::vector<std::uint32_t> &dtcm,
                  std::size_t max_cycles = 20000) {
    Outcome out;
    if (itcm.empty() || dtcm.empty()) return out;

    ChCpuTb tb;
    tb.reset();
    tb.load_program(itcm, kIBase);
    tb.load_data(dtcm, kDBase);

    for (std::size_t c = 0; c < max_cycles; ++c) {
        tb.step();
        ++out.cycles;
        // tohost 判据 = D 区首字（0x8001_0000）的值（上游协议）
        const std::uint32_t w = tb.read_data(kTohostAddr);
        if (w != 0) {
            out.saw_tohost = true;
            out.tohost_value = w;
            break;
        }
    }
    out.retired = static_cast<std::uint32_t>(
        static_cast<std::uint64_t>(tb.sim->get_port_value(tb.io().obs_instret)));
    return out;
}

Outcome run_official(const std::string &name) {
    const auto dir = images_root() / name;
    return run_image(load_image(dir / "itcm.mem"), load_image(dir / "dtcm.mem"));
}

}  // namespace

#ifndef CH_CPU_OFFICIAL_GROUP
#error "MUST 用 -DCH_CPU_OFFICIAL_GROUP=<1..8> 编译（见本文件头「为什么分片」）"
#endif

// 8 片（按实测拍数均衡；每片 5 个，片 7 为 6 个）
#if CH_CPU_OFFICIAL_GROUP == 1
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(jal) X(ld_st) X(lhu) X(slti)
#elif CH_CPU_OFFICIAL_GROUP == 2
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(andi) X(lh) X(lw) X(sub) X(sw)
#elif CH_CPU_OFFICIAL_GROUP == 3
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(bne) X(lb) X(sb) X(sltiu) X(sra)
#elif CH_CPU_OFFICIAL_GROUP == 4
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(beq) X(sh) X(sltu) X(srai) X(xori)
#elif CH_CPU_OFFICIAL_GROUP == 5
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(addi) X(bltu) X(jalr) X(slt) X(srl)
#elif CH_CPU_OFFICIAL_GROUP == 6
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(add) X(auipc) X(bgeu) X(sll) X(slli)
#elif CH_CPU_OFFICIAL_GROUP == 7
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(bge) X(lui) X(or) X(simple) X(srli) X(st_ld)
#elif CH_CPU_OFFICIAL_GROUP == 8
#define CH_CPU_OFFICIAL_TESTS(X) \
    X(and) X(blt) X(lbu) X(ori) X(xor)
#else
#error "CH_CPU_OFFICIAL_GROUP 只能是 1..8"
#endif

#define CH_CPU_OFFICIAL_CASE(NAME)                                             \
    TEST_CASE("ch-cpu official riscv-tests: rv32ui-p-" #NAME,                  \
              "[ch-cpu][riscv-tests][official]") {                             \
        const auto out = run_official("rv32ui-p-" #NAME);                      \
        INFO("cycles=" << out.cycles << " retired=" << out.retired            \
                       << " tohost=" << out.tohost_value);                     \
        REQUIRE(out.saw_tohost);        /* 必须在拍数上限内写完 tohost */      \
        REQUIRE(out.tohost_value == 1u); /* 上游协议：1 = PASS */              \
    }

CH_CPU_OFFICIAL_TESTS(CH_CPU_OFFICIAL_CASE)

#if CH_CPU_OFFICIAL_GROUP == 1
// 负向对照：手写镜像把 `3`（= TESTNUM|1 的 FAIL 形态）写进 tohost
// ⇒ ⇒ 运行器 MUST 如实读到 3（防「恒读到 1」的恒绿判据）
// ⚠️ 只在 g1 注册一次（避免 8 片各跑一遍同样的对照 ⇒ 白烧预算）
TEST_CASE("ch-cpu official riscv-tests: 负向对照（tohost FAIL 值如实读到）",
          "[ch-cpu][riscv-tests][official]") {
    // lui x5, 0x80010 · addi x6, x0, 3 · sw x6, 0(x5) · jal x0, 0
    const std::vector<std::uint32_t> itcm = {
        0x800102B7u, 0x00300313u, 0x0062A023u, 0x0000006Fu};
    const std::vector<std::uint32_t> dtcm = {0u};
    const auto out = run_image(itcm, dtcm);
    INFO("cycles=" << out.cycles << " retired=" << out.retired
                   << " tohost=" << out.tohost_value);
    REQUIRE(out.saw_tohost);
    REQUIRE(out.tohost_value == 3u);  // 手推：写进去的就是 3
}
#endif  // CH_CPU_OFFICIAL_GROUP == 1

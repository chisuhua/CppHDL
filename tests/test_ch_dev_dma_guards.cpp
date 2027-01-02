// tests/test_ch_dev_dma_guards.cpp
//
// ADR-107 V1 静态判据：端口封闭清单 / 结构约束 / 无通用双面基类头 /
// 无 SoC 基址字面量。与 `test_ch_dev_periph_guards.cpp` 同型。
// ⚠ 测试注释不写带 `rst_n` 的组件类名（用「DMA 本体」角色名）。

#include "catch_amalgamated.hpp"
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::string read_file_dma(const fs::path &p) {
    std::ifstream in(p);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static bool contains_dma(const std::string &hay, const std::string &needle) {
    return hay.find(needle) != std::string::npos;
}

static std::string find_repo_root_dma() {
    for (auto p : {fs::path(".."), fs::path("../.."), fs::path(".")}) {
        if (fs::exists(p / "include/ch-dev/ch_dev_slave_core.h"))
            return fs::weakly_canonical(p).string();
    }
    fs::path f(__FILE__);
    return fs::weakly_canonical(f.parent_path().parent_path()).string();
}

// 提取 `__io( ... )` 块内所有 `"..."` 的标识名
static std::set<std::string> io_ident_set(const std::string &src) {
    std::set<std::string> out;
    const auto pos = src.find("__io(");
    REQUIRE(pos != std::string::npos);
    std::size_t i = pos + 5;
    int depth = 1;
    std::string block;
    while (i < src.size() && depth > 0) {
        const char c = src[i];
        if (c == '(') ++depth;
        if (c == ')') --depth;
        if (depth > 0) block.push_back(c);
        ++i;
    }
    std::size_t q = 0;
    while ((q = block.find('"', q)) != std::string::npos) {
        const auto e = block.find('"', q + 1);
        if (e == std::string::npos) break;
        out.insert(block.substr(q + 1, e - q - 1));
        q = e + 1;
    }
    return out;
}

TEST_CASE("ch-dev dma V1: port closed-list and structure guards",
          "[ch_dev][dma][guards][v1]") {
    const fs::path root = find_repo_root_dma();
    const fs::path dev = root / "include/ch-dev";
    const fs::path p = dev / "peripherals/ch_dma.h";
    REQUIRE(fs::exists(p));
    const std::string s = read_file_dma(p);

    // 组件存在 + 继承 Component（不继承任何通用双面基类）
    CHECK(contains_dma(s, "class ChDma"));
    CHECK(contains_dma(s, "public ch::Component"));
    CHECK_FALSE(contains_dma(s, "class ChDma : public ch::Module"));

    // `__io` 成员集合 == {rst_n, up_, down_, irq}
    const std::set<std::string> expected_io = {"rst_n", "up_", "down_", "irq"};
    CHECK(io_ident_set(s) == expected_io);

    // 无 RegBlock / 无寄存器 DSL / 无 AXI4 端口面 / 无裸线控制面
    CHECK_FALSE(contains_dma(s, "ChMemMappedRegBlock"));
    CHECK_FALSE(contains_dma(s, "ChRegSpec"));
    CHECK_FALSE(contains_dma(s, "RegEntry"));
    CHECK_FALSE(contains_dma(s, "axi4/"));
    CHECK_FALSE(contains_dma(s, "reg_start"));
    CHECK_FALSE(contains_dma(s, "status_busy"));
    CHECK_FALSE(contains_dma(s, "awaddr"));
    CHECK_FALSE(contains_dma(s, "araddr"));

    // 复用共享骨架（不重复创建协议 FSM）
    CHECK(contains_dma(s, "#include \"ch-dev/ch_dev_slave_core.h\""));
    CHECK(contains_dma(s, "ChDevSlaveCore"));
    CHECK(contains_dma(s, "core.step("));
    CHECK(contains_dma(s, "drive_up_from_core"));

    // 无 SoC 基址字面量 / 无 riscv:: 引用
    CHECK_FALSE(contains_dma(s, "riscv::"));
    CHECK_FALSE(contains_dma(s, "0x8010"));
    CHECK_FALSE(contains_dma(s, "0x8000"));
    CHECK_FALSE(contains_dma(s, "0x10000000"));

    // 无通用双面设备基类/框架头：include/ch-dev 顶层头文件集合封闭
    std::set<std::string> top_headers;
    for (auto &e : fs::directory_iterator(dev)) {
        if (!e.is_regular_file()) continue;
        if (e.path().extension() == ".h") top_headers.insert(e.path().filename().string());
    }
    const std::set<std::string> expected_top = {
        "ch_dev_common.h", "ch_dev_slave_core.h", "ch_mem_mapped_ram_slave.h",
        "ch_mem_mapped_reg_block.h"};
    CHECK(top_headers == expected_top);
}

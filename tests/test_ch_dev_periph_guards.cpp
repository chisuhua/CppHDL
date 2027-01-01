// tests/test_ch_dev_periph_guards.cpp
//
// ADR-106 V1 静态判据（端口封闭清单 / 结构约束 / 委托收敛）。
// 说明：注释只用角色名（不写带 `rst_n` 的组件类名），避免触发 verify_rst_n_wiring 文本误判。

#include "catch_amalgamated.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::string read_file(const fs::path &p) {
    std::ifstream in(p);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static bool contains(const std::string &hay, const std::string &needle) {
    return hay.find(needle) != std::string::npos;
}

static std::string find_repo_root() {
    // 测试从 build/ 目录运行；源树在 .. 或由 CMake 注入。尝试常见位置。
    for (auto p : {fs::path(".."), fs::path("../.."), fs::path(".")}) {
        if (fs::exists(p / "include/ch-dev/ch_dev_slave_core.h"))
            return fs::weakly_canonical(p).string();
    }
    // 兜底：从 __FILE__ 回溯
    fs::path f(__FILE__);
    return fs::weakly_canonical(f.parent_path().parent_path()).string();
}

struct IpSpec {
    std::string file;
    std::string cls; // 用于存在性/静态断言检查（不在注释里重复）
    std::vector<std::string> must_ports;
    std::vector<std::string> must_not_ports;
};

TEST_CASE("ch-dev peripherals V1: port closed-list and structure guards", "[ch_dev][guards][v1]") {
    const fs::path root = find_repo_root();
    const fs::path dev = root / "include/ch-dev";
    const fs::path core = dev / "ch_dev_slave_core.h";
    const fs::path reg  = dev / "ch_mem_mapped_reg_block.h";

    REQUIRE(fs::exists(core));
    REQUIRE(fs::exists(reg));

    const std::string core_s = read_file(core);
    const std::string reg_s  = read_file(reg);

    // 骨架：非 Component、无 ch_in/ch_out 端口面
    CHECK_FALSE(contains(core_s, ": public ch::Component"));
    CHECK_FALSE(contains(core_s, "__io("));
    CHECK_FALSE(contains(core_s, "ch_in<"));
    CHECK_FALSE(contains(core_s, "ch_out<"));
    CHECK(contains(core_s, "class ChDevSlaveCore"));

    // RegBlock 收敛：委托骨架
    CHECK(contains(reg_s, "#include \"ch-dev/ch_dev_slave_core.h\""));
    CHECK(contains(reg_s, "ChDevSlaveCore"));
    CHECK(contains(reg_s, "core.step("));

    // 6 个外设 IP
    const std::vector<IpSpec> ips = {
        {"include/ch-dev/peripherals/ch_gpio.h", "ChGpio",
         {"rst_n", "up_", "gpio_out", "gpio_in", "gpio_dir", "irq"}, {}},
        {"include/ch-dev/peripherals/ch_uart.h", "ChUart",
         {"rst_n", "up_", "uart_tx", "uart_rx", "irq"}, {}},
        {"include/ch-dev/peripherals/ch_timer.h", "ChTimer",
         {"rst_n", "up_", "irq"}, {}},
        {"include/ch-dev/peripherals/ch_pwm.h", "ChPwm",
         {"rst_n", "up_", "pwm_out_0", "pwm_out_1", "pwm_out_2", "pwm_out_3", "irq"}, {}},
        {"include/ch-dev/peripherals/ch_i2c.h", "ChI2c",
         {"rst_n", "up_", "i2c_sda", "i2c_scl", "irq"},
         {"i2c_sda_in", "i2c_scl_in"}},
        {"include/ch-dev/peripherals/ch_spi.h", "ChSpi",
         {"rst_n", "up_", "spi_mosi", "spi_miso", "spi_sclk", "spi_cs", "irq"}, {}},
    };

    for (const auto &ip : ips) {
        const fs::path p = root / ip.file;
        REQUIRE(fs::exists(p));
        const std::string s = read_file(p);
        INFO(ip.file);

        CHECK(contains(s, "class " + ip.cls));
        CHECK(contains(s, "__io("));
        CHECK(contains(s, "up{\"up_\"}"));
        CHECK(contains(s, "rst_n{\"rst_n\"}"));

        // 无通用寄存器 DSL / 无 RegBlock 子实例
        CHECK_FALSE(contains(s, "ChMemMappedRegBlock"));
        CHECK_FALSE(contains(s, "ChRegSpec"));
        CHECK_FALSE(contains(s, "RegEntry"));

        // 无 AXI4-Lite 端口面
        CHECK_FALSE(contains(s, "awaddr"));
        CHECK_FALSE(contains(s, "araddr"));

        // 无 SoC 基地址字面量（0x1000_0000 / 0x8010_xxxx / 0x8000_0000 等）
        CHECK_FALSE(contains(s, "0x8010"));
        CHECK_FALSE(contains(s, "0x8000"));
        CHECK_FALSE(contains(s, "0x1000"));

        for (const auto &m : ip.must_ports) {
            INFO("must have port: " << m);
            CHECK(contains(s, "\"" + m + "\""));
        }
        for (const auto &nm : ip.must_not_ports) {
            INFO("must NOT have port: " << nm);
            CHECK_FALSE(contains(s, "\"" + nm + "\""));
        }
    }

    // ch-dev 目录整体无 SoC 基址字面量（含头文件）
    for (auto &entry : fs::recursive_directory_iterator(dev)) {
        if (!entry.is_regular_file()) continue;
        auto ext = entry.path().extension().string();
        if (ext != ".h" && ext != ".hpp") continue;
        const std::string hs = read_file(entry.path());
        INFO(entry.path().string());
        CHECK_FALSE(contains(hs, "0x8010"));
        CHECK_FALSE(contains(hs, "0x10000000")); // 作为字面量形式出现也禁止
    }
}

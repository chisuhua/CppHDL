// ⚠️⚠️ **路线 B（H 批）—— `chlib::priority_selector` / `round_robin_selector` 进双后端 parity**
// （2026-11-03）
//
// ## 为什么选这两个（而不是同文件的 `round_robin_arbiter`）
//
// `include/chlib/selector_arbiter.h` 里三个组合子，本批**只取两个干净的**：
//
// | 组合子 | 状态 | 理由 |
// |---|---|---|
// | `priority_selector` | ✅ 本批 | **纯组合**（无 `ch_reg`、无 C++ `if`）⇒ 语义确定 |
// | `round_robin_selector` | ✅ 本批 | 同上；**且有生产消费者**（`include/chlib/stream.h` 的 `stream_arbiter_round_robin` 调它） |
// | `round_robin_arbiter` | 🔴 **不做** | `UpdatePriority` 的 `if (result.valid)` **建图期求值** ⇒ 恒假 ⇒ **`next_ptr` 恒 0 ⇒ 不轮转**（实测）⇒ **带真缺陷** ⇒ ⇒ dual parity 会给缺陷**盖章** ⇒ ⇒ **先修缺陷再覆盖**（独立立项 `.rddf/improvements/selector-round-robin-not-rotating-2026-11.md`） |
//
// ## 4 问
//
// ① **重复**：`priority_selector` / `round_robin_selector` 在全仓 54 个 dual 文件里
//    **各出现 0 次** ⇒ 无重复。
// ② **判别力**：见下（6 条变异）⇒ **关键**：优先级方向与轮转起点**只有多位置位时
//    才可观测** ⇒ ⇒ 激励 MUST 含**多位同时置位**的向量（既有单后端测试也有这类向量）。
// ③ **与后端无关**：**否** —— 真跑仿真 + 读顶层端口，正是要对比两后端。
// ④ **值得新写**：既有 `tests/chlib/test_selector_priority.cpp`（4 用例）与
//    `tests/chlib/test_selector_round_robin.cpp`（2 用例）**全是裸 context**
//    （`ch_device=0`、无顶层端口）⇒ ⇒ 命中 **R6 排除项** ⇒ ⇒ **不可转换**
//    ⇒ ⇒ 必须新写（自带 wrapper DUT + 手推期望）。
//    ⚠️ 两个原文件 **MUST NOT 修改**。
//
// ## DUT 形态（wrapper）
//
// 两个组合子都是**函数式**（返回 result struct），**不是** `Component`
// ⇒ ⇒ 需要一层「端口 ↔ 结果字段」的适配 wrapper。
// ⚠️ **不是「DUT 复制」**：wrapper 只做适配，**被测的 `select` 链全部在库组件里**
// ⇒ ⇒ 测的就是生产代码本身。
//
// ## 期望值（**手推**，禁抄仿真输出）
//
// 模型（`/tmp/opencode/gen_selector_table.py`，独立 Python 实现）：
//
//     priority_selector<N>(request):
//         grant = 0 ; valid = false
//         for i in 0..N-1:                       ← 低位 → 高位
//             grant = (bit_i(request) and not valid) ? (1 << i) : grant
//             valid = bit_i(request) or valid
//         ⇒ grant = **最低**置位胜；valid = (request != 0)
//
//     round_robin_selector<N>(request, last_grant):   ← last_grant 是 one-hot
//         has_last  = last_grant != 0
//         last_idx  = onehot_to_binary(last_grant) if has_last else 0
//         start_pos = (last_idx + 1) % N
//         grant = 0 ; valid = false
//         for i in 0..N-1:
//             pos = (start_pos + i) % N          ← **环绕**扫描
//             grant = (bit_pos(request) and not valid) ? (1 << pos) : grant
//             valid = bit_pos(request) or valid
//
// ⚠️ **位宽自洽性**：`compute_idx_width(4)` = `bit_width(3)` = **2**
// ⇒ ⇒ 「2 位加减」在数值上**恒等于 mod 4** ⇒ ⇒ `(start_pos + i) % 4` 的环绕语义
// **无歧义**（无论加法结果被扩到 2 位还是 3 位，mod 4 的结果相同）。
//
// ### ⚠️ 判别力要害：**单位置位时两种语义给出同一个 grant**
//
// `priority_selector` 的「低位优先」**只有多位同时置位时才可观测**
// ⇒ ⇒ 激励 MUST 含 `0b1010`（⇒ grant `0b0010`）、`0b1111`（⇒ grant `0b0001`）。
// `round_robin_selector` 的「起点 = 上次授予位置 + 1」同理：
// `request=0b1111` + `last_grant=0b0001` ⇒ 起点 1 ⇒ grant `0b0010`
// ⇒ ⇒ 若把起点错写成恒 0 ⇒ grant 会是 `0b0001` ⇒ 转红。
//
// ### 激励
//
// `priority`（7 组）：0 / 单点位0 / 位1 / 位3 / **位1+位3** / **四位全置** / 位1+位2
// `round_robin`（10 组）：无请求 · 起点 0 的三种单点 · **起点 1** · **起点 2** ·
//                        **环绕（last=pos3 ⇒ 起点 0）** · **起点 1 + 全请求** ·
//                        **环绕扫描（start=2 ⇒ 扫 2,3,0,1）** · **再环绕（start=3）**
//
// ⚠️ **陷阱 T3**：body 参数里**花括号内的逗号**会被预处理器当参数分隔
//    ⇒ ⇒ 拍表放**文件作用域**。
// ⚠️ **判据（N2′）**：断言数(with verilator) == **2 ×** 断言数(interpreter-only)。
#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"
#include "external_tool_helpers.h"

#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "codegen_verilog.h"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace chlib;

namespace {

constexpr unsigned kN = 4;

// ── `priority_selector<4>` 的向量（request, grant, valid）──
struct PriorityCase {
    uint64_t request, grant, valid;
};
const PriorityCase kPriority[] = {
    {0b0000, 0b0000, 0},  // 无请求 ⇒ 无授予、无效
    {0b0001, 0b0001, 1},  // 单点位 0
    {0b0010, 0b0010, 1},  // 单点位 1
    {0b1000, 0b1000, 1},  // 单点位 3
    {0b1010, 0b0010, 1},  // ⚠️ 位1+位3 ⇒ **最低**置位（bit1）胜 ⇒ 判别「低位优先」
    {0b1111, 0b0001, 1},  // ⚠️ 四位全置 ⇒ bit0 胜
    {0b0110, 0b0010, 1},  // 位1+位2 ⇒ bit1 胜
};

// ── `round_robin_selector<4>` 的向量（request, last_grant, grant, valid）──
struct RoundRobinCase {
    uint64_t request, last_grant, grant, valid;
};
const RoundRobinCase kRoundRobin[] = {
    {0b0000, 0b0000, 0b0000, 0},  // 无请求
    {0b0001, 0b0000, 0b0001, 1},  // 无上次 ⇒ 起点 0 ⇒ 位 0
    {0b0010, 0b0000, 0b0010, 1},  // 无上次 ⇒ 起点 0 ⇒ 扫到位 1
    {0b0100, 0b0000, 0b0100, 1},  // 无上次 ⇒ 起点 0 ⇒ 扫到位 2
    {0b0010, 0b0001, 0b0010, 1},  // last=pos0 ⇒ 起点 1
    {0b0100, 0b0010, 0b0100, 1},  // last=pos1 ⇒ 起点 2
    {0b0001, 0b1000, 0b0001, 1},  // ⚠️ last=pos3 ⇒ 起点 (3+1)%4 = 0（**环绕**）
    {0b1111, 0b0001, 0b0010, 1},  // ⚠️ last=pos0 ⇒ 起点 1 ⇒ 首个置位是 pos1
    {0b1001, 0b0010, 0b1000, 1},  // ⚠️ last=pos1 ⇒ 起点 2 ⇒ 扫 2,3,0,1 ⇒ pos3
    {0b0110, 0b0100, 0b0010, 1},  // ⚠️ last=pos2 ⇒ 起点 3 ⇒ 扫 3,0,1,2 ⇒ pos1
};

// ---------------------------------------------------------------------------
// DUT Ⓐ：`priority_selector<4>`
// ---------------------------------------------------------------------------
class PrioritySelectorDut : public ch::Component {
public:
    __io(ch_in<ch_uint<kN>> request;
         ch_out<ch_uint<kN>> grant;
         ch_out<ch_bool> valid;)

    PrioritySelectorDut(ch::Component *parent = nullptr,
                        const std::string &name = "priority_selector_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_uint<kN> req(io().request.impl());
        auto r = priority_selector<kN>(req);
        io().grant = r.grant;
        io().valid = r.valid;
    }
};

// ---------------------------------------------------------------------------
// DUT Ⓑ：`round_robin_selector<4>`
// ---------------------------------------------------------------------------
class RoundRobinSelectorDut : public ch::Component {
public:
    __io(ch_in<ch_uint<kN>> request;
         ch_in<ch_uint<kN>> last_grant;
         ch_out<ch_uint<kN>> grant;
         ch_out<ch_bool> valid;)

    RoundRobinSelectorDut(ch::Component *parent = nullptr,
                          const std::string &name = "round_robin_selector_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_uint<kN> req(io().request.impl());
        ch_uint<kN> last(io().last_grant.impl());
        auto r = round_robin_selector<kN>(req, last);
        io().grant = r.grant;
        io().valid = r.valid;
    }
};

// ---------------------------------------------------------------------------
// DUT Ⓒ：`round_robin_selector<1>`（N=1 退化形态）
//
// ⚠️ 为什么需要它（C1 缺口 · 2026-12-11）：`src/codegen_verilog.cpp::print_bit_select`
//   对 **1 位 lhs** 有特判（Verilog 里标量**不可**位选 ⇒ 印 `x[0]` 是硬语法错误，
//   verilator 报 "Illegal bit or array select"）。该特判此前**零单测覆盖** ——
//   既有 `round_robin_selector` 用例全是 N = 4/5/6/8，1 位位选只在
//   `examples/stream-riscv-mini` 的 `EngineMS<1,1>` 路径间接触发。
// ---------------------------------------------------------------------------
constexpr unsigned kN1 = 1;

class RoundRobinSelector1Dut : public ch::Component {
public:
    __io(ch_in<ch_uint<kN1>> request;
         ch_in<ch_uint<kN1>> last_grant;
         ch_out<ch_uint<kN1>> grant;
         ch_out<ch_bool> valid;)

    RoundRobinSelector1Dut(ch::Component *parent = nullptr,
                           const std::string &name = "round_robin_selector1_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_uint<kN1> req(io().request.impl());
        ch_uint<kN1> last(io().last_grant.impl());
        auto r = round_robin_selector<kN1>(req, last);
        io().grant = r.grant;
        io().valid = r.valid;
    }
};

// ── `round_robin_selector<1>` 的手推期望（**禁抄仿真输出**）──
//
// N=1 ⇒ `compute_idx_width(1)` = 1（`include/lnode/literal_ext.h:19`）
// ⇒ `start_pos = (last_idx + 1) % 1` = **恒 0**（任何数 mod 1 = 0）
// ⇒ 循环只剩 pos 0 一项 ⇒ `req_at_pos_0 = bit_select(request, 0)` = `request` 本身
//   （1 位量的唯一合法索引是 0 ⇒ 位选恒等）
// ⇒ `grant = request ? 1 : 0` · `valid = request ? 1 : 0`
// ⇒ ⇒ **`last_grant` 对结果无影响**（这是 N=1 的退化语义，值得显式钉住）
const RoundRobinCase kRoundRobin1[] = {
    {0b0, 0b0, 0b0, 0},  // 无请求 ⇒ 无授予、无效
    {0b1, 0b0, 0b1, 1},  // 有请求 · 无上次 ⇒ 起点 0 ⇒ 授予位 0
    {0b1, 0b1, 0b1, 1},  // 有请求 · 上次=位 0 ⇒ 起点 (0+1)%1 = 0 ⇒ 仍授予位 0
    {0b0, 0b1, 0b0, 0},  // ⚠️ 无请求 · 上次=位 0 ⇒ 起点 0 但位 0 无请求 ⇒ 无效
                         //    （N=1 时「扫一圈」也只有位 0 ⇒ 无回退候选）
};

// ---------------------------------------------------------------------------
// 产物面扫描辅助（**不依赖 verilator** ⇒ 恒可执行）
// ---------------------------------------------------------------------------

std::string slurp(const std::string &path) {
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string unique_temp_verilog_path(const std::string &tag) {
    return (std::filesystem::temp_directory_path() /
            ("test_selector_bit_select_" + tag + "_" +
             std::to_string(::getpid()) + ".v"))
        .string();
}

/// 产物里**有显式位宽**的信号名集合（`logic [N:0] x;` / `input [N:0] x,` / `output [N:0] x`）。
///
/// ⚠️ **必须同时收端口**：顶层端口的位宽写在 module header（`input  top_x,` /
/// `input  [3:0] top_y,`），没有 `logic` 声明行 ⇒ 只看 `logic` 会漏掉端口
/// ⇒ ⇒ 「1 位端口被位选」这条正是被测形态（实测漏判过一次）。
std::set<std::string> ranged_signal_decls(const std::string &verilog) {
    static const std::regex logic_re(
        R"RX(^\s*logic\s*\[[^\]]+\]\s+([A-Za-z_][A-Za-z0-9_]*))RX");
    static const std::regex port_re(
        R"RX(^\s*(?:input|output)\s*\[[^\]]+\]\s+([A-Za-z_][A-Za-z0-9_]*))RX");
    std::set<std::string> out;
    std::istringstream iss(verilog);
    std::string line;
    while (std::getline(iss, line)) {
        std::smatch m;
        if (std::regex_search(line, m, logic_re) ||
            std::regex_search(line, m, port_re)) {
            out.insert(m[1].str());
        }
    }
    return out;
}

/// `assign <lhs> = <rhs>;` 行里，rhs 对某标识符取下标（`name[...]`）的次数。
/// 返回 (被索引标识符 → 次数)，按名字排序后的 vector 便于断言输出。
std::vector<std::pair<std::string, int>>
assign_index_uses(const std::string &verilog) {
    static const std::regex assign_re(
        R"RX(^\s*assign\s+[A-Za-z_][A-Za-z0-9_]*\s*=\s*(.+?);\s*$)RX");
    static const std::regex idx_re(R"RX(([A-Za-z_][A-Za-z0-9_]*)\s*\[)RX");
    std::map<std::string, int> counts;
    std::istringstream iss(verilog);
    std::string line;
    while (std::getline(iss, line)) {
        auto comment = line.find("//");
        if (comment != std::string::npos) line.erase(comment);
        std::smatch m;
        if (!std::regex_search(line, m, assign_re)) continue;
        const std::string rhs = m[1].str();
        for (auto it = std::sregex_iterator(rhs.begin(), rhs.end(), idx_re);
             it != std::sregex_iterator(); ++it) {
            counts[(*it)[1].str()] += 1;
        }
    }
    return {counts.begin(), counts.end()};
}

}  // namespace

// ===========================================================================
// pair 1：`priority_selector` —— **低位优先**（多位同时置位时才可观测）
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    PrioritySelectorDut,
    "priority_selector：最低置位优先（多位同时置位时）/ 无请求时无授予",
    "[chlib][selector][priority][grant][dual]",
    [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kPriority) {
            sim.set_input_value(io.request, tc.request);
            sim.tick();
            INFO("request=0b" << std::hex << tc.request);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.grant)) ==
                    tc.grant);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid)) ==
                    tc.valid);
        }
    });

// ===========================================================================
// pair 2：`round_robin_selector` —— 起点 = 上次授予位置 + 1（环绕扫描）
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    RoundRobinSelectorDut,
    "round_robin_selector：起点 = 上次授予 + 1（环绕扫描）/ 全请求时取起点后的首个置位",
    "[chlib][selector][round_robin][grant][dual]",
    [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kRoundRobin) {
            sim.set_input_value(io.request, tc.request);
            sim.set_input_value(io.last_grant, tc.last_grant);
            sim.tick();
            INFO("request=0b" << std::hex << tc.request
                              << " last_grant=0b" << tc.last_grant);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.grant)) ==
                    tc.grant);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid)) ==
                    tc.valid);
        }
    });

// ===========================================================================
// pair 3：`round_robin_selector<1>` —— N=1 退化形态（**1 位位选的唯一仓内用例**）
//
// ⚠️ 与 pair 2 的分工：pair 2 钉 N=4 的多位语义；本 pair 钉 **N=1** 的退化语义
//   （起点恒 0、`last_grant` 不影响结果）。它同时是 `print_bit_select` 1 位特判的
//   **行为面**入口 —— 但注意：
//
//   ⚠️ **本 pair 对「特判被删」结构性失明**：`DUAL_BACKEND_TEST_PAIR` 的 verilator
//     分半在 `try_initialize` 失败时只发 WARN 并 return（fixture R4/R5）⇒ 特判被删
//     ⇒ 产物出现 `x[0]`（Verilog 标量位选）⇒ verilator 编译失败 ⇒ **WARN 跳过**
//     ⇒ 本 pair 仍绿。兜住这一格的是下面的产物面判据（`[codegen]` 两条）。
// ===========================================================================
DUAL_BACKEND_TEST_PAIR(
    RoundRobinSelector1Dut,
    "round_robin_selector<1>：起点恒 0 / last_grant 不影响结果（N=1 退化语义）",
    "[chlib][selector][round_robin][n1][dual]",
    [&]() {
        auto &io = dev.instance().io();
        for (const auto &tc : kRoundRobin1) {
            sim.set_input_value(io.request, tc.request);
            sim.set_input_value(io.last_grant, tc.last_grant);
            sim.tick();
            INFO("request=0b" << std::hex << tc.request
                              << " last_grant=0b" << tc.last_grant);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.grant)) ==
                    tc.grant);
            REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.valid)) ==
                    tc.valid);
        }
    });

// ===========================================================================
// `print_bit_select` 1 位特判的**产物面**判据（C1 缺口 · 不依赖 verilator）
//
// 判据：产物里**不存在**「对 1 位标量取下标」的 assign。
//   Verilog/SystemVerilog 里标量（`logic x;`）不可位选 ⇒ `x[0]` 是**硬语法错误**
//   ⇒ ⇒ 该形态一旦出现，产物对任何下游工具（verilator / iverilog / 综合）都不可用。
//
// 变异自证（手工执行 · 2026-12-11）：注释掉 `print_bit_select` 的 `lhs->size() == 1`
//   分支 ⇒ 重建 `libcpphdl` ⇒ 本判据**红**（产物出现 `assign ... = top___xxx[0];`）
//   ⇒ 还原 + 重建 ⇒ 复绿。
// ===========================================================================
TEST_CASE("bit_select on a 1-bit lhs emits direct connect (no x[0])",
          "[chlib][selector][codegen][bit_select]") {
    ch::ch_device<RoundRobinSelector1Dut> device;
    const std::string out_file = unique_temp_verilog_path("n1");
    toVerilog(out_file, device.context());
    const std::string verilog = slurp(out_file);
    std::error_code ec;
    std::filesystem::remove(out_file, ec);

    REQUIRE(!verilog.empty());
    REQUIRE(verilog.find("module") != std::string::npos);

    const auto ranged = ranged_signal_decls(verilog);
    REQUIRE_FALSE(ranged.empty());  // 产物确实有位宽声明（否则判据空转）

    // 正向前提：N=1 的 `bit_select` 节点**确实被发射**了
    // （否则「没有违规」可能是因为根本没走这条 codegen 路径 ⇒ 假绿）
    REQUIRE(verilog.find("assign top_bit_select") != std::string::npos);

    const auto uses = assign_index_uses(verilog);
    std::vector<std::string> violations;
    for (const auto &[name, count] : uses) {
        // 被索引却是**无位宽**信号 ⇒ Verilog 标量位选 ⇒ 硬语法错误
        if (ranged.count(name) == 0) violations.push_back(name);
    }
    INFO("有位宽声明数=" << ranged.size() << " · 被索引标识符数=" << uses.size());
    REQUIRE(violations.empty());

    // 可选加强（有 verilator 时）：真实硬语法错误判据
    if (ch_test::tool_available("verilator")) {
        const std::string lint_path = unique_temp_verilog_path("n1_lint");
        std::ofstream(lint_path) << verilog;
        auto r = ch_test::run_tool("verilator --lint-only -Wno-fatal " +
                                   lint_path + " 2>&1");
        std::filesystem::remove(lint_path, ec);
        INFO("verilator lint exit=" << r.exit_code << "\n" << r.stdout_out);
        REQUIRE(r.stdout_out.find("Illegal bit or array select") ==
                std::string::npos);
        REQUIRE(r.exit_code == 0);
    }
}

// ===========================================================================
// 反向自证：同一扫描器在 N=4 产物上**必须看到**位选
//
// 只断言「N=1 产物没有标量位选」的话，扫描器写错（例如正则永不命中）也会绿
// ⇒ ⇒ 本 TEST_CASE 用 N=4（lhs 是 4 位向量 ⇒ 位选是**合法**形态）证明：
//   ① 扫描器确实能看见 `name[...]` 形态 ⇒ 上条判据不是空转；
//   ② 它正确地**不**把向量位选判成违规（标量判定基于声明形态）。
// ===========================================================================
TEST_CASE("bit_select index scanning is live (N=4 product has vector selects)",
          "[chlib][selector][codegen][bit_select]") {
    ch::ch_device<RoundRobinSelectorDut> device;
    const std::string out_file = unique_temp_verilog_path("n4");
    toVerilog(out_file, device.context());
    const std::string verilog = slurp(out_file);
    std::error_code ec;
    std::filesystem::remove(out_file, ec);

    const auto ranged = ranged_signal_decls(verilog);
    const auto uses = assign_index_uses(verilog);

    INFO("有位宽声明数=" << ranged.size() << " · 被索引标识符数=" << uses.size());
    REQUIRE_FALSE(uses.empty());  // 扫描器必须看见位选（否则上一 TEST_CASE 空转）
    // 且被索引的名字**全部有位宽**（向量位选 = 合法形态 ⇒ 不判违规）
    for (const auto &[name, count] : uses) {
        INFO("indexed=" << name << " count=" << count);
        REQUIRE(ranged.count(name) == 1);
    }
}

// tests/test_axi_window_overlap_guard.cpp
//
// `include/axi4/interconnect_common.h` 的窗口重叠判据（AC1）。
//
// 契约来源：change `axi-interconnect-window-overlap-guard-2026-11`（design.md §3.1）·
//           ADR-081（rev.4 · Accepted）· capability `axi-interconnect-routing`。
//
// 期望值全部按**有效覆盖集（截断）语义**手推（**不是**从实现反推）：
//   覆盖集 = `[base, min(base + size, 2^addr_width))` ⇒ ⇒ 溢出部分**不**回绕到低地址。
// 每行注释**并列写出**「按无界半开区间 `[base, base+size)` 语义会得到什么」⇒ 防再次翻车。

#include "catch_amalgamated.hpp"

#include "axi4/interconnect_common.h"

namespace {

using axi4::AxiAddrWindow;
using axi4::AxiLiteMapWindow;
using axi4::axi_first_overlapping_pair;
using axi4::axi_window_is_valid;
using axi4::axi_window_overlap;
using axi4::axi_windows_non_overlapping;

// 窗口表 ①：相邻不重叠（①）+ 部分重叠（③）的组合，用于 ⑦⑧。
constexpr AxiAddrWindow kAdjacent[2] = {
    {0x0000'0000ull, 0x1000ull},
    {0x0000'1000ull, 0x1000ull},
};

// 窗口表 ②：③ 与 ④ 重叠（首对相交 = (0, 1)）。
constexpr AxiAddrWindow kOverlapping[3] = {
    {0x0000'0000ull, 0x1000ull},
    {0x0000'0800ull, 0x1000ull},  // 与窗口 0 部分重叠
    {0x0000'4000ull, 0x1000ull},  // 与前面都不重叠
};

// 泛型对照：`AxiLiteMapWindow`（带 target）走**同一套**判据。
constexpr AxiLiteMapWindow kLiteMap[2] = {
    {0x0000'0000ull, 0x2000ull, 0},
    {0x0000'2000ull, 0x2000ull, 1},
};

}  // namespace

TEST_CASE("axi_window_overlap 按有效覆盖集语义判定", "[axi][interconnect][window-overlap]") {
    // ① 相邻：a = [0x0000, 0x1000) · b = [0x1000, 0x2000)
    //    有效覆盖集：两段恰好首尾相接、无公共字节 ⇒ 不重叠。
    //    无界半开区间语义：[0x0000,0x1000) 与 [0x1000,0x2000) ⇒ 同样不重叠（一致）。
    STATIC_REQUIRE(!axi_window_overlap(kAdjacent[0], kAdjacent[1]));

    // ② 分离：a = [0x0000, 0x1000) · b = [0x8000, 0x9000) ⇒ 不重叠。
    //    无界语义同答（不重叠）。
    STATIC_REQUIRE(!axi_window_overlap(AxiAddrWindow{0x0000'0000ull, 0x1000ull},
                                       AxiAddrWindow{0x0000'8000ull, 0x1000ull}));

    // ③ 部分重叠：a = [0x0000, 0x1000) · b = [0x0800, 0x1800) ⇒ 交集 [0x0800,0x1000) ⇒ 重叠。
    //    无界语义同答（重叠）。
    STATIC_REQUIRE(axi_window_overlap(AxiAddrWindow{0x0000'0000ull, 0x1000ull},
                                      AxiAddrWindow{0x0000'0800ull, 0x1000ull}));

    // ④ 完全包含：a = [0x0000, 0x1000) · b = [0x0800, 0x0900) ⊂ a ⇒ 重叠。
    //    无界语义同答（重叠）。
    STATIC_REQUIRE(axi_window_overlap(AxiAddrWindow{0x0000'0000ull, 0x1000ull},
                                      AxiAddrWindow{0x0000'0800ull, 0x0100ull}));

    // ⑤ 同 base 不同 size：a = [0x0000, 0x1000) · b = [0x0000, 0x0800) ⊂ a ⇒ 重叠。
    //    无界语义同答（重叠）。
    STATIC_REQUIRE(axi_window_overlap(AxiAddrWindow{0x0000'0000ull, 0x1000ull},
                                      AxiAddrWindow{0x0000'0000ull, 0x0800ull}));

    // ⑥ 溢出声判别行（M2 的唯一判别行）：两个窗口**均合法**、`base + size` **均恰为 2^64**。
    //    a = [0xFFFF_FFFF_FFFF_FFE0, 2^64)（size 0x20，base 按 0x1F 对齐）
    //    b = [0xFFFF_FFFF_FFFF_FFC0, 2^64)（size 0x40，base 按 0x3F 对齐）⊃ a ⇒ 重叠。
    //    正确实现（小数减大数）：b.base − a.base = 0x20 < b.size 0x40 ⇒ 重叠。
    //    base+size 版：两者 base+size 均回绕成 0 ⇒ 误判「不重叠」⇒ 异答 ⇒ 有判别力。
    //    无界半开区间语义：a=[..,2^64) · b=[..,2^64) ⇒ 同样重叠（差异只在回绕实现上暴露）。
    constexpr AxiAddrWindow hi_a{0xFFFF'FFFF'FFFF'FFE0ull, 0x20ull};
    constexpr AxiAddrWindow hi_b{0xFFFF'FFFF'FFFF'FFC0ull, 0x40ull};
    STATIC_REQUIRE(axi_window_is_valid(hi_a));
    STATIC_REQUIRE(axi_window_is_valid(hi_b));
    STATIC_REQUIRE(axi_window_overlap(hi_a, hi_b));
}

TEST_CASE("axi_windows_non_overlapping 与泛型", "[axi][interconnect][window-overlap]") {
    // 全部两两不重叠 ⇒ true
    STATIC_REQUIRE(axi_windows_non_overlapping(kAdjacent));
    // 含一对相交 ⇒ false
    STATIC_REQUIRE(!axi_windows_non_overlapping(kOverlapping));
    // 泛型：AxiLiteMapWindow 走同一套判据
    STATIC_REQUIRE(axi_windows_non_overlapping(kLiteMap));
}

TEST_CASE("axi_first_overlapping_pair 的返回值", "[axi][interconnect][window-overlap]") {
    // ⑦ 无重叠 ⇒ −1
    STATIC_REQUIRE(axi_first_overlapping_pair(kAdjacent) == -1);
    // ⑧ 有重叠 ⇒ 解出窗口下标对（kOverlapping 的首对相交 = (0, 1) ⇒ 0*1000+1 = 1）
    STATIC_REQUIRE(axi_first_overlapping_pair(kOverlapping) == 1);
}

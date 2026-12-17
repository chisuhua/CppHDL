#pragma once
// ────────────────────────────────────────────────────────────────
// window_desc.h —— 通用互连层的中立窗口描述符
//
// ADR-092 D3：窗口描述符与不重叠守卫抽到中立头，旧 `include/axi4/**` 保持冻结。
// 与 `include/axi4/interconnect_common.h` 的窗口语义 MUST 一致（共享向量夹具双跑）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/uint.h"
#include <array>
#include <cstdint>

namespace ch::interconnect {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

// 中立窗口描述符：size MUST 为 2 的幂，base MUST 按 size 对齐。
struct WindowDesc {
    uint64_t base;
    uint64_t size;
};

constexpr bool window_is_valid(const WindowDesc &w) {
    return w.size != 0 && (w.size & (w.size - 1)) == 0 &&
           (w.base & (w.size - 1)) == 0;
}

constexpr bool window_fits(const WindowDesc &w, unsigned addr_width) {
    if (addr_width >= 64) return true;
    return ((w.base | (w.size - 1)) >> addr_width) == 0;
}

// 溢出安全的窗口相交判据（语义与 axi4::axi_window_overlap 逐条同构）。
constexpr bool window_overlap(const WindowDesc &a, const WindowDesc &b) {
    return (a.base < b.base) ? ((b.base - a.base) < a.size)
                             : ((a.base - b.base) < b.size);
}

template <unsigned N>
constexpr bool windows_non_overlapping(const WindowDesc (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

template <std::size_t N>
constexpr bool windows_non_overlapping(const std::array<WindowDesc, N> &windows) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

// 模板可用的窗口描述符（Map::windows 为 `WindowDesc` 静态数组）。
template <typename Map, unsigned S, unsigned ADDR_W = 32> struct WindowTable {
    static constexpr unsigned N =
        sizeof(Map::windows) / sizeof(Map::windows[0]);
    static_assert(N >= 1, "interconnect-window-empty: 至少一个窗口");
    static_assert(N == S, "interconnect-window-n-ne-s: 窗口数 N MUST 等于从口数 S");
    static_assert(windows_non_overlapping(Map::windows),
                  "interconnect-window-overlap: 地址窗口表两两不重叠");
    static constexpr bool all_windows_valid() {
        for (unsigned i = 0; i < N; ++i) {
            if (!window_is_valid(Map::windows[i])) return false;
            if (!window_fits(Map::windows[i], ADDR_W)) return false;
        }
        return true;
    }
    static_assert(all_windows_valid(),
                  "interconnect-window-single-guard: 每个窗口合法且落在地址域内");

    // 命中判据：返回命中的从口下标，未命中 ⇒ N（DECERR 档）。
    ch_uint<32> decode(ch_uint<ADDR_W> addr) const {
        ch_uint<32> hit = ch_uint<32>(N);
        for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
            const auto &w = Map::windows[i];
            const uint64_t mask = ~(w.size - 1);
            const ch_bool in = ((addr & ch_uint<ADDR_W>(mask)) ==
                                ch_uint<ADDR_W>(w.base));
            hit = select(in, ch_uint<32>(static_cast<uint64_t>(i)), hit);
        }
        return hit;
    }
};

} // namespace ch::interconnect

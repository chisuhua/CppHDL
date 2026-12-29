#pragma once
// ────────────────────────────────────────────────────────────────
// window_desc.h —— 通用互连层的中立窗口描述符
//
// ADR-092 D3：窗口描述符与不重叠守卫抽到中立头，旧 `include/axi4/**` 保持冻结。
// ADR-103 D1/D2：几何 `WindowDesc{base,size}` 保留；路由窗口表使用非聚合
//   `RoutedWindowDesc{base,size,target}` + `kErr`；`WindowTable` 允许 N≠S，
//   `decode` 把 `kErr`/未命中统一映射到错误档 `S`。
// 与 `include/axi4/interconnect_common.h` 的窗口语义 MUST 一致（共享向量夹具双跑）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/uint.h"
#include <array>
#include <cstdint>
#include <type_traits>

namespace ch::interconnect {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

// 中立窗口描述符：size MUST 为 2 的幂，base MUST 按 size 对齐。
struct WindowDesc {
    uint64_t base;
    uint64_t size;
};

// 路由窗口描述符：目标 = slave 索引（< S）或 kErr。
// 非聚合 + 仅三参 constexpr 构造（无两参构造 / 无默认实参）⇒ 禁止漏写 target
// 被聚合值初始化静默补 0（ADR-103 D1）。
struct RoutedWindowDesc {
    uint64_t base;
    uint64_t size;
    uint32_t target;
    constexpr RoutedWindowDesc(uint64_t b, uint64_t s, uint32_t t)
        : base(b), size(s), target(t) {}
};

// 窗口目标哨兵：互连层自应答 DECERR（与 axi4::kErr 同值同义）。
inline constexpr uint32_t kErr = 0xFFFF'FFFFu;

template <typename W>
constexpr bool window_is_valid(const W &w) {
    return w.size != 0 && (w.size & (w.size - 1)) == 0 &&
           (w.base & (w.size - 1)) == 0;
}

template <typename W>
constexpr bool window_fits(const W &w, unsigned addr_width) {
    if (addr_width >= 64) return true;
    return ((w.base | (w.size - 1)) >> addr_width) == 0;
}

// 溢出安全的窗口相交判据（语义与 axi4::axi_window_overlap 逐条同构；同/异型可用）。
template <typename A, typename B>
constexpr bool window_overlap(const A &a, const B &b) {
    return (a.base < b.base) ? ((b.base - a.base) < a.size)
                             : ((a.base - b.base) < b.size);
}

template <typename W, unsigned N>
constexpr bool windows_non_overlapping(const W (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

template <typename W, std::size_t N>
constexpr bool windows_non_overlapping(const std::array<W, N> &windows) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

// Map::windows 元素类型谓词（仅 C 数组 map）。
template <typename Map>
inline constexpr bool is_routed_window_map =
    std::is_same_v<std::remove_cvref_t<decltype(Map::windows[0])>,
                   RoutedWindowDesc>;

// 模板可用的路由窗口表（Map::windows 为 `RoutedWindowDesc` 静态数组）。
template <typename Map, unsigned S, unsigned ADDR_W = 32> struct WindowTable {
    static constexpr unsigned N =
        sizeof(Map::windows) / sizeof(Map::windows[0]);
    static_assert(N >= 1, "interconnect-window-empty: 至少一个窗口");
    static_assert(is_routed_window_map<Map>,
                  "interconnect-window-desc-invalid: Map::windows 元素类型 MUST 为 RoutedWindowDesc");
    static_assert(windows_non_overlapping(Map::windows),
                  "interconnect-window-overlap: 地址窗口表两两不重叠");
    static constexpr bool target_valid(uint32_t t) {
        if (t == kErr) return true;
        return static_cast<uint64_t>(t) < static_cast<uint64_t>(S);
    }
    static constexpr bool all_targets_valid() {
        for (unsigned i = 0; i < N; ++i) {
            if (!target_valid(Map::windows[i].target)) return false;
        }
        return true;
    }
    static_assert(all_targets_valid(),
                  "interconnect-window-target-invalid: 每个窗口 target < S 或等于 kErr");
    static constexpr bool all_windows_valid() {
        for (unsigned i = 0; i < N; ++i) {
            if (!window_is_valid(Map::windows[i])) return false;
            if (!window_fits(Map::windows[i], ADDR_W)) return false;
        }
        return true;
    }
    static_assert(all_windows_valid(),
                  "interconnect-window-single-guard: 每个窗口合法且落在地址域内");

    // 命中判据：返回命中的目标（target）；`kErr` 与未命中统一映射到错误档 S。
    ch_uint<32> decode(ch_uint<ADDR_W> addr) const {
        ch_uint<32> hit = ch_uint<32>(S);
        for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
            const auto &w = Map::windows[i];
            const uint64_t mask = ~(w.size - 1);
            const ch_bool in = ((addr & ch_uint<ADDR_W>(mask)) ==
                                ch_uint<ADDR_W>(w.base));
            const uint32_t t = w.target;
            // 先判 kErr 再判 < S（两条都合法）；其余值在编译期已被 target 守卫拒收。
            const bool is_err =
                (t == kErr) || !(static_cast<uint64_t>(t) < static_cast<uint64_t>(S));
            const ch_uint<32> tgt =
                is_err ? ch_uint<32>(static_cast<uint64_t>(S))
                       : ch_uint<32>(static_cast<uint64_t>(t));
            hit = select(in, tgt, hit);
        }
        return hit;
    }
};

} // namespace ch::interconnect

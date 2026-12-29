#pragma once
// include/ch-cache/ch_cache_config.h —— stream-native cache 的配置 / 几何 / 位段 / 窗口断言
//
// ADR-098 D1（独立库 · namespace `ch::ch_cache` · **不** include `cpu/**` / `ch-cpu/**` /
// `interconnect/proto/**` / `include/interconnect.h` 聚合头）与 D5（首期几何与宽度钉死）：
//   · 宽度：`DW == 32 && SW == 4`（token `ch_cache_width_violation`）；`STRB_W = DW/8` 是**派生量**
//     （token `ch_cache_strb_width_violation`）—— 模板参数只有 `AW/IDW/DW/SW/CAPACITY/ASSOC/LINE_SIZE`。
//   · 几何默认：4KB / 2-way / 16B line / 128 sets（token `ch_cache_cap_pow2_violation` /
//     `ch_cache_assoc_violation` / `ch_cache_line_violation`）。
//   · 位段：`offset = addr[OFF_BITS-1:0]` · `index = addr[OFF_BITS+IDX_BITS-1:OFF_BITS]` ·
//     `tag = addr[AW-1:OFF_BITS+IDX_BITS]`；字选 `addr[OFF_BITS-1:2]`；字节道 `addr[1:0]`。
//   · 窗口：单窗口；`window_is_valid` / `window_fits` / `size >= LINE_SIZE` 编译期断言
//     （token `ch_cache_window_violation`）；**cache 窗口 MUST 是 fabric 窗口的子集或相等**
//     ⇒ constexpr 助手（消费方 = SoC 装配方，在其 static_assert 里调用）。
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/window_desc.h"

#include <cstdint>

namespace ch::ch_cache {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::interconnect::WindowDesc;

namespace detail {

/// 编译期 log2（`v` 必须是 2 的幂；调用方已用守卫保证）
constexpr unsigned ilog2(unsigned v) {
    unsigned r = 0;
    while (v > 1) {
        v >>= 1;
        ++r;
    }
    return r;
}

constexpr bool is_pow2(unsigned v) { return v != 0 && (v & (v - 1)) == 0; }

} // namespace detail

/// cache 的配置 / 几何 / 位段常量（**纯编译期** · 无硬件节点）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, unsigned Capacity = 4096,
          unsigned Assoc = 2, unsigned LineSize = 16>
struct ChCacheConfig {
    // ── 宽度 ────────────────────────────────────────────────────────
    // ⚠️ **顺序有意义**：`SW == DW/8` 的守卫**必须在前** ⇒ 两个 token 各自可被独立触发
    //   （`DW=32,SW=2` ⇒ strb token；`DW=16,SW=2` ⇒ width token）⇒ 负例 TU 才能一一对应。
    static_assert(SW == DW / 8, "ch_cache_strb_width_violation: SW MUST equal DW/8");
    static_assert(DW == 32 && SW == 4,
                  "ch_cache_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8, "ch_cache_width_violation: AW MUST be >= 8");
    static_assert(IDW >= 1, "ch_cache_width_violation: IDW MUST be >= 1");

    // ── 几何 ────────────────────────────────────────────────────────
    static_assert(detail::is_pow2(Capacity),
                  "ch_cache_cap_pow2_violation: CAPACITY MUST be a power of two");
    static_assert(Assoc >= 1 && detail::is_pow2(Assoc),
                  "ch_cache_assoc_violation: ASSOC MUST be a power of two >= 1");
    static_assert(detail::is_pow2(LineSize) && LineSize >= DW / 8 &&
                      (Capacity % (Assoc * LineSize)) == 0,
                  "ch_cache_line_violation: LINE_SIZE MUST be a power of two >= DW/8 and "
                  "MUST divide CAPACITY/ASSOC");

    // ── 几何常量（与仓内 `DCacheConfig` 同款全大写命名）───────────────
    static constexpr unsigned CAPACITY = Capacity;
    static constexpr unsigned ASSOC = Assoc;
    static constexpr unsigned LINE_SIZE = LineSize;
    /// 字节道数（派生量 · 非模板参数）
    static constexpr unsigned STRB_W = DW / 8;
    /// 每字字节数的 log2（= 一个 32-bit 字在行内占用的字节数位宽）
    static constexpr unsigned STRB_LOG2 = detail::ilog2(STRB_W);
    /// 组数（sets）
    static constexpr unsigned NUM_SETS = CAPACITY / (ASSOC * LINE_SIZE);
    /// 每行字数（32-bit 字）
    static constexpr unsigned WORDS_PER_LINE = LINE_SIZE / STRB_W;
    /// 每行填充拍数（单拍 ⇒ BEATS_PER_LINE == WORDS_PER_LINE）
    static constexpr unsigned BEATS_PER_LINE = WORDS_PER_LINE;
    /// 整行位宽（bit）
    static constexpr unsigned LINE_BITS = LINE_SIZE * 8;
    /// 行内偏移位宽（byte）
    static constexpr unsigned OFF_BITS = detail::ilog2(LINE_SIZE);
    /// 组号位宽
    static constexpr unsigned IDX_BITS = detail::ilog2(NUM_SETS);
    /// 标签位宽
    static constexpr unsigned TAG_BITS = AW - OFF_BITS - IDX_BITS;
    /// 行内字选位宽（= 行内字数位宽 = `OFF_BITS - log2(STRB_W)`）
    /// ⚠️ **不是** `log2(STRB_W)`：字选字段覆盖 `addr[OFF_BITS-1 : log2(STRB_W)]`
    ///   ⇒ 位宽 = `OFF_BITS - log2(STRB_W)`（默认几何 16B line ⇒ 4-2 = 2 bit · 与
    ///   design.md §3「字选 = `addr[OFF_BITS-1:2]`」一致）。
    static constexpr unsigned WORD_SEL_BITS = OFF_BITS - STRB_LOG2;
    /// 有效位向量位宽（NUM_SETS × ASSOC · **可复位** ⇒ 不入无复位的 ch_mem）
    static constexpr unsigned VALID_BITS = NUM_SETS * ASSOC;

    static_assert(OFF_BITS >= 2, "ch_cache_line_violation: LINE_SIZE MUST be >= 4 bytes");
    static_assert(OFF_BITS >= STRB_LOG2,
                  "ch_cache_line_violation: LINE_SIZE MUST hold at least one word");
    static_assert(TAG_BITS >= 1, "ch_cache_width_violation: AW too small for the geometry");
};

// ── 窗口断言助手（消费方在 static_assert 里调用）────────────────────────

/// cache 单窗口的合法性：`window_is_valid` && `window_fits` && `size >= LINE_SIZE`。
/// `WindowT` MUST 提供 `static constexpr WindowDesc window;`。
template <typename WindowT, unsigned AW, unsigned LINE_SIZE>
constexpr bool ch_cache_window_ok() {
    constexpr WindowDesc w = WindowT::window;
    return ch::interconnect::window_is_valid(w) && ch::interconnect::window_fits(w, AW) &&
           w.size >= LINE_SIZE;
}

/// cache 窗口 MUST 是 fabric 窗口的**子集或相等**。
/// `FabricMapT` MUST 提供 `static constexpr windows[N]`，元素类型含 `base`/`size`
/// （`WindowDesc` 或 `RoutedWindowDesc`；与 `interconnect::WindowTable` 约定同形）。
template <typename WindowT, typename FabricMapT>
constexpr bool ch_cache_window_subset_of_fabric() {
    constexpr WindowDesc cw = WindowT::window;
    constexpr unsigned N = sizeof(FabricMapT::windows) / sizeof(FabricMapT::windows[0]);
    bool subset = false;
    for (unsigned i = 0; i < N; ++i) {
        const auto &fw = FabricMapT::windows[i];
        // 子集：cache 的 [base, base+size) 落在 fabric 窗口内
        const bool inside = (fw.size >= cw.size) && (cw.base >= fw.base) &&
                            (cw.base - fw.base <= fw.size - cw.size);
        subset = subset || inside;
    }
    return subset;
}

} // namespace ch::ch_cache

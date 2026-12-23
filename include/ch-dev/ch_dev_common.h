#pragma once
// include/ch-dev/ch_dev_common.h —— ch-dev 片上从端设备库内部公共头
//
// ADR-099 D4（独立库 · namespace `ch::ch_dev` · 协议无关 · SoC 无关）：
//   · 依赖方向（只允许）：interconnect/canonical/** · interconnect/window_desc.h ·
//     core/** · chlib/** · bundle/** · utils/**；
//   · **禁止**：cpu/ · ch-cpu/ · ch-cache/ · axi4/ · interconnect/proto/ · interconnect.h；
//   · 本头被库内两个组件头 include ⇒ 有库侧消费者（不计入 example-only 豁免）。
//
// 内容：编译期几何助手 + 窗口合法性 + `RegAccess` / `RegEntry` / `ChRegSpec` 策略模型
//       + 通用 `ChDevBasicRegSpec`（可读写 + 可观测的最小示例，不绑定任何外设语义）。

#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/uint.h"
#include "interconnect/window_desc.h"

#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

namespace ch::ch_dev {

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

/// 窗口合法性（与 interconnect::window_is_valid / window_fits 同判据）：
/// `size` 非 0 且为 2 的幂 · `base` 按 `size` 对齐 · `base + size <= 2^aw`。
constexpr bool window_ok(uint64_t base, uint64_t size, unsigned aw) {
    if (size == 0 || (size & (size - 1)) != 0) return false;
    if ((base & (size - 1)) != 0) return false;
    if (aw < 64 && ((base | (size - 1)) >> aw) != 0) return false;
    return true;
}

/// 宽度 `width`（bit）的掩码（`width <= 32`）。
constexpr uint64_t reg_mask(unsigned width) {
    if (width >= 64) return ~uint64_t(0);
    if (width == 0) return 0;
    return (uint64_t(1) << width) - 1;
}

/// 索引序列遍历助手（编译期展开 · 供 RegSpec 表驱动）。
template <std::size_t... I, typename F>
constexpr void for_each_index(std::index_sequence<I...>, F &&f) {
    (f(std::integral_constant<std::size_t, I>{}), ...);
}

/// 寄存器表合法性：偏移 4B 对齐 · 宽度 1..32 · 两两不重叠。
template <typename... Es>
constexpr bool regspec_layout_ok(std::tuple<Es...>) {
    constexpr std::size_t n = sizeof...(Es);
    if (n == 0) return false;
    const uint64_t offs[] = {static_cast<uint64_t>(Es::offset)...};
    const unsigned widths[] = {Es::width...};
    for (std::size_t i = 0; i < n; ++i) {
        if ((offs[i] % 4) != 0) return false;
        if (widths[i] == 0 || widths[i] > 32) return false;
    }
    for (std::size_t i = 0; i < n; ++i) {
        const uint64_t si = offs[i];
        const uint64_t ei = si + (widths[i] + 7) / 8;
        for (std::size_t j = i + 1; j < n; ++j) {
            const uint64_t sj = offs[j];
            const uint64_t ej = sj + (widths[j] + 7) / 8;
            if (si < ej && sj < ei) return false;
        }
    }
    return true;
}

} // namespace detail

// ── 寄存器策略模型（RegSpec 驱动 · 组件本身不绑定任何外设语义）──────────

enum class RegAccess : unsigned { RO = 0, RW = 1, W1C = 2 };

template <unsigned OFFSET, unsigned WIDTH, uint64_t RESET, RegAccess ACCESS,
          bool READ_SIDE_EFFECT = false, bool WRITE_SIDE_EFFECT = false>
struct RegEntry {
    static_assert(WIDTH >= 1 && WIDTH <= 32,
                  "ch_dev_regspec_violation: register width MUST be within 1..32");
    static constexpr unsigned offset = OFFSET;
    static constexpr unsigned width = WIDTH;
    static constexpr uint64_t reset = RESET;
    static constexpr RegAccess access = ACCESS;
    static constexpr bool read_side_effect = READ_SIDE_EFFECT;
    static constexpr bool write_side_effect = WRITE_SIDE_EFFECT;
};

/// 寄存器块策略类型：窗口 + 寄存器表（`SHIFT` 偏移为窗口内字节偏移）。
template <uint64_t WINDOW_BASE, unsigned WINDOW_SIZE, typename... Entries>
struct ChRegSpec {
    static constexpr ch::interconnect::WindowDesc window{WINDOW_BASE, WINDOW_SIZE};
    using entries = std::tuple<Entries...>;
    static constexpr unsigned count = sizeof...(Entries);
    static_assert(detail::is_pow2(WINDOW_SIZE),
                  "ch_dev_window_violation: RegSpec window size MUST be a power of two");
    static_assert((WINDOW_BASE & (static_cast<uint64_t>(WINDOW_SIZE) - 1)) == 0,
                  "ch_dev_window_violation: RegSpec window base MUST be aligned to size");
    static_assert(detail::regspec_layout_ok(entries{}),
                  "ch_dev_regspec_violation: register offsets MUST be 4B aligned and "
                  "non-overlapping with widths within 1..32");
};

/// 首期通用示例 RegSpec：四个 32-bit 可读写寄存器（offset 0x00/0x04/0x08/0x0C，
/// 语义示例 = src_addr / dst_addr / length / status；`status` 带写副作用）。
/// 组件本身**不绑定 DMA 语义** —— 此别名只是「可读写 + 可观测」的最小示例。
template <uint64_t WINDOW_BASE, unsigned WINDOW_SIZE>
using ChDevBasicRegSpec = ChRegSpec<
    WINDOW_BASE, WINDOW_SIZE,
    RegEntry<0x00, 32, 0, RegAccess::RW>, RegEntry<0x04, 32, 0, RegAccess::RW>,
    RegEntry<0x08, 32, 0, RegAccess::RW>,
    RegEntry<0x0C, 32, 0, RegAccess::RW, false, true>>;

} // namespace ch::ch_dev

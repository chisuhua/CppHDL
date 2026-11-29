/**
 * @file interconnect_common.h
 * @brief AXI **互连层**（4×4 crossbar / 2×2 matrix）共用的契约类型
 *
 * 契约：`openspec/specs/axi-interconnect-routing/spec.md`
 *
 * 本头只放**两个互连组件共享**的类型：
 *   * `AxiResp` —— AXI 响应码（互连层的 error responder 用它回 DECERR；
 *     定义在 `axi4/axi_resp.h`，**全 AXI 家族的唯一权威**）
 *   * `AxiAddrWindow` + 两个默认地址映射 —— **编译期可配置**的地址窗口
 *
 * ⚠️ **为什么地址映射 MUST 可配置**：
 *   旧实现把 slave 索引硬编码成「地址的某个固定位」（4×4 是 `awaddr >> 30`，
 *   2×2 是 `awaddr >> (ADDR_WIDTH-1)`）⇒ **整个地址空间都被映射** ⇒
 *   DECERR 分支**永远不可达**（静默的死代码）。
 *
 * ⚠️ **默认映射的覆盖度**（契约的一部分，MUST 被记录）：
 *   下面两个默认映射都把**全部**地址空间铺满 ⇒ **默认配置下 DECERR 不可触发**。
 *   ⇒ 测 DECERR 的用例 MUST 用**非默认映射**实例化（见各测试文件的 `SparseTestMap`）。
 */

#pragma once

#include "axi4/axi_resp.h"
#include <cstdint>

namespace axi4 {

// AXI 响应码来自 `axi4/axi_resp.h`（**全 AXI 家族的唯一权威定义**）

// 地址窗口：`size` MUST 是 2 的幂，`base` MUST 按 `size` 对齐。
// 窗口命中判据 = `(addr & ~(size-1)) == base`
//   —— MUST NOT 用运行期移位算 `2^N`（`size` 恒为 2 的幂，编译期常量掩码即可）。
struct AxiAddrWindow {
    uint64_t base;
    uint64_t size;
};

// 窗口合法性（**编译期**校验 —— 传错会得到静默的错误解码）：
//   * `size` MUST 非 0 且为 2 的幂（否则 `~(size-1)` 掩码不是「按 size 对齐」）
//   * `base` MUST 按 `size` 对齐（否则窗口会与其前一个窗口重叠）
constexpr bool axi_window_is_valid(const AxiAddrWindow &w) {
    return w.size != 0 && (w.size & (w.size - 1)) == 0 && (w.base & (w.size - 1)) == 0;
}

// 窗口 MUST **完整落在** `addr_width` 位地址空间内。
//
// ⚠️ 为什么必需：`window_hit` 会把 base / 掩码**截到 `addr_width` 位**再构造逻辑值
//   （否则调试构建触发 `CH_CHECK`「value out of range」）。截断的副作用是：
//   `base >= 2^addr_width` 的窗口会**静默别名**到低地址（与窗口 0 双命中 ⇒
//   按优先级静默错路由），而截断**消除**了原本唯一的配置错误检测。
//   ⇒ 用编译期断言把这个检测补回来（`decode_addr` 里实例化）。
//
// 用 `base | (size - 1)` 而不是 `base + size - 1`：后者在极端配置下会 64 位溢出。
constexpr bool axi_window_fits(const AxiAddrWindow &w, unsigned addr_width) {
    return addr_width >= 64 ? true : ((w.base | (w.size - 1)) >> addr_width) == 0;
}

// 默认映射（4×4 互连）：4 个 1 GiB 窗口把 32 位地址空间完整铺满。
// ⚠️ 与旧的硬编码 `awaddr >> 30` **逐位等价**（避免破坏既有实例化点）。
struct AxiDefaultInterconnectMap {
    static constexpr AxiAddrWindow windows[4] = {
        {0x0000'0000ull, 0x4000'0000ull},
        {0x4000'0000ull, 0x4000'0000ull},
        {0x8000'0000ull, 0x4000'0000ull},
        {0xC000'0000ull, 0x4000'0000ull},
    };
};

// 默认映射（2×2 矩阵）：2 个 2 GiB 窗口 —— 与旧实现的
// `awaddr >> (ADDR_WIDTH-1)` **逐位等价**（最高位 0 ⇒ s0，最高位 1 ⇒ s1）。
struct AxiLiteDefaultMatrixMap {
    static constexpr AxiAddrWindow windows[2] = {
        {0x0000'0000ull, 0x8000'0000ull},
        {0x8000'0000ull, 0x8000'0000ull},
    };
};

// 窗口的**目标**：slave 索引，或 `kErr`（互连层自应答 DECERR）。
//
// ⚠️ `kErr` 是**窗口目标**，不是「未命中」：未命中任何窗口的地址同样路由到
//   ERR 路（互连自应答 DECERR）⇒ ⇒ 两者在互联内部**同一档**（demux 的最后一路）。
inline constexpr uint32_t kErr = 0xFFFF'FFFFu;

// N×M Lite 互联的地址窗口（带目标）。
struct AxiLiteMapWindow {
    uint64_t base;
    uint64_t size;
    uint32_t target;  // slave 索引（< M）或 `kErr`
};

// ---------------------------------------------------------------------------
// 窗口表两两不重叠（**纯 constexpr** ⇒ 只用于 `static_assert`，不产生任何运行期代码）
//
// 窗口语义 = **有效覆盖集**（与运行期 `window_hit` 的掩码比较同义）：
//   覆盖集 = `[base, min(base + size, 2^addr_width))` 的字节地址 ⇒ ⇒
//   **溢出部分不回绕到低地址**（`base + size` 越界时命中集被截断到 `2^addr_width`）。
//
// 判据**溢出安全**：用「小数减大数」比较差值，**MUST NOT** 写 `a.base + a.size`
//   —— `addr_width == 64` 时 `axi_window_fits` 恒真、不再兜底，而合法窗口可让
//   `base + size` **恰等于** `2^addr_width` ⇒ 64 位运算下回绕成 0 ⇒ ⇒
//   「相交」会被误判成「不相交」（判据自身不可靠）。
// 「差值 == size」⇒ 前窗末 == 后窗首 ⇒ **相邻**（半开区间语义）⇒ 判为**不**重叠。
//
// ⚠️ 等价性**仅对合法窗口成立**：base 非 size 对齐时掩码命中集为空，
//   该形态由既有的 `axi_window_is_valid` **先行拒收**。
//
// 泛型：对 `AxiAddrWindow`（`base`/`size`）与 `AxiLiteMapWindow`（`base`/`size`/`target`）
//   **同型可用** ⇒ ⇒ 两张表同一套判据（MUST NOT 写两份）。
// ---------------------------------------------------------------------------

// 两窗口是否相交（**有效覆盖集**语义 · 溢出安全）。
template <typename W>
constexpr bool axi_window_overlap(const W &a, const W &b) {
    return (a.base < b.base) ? ((b.base - a.base) < a.size)
                             : ((a.base - b.base) < b.size);
}

// 窗口表是否**两两不重叠**（O(N²) 全对比较；`W` / `N` 均由实参推导 ⇒
// 调用点 MUST NOT 显式写模板实参 —— 写死 `N` 会在窗口数变化时漏改调用点）。
template <typename W, unsigned N>
constexpr bool axi_windows_non_overlapping(const W (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (axi_window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

// 首个相交窗口对的编码（无重叠 ⇒ −1；否则 `i * 1000 + j`）。
//
// ⚠️ **已知边界**：C++23 的 `static_assert` message **不可内插** ⇒ ⇒ 本函数的返回值
//   **没有任何通道能送进诊断** ⇒ ⇒ 它**唯一**的可达形态 = 开发者写**临时**
//   `static_assert(axi_first_overlapping_pair(w) == <猜测>)` 做**二分定位**
//   （失败即「不是这一对」）⇒ ⇒ **MUST NOT** 宣称「诊断会显示冲突的窗口对」。
//   编码上界取「窗口下标 < 1000」（不写死 N ≤ 8 —— 窗口数会增长）。
template <typename W, unsigned N>
constexpr int axi_first_overlapping_pair(const W (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (axi_window_overlap(windows[i], windows[j])) {
                return static_cast<int>(i) * 1000 + static_cast<int>(j);
            }
        }
    }
    return -1;
}

}  // namespace axi4

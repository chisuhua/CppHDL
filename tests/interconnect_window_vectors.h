#pragma once
// 通用互连窗口共享一致性向量夹具（ADR-092 D3）
// 同一组原始窗口向量同时喂给中立 helper（ch::interconnect）与 axi4 侧 helper，
// 两侧判定 MUST 一致（`verify_interconnect_window_guard.sh` + scaffold test 双跑）。
#include <cstdint>

namespace ch_test::interconnect::window_vectors {

struct RawWindow {
    uint64_t base;
    uint64_t size;
};

// 合法且相邻（末 == 首）⇒ 不重叠
inline constexpr RawWindow kAdjacent[] = {
    {0x0000'1000ull, 0x1000ull},
    {0x0000'2000ull, 0x1000ull},
};

// 重叠（两窗均合法，但覆盖集相交）
inline constexpr RawWindow kOverlap[] = {
    {0x0000'1000ull, 0x2000ull},
    {0x0000'2000ull, 0x1000ull},
};

// 单窗非法：base 未按 size 对齐
inline constexpr RawWindow kUnaligned[] = {
    {0x0000'1001ull, 0x1000ull},
};

// 单窗非法：size == 0
inline constexpr RawWindow kZeroSize[] = {
    {0x0000'0000ull, 0ull},
};

// 边界：窗口恰抵 64 位地址空间顶端（溢出安全判据）
inline constexpr RawWindow kTopBoundary[] = {
    {0xFFFF'FFFF'FFFF'F000ull, 0x1000ull},
    {0x0000'0000'0000'0000ull, 0x1000ull},
};

// 单窗口表（`N==S` 失败 / 最小合法）
inline constexpr RawWindow kSingle[] = {
    {0x0000'1000ull, 0x1000ull},
};

} // namespace ch_test::interconnect::window_vectors

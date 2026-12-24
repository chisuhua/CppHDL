#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h
//
// mini SoC 的三窗口（ADR-099 D1 钉死 · base/size 逐字）。
#include "interconnect/window_desc.h"

#include <cstdint>

namespace ch::ch_riscv_soc {

/// mini SoC 的三窗口（ADR-099 D1）。
struct ChRiscvSocWinMap {
    static constexpr ch::interconnect::WindowDesc windows[3] = {
        {0x8000'0000ull, 0x0002'0000ull},  // s0 片上 RAM
        {0x1000'0000ull, 0x0000'1000ull},  // s1 片上 MMIO 寄存器块
        {0x4000'0000ull, 0x1000'0000ull},  // s2 对外扩展窗口
    };
};

static_assert(sizeof(ChRiscvSocWinMap::windows) /
                      sizeof(ChRiscvSocWinMap::windows[0]) ==
                  3,
              "ch_riscv_soc_window_count_violation: mini SoC fixed S == 3");
static_assert(ch::interconnect::windows_non_overlapping(ChRiscvSocWinMap::windows),
              "ch_riscv_soc_window_overlap_violation: windows MUST NOT overlap");

} // namespace ch::ch_riscv_soc

#pragma once
// include/ch-cache/ch_stream_i_cache.h —— stream-native I-cache（只读特化 · canonical MemMapped 双边）
//
// ADR-098 D1（独立库 · namespace `ch::ch_cache`）+ D5（几何 / 宽度钉死）；
// 实施形态权威 = `openspec/changes/ch-cache-stream-native-2026-12/design.md`
//   §1（交付物）· §2（端口面）· §6 P9（I-cache 只读特化）。
//
// `ChStreamICache` = `ChStreamDCache<..., ReadOnly = true>`：
//   · 读路径与 D-cache 一致（命中 / 冷 miss fill / 窗口外 1:1 旁路 / 非法读显式失败）
//   · 写请求（正常不会）一律按 design.md §6 P9 拒收：
//     **不向下游发写**；收 `wr_addr` + 排空 `wr_beat` 至 `last` ⇒ 保持型
//     `wr_resp` `SlaveErr`，id 回显
//   · 端口面 / 根级 `rst_n` / 依赖方向（ADR-098 D1）同 `ch_stream_d_cache.h`
#include "ch-cache/ch_stream_d_cache.h"

namespace ch::ch_cache {

template <typename WindowT, unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          unsigned Capacity = 4096, unsigned Assoc = 2, unsigned LineSize = 16>
using ChStreamICache =
    ChStreamDCache<WindowT, AW, IDW, DW, SW, Capacity, Assoc, LineSize, true>;

} // namespace ch::ch_cache

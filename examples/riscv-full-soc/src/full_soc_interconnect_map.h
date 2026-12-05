// examples/riscv-full-soc/src/full_soc_interconnect_map.h
//
// **full-soc 的 full 互连窗口表**（change `rv32i-full-interconnect-2026-12` · a1/a2 批）
//
// ⚠️ **为什么单独成头**：a2 批的**互连层判据**（窗口路由 + 未映射 DECERR）需要一个
//   **只含窗口表**的装配 ⇒ ⇒ 若窗口表住在 `rv32i_full_soc_top.h` 里，判据就得把整个
//   SoC 顶层拖进来（连带 Lite 互联 / DMA / 源记忆体）⇒ ⇒ 判据的被测面会被稀释。
//   ⇒ ⇒ 故窗口表单独成头 ⇒ ⇒ **SoC 顶层与判据探针共用同一份**（单一真相）。
//
// ⚠️ **窗口表没有 `target` 字段**：`AxiInterconnect4x4` 的 `Map::windows` 元素是
//   `AxiAddrWindow{base, size}`（**没有 `target`**）⇒ ⇒ **窗口下标 == 从口下标**
//   （`h0 → s0` … `h3 → s3`）⇒ ⇒ 「指向错误口」只能靠「**不进表**」实现
//   （未命中 ⇒ 互连**自应答 DECERR**）。
//
// ⚠️ **MMIO 段 MUST NOT 进表**：MMIO 在 `0x8010_0000` ⇒ ⇒ 若进表就会被路由到某个从口
//   ⇒ ⇒ 本 SoC 的 MMIO **继续挂 Lite 互联**（用户裁决 2026-12-02 ⑤）⇒ ⇒ MMIO 段在
//   full 互连上**未映射** ⇒ ⇒ D 侧访问 MMIO 地址 ⇒ 互连**自应答 DECERR**。
//
// ⚠️ **预留窗口（w2 / w3）的后果**：它们**在表里** ⇒ ⇒ 访问 `0xF000_0000` /
//   `0xF001_0000` 会被**路由到 s2 / s3**（本批 tie 0 ⇒ `awready`/`arready` 恒 0）
//   ⇒ ⇒ 后果是「**无响应 ⇒ 挂死**」，**不是** DECERR ⇒ ⇒ 判据 MUST 区分这两者
//   ⇒ ⇒ **b 批 MUST 把 s2 / s3 接上**。
//
// ⚠️ **编译期护栏（自动生效）**：窗口 `size` MUST 非 0 且为 **2 的幂**、`base` MUST 按
//   `size` 对齐、窗口 MUST 两两不重叠（`axi_windows_non_overlapping` · ADR-081）。

#pragma once

#include "axi4/interconnect_common.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>

namespace riscv_full_soc {

/// **full-soc 的 full 互连窗口表**（4 窗口 · **下标 == 从口下标** · 逐段派生自库层表）
struct FullSocInterconnectMap {
    static constexpr axi4::AxiAddrWindow windows[4] = {
        {riscv::kItcm.base, riscv::kItcm.size},       // w0 → s0 = SoC 级 I-TCM
        {riscv::kDtcm.base, riscv::kDtcm.size},       // w1 → s1 = SoC 级 D-TCM
        {riscv::kReserved.base, riscv::kReserved.size},  // w2 → s2 = **预留**（ADR-086 D1 · 不接设备 ⇒ tie 0）
        {riscv::kDram.base, riscv::kDram.size},          // w3 → s3 = **主存段**（ADR-086 D1 ⇒ s3 = L2 · b2/b3 批接上）
    };
};

// 逐段钉死「窗口 == 库层表」（**编译期** ⇒ 换基址即编译失败）
static_assert(FullSocInterconnectMap::windows[0].base == riscv::kItcm.base &&
                  FullSocInterconnectMap::windows[0].size == riscv::kItcm.size,
              "窗口 0 MUST 等于库层表 kItcm（→ s0）");
static_assert(FullSocInterconnectMap::windows[1].base == riscv::kDtcm.base &&
                  FullSocInterconnectMap::windows[1].size == riscv::kDtcm.size,
              "窗口 1 MUST 等于库层表 kDtcm（→ s1）");
static_assert(FullSocInterconnectMap::windows[2].base == riscv::kReserved.base &&
                  FullSocInterconnectMap::windows[2].size == riscv::kReserved.size,
              "窗口 2 MUST 等于库层表 kReserved（→ s2 · 预留）");
static_assert(FullSocInterconnectMap::windows[3].base == riscv::kDram.base &&
                  FullSocInterconnectMap::windows[3].size == riscv::kDram.size,
              "窗口 3 MUST 等于库层表 kDram（→ s3 = L2）");

// ⚠️ **MMIO 段 MUST NOT 落进任何一个窗口**（否则 MMIO 会被 full 互连吞掉 ⇒ ⇒ 挂死）
static_assert(riscv::kMmioBase >= riscv::kDtcm.base + riscv::kDtcm.size &&
                  riscv::kMmioBase + riscv::kMmioBytes <= riscv::kReserved.base,
              "MMIO 段 MUST NOT 与 kItcm/kDtcm 窗口重叠，也 MUST NOT 落进 w2/w3 窗口");

}  // namespace riscv_full_soc

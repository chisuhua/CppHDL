#pragma once
// examples/stream-full-core/src/stream_full_core_map.h
//
// **stream-bus 产品线 IP 级第二形态（ADR-090）窗口表**
//
// 2 窗 = 下标 == 从口：w0 → s0 I-TCM · w1 → s1 D-TCM（ADR-090 D3）。
// ⚠️ 派生口径（ADR-081 D1）：逐窗基址/容量 MUST 从 `rv32i_mem_map.h` 派生（编译期钉死），
//    禁在本 TU 再写第二份地址真相；重叠/合法性守卫复用 `FullWindowDesc` 类作用域 static_assert
//    （本文件 MUST NOT 再写一份）。
// ⚠️ 未映射语义（ADR-090 D3）：表外地址（`kDram` / `kReserved` / 其它非 MMIO 段）不进表
//    ⇒ 引擎 ERR 档自应答 DECERR（读 `arlen+1` 拍逐拍 DECERR + 末拍 `rlast` + ID 回显；
//    写末 W 后保持型 B）；取指未映射按 ADR-071 v1.3 陷入。
// ⚠️ N==S 是承重不变量：N 从表派生、S 从 `EngineMS::kS` 派生（`S` 禁另写数字）。

#include "axi4/interconnect_common.h"
#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_s6.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>

namespace stream_full_core {

using namespace riscv;

/// **2 窗** · 下标 == 从口（w0 → s0 I-TCM · w1 → s1 D-TCM）
struct StreamFullCoreMap {
    static constexpr axi4::AxiAddrWindow windows[2] = {
        {riscv::kItcm.base, riscv::kItcm.size},  // w0 → s0 = 内部 I-TCM
        {riscv::kDtcm.base, riscv::kDtcm.size},  // w1 → s1 = 内部 D-TCM
    };
};

// ── 逐段钉死「窗口 == 库层表」（换基址即编译失败）─────────────────────────
static_assert(StreamFullCoreMap::windows[0].base == riscv::kItcm.base &&
                  StreamFullCoreMap::windows[0].size == riscv::kItcm.size,
              "stream-full-core-window-0: 窗口 0 MUST 等于库层表 kItcm（→ s0）");
static_assert(StreamFullCoreMap::windows[1].base == riscv::kDtcm.base &&
                  StreamFullCoreMap::windows[1].size == riscv::kDtcm.size,
              "stream-full-core-window-1: 窗口 1 MUST 等于库层表 kDtcm（→ s1）");

// ── `kReserved` 与 `kDram` MUST NOT 命中任一窗口（未映射 ⇒ 引擎 ERR ⇒ DECERR）──
static_assert((riscv::kReserved.base & ~(StreamFullCoreMap::windows[0].size - 1)) !=
                  StreamFullCoreMap::windows[0].base,
              "stream-full-core-reserved-in-table: kReserved MUST NOT 命中 w0");
static_assert((riscv::kReserved.base & ~(StreamFullCoreMap::windows[1].size - 1)) !=
                  StreamFullCoreMap::windows[1].base,
              "stream-full-core-reserved-in-table: kReserved MUST NOT 命中 w1");
static_assert((riscv::kDram.base & ~(StreamFullCoreMap::windows[0].size - 1)) !=
                  StreamFullCoreMap::windows[0].base,
              "stream-full-core-dram-in-table: kDram MUST NOT 命中 w0");
static_assert((riscv::kDram.base & ~(StreamFullCoreMap::windows[1].size - 1)) !=
                  StreamFullCoreMap::windows[1].base,
              "stream-full-core-dram-in-table: kDram MUST NOT 命中 w1");

// ── 产品引擎签名（M=2 {m0=D 腿, m1=I 腿} · S=2 {s0=I-TCM, s1=D-TCM}）────────
using StreamFullCoreDesc = axi4::FullWindowDesc<StreamFullCoreMap>;
using StreamFullCoreEngine = axi4::EngineMS<2, 2, 32, 4, 32, 4, StreamFullCoreDesc>;

// ── **N==S 硬不变量**（ADR-090 D3 / ADR-081 D1 派生口径）────────────────────
static_assert(StreamFullCoreDesc::N == StreamFullCoreEngine::kS,
              "stream-full-core-ic-guard-n-ne-s: FullWindowDesc::N MUST == EngineMS::kS"
              "（未命中哨兵错位 ⇒ 静默错路由）");

}  // namespace stream_full_core

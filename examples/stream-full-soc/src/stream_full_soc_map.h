#pragma once
// examples/stream-full-soc/src/stream_full_soc_map.h
//
// **stream-bus 产品线的 full 互连窗口表**（ADR-088 · 设计 §2）
//
// ⚠️ **派生口径**（ADR-088 D3）：区域基址/容量逐段派生自 `rv32i_mem_map.h`（编译期钉死）；
//   **不继承** `kReserved` 的 legacy 路由语义（legacy s2 tie0 ⇒ 挂死是 **legacy full SoC 装配
//   语义**，本线 `0xF000_0000` **不进表** ⇒ 引擎 ERR 档自应答 **DECERR**）。
// ⚠️ **差异登记**（golden manifest · `.rddf/checks/stream-golden-manifest.md`）：
//   ① `kReserved`：legacy=路由挂死 / stream=DECERR（故意不同 · ADR-088 D3/D5）；
//   ② `kDma`（MMIO 段）：legacy=Lite 互联 / stream=**进 full 引擎表**（ADR-088 D3 MMIO 裁定）；
//   其余 7 个 MMIO 段不进表 ⇒ 与未映射同走 ERR（值同路径异 ⇒ 差分失明面由 A3 探针判据覆盖）。
// ⚠️ **下标 == 从口**（`FullWindowDesc` 无 target · ADR-087 D4）⇒ **N==S 是承重不变量**：
//   `decode` 未命中返回 N、引擎判 `mapped=(tgt!=S)` ⇒ N≠S ⇒ 静默错路由（N<S ⇒ 未映射被
//   合法从口按 OKAY 接收 ⇒ 写坏主存；N>S ⇒ 挂死/误判）。本 TU 下方 `static_assert` 钉死，
//   S 的派生源 = `EngineMS::kS`（**禁本 TU 另写数字** —— 第二真相）。
// ⚠️ 重叠/合法性守卫复用 `FullWindowDesc` 类作用域 `static_assert`
//   （`axi-window-overlap-guard` · ADR-081 D1 判据唯一 —— 本文件 MUST NOT 再写一份）。

#include "axi4/interconnect_common.h"
#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_s6.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>

namespace stream_full_soc {

/// **4 窗 · 下标 == 从口**（w0→s0 I-TCM · w1→s1 D-TCM · w2→s2 L2 · w3→s3 dma_regs）
struct StreamFullSocMap {
    static constexpr axi4::AxiAddrWindow windows[4] = {
        {riscv::kItcm.base, riscv::kItcm.size},  // w0 → s0 = SoC 级 I-TCM
        {riscv::kDtcm.base, riscv::kDtcm.size},  // w1 → s1 = SoC 级 D-TCM
        {riscv::kDram.base, riscv::kDram.size},  // w2 → s2 = L2（下游 DRAM 私有 · ADR-086 D2）
        {riscv::kDma.base,  riscv::kDma.size},   // w3 → s3 = AxiDmaLiteRegs（差异②：MMIO 入表）
    };
};

// ── 逐段钉死「窗口 == 库层表」（编译期 · ADR-081 · 换基址即编译失败）────────
static_assert(StreamFullSocMap::windows[0].base == riscv::kItcm.base &&
                  StreamFullSocMap::windows[0].size == riscv::kItcm.size,
              "窗口 0 MUST 等于库层表 kItcm（→ s0）");
static_assert(StreamFullSocMap::windows[1].base == riscv::kDtcm.base &&
                  StreamFullSocMap::windows[1].size == riscv::kDtcm.size,
              "窗口 1 MUST 等于库层表 kDtcm（→ s1）");
static_assert(StreamFullSocMap::windows[2].base == riscv::kDram.base &&
                  StreamFullSocMap::windows[2].size == riscv::kDram.size,
              "窗口 2 MUST 等于库层表 kDram（→ s2 = L2）");
static_assert(StreamFullSocMap::windows[3].base == riscv::kDma.base &&
                  StreamFullSocMap::windows[3].size == riscv::kDma.size,
              "窗口 3 MUST 等于库层表 kDma（→ s3 · 差异② 显式登记）");

// ── `kReserved` MUST NOT 落进任何窗口（差异①的机判形态：进了表 = 本线被静默改回挂死语义）──
static_assert((riscv::kReserved.base & ~(StreamFullSocMap::windows[0].size - 1)) !=
                  riscv::kItcm.base,
              "stream-ic-reserved-in-table: kReserved MUST NOT 命中 w0");
static_assert((riscv::kReserved.base & ~(StreamFullSocMap::windows[1].size - 1)) !=
                  riscv::kDtcm.base,
              "stream-ic-reserved-in-table: kReserved MUST NOT 命中 w1");
static_assert((riscv::kReserved.base & ~(StreamFullSocMap::windows[2].size - 1)) !=
                  riscv::kDram.base,
              "stream-ic-reserved-in-table: kReserved MUST NOT 命中 w2");
static_assert((riscv::kReserved.base & ~(StreamFullSocMap::windows[3].size - 1)) !=
                  riscv::kDma.base,
              "stream-ic-reserved-in-table: kReserved MUST NOT 命中 w3");

// ── 产品引擎签名（M=3：d/i/axil；S=4：itcm/dtcm/l2/dma）· 表与装配的唯一配对 ──────
using StreamFullSocDesc = axi4::FullWindowDesc<StreamFullSocMap>;
using StreamFullSocEngine = axi4::EngineMS<3, 4, 32, 4, 32, 4, StreamFullSocDesc>;

// ── **N==S 硬不变量**（ADR-088 D3 · 判据 A8=V8）：N 从表派生、S 从引擎派生 ──────────
static_assert(StreamFullSocDesc::N == StreamFullSocEngine::kS,
              "stream-ic-n-ne-s guard: FullWindowDesc::N MUST == EngineMS::kS"
              "（未命中哨兵错位 ⇒ 静默错路由）");

}  // namespace stream_full_soc

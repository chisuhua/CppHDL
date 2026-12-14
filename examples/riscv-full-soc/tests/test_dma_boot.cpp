// examples/riscv-full-soc/tests/test_dma_boot.cpp
//
// **DMA boot 的端到端判据**（change `rv32i-full-dma-boot-2026-12` · C6 批 · AC6 /
// 母 ACs4-3）
//
// ## 判的是什么（**一条链**，缺任一环即红）
//
//   一级固件（I-TCM 的 word 0 起 · 经 `prog_*` 装载）
//     → 经 **MMIO** 写 DMA 的 4 个字（SRC / DST / LENGTH / CTRL.start）
//     → DMA 从 **SoC 内的源记忆体**搬 16 字节到 **I-TCM 的 0x100**
//     → 一级固件**轮询** `STATUS.done`
//     → 见到 done 后 `jal` 到 0x100
//     → 二级镜像执行 1 条 `sw` ⇒ `store_count` **+1**
//
// ## 为什么 `store_count` 是**承重**判据
//
// 一级固件的 4 条 `sw` 打的是 **MMIO**（DMA 寄存器窗口）⇒ ⇒ 它们**也计入**
// `store_count`（`obs_data_write_en` 是流水线的 store 事件，与是否命中 D-TCM 无关 ——
// C4 批的 `test_full_mmio` 已按同一口径判过 3 条事件）。
// ⇒ ⇒ **`store_count == 5` = 一级 4 条 + 二级 1 条**，且**与 DMA / 轮询的拍数无关**
// （循环体里没有 store）。
//
//   · `== 4` ⇒ 二级镜像**没跑** ⇒ DMA 没搬成 / 跳转没发生 / I-TCM 的 word 64 仍是初值 0
//     ⇒ 非法指令陷阱（**不会**静默通过）
//   · `> 5` ⇒ 有 store 被**重放**（C4 批修过的那类缺陷复发）
//
// ## 期望值手推（**禁**从仿真输出转录）
//
// | 量 | 手推值 | 依据 |
// |---|---|---|
// | `store_count` | **5** | 一级 4 条 MMIO `sw`（i = 2 / 4 / 6 / 8）+ 二级镜像 1 条 `sw` |
// | `writeback_count` | **≥ 7** | 一级写 x5 / x6 / x7 / x8 / x9 各 1 次（5）+ 轮询循环每轮 `lw`→x10、`andi`→x11（≥ 2） |
//
// ⚠️ **`writeback_count` 只判下界**：轮询循环的**轮数**由 DMA 的完成时刻决定 ⇒ ⇒
//   把它固定成常数 = 把时序写死（`.rddf/checks/examples-rtl-sim-targets.tsv` 的 note 明确
//   反对「按拍号硬编码会锁死时间线」）⇒ ⇒ 取**下界**；下界仍能抓住「一级根本没跑」。
//
// ⚠️ **观测面**：SoC 根只有 3 个可观测量（两个计数 + `line_id`）⇒ ⇒ `STATUS` 的终值
//   **不可观测**（不是根端口）⇒ ⇒ 它的**等价证据** = `store_count == 5`（二级跑到了
//   ⇒ done 必被看到过）。
//
// ## 已知边界（**写给读者，不是欠账**）
//
// I-L1 **没有** invalidate 通路 ⇒ ⇒ 本用例把二级镜像放在 **0x100**（一级固件执行期间
// **从未**取过的 line）⇒ ⇒ 不出现「缓存里留着旧镜像」。**若**二级镜像要覆盖**已缓存**
// 的区域 ⇒ ⇒ 需要 I-cache 失效（本 change **不做**，登记在 `tasks.md §11`）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "device.h"
#include "rv32i_full_soc_top.h"
#include "simulator.h"

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include "dma_boot_program.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using riscv_full_soc::Rv32iFullSocTop;
using riscv_full_soc::kFullLineId;

namespace {

using namespace riscv_full_soc::dma_boot;

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

}  // namespace

// ----------------------------------------------------------------------------
// D1–D5：端到端 DMA boot
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: DMA boot —— MMIO 配置 → I-TCM 装载 → 跳转执行",
          "[full-soc][dma-boot]") {
    const std::vector<std::uint32_t> prog = level1_firmware();
    // 固件 MUST 装得进装载窗口，且 MUST 不覆盖二级镜像的落点
    REQUIRE(prog.size() <= kFillWords);
    REQUIRE(4u * kFillWords <= kDstOffset);

    std::vector<std::uint32_t> img = level2_image();

    // `src_init` 是第 5 个构造参数 ⇒ 前两个（I/D-TCM 初值）留空
    ch::ch_device<Rv32iFullSocTop, std::vector<std::uint32_t>, std::vector<std::uint32_t>,
                  std::vector<std::uint32_t>>
        dev(std::vector<std::uint32_t>{}, std::vector<std::uint32_t>{}, std::move(img));
    Simulator sim(dev.context());
    auto& io = dev.instance().io();

    const bool load_clean = load_firmware(sim, io, prog);

    // ── D1：装载期两计数 MUST 仍为 0（核在复位）──
    CHECK(u64(sim.get_port_value(io.store_count)) == 0u);
    CHECK(u64(sim.get_port_value(io.writeback_count)) == 0u);
    CHECK(load_clean);

    // ── 释放复位并运行 ──
    sim.set_input_value(io.ext_rst, 0u);
    std::uint64_t prev_store = 0;
    std::uint64_t prev_wb = 0;
    bool monotonic_ok = true;
    std::uint64_t tail_store = 0;
    std::uint64_t tail_wb = 0;
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
        const std::uint64_t st = u64(sim.get_port_value(io.store_count));
        const std::uint64_t wb = u64(sim.get_port_value(io.writeback_count));
        if (st < prev_store || wb < prev_wb) monotonic_ok = false;
        prev_store = st;
        prev_wb = wb;
        if (c == kTailCycle) {
            tail_store = st;
            tail_wb = wb;
        }
    }
    sim.eval_combinational();

    const std::uint64_t stores = u64(sim.get_port_value(io.store_count));
    const std::uint64_t wbs = u64(sim.get_port_value(io.writeback_count));

    INFO("store_count=" << stores << " writeback_count=" << wbs);
    INFO("（手推：store_count == 5 = 一级 4 条 MMIO + 二级 1 条；"
         "writeback_count >= 7）");

    // ── D2：**承重判据** —— 一级 4 条 MMIO store + 二级 1 条 = 5 ──
    CHECK(stores == kExpectStores);

    // ── D3：写回数下界（一级确实执行过 + 轮询循环至少一轮）──
    CHECK(wbs >= kMinWritebacks);

    // ── D4：两计数单调不减（饱和计数器只增）──
    CHECK(monotonic_ok);

    // ── D5：尾段不再增长（二级已进入自环 ⇒ 没有迟到的 store / 写回）──
    CHECK(stores == tail_store);
    CHECK(wbs >= tail_wb);
    CHECK(u64(sim.get_port_value(io.line_id)) == u64(kFullLineId));
}

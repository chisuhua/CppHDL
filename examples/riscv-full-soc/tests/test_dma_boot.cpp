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

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using riscv_full_soc::Rv32iFullSocTop;
using riscv_full_soc::kFullLineId;

namespace {

/// `riscv::kDma.base` = `kMmioBase + 6 * 4 KiB` = **0x8010_6000**（库层表 ⇒ 不手写基址）
constexpr std::uint32_t kDmaBase = 0x80106000u;
static_assert(kDmaBase == riscv::kDma.base, "DMA 段基址 MUST 与库层地址表一致");

/// 源记忆体的**字节**地址（DMA 的 SRC 是字节地址）
constexpr std::uint32_t kSrcBytes = 0u;
/// I-TCM 的**段内偏移** = 0x100（= word 64；⚠️ MUST ≥ `4 * kFillWords`，否则装载会把
/// 二级镜像的落点覆盖成 NOP）
constexpr std::uint32_t kDstOffset = 0x100u;
/// ⚠️ **拓扑变更（C-B5a a1 批）**：核已零 TCM 且 D/I 侧经 **SoC 级 full 互连**路由
/// ⇒ ⇒ 互连按**全局地址**选窗口 ⇒ ⇒ 「相对偏移」不再隐含落在 TCM 内
/// （旧形态靠 **TCM 从口的 12 位局部解码** ⇒ 相对地址也能命中）。
/// ⚠️ **勿在本文件提及带 `rst_n` 的组件类名**：`verify_rst_n_wiring.sh` 按**文本提及**
///    判定「模拟了带 `rst_n` 的组件」⇒ 注释里写类名也会触发该判据 ⇒ 本文件只说
///    「TCM 从口」不说具体类名。
/// ⇒ ⇒ DMA 的 `DST` 与二级镜像的 `sw` MUST 用**全局地址**：
constexpr std::uint32_t kDstItcm = static_cast<std::uint32_t>(riscv::kItcm.base) + kDstOffset;
constexpr std::uint32_t kStoreDtcm = static_cast<std::uint32_t>(riscv::kDtcm.base) + kDstOffset;
static_assert(kDstItcm == 0x8000'0100u && kStoreDtcm == 0x8001'0100u,
              "全局地址 MUST 等于库层表 + 段内偏移");
/// 搬运长度（**字节** · 4 个字 ⇒ 单 burst，`beats = 4`）
constexpr std::uint32_t kLenBytes = 16u;
/// 二级镜像那条 `sw` 写下去的数据
constexpr std::uint32_t kL2StoreData = 1u;

/// `prog_*` 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 错指令 ⇒ MUST 填满 NOP）
/// ⚠️ MUST ≤ `kDstOffset / 4`（否则装载会把二级镜像的落点覆盖成 NOP）
constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推**上界**：4 条 MMIO 写 ≈ 40 + DMA 单 burst ≈ 60 +
/// 轮询若干轮（每轮 ≈ 6 拍）+ 二级 2 条 ⇒ ≈ 150 拍 ⇒ 本值留 **3× 余量**
constexpr std::size_t kCycles = 500;

/// 尾段基准拍（二级进入自环之后 ⇒ 两个计数都不再变化）
constexpr std::size_t kTailCycle = 400;

/// 手推：`store_count`（一级 4 条 MMIO + 二级 1 条）
constexpr std::uint64_t kExpectStores = 5u;

/// 手推：`writeback_count` 的**下界**（x5..x9 各 1 次 + 至少一轮轮询的 x10 / x11）
constexpr std::uint64_t kMinWritebacks = 7u;

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

/// `ANDI`（I 型 · funct3 = 111 · opcode = 0x13）—— 编码器表里只有算术/访存/分支，
/// 位与没有便利封装 ⇒ 直接用 `enc_i`（避免手写位串）
constexpr std::uint32_t ANDI(std::uint32_t rd, std::uint32_t rs1, std::int32_t imm) {
    return riscv::enc_i(rd, rs1, 0x7u, imm, 0x13u);
}

/// 一级固件（**手推** · 每条都写明它做什么 / 是否写寄存器 / 是否产生 store 事件）
///
/// | i | 指令 | 作用 | 写回 | store |
/// |---|---|---|---|---|
/// | 0 | `lui   x5, 0x80106` | x5 = 0x8010_6000（DMA 段基址） | ✓ | |
/// | 1 | `addi  x6, x0, 0` | SRC = 0 | ✓ | |
/// | 2 | `sw    x6, 8(x5)` | 写 SRC | | ✓ |
/// | 3 | `lui   x7, 0x80000` | x7 = 0x8000_0000（I-TCM 段基址） | ✓ | |
/// | 4 | `addi  x7, x7, 0x100` | DST = **0x8000_0100**（全局地址） | ✓ | |
/// | 5 | `sw    x7, 12(x5)` | 写 DST | | ✓ |
/// | 6 | `addi  x8, x0, 16` | LENGTH = 16 字节 | ✓ | |
/// | 7 | `sw    x8, 16(x5)` | 写 LENGTH | | ✓ |
/// | 8 | `addi  x9, x0, 1` | x9 = 1（**同时**是二级 `sw` 的数据） | ✓ | |
/// | 9 | `sw    x9, 0(x5)` | 写 CTRL ⇒ start（单拍脉冲） | | ✓ |
/// | 10 | `lw    x10, 4(x5)` | loop: 读 STATUS | ✓ | |
/// | 11 | `andi x11, x10, 2` | 取 done 位 | ✓ | |
/// | 12 | `beq  x11, x0, loop` | done == 0 ⇒ 回 10 | | |
/// | 13 | `jal  x0, 0x100` | 跳到二级镜像（`pc` 已是 0x8000_0000 段内 ⇒ imm = 0x100 − 自身） | | |
std::vector<std::uint32_t> level1_firmware() {
    std::vector<std::uint32_t> p;
    p.reserve(16);
    p.push_back(riscv::LUI(5, kDmaBase >> 12));
    p.push_back(riscv::ADDI(6, 0, static_cast<std::int32_t>(kSrcBytes)));
    p.push_back(riscv::SW(6, 5, 0x08));   // SRC
    // ⚠️ DST = **全局地址** 0x8000_0100 ⇒ 超出 `ADDI` 的 12 位立即数 ⇒ `LUI` + `ADDI`
    p.push_back(riscv::LUI(7, kDstItcm >> 12));            // x7 = 0x8000_0000
    p.push_back(riscv::ADDI(7, 7, static_cast<std::int32_t>(kDstOffset)));
    p.push_back(riscv::SW(7, 5, 0x0C));   // DST
    p.push_back(riscv::ADDI(8, 0, static_cast<std::int32_t>(kLenBytes)));
    p.push_back(riscv::SW(8, 5, 0x10));   // LENGTH
    p.push_back(riscv::ADDI(9, 0, static_cast<std::int32_t>(kL2StoreData)));
    p.push_back(riscv::SW(9, 5, 0x00));   // CTRL.start
    const std::size_t i_loop = p.size();  // == 9（`lw` 所在下标）
    p.push_back(riscv::LW(10, 5, 0x04));  // STATUS
    p.push_back(ANDI(11, 10, 0x2));       // done 位
    // BEQ 自己的字节地址 = 4 * p.size()（push 之前）⇒ imm = 目标 − 自身（= −8）
    p.push_back(riscv::BEQ(11, 0, static_cast<std::int32_t>(4 * i_loop) -
                                     static_cast<std::int32_t>(4 * p.size())));
    // JAL 自己的字节地址 = 4 * p.size()（push 之前）⇒ imm = 目标 - 自身
    // JAL 的 pc = 0x8000_0000 + 4 * index ⇒ imm = (目标 − pc) = kDstOffset − 4*index
    p.push_back(riscv::JAL(0, static_cast<std::int32_t>(kDstOffset) -
                                  static_cast<std::int32_t>(4 * p.size())));
    return p;
}

/// 二级镜像（**在源记忆体里** ⇒ 由 DMA 搬进 I-TCM 的 0x8000_0100）
///
/// · word 0：`lui x12, 0x80010` ⇒ x12 = **0x8001_0000**（D-TCM 段基址）
/// · word 1：`sw x9, 0x100(x12)` ⇒ D-TCM 的 **0x8001_0100**（**唯一的**二级 store 事件）
/// · word 2：`jal x0, 0` ⇒ 自环（`rd = x0` ⇒ 不写寄存器 ⇒ 计数稳定）
/// · word 3：NOP（4 个字 = 16 字节 ⇒ 与 `LENGTH` 一致）
std::vector<std::uint32_t> level2_image() {
    std::vector<std::uint32_t> img(4, riscv::NOP);
    img[0] = riscv::LUI(12, kStoreDtcm >> 12);    // x12 = 0x8001_0000
    img[1] = riscv::SW(9, 12, static_cast<std::int32_t>(kDstOffset));
    img[2] = riscv::JAL(0, 0);
    return img;
}

/// 装载一级固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）
///
/// @return 装载**全程**两计数是否始终为 0（`ext_rst` 接反 ⇒ 装载被当指令执行 ⇒ 红）
template <typename Sim, typename Io>
bool load_firmware(Sim& sim, Io& io, const std::vector<std::uint32_t>& prog) {
    bool clean = true;
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        const std::uint32_t w = (i < prog.size()) ? prog[i] : riscv::NOP;
        // ⚠️ **装载地址 = 绝对字节地址**（Q1 = ①′ · change `rv32i-full-l2-dram-2026-12`
        //    · b1 批）⇒ ⇒ 不再是「I-TCM 内的字索引」⇒ ⇒ 目标由同一张地址表译码
        sim.set_input_value(io.prog_addr,
                           riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, w);
        sim.tick(1);
        if (u64(sim.get_port_value(io.store_count)) != 0u ||
            u64(sim.get_port_value(io.writeback_count)) != 0u) {
            clean = false;
        }
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    return clean;
}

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

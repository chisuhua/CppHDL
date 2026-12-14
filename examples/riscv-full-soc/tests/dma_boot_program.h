// examples/riscv-full-soc/tests/dma_boot_program.h
//
// **DMA boot 的共享程序 / 装载原语**（change `stream-dma-boot-program-diff-2026-12`）
//
// 从 `test_dma_boot.cpp` 的匿名 namespace **逐字抽出**（legacy 断言与期望不变），
// 供 legacy 端到端测试与 stream 线同程序差分共用 ⇒ ⇒ 「同一段固件」是**同一符号**，
// 不是「两份看起来一样的」。
//
// ⚠️ 本头只放纯数据 / 纯函数：不持有任何组件、不建图 ⇒ 两线可各起 `ch_device`。
// ⚠️ 勿在本文件提及带 `rst_n` 的组件类名（`verify_rst_n_wiring.sh` 按文本提及判定）。
#pragma once

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace riscv_full_soc::dma_boot {

/// `riscv::kDma.base` = `kMmioBase + 6 * 4 KiB` = **0x8010_6000**（库层表 ⇒ 不手写基址）
inline constexpr std::uint32_t kDmaBase = 0x80106000u;
static_assert(kDmaBase == riscv::kDma.base, "DMA 段基址 MUST 与库层地址表一致");

/// 源记忆体的**字节**地址（DMA 的 SRC 是字节地址）
inline constexpr std::uint32_t kSrcBytes = 0u;
/// I-TCM 的**段内偏移** = 0x100（= word 64；⚠️ MUST ≥ `4 * kFillWords`，否则装载会把
/// 二级镜像的落点覆盖成 NOP）
inline constexpr std::uint32_t kDstOffset = 0x100u;
/// DMA 的 `DST` 与二级镜像的 `sw` MUST 用**全局地址**（SoC 级互连按全局地址选窗口）
inline constexpr std::uint32_t kDstItcm =
    static_cast<std::uint32_t>(riscv::kItcm.base) + kDstOffset;
inline constexpr std::uint32_t kStoreDtcm =
    static_cast<std::uint32_t>(riscv::kDtcm.base) + kDstOffset;
static_assert(kDstItcm == 0x8000'0100u && kStoreDtcm == 0x8001'0100u,
              "全局地址 MUST 等于库层表 + 段内偏移");
/// 搬运长度（**字节** · 4 个字 ⇒ 单 burst，`beats = 4`）
inline constexpr std::uint32_t kLenBytes = 16u;
/// 二级镜像那条 `sw` 写下去的数据
inline constexpr std::uint32_t kL2StoreData = 1u;

/// `prog_*` 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 错指令 ⇒ MUST 填满 NOP）
/// ⚠️ MUST ≤ `kDstOffset / 4`（否则装载会把二级镜像的落点覆盖成 NOP）
inline constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推**上界**：4 条 MMIO 写 ≈ 40 + DMA 单 burst ≈ 60 +
/// 轮询若干轮（每轮 ≈ 6 拍）+ 二级 2 条 ⇒ ≈ 150 拍 ⇒ 本值留 **3× 余量**
inline constexpr std::size_t kCycles = 500;

/// 尾段基准拍（二级进入自环之后 ⇒ 两个计数都不再变化）
inline constexpr std::size_t kTailCycle = 400;

/// 手推：`store_count`（一级 4 条 MMIO + 二级 1 条）
inline constexpr std::uint64_t kExpectStores = 5u;

/// 手推：`writeback_count` 的**下界**（x5..x9 各 1 次 + 至少一轮轮询的 x10 / x11）
inline constexpr std::uint64_t kMinWritebacks = 7u;

/// 分支变体的 `writeback_count` 下界：一级 5 + 一轮轮询 2 + 二级 `lui`/`addi` 2
inline constexpr std::uint64_t kMinWritebacksBranch = 9u;

/// `ANDI`（I 型 · funct3 = 111 · opcode = 0x13）—— 编码器表里只有算术/访存/分支，
/// 位与没有便利封装 ⇒ 直接用 `enc_i`（避免手写位串）
inline constexpr std::uint32_t ANDI(std::uint32_t rd, std::uint32_t rs1, std::int32_t imm) {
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
/// | 6 | `addi  x8, x0, 16` | LENGTH = 16 字节（可变：分支变体传 20） | ✓ | |
/// | 7 | `sw    x8, 16(x5)` | 写 LENGTH | | ✓ |
/// | 8 | `addi  x9, x0, 1` | x9 = 1（**同时**是二级 `sw` 的数据） | ✓ | |
/// | 9 | `sw    x9, 0(x5)` | 写 CTRL ⇒ start（单拍脉冲） | | ✓ |
/// | 10 | `lw    x10, 4(x5)` | loop: 读 STATUS | ✓ | |
/// | 11 | `andi x11, x10, 2` | 取 done 位 | ✓ | |
/// | 12 | `beq  x11, x0, loop` | done == 0 ⇒ 回 10 | | |
/// | 13 | `jal  x0, 0x100` | 跳到二级镜像（`pc` 已是 0x8000_0000 段内 ⇒ imm = 0x100 − 自身） | | |
inline std::vector<std::uint32_t> level1_firmware(std::uint32_t len_bytes = kLenBytes) {
    std::vector<std::uint32_t> p;
    p.reserve(16);
    p.push_back(riscv::LUI(5, kDmaBase >> 12));
    p.push_back(riscv::ADDI(6, 0, static_cast<std::int32_t>(kSrcBytes)));
    p.push_back(riscv::SW(6, 5, 0x08));   // SRC
    // ⚠️ DST = **全局地址** 0x8000_0100 ⇒ 超出 `ADDI` 的 12 位立即数 ⇒ `LUI` + `ADDI`
    p.push_back(riscv::LUI(7, kDstItcm >> 12));            // x7 = 0x8000_0000
    p.push_back(riscv::ADDI(7, 7, static_cast<std::int32_t>(kDstOffset)));
    p.push_back(riscv::SW(7, 5, 0x0C));   // DST
    p.push_back(riscv::ADDI(8, 0, static_cast<std::int32_t>(len_bytes)));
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

/// 一级固件按字索引取（`prog_*` 装载用；越界 = NOP）
inline std::uint32_t level1_word(std::size_t i, std::uint32_t len_bytes = kLenBytes) {
    const auto p = level1_firmware(len_bytes);
    return i < p.size() ? p[i] : riscv::NOP;
}

/// 二级镜像（**在源记忆体里** ⇒ 由 DMA 搬进 I-TCM 的 0x8000_0100）
///
/// · word 0：`lui x12, 0x80010` ⇒ x12 = **0x8001_0000**（D-TCM 段基址）
/// · word 1：`sw x9, 0x100(x12)` ⇒ D-TCM 的 **0x8001_0100**（**唯一的**二级 store 事件）
/// · word 2：`jal x0, 0` ⇒ 自环（`rd = x0` ⇒ 不写寄存器 ⇒ 计数稳定）
/// · word 3：NOP（4 个字 = 16 字节 ⇒ 与 `LENGTH` 一致）
inline std::vector<std::uint32_t> level2_image() {
    std::vector<std::uint32_t> img(4, riscv::NOP);
    img[0] = riscv::LUI(12, kStoreDtcm >> 12);    // x12 = 0x8001_0000
    img[1] = riscv::SW(9, 12, static_cast<std::int32_t>(kDstOffset));
    img[2] = riscv::JAL(0, 0);
    return img;
}

/// 二级镜像的**条件分支变体**（同程序差分的「条件控制流证据」载体）
///
/// · word 0：`lui  x12, 0x80010`        ⇒ x12 = 0x8001_0000
/// · word 1：`addi x13, x0, 1 | 2`      ⇒ match 时 x13 == x9(=1)，否则不等
/// · word 2：`bne  x13, x9, +8`         ⇒ 不等 ⇒ **跳过** word 3 的 `sw`
/// · word 3：`sw   x9, 0x100(x12)`      ⇒ 二级唯一 store（match ⇒ 执行 / mismatch ⇒ 跳过）
/// · word 4：`jal  x0, 0`               ⇒ 自环
///
/// 手推：match ⇒ `store_count` = 一级 4 + 二级 1 = **5**；mismatch ⇒ **4**（差恒 1）。
/// ⇒ ⇒ 用 `store_count`（轮询无 store ⇒ 确定性），**不用** `writeback_count`（随轮询轮数漂移）。
inline std::vector<std::uint32_t> level2_image_branch(bool match) {
    std::vector<std::uint32_t> img(5, riscv::NOP);
    img[0] = riscv::LUI(12, kStoreDtcm >> 12);
    img[1] = riscv::ADDI(13, 0, match ? 1 : 2);
    img[2] = riscv::BNE(13, 9, 8);   // 不等 ⇒ 跳过 word 3（+8 字节）
    img[3] = riscv::SW(9, 12, static_cast<std::int32_t>(kDstOffset));
    img[4] = riscv::JAL(0, 0);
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
        if (static_cast<std::uint64_t>(sim.get_port_value(io.store_count)) != 0u ||
            static_cast<std::uint64_t>(sim.get_port_value(io.writeback_count)) != 0u) {
            clean = false;
        }
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    return clean;
}

}  // namespace riscv_full_soc::dma_boot

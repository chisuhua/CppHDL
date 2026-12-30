#pragma once
// examples/ch-dev/tests/ch_verif_dev_device_truth_table.h
//
// ch-dev 器件级业务真值表（**X1 独立 change** `ch-verif-dev-cache-scenarios-2026-12`
// · 契约依据 = ADR-104 V7 + 缺口清单 §4 · **与 ADR-105 解耦** —— 测试侧）：
//   **同一张表同时生成激励与期望**（禁两处各写一份 —— 库内无业务语义）。
//
// 手推期望的权威 = 器件契约（**不抄仿真输出**）：
//   · RAM 从端（`ChMemMappedRamSlave` · `include/ch-dev/AGENTS.md`）：
//     4 字节银行 · 小端（`wstrb` bit i ↔ byte i）· 无 RMW（未选道字节天然保持）·
//     窗口内 + 4B 对齐 + `size == log2(DW/8)` + `len == 0` + `INCR` +
//     `opcode ∈ {Get, PutFull, PutPartial}` ⇒ 合法；
//     其余 ⇒ 显式失败（读 = `len+1` 拍 `SlaveErr`（末拍 `last=1` · id 回显 · data=0）；
//     写 = 排空 `wr_beat` 至 `last` 后保持型 `SlaveErr`（id 回显））。
//     写提交观测 `wr_obs_addr` / `wr_obs_data` = 该次**合法**总线写的绝对地址 /
//     **`wr_beat_data` 原值（未与旧行合并）**；`wr_obs_valid` = 单拍脉冲；
//     非法写 / direct 写**不产生**。
//   · 寄存器块（`ChMemMappedRegBlock` + 本表自定义 `RegSpec`）：
//     `RO` 写不改值（响应仍 `Okay`）· `RW` 按 `wstrb` 字节道合并后按 `width` 掩码 ·
//     写副作用寄存器 = 提交拍脉冲 + `wr_se_count` 累计（**`wstrb == 0` 的写不触发**）·
//     窗口内但**未命中任何 `RegEntry::offset`** ⇒ 显式失败（`SlaveErr`）。

#include "ch-dev/ch_dev_common.h"
#include "interconnect/canonical/fields.h"

#include <array>
#include <cstdint>

namespace ch_verif_dev_truth {

using ch::interconnect::canonical::kOpGet;
using ch::interconnect::canonical::kOpPutFull;
using ch::interconnect::canonical::kOpPutPartial;
using ch::interconnect::canonical::kRespOkay;
using ch::interconnect::canonical::kRespSlaveErr;

// ── 面参数 ────────────────────────────────────────────────────────────────
inline constexpr unsigned kAW = 32;
inline constexpr unsigned kIDW = 4;   // ⚠️ 须容下本表全部 `id`（RAM 1..7 · 寄存器块 7..15）
inline constexpr unsigned kDW = 32;
inline constexpr unsigned kSW = 4;

// ── RAM 窗口（4 KiB ⇒ Words = 1024；`Words * (DW/8) == WindowSize`）────────
inline constexpr std::uint64_t kRamBase = 0x8000'0000ull;
inline constexpr unsigned kRamSize = 0x0000'1000u;
inline constexpr unsigned kRamWords = kRamSize / (kDW / 8);

// ── 寄存器块窗口（256 B）────────────────────────────────────────────────
inline constexpr std::uint64_t kRegBase = 0x4000'0000ull;
inline constexpr unsigned kRegSize = 0x0000'0100u;

// ── RAM 业务序列（字节道实验）────────────────────────────────────────────
// 整字写 0x11223344 ⇒ bank0=0x44 · bank1=0x33 · bank2=0x22 · bank3=0x11
inline constexpr std::uint64_t kRamWordAddr = kRamBase + 0x20;
inline constexpr std::uint64_t kRamWordValue = 0x1122'3344ull;
// 部分写：只写字节 1（`wstrb = 0b0010`）· 数据字节 1 = 0xAA ⇒ 其余字节天然保持
// ⚠️ 小端：byte1 = bits[15:8] ⇒ 「字节 1 = 0xAA」对应整字 **0x0000AA00**（不是 0x00AA0000）
inline constexpr std::uint8_t kRamByteStrobe = 0x2u;
inline constexpr std::uint64_t kRamByteData = 0x0000'AA00ull;
inline constexpr std::uint64_t kRamWordAfterByte = 0x1122'AA44ull;

// ── 寄存器块业务序列 ─────────────────────────────────────────────────────
inline constexpr std::uint64_t kRegRwOffset = 0x00;
inline constexpr std::uint64_t kRegRoOffset = 0x04;
inline constexpr std::uint64_t kRegSeOffset = 0x08;
inline constexpr std::uint64_t kRegRwValue = 0xA5A5'A5A5ull;
inline constexpr std::uint64_t kRegRoReset = 0x1234'5678ull;
inline constexpr std::uint64_t kRegRoWriteValue = 0xFFFF'FFFFull;
inline constexpr std::uint64_t kRegSeValue = 0x0000'0001ull;
inline constexpr std::uint64_t kRegSeCount = 2ull;  // 两次 `wstrb != 0` 的副作用写 ⇒ 计数 2

// ── 错误路径 ─────────────────────────────────────────────────────────────
inline constexpr std::uint64_t kRamOutOfWindow = kRamBase + kRamSize;
inline constexpr std::uint64_t kRegUnmappedOffset = 0x10;  // 窗口内 · 无 RegEntry
inline constexpr std::uint64_t kRegOutOfWindow = kRegBase + kRegSize;

/// 寄存器表（**测试侧器件语义** —— 库内不持有任何器件真值表）
using DevRegSpec = ch::ch_dev::ChRegSpec<
    kRegBase, kRegSize,
    ch::ch_dev::RegEntry<0x00, 32, 0, ch::ch_dev::RegAccess::RW>,
    ch::ch_dev::RegEntry<0x04, 32, kRegRoReset, ch::ch_dev::RegAccess::RO>,
    ch::ch_dev::RegEntry<0x08, 32, 0, ch::ch_dev::RegAccess::RW, false, true>>;

/// 一行 = 一次总线事务（激励 + 期望同源）
struct Row {
    const char *name;
    bool write;               ///< true = 写 · false = 读
    std::uint64_t addr;
    std::uint64_t wdata;
    std::uint8_t wstrb;
    std::uint64_t size_log2;  ///< `size` 字段（log2 字节数）
    std::uint64_t opcode;     ///< 写：`kOpPutFull` / `kOpPutPartial`（**按字节道语义选**）
    std::uint64_t id;
    std::uint64_t expect_resp;      ///< 期望 resp 码
    std::uint64_t expect_rdata;     ///< 期望读回整字（`check_rdata` 为真时）
    bool check_rdata;
};

/// RAM 序列（**手推**）：整字写 → 读回 → 字节道部分写 → 读回 → 窗口外读 → 窄读 → 窗口外写
inline constexpr std::array<Row, 7> kRamRows = {{
    {"ram: write full word", true, kRamWordAddr, kRamWordValue, 0xFu, 2, kOpPutFull, 1, kRespOkay, 0,
     false},
    {"ram: read back full word", false, kRamWordAddr, 0, 0, 2, kOpGet, 2, kRespOkay, kRamWordValue,
     true},
    {"ram: write byte lane 1 only", true, kRamWordAddr, kRamByteData, kRamByteStrobe, 2, kOpPutPartial,
     3, kRespOkay, 0, false},
    {"ram: read back merged word", false, kRamWordAddr, 0, 0, 2, kOpGet, 4, kRespOkay,
     kRamWordAfterByte, true},
    {"ram: error read out of window", false, kRamOutOfWindow, 0, 0, 2, kOpGet, 5, kRespSlaveErr, 0,
     false},
    {"ram: error narrow read (size=1)", false, kRamWordAddr, 0, 0, 1, kOpGet, 6, kRespSlaveErr, 0,
     false},
    {"ram: error write out of window (no wr_obs)", true, kRamOutOfWindow, 0xFFFF'FFFFull, 0xFu, 2,
     kOpPutFull, 7, kRespSlaveErr, 0, false},
}};

/// 寄存器块序列（**手推**）：RW 写 → 读回 · RO 写（不改值）→ 读回 · 副作用写 ×2 ·
/// `wstrb=0` 的副作用写（不触发）· 未映射偏移读 · 窗口外读
inline constexpr std::array<Row, 9> kRegRows = {{
    {"reg: write RW register", true, kRegBase + kRegRwOffset, kRegRwValue, 0xFu, 2, kOpPutFull, 7,
     kRespOkay, 0, false},
    {"reg: read back RW register", false, kRegBase + kRegRwOffset, 0, 0, 2, kOpGet, 8, kRespOkay,
     kRegRwValue, true},
    {"reg: write RO register (value unchanged)", true, kRegBase + kRegRoOffset, kRegRoWriteValue, 0xFu,
     2, kOpPutFull, 9, kRespOkay, 0, false},
    {"reg: read back RO register (reset value)", false, kRegBase + kRegRoOffset, 0, 0, 2, kOpGet, 10,
     kRespOkay, kRegRoReset, true},
    {"reg: write side-effect register", true, kRegBase + kRegSeOffset, kRegSeValue, 0xFu, 2,
     kOpPutFull, 11, kRespOkay, 0, false},
    {"reg: write side-effect register again (count -> 2)", true, kRegBase + kRegSeOffset, kRegSeValue,
     0xFu, 2, kOpPutFull, 12, kRespOkay, 0, false},
    {"reg: write side-effect register with wstrb=0 (no trigger)", true, kRegBase + kRegSeOffset,
     kRegSeValue, 0x0u, 2, kOpPutPartial, 13, kRespOkay, 0, false},
    {"reg: error read unmapped offset", false, kRegBase + kRegUnmappedOffset, 0, 0, 2, kOpGet, 14,
     kRespSlaveErr, 0, false},
    {"reg: error read out of window", false, kRegOutOfWindow, 0, 0, 2, kOpGet, 15, kRespSlaveErr, 0,
     false},
}};

/// ⚠️ `id` MUST < 2^kIDW（否则**运行期**被截断 ⇒ 断言红且难定位）⇒ 编译期钉死
template <std::size_t N>
constexpr bool ids_fit(const std::array<Row, N> &rows, unsigned idw) {
    const std::uint64_t limit = 1ull << idw;
    for (const Row &r : rows) {
        if (r.id >= limit) {
            return false;
        }
    }
    return true;
}
static_assert(ids_fit(kRamRows, kIDW),
              "ch-verif-dev-truth: RAM 行的 id MUST < 2^kIDW（否则运行期截断）");
static_assert(ids_fit(kRegRows, kIDW),
              "ch-verif-dev-truth: 寄存器块行的 id MUST < 2^kIDW（否则运行期截断）");

}  // namespace ch_verif_dev_truth

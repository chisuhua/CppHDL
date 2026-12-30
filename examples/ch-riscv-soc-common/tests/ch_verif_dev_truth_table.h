#pragma once
// examples/ch-riscv-soc-common/tests/ch_verif_dev_truth_table.h
//
// 器件合法性真值表（ADR-104 · V7 · 测试侧具名文件）：
//   **同一张表同时生成激励与期望**（禁两处各写一份）。
//
// 窗口与 ch-riscv mini SoC 的 s0/s1 一致（ChRiscvSocWinMap · static_assert 在测试里）。
// 触发链：s1.status（offset 0x0C · 写副作用）⇒ harness 把 wr_se_valid 接到 s0 RAM
// 的 direct_we（固定地址 / 数据的 direct 写），再由 Driver 读回 s0 RAM 比对。

#include "interconnect/canonical/fields.h"

#include <array>
#include <cstdint>

namespace ch_verif_soc_truth {

using ch::interconnect::canonical::kRespOkay;
using ch::interconnect::canonical::kRespSlaveErr;

enum class Dev : unsigned { Ram = 0, Reg = 1 };
enum class Op : unsigned { Read = 0, Write = 1 };

inline constexpr std::uint64_t kRamBase = 0x8000'0000ull;
inline constexpr unsigned kRamSize = 0x0002'0000u;
inline constexpr std::uint64_t kRegBase = 0x1000'0000ull;
inline constexpr unsigned kRegSize = 0x0000'1000u;

// 写副作用触发链（s1.status ⇒ s0 RAM direct write）
inline constexpr std::uint64_t kStatusOffset = 0x0C;
inline constexpr std::uint64_t kStatusWriteValue = 0x0000'0001ull;
inline constexpr std::uint64_t kTriggerRamAddr = kRamBase + 0x10;
inline constexpr std::uint64_t kTriggerRamData = 0xCAFE'0001ull;
inline constexpr std::uint64_t kExpectedStatusSeCount = 1;

// 错误路径（窗口外访问 ⇒ SlaveErr）
inline constexpr std::uint64_t kRegOutOfWindow = kRegBase + kRegSize;
inline constexpr std::uint64_t kRamOutOfWindow = kRamBase + kRamSize;

struct Row {
    const char *name;
    Dev dev;
    Op op;
    std::uint64_t addr;
    std::uint64_t wdata;
    std::uint8_t wstrb;
    std::uint64_t id;
    std::uint64_t expect_resp;
    std::uint64_t expect_rdata;
    bool check_rdata;
};

inline constexpr std::array<Row, 9> kRows = {{
    {"write s1 RW register", Dev::Reg, Op::Write, kRegBase + 0x00,
     0x1111'2222ull, 0xFu, 1, kRespOkay, 0, false},
    {"read s1 RW register", Dev::Reg, Op::Read, kRegBase + 0x00, 0,
     0, 0, kRespOkay, 0x1111'2222ull, true},
    {"write s1 status (triggers s0 RAM direct write)", Dev::Reg, Op::Write,
     kRegBase + kStatusOffset, kStatusWriteValue, 0xFu, 1, kRespOkay, 0, false},
    {"read s1 status", Dev::Reg, Op::Read, kRegBase + kStatusOffset, 0,
     0, 0, kRespOkay, kStatusWriteValue, true},
    {"read s0 RAM triggered word", Dev::Ram, Op::Read, kTriggerRamAddr, 0,
     0, 1, kRespOkay, kTriggerRamData, true},
    {"write s0 RAM word", Dev::Ram, Op::Write, kRamBase + 0x20,
     0x5A5A'1234ull, 0xFu, 0, kRespOkay, 0, false},
    {"read s0 RAM word", Dev::Ram, Op::Read, kRamBase + 0x20, 0,
     0, 1, kRespOkay, 0x5A5A'1234ull, true},
    {"error: read s1 out of window", Dev::Reg, Op::Read, kRegOutOfWindow, 0,
     0, 0, kRespSlaveErr, 0, false},
    {"error: write s0 out of window", Dev::Ram, Op::Write, kRamOutOfWindow,
     0xFFFF'FFFFull, 0xFu, 1, kRespSlaveErr, 0, false},
}};

} // namespace ch_verif_soc_truth

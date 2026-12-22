#pragma once
// tests/ch_cpu_tb.h —— ch-cpu（stream-native RV32I）测试夹具
//
// 内容：
//   ① RV32I 指令编码器（**自实现**，零 `include/cpu/**` 依赖）
//   ② `ChCpuTbTop` —— 测试用 DUT：ChCpuCore + 每腿 ChCpuAdapter
//      （对外平铺标量 I/D 两腿 + rst_n + 观测口；slave 在夹具内装配）
//   ③ `ChCpuTb` —— 共享平坦 RAM slave 驱动器（A / DW / R 三通道 + 观测）
//
// ⚠️ **零 include/cpu 纪律**（ADR-096 D1）：本头**不得** `#include "cpu/..."`；
//    指令编码与地址常量在本地独立定义（`include/ch-cpu/ch_cpu_mem_map.h` 亦自有一份）。
//
// ⚠️ **为什么根 `tests/` 自带封装层**（而不是复用示例头）：
//    `scripts/verify_no_duplicate_rv32i_headers.sh` C3 禁止根 `tests/**`
//    引用示例目录的路径 ⇒ ⇒ 测试 MUST 自带 DUT 组装。
//    ⚠️ 本封装层是**测试脚手架**（test-only），不是产品封装层 ——
//    产品封装层 = `examples/ch-riscv-mini/ch_riscv_mini_top.h`（ADR-096 D7 R1）。
//
// ⚠️ **共享 RAM 仲裁口径**（ADR-096 D7 R7）：
//   · 一个平坦 RAM 覆盖 I 区（`0x8000_0000` 起）与 D 区（`0x8001_0000` 起）；
//   · 每拍至多接受一个 A：**I 腿固定优先**，D 腿同拍被反压（`d_a_ready=0`）；
//   · 写事务：A 接受后等 DW（tag 回显），DW 到达即按 `mask` 做字节道 RMW，再回 R；
//   · R 每拍至多一笔，**按腿 + 接受顺序**返回。
//
// SPDX-License-Identifier: BSD-3-Clause

#include "ch.hpp"
#include "component.h"
#include "simulator.h"

#include "ch-cpu/ch_cpu_adapter.h"
#include "ch-cpu/ch_cpu_core.h"
#include "ch-cpu/ch_cpu_pack.h"
#include "ch-cpu/ch_cpu_ports.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ch_cpu_tb {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::core::get_bundle_width;
using ch::ch_cpu::ch_cpu_pack;
using ch::ch_cpu::ch_cpu_unpack;

// ── 地址常量（与 include/ch-cpu/ch_cpu_mem_map.h 独立定义的一致口径）──────
inline constexpr std::uint32_t kIBase = 0x80000000u;
inline constexpr std::uint32_t kDBase = 0x80010000u;
inline constexpr std::uint32_t kTohostAddr = kDBase;  // 官方 env 的 tohost

// ══════════════════════════════════════════════════════════════════════
// ① RV32I 指令编码器（自实现 · 零 include/cpu 依赖）
// ══════════════════════════════════════════════════════════════════════
inline std::uint32_t enc_r(std::uint32_t op, std::uint32_t rd, std::uint32_t f3,
                           std::uint32_t rs1, std::uint32_t rs2,
                           std::uint32_t f7 = 0) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20) | ((f7 & 0x7fu) << 25);
}
inline std::uint32_t enc_i(std::uint32_t op, std::uint32_t rd, std::uint32_t f3,
                           std::uint32_t rs1, std::int32_t imm) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) |
           ((static_cast<std::uint32_t>(imm) & 0xfffu) << 20);
}
inline std::uint32_t enc_s(std::uint32_t op, std::uint32_t f3, std::uint32_t rs1,
                           std::uint32_t rs2, std::int32_t imm) {
    const std::uint32_t u = static_cast<std::uint32_t>(imm);
    return (op & 0x7fu) | ((u & 0x1fu) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20) |
           (((u >> 5) & 0x7fu) << 25);
}
inline std::uint32_t enc_b(std::uint32_t f3, std::uint32_t rs1, std::uint32_t rs2,
                           std::int32_t imm) {
    const std::uint32_t u = static_cast<std::uint32_t>(imm);
    return 0x63u | (((u >> 11) & 1u) << 7) | (((u >> 1) & 0xfu) << 8) |
           ((f3 & 7u) << 12) | ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20) |
           (((u >> 5) & 0x3fu) << 25) | (((u >> 12) & 1u) << 31);
}
inline std::uint32_t enc_u(std::uint32_t op, std::uint32_t rd,
                           std::uint32_t imm20) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((imm20 & 0xfffffu) << 12);
}
inline std::uint32_t enc_j(std::uint32_t rd, std::int32_t imm) {
    const std::uint32_t u = static_cast<std::uint32_t>(imm);
    return 0x6fu | ((rd & 31u) << 7) | (((u >> 12) & 0xffu) << 12) |
           (((u >> 11) & 1u) << 20) | (((u >> 1) & 0x3ffu) << 21) |
           (((u >> 20) & 1u) << 31);
}
inline std::uint32_t enc_csr(std::uint32_t f3, std::uint32_t rd,
                             std::uint32_t csr, std::uint32_t rs1) {
    return 0x73u | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((csr & 0xfffu) << 20);
}

// 常用指令
inline std::uint32_t addi(std::uint32_t rd, std::uint32_t rs1, std::int32_t imm) {
    return enc_i(0x13, rd, 0, rs1, imm);
}
inline std::uint32_t add(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 0, rs1, rs2);
}
inline std::uint32_t sub(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 0, rs1, rs2, 0x20);
}
inline std::uint32_t sll(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 1, rs1, rs2);
}
inline std::uint32_t slt(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 2, rs1, rs2);
}
inline std::uint32_t sltu(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 3, rs1, rs2);
}
inline std::uint32_t xor_(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 4, rs1, rs2);
}
inline std::uint32_t srl(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 5, rs1, rs2);
}
inline std::uint32_t sra(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 5, rs1, rs2, 0x20);
}
inline std::uint32_t or_(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 6, rs1, rs2);
}
inline std::uint32_t and_(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 7, rs1, rs2);
}
inline std::uint32_t sw(std::uint32_t rs2, std::int32_t imm, std::uint32_t rs1) {
    return enc_s(0x23, 2, rs1, rs2, imm);
}
inline std::uint32_t sh(std::uint32_t rs2, std::int32_t imm, std::uint32_t rs1) {
    return enc_s(0x23, 1, rs1, rs2, imm);
}
inline std::uint32_t sb(std::uint32_t rs2, std::int32_t imm, std::uint32_t rs1) {
    return enc_s(0x23, 0, rs1, rs2, imm);
}
inline std::uint32_t lw(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 2, rs1, imm);
}
inline std::uint32_t lh(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 1, rs1, imm);
}
inline std::uint32_t lhu(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 5, rs1, imm);
}
inline std::uint32_t lb(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 0, rs1, imm);
}
inline std::uint32_t lbu(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 4, rs1, imm);
}
inline std::uint32_t beq(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(0, rs1, rs2, imm);
}
inline std::uint32_t bne(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(1, rs1, rs2, imm);
}
inline std::uint32_t blt(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(4, rs1, rs2, imm);
}
inline std::uint32_t bge(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(5, rs1, rs2, imm);
}
inline std::uint32_t bltu(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(6, rs1, rs2, imm);
}
inline std::uint32_t bgeu(std::uint32_t rs1, std::uint32_t rs2, std::int32_t imm) {
    return enc_b(7, rs1, rs2, imm);
}
inline std::uint32_t jal(std::uint32_t rd, std::int32_t imm) {
    return enc_j(rd, imm);
}
inline std::uint32_t jalr(std::uint32_t rd, std::uint32_t rs1, std::int32_t imm) {
    return enc_i(0x67, rd, 0, rs1, imm);
}
inline std::uint32_t lui(std::uint32_t rd, std::uint32_t imm20) {
    return enc_u(0x37, rd, imm20);
}
inline std::uint32_t auipc(std::uint32_t rd, std::uint32_t imm20) {
    return enc_u(0x17, rd, imm20);
}
inline constexpr std::uint32_t kEcall = 0x00000073u;
inline constexpr std::uint32_t kEbreak = 0x00100073u;
inline constexpr std::uint32_t kWfi = 0x10500073u;
inline constexpr std::uint32_t kMret = 0x30200073u;
inline constexpr std::uint32_t kSret = 0x10200073u;

// CSR 地址（与 include/ch-cpu/ch_cpu_mem_map.h 独立定义的一致口径）
inline constexpr std::uint32_t kCsrMstatus = 0x300u;
inline constexpr std::uint32_t kCsrMtvec = 0x305u;
inline constexpr std::uint32_t kCsrMscratch = 0x340u;
inline constexpr std::uint32_t kCsrMepc = 0x341u;
inline constexpr std::uint32_t kCsrMcause = 0x342u;
inline constexpr std::uint32_t kCsrMtval = 0x343u;
inline constexpr std::uint32_t kCsrMhartid = 0xF14u;
inline constexpr std::uint32_t kCsrMcycle = 0xB00u;
inline constexpr std::uint32_t kCsrMinstret = 0xB02u;
// 未实现地址（读 0 / 写忽略 / 不 trap）
inline constexpr std::uint32_t kCsrUnimplemented = 0x7C0u;

// ══════════════════════════════════════════════════════════════════════
// ② 测试用 DUT：Core + 每腿 ChCpuAdapter（平铺标量端口面）
// ══════════════════════════════════════════════════════════════════════
class ChCpuTbTop : public ch::Component {
public:
    using PA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
    using PDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
    using PR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
    using MP = ch::ch_cpu::ChCpuMasterPorts<32, 4, 32, 4>;

    __io(
        ch_in<ch_bool> rst_n;
        MP i_m{"i_"};
        MP d_m{"d_"};
        ch_out<ch_bool> fetch_err;
        ch_out<ch_bool> data_err;
        ch_out<ch_bool> opcode_err;
        ch_out<ch_uint<32>> obs_pc;
        ch_out<ch_uint<32>> obs_instret;
    )

    ChCpuTbTop(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_tb_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ch::ch_cpu::ChCpuCore> core{"core"};
        core.io().rst_n <<= ch_bool(io().rst_n.impl());

        // ── I 腿 ──────────────────────────────────────────────
        {
            ch_stream<PA> ia;
            ia.ready <<= ch_bool(io().i_m.a_ready.impl());
            ia.payload = ch_cpu_unpack<PA>(ch_uint<get_bundle_width<PA>()>(
                core.io().i_a.payload.impl()));
            ia.valid = ch_bool(core.io().i_a.valid.impl());
            core.io().i_a.ready <<= ch_bool(ia.ready.impl());

            ch_stream<PDW> zdw;
            zdw.payload = ch_cpu_unpack<PDW>(ch_uint<get_bundle_width<PDW>()>(
                ch_uint<get_bundle_width<PDW>()>(0)));
            zdw.valid = ch_bool(false);
            zdw.ready <<= ch_bool(false);

            ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_stream_out(io().i_m, ia, zdw);

            ch_stream<PR> ir;
            ir.ready <<= ch_bool(core.io().i_r.ready.impl());
            ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_stream_in(io().i_m, ir);
            core.io().i_r.payload <<= ch_cpu_pack(ir.payload);
            core.io().i_r.valid <<= ch_bool(ir.valid.impl());
        }

        // ── D 腿 ──────────────────────────────────────────────
        {
            ch_stream<PA> da;
            da.ready <<= ch_bool(io().d_m.a_ready.impl());
            da.payload = ch_cpu_unpack<PA>(ch_uint<get_bundle_width<PA>()>(
                core.io().d_a.payload.impl()));
            da.valid = ch_bool(core.io().d_a.valid.impl());
            core.io().d_a.ready <<= ch_bool(da.ready.impl());

            ch_stream<PDW> ddw;
            ddw.ready <<= ch_bool(io().d_m.dw_ready.impl());
            ddw.payload = ch_cpu_unpack<PDW>(ch_uint<get_bundle_width<PDW>()>(
                core.io().d_dw.payload.impl()));
            ddw.valid = ch_bool(core.io().d_dw.valid.impl());
            core.io().d_dw.ready <<= ch_bool(ddw.ready.impl());

            ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_stream_out(io().d_m, da, ddw);

            ch_stream<PR> dr;
            dr.ready <<= ch_bool(core.io().d_r.ready.impl());
            ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>::master_stream_in(io().d_m, dr);
            core.io().d_r.payload <<= ch_cpu_pack(dr.payload);
            core.io().d_r.valid <<= ch_bool(dr.valid.impl());
        }

        io().fetch_err <<= core.io().fetch_err;
        io().data_err <<= core.io().data_err;
        io().opcode_err <<= core.io().opcode_err;
        io().obs_pc <<= ch_uint<32>(core.io().obs_pc.impl());
        io().obs_instret <<= ch_uint<32>(core.io().obs_instret.impl());
        io().i_m.opcode_err <<= ch_bool(false);
        io().d_m.opcode_err <<= ch_bool(false);
    }
};


// ══════════════════════════════════════════════════════════════════════
// ③ 共享平坦 RAM slave 驱动器
// ══════════════════════════════════════════════════════════════════════

/// 一次已接受的写事务（A + DW 配对）
///
/// ⚠️ **用 `active` 标志判定在途**（**不用 `addr != 0`**）——
///    地址 0 是合法地址（`sw x3, 0(x0)`）⇒ 用 addr 判定会把地址 0 的写事务
///    误判成「无在途」⇒ DW 永不被接受 ⇒ 死锁。
struct PendingWrite {
    std::uint32_t addr = 0;
    std::uint32_t mask = 0;
    std::uint32_t tag = 0;
    bool active = false;
    bool has_dw = false;
    std::uint32_t data = 0;
    std::uint64_t accept_seq = 0;  // 该写 A 被接受时的全局序（R 返回序位）
};

/// early-DW 暂存槽（D7 R6：无待配对 A 的 DW 先锁存；1 深/腿）
struct EarlyDw {
    bool valid = false;
    std::uint32_t data = 0;
    std::uint32_t mask = 0;
    std::uint32_t tag = 0;
};

/// 响应队列项
struct Response {
    std::uint32_t data = 0;
    std::uint32_t mask = 0;
    std::uint32_t status = 0;
    std::uint32_t tag = 0;
    bool bad = false;
    int delay = 2;  // 入队后到可被驱动的等待拍数
    std::uint64_t seq = 0;  // 跨腿全局返回序（= 对应 A 接受时刻的 accept seq）
};

/// 共享平坦 RAM（字节地址 → 字节）
class Ram {
public:
    std::unordered_map<std::uint32_t, std::uint8_t> mem;

    std::uint32_t read_word(std::uint32_t addr) const {
        std::uint32_t v = 0;
        for (int b = 0; b < 4; ++b) {
            auto it = mem.find((addr & ~3u) + static_cast<std::uint32_t>(b));
            if (it != mem.end()) v |= static_cast<std::uint32_t>(it->second) << (8 * b);
        }
        return v;
    }
    void write_byte(std::uint32_t addr, std::uint8_t v) { mem[addr] = v; }
    void write_word(std::uint32_t addr, std::uint32_t v) {
        for (int b = 0; b < 4; ++b) {
            write_byte((addr & ~3u) + static_cast<std::uint32_t>(b),
                       static_cast<std::uint8_t>((v >> (8 * b)) & 0xffu));
        }
    }
    /// 按字节道掩码做 RMW（写事务落地）
    void apply_write(std::uint32_t addr, std::uint32_t mask, std::uint32_t data) {
        for (int b = 0; b < 4; ++b) {
            if (!(mask & (1u << b))) continue;
            write_byte((addr & ~3u) + static_cast<std::uint32_t>(b),
                       static_cast<std::uint8_t>((data >> (8 * b)) & 0xffu));
        }
    }
};

/// 两腿（A / DW / R）slave 状态机 + 观测
class SlaveState {
public:
    Ram ram;
    PendingWrite pending[2];       // 0 = I 腿 · 1 = D 腿（已接受写 A 等 DW）
    std::deque<Response> rsp[2];   // 每腿响应队列（按接受顺序）
    EarlyDw early[2];              // 每腿 1 深 early-DW 暂存槽（D7 R6）
    std::uint64_t next_accept_seq = 0;  // 跨腿全局 accept 序（D7 R7 返回顺序）

    /// 观测：本拍是否发生孤儿 DW 丢弃（寄存单拍；`begin_cycle` 清零）
    bool orphan_dw_pulse = false;
    std::vector<std::uint32_t> orphan_dw_tags;
    std::uint32_t orphan_dw_count = 0;

    /// 观测：跨腿全局返回顺序（leg / tag / seq）
    struct ServedEvent {
        int leg = 0;
        std::uint32_t tag = 0;
        std::uint64_t seq = 0;
    };
    std::vector<ServedEvent> served_events;

    /// 观测：tohost 写（官方协议判据）
    bool saw_tohost = false;
    std::uint32_t tohost_value = 0;
    std::uint32_t tohost_addr = 0;

    /// 观测：store 提交事件序列
    struct StoreEvent {
        std::uint32_t addr = 0;
        std::uint32_t data = 0;
        std::uint32_t mask = 0;
    };
    std::vector<StoreEvent> stores;

    /// 观测：A 通道接受序列（腿 + 地址 + tag + opcode + mask）
    struct AcceptEvent {
        int leg = 0;
        std::uint32_t addr = 0;
        std::uint32_t tag = 0;
        std::uint32_t opcode = 0;
        std::uint32_t mask = 0;
        std::uint64_t cycle = 0;
        std::uint64_t seq = 0;  // 跨腿全局 accept 序
    };
    std::vector<AcceptEvent> accepts;

    /// 观测：每腿 R 响应的 tag 出队顺序（按接受顺序）
    std::vector<std::uint32_t> served_tags[2];

    /// 错误注入：命中 (leg, addr>>2) 的读返回 bad 响应
    int err_leg = -1;
    std::uint32_t err_word = 0;
    std::uint32_t err_status = 3;  // DecErr

    /// 反压注入：指定腿的 a_ready 在下一拍为 0（测反压保持）
    bool stall_a[2] = {false, false};
    /// DW 反压注入：指定腿在 pending 写时 dw_ready 保持 0（测 DW 反压保持）
    bool stall_dw[2] = {false, false};
    /// 响应可驱动延迟（按腿；默认 2 = 既有行为；测试可调大/调小）
    int rsp_delay[2] = {2, 2};

    /// 复位清空 slave 状态（随核同复位）：pending / early 槽 / 响应队列
    void reset_state() {
        pending[0] = PendingWrite{};
        pending[1] = PendingWrite{};
        early[0] = EarlyDw{};
        early[1] = EarlyDw{};
        rsp[0].clear();
        rsp[1].clear();
        orphan_dw_pulse = false;
    }

    /// 每拍开始：清本拍孤儿 DW 脉冲（寄存单拍）
    void begin_cycle() { orphan_dw_pulse = false; }

    void mark_orphan_dw(std::uint32_t tag) {
        orphan_dw_pulse = true;
        ++orphan_dw_count;
        orphan_dw_tags.push_back(tag);
    }

    /// 写事务提交（RMW 落盘 + 入队 R；R.seq = 对应 A 接受序）
    void commit_write(int leg, std::uint32_t addr, std::uint32_t mask,
                      std::uint32_t data, std::uint32_t tag, std::uint64_t seq) {
        const bool werr = (err_leg == leg && (addr >> 2) == err_word);
        if (!werr) ram.apply_write(addr, mask, data);
        Response r;
        r.data = 0;  // 写事务：R.data = 0（D2 真值表）
        r.mask = 0;  // 写事务：R.mask = 0
        r.status = werr ? err_status : 0u;
        r.bad = werr;
        r.tag = tag;
        r.seq = seq;
        r.delay = rsp_delay[leg];
        rsp[leg].push_back(r);
    }

    /// DW 握手（D7 R6）：同 tag 在途写 A 配对提交；否则进 1 深 early 槽 / 槽满丢新 + 脉冲
    void on_dw_accept(int leg, std::uint32_t data, std::uint32_t mask, std::uint32_t tag) {
        PendingWrite &w = pending[leg];
        EarlyDw &e = early[leg];
        if (w.active && w.tag == tag) {
            commit_write(leg, w.addr, mask, data, tag, w.accept_seq);
            w = PendingWrite{};
        } else if (!e.valid) {
            e.valid = true;
            e.data = data;
            e.mask = mask;
            e.tag = tag;
        } else {
            // 槽已占 ⇒ 丢新 DW + 1 拍脉冲（保留原槽；不阻塞新请求）
            mark_orphan_dw(tag);
        }
    }

    /// A 握手：读入队 R / 写设 pending A 或与 early DW 配对提交；
    /// 非写 A / 异 tag A ⇒ 丢暂存 DW + 1 拍脉冲（不阻塞后续请求）
    void on_a_accept(int leg, std::uint32_t addr, std::uint32_t opcode,
                     std::uint32_t tag, std::uint32_t mask, std::uint64_t cycle) {
        const std::uint64_t seq = next_accept_seq++;
        AcceptEvent ev;
        ev.leg = leg;
        ev.addr = addr;
        ev.tag = tag;
        ev.opcode = opcode;
        ev.mask = mask;
        ev.cycle = cycle;
        ev.seq = seq;
        accepts.push_back(ev);
        EarlyDw &e = early[leg];
        if (opcode == 0) {
            // 读（Get）：非写 A ⇒ 有暂存 DW 则丢弃 + 脉冲
            if (e.valid) {
                mark_orphan_dw(e.tag);
                e = EarlyDw{};
            }
            Response r;
            r.data = ram.read_word(addr);
            r.mask = 0xFu;  // 读：字节道全 1
            r.status = 0;
            r.tag = tag;
            r.seq = seq;
            r.delay = rsp_delay[leg];
            if (err_leg == leg && (addr >> 2) == err_word) {
                r.bad = true;
                r.status = err_status;
                r.data = 0;
            }
            rsp[leg].push_back(r);
            return;
        }
        // 写（PutFull / PutPartial）
        if (e.valid) {
            if (e.tag == tag) {
                // 同 tag early DW 配对提交（按 early 的 data/mask 落盘）
                commit_write(leg, addr, e.mask, e.data, tag, seq);
                e = EarlyDw{};
                return;
            }
            // 异 tag A ⇒ 丢弃暂存 DW + 脉冲（然后按普通写 A 处理）
            mark_orphan_dw(e.tag);
            e = EarlyDw{};
        }
        PendingWrite &w = pending[leg];
        w.addr = addr;
        w.mask = mask;
        w.tag = tag;
        w.active = true;
        w.has_dw = false;
        w.data = 0;
        w.accept_seq = seq;
    }

};


// ══════════════════════════════════════════════════════════════════════
// ④ 驱动器：ChCpuTb（顶层平铺标量端口面的共享 RAM slave）
// ══════════════════════════════════════════════════════════════════════

/// 一次拍内的请求（上一拍采样到的输出 ⇒ 本拍被握手）
struct SampledReq {
    bool valid = false;
    std::uint32_t addr = 0;
    std::uint32_t opcode = 0;
    std::uint32_t tag = 0;
    std::uint32_t mask = 0;
    std::uint32_t dw_data = 0;
    std::uint32_t dw_mask = 0;
    bool dw_valid = false;
    std::uint32_t dw_tag = 0;
};

/// ch-cpu 顶层 DUT + 共享 RAM slave 驱动器
///
/// 握手模型（本仓解释器语义）：
///   · 拍末采样到的 `a_valid` / `dw_valid` 是**下一拍期间**呈现给 slave 的值；
///   · 本拍驱动的 `a_ready` / `dw_ready` 决定那次握手是否在**本拍边沿**成立；
///   · 响应（`r_valid`）由 slave 按「每腿至多一笔 + 固定延迟」驱动。
///
/// ⇒ ⇒ 每拍顺序：**算 ready → 驱动 → tick → 结算握手 → 采样**。
class ChCpuTb {
public:
    using Top = ChCpuTbTop;
    using MP = Top::MP;

    std::unique_ptr<ch::core::context> ctx;
    std::unique_ptr<ch::ch_device<Top>> dev;
    std::unique_ptr<ch::Simulator> sim;
    SlaveState slave;

    /// 上一拍采样到的请求（本拍边沿结算用）
    SampledReq req[2];

    /// 本拍驱动的 ready（结算时用）
    bool ready_a[2] = {false, false};
    bool ready_dw[2] = {false, false};

    /// 本拍驱动了哪一腿的 r_valid（-1 = 无；跨腿每拍至多一笔 · D7 R7）
    int driven_r_leg = -1;

    /// 复位状态
    bool in_reset = true;

    /// 拍计数（观测用）
    std::uint64_t cycles = 0;

    ChCpuTb() {
        ctx = std::make_unique<ch::core::context>("ch_cpu_tb");
        ch::core::ctx_swap swap(ctx.get());
        dev = std::make_unique<ch::ch_device<Top>>();
        sim = std::make_unique<ch::Simulator>(dev->context());
    }

    auto &io() { return dev->instance().io(); }

    /// 复位（rst_n 拉低 2 拍再释放；slave 状态随核同复位清空）
    void reset() {
        in_reset = true;
        sim->set_input_value(io().rst_n, 0u);
        slave.reset_state();
        req[0] = SampledReq{};
        req[1] = SampledReq{};
        ready_a[0] = ready_a[1] = false;
        ready_dw[0] = ready_dw[1] = false;
        driven_r_leg = -1;
        for (int i = 0; i < 2; ++i) {
            drive();
            sim->tick();
            ++cycles;
        }
        in_reset = false;
        sim->set_input_value(io().rst_n, 1u);
    }

    /// 运行中复位入口：拉低 rst_n 并置 in_reset（step() 可逐拍断言复位输出）。
    /// clear_slave=false 保留 slave 状态/响应队列（用于陈旧响应注入场景）。
    void begin_reset(bool clear_slave = true) {
        in_reset = true;
        sim->set_input_value(io().rst_n, 0u);
        if (clear_slave) slave.reset_state();
        req[0] = SampledReq{};
        req[1] = SampledReq{};
        ready_a[0] = ready_a[1] = false;
        ready_dw[0] = ready_dw[1] = false;
        driven_r_leg = -1;
    }

    /// 运行中复位释放：恢复 rst_n=1 与 in_reset=false（调用方随后 step() 观察新程序）
    void end_reset() {
        in_reset = false;
        sim->set_input_value(io().rst_n, 1u);
    }

    /// 把程序（32 位字）装到 I 区
    void load_program(const std::vector<std::uint32_t> &words,
                      std::uint32_t base = kIBase) {
        for (std::size_t i = 0; i < words.size(); ++i) {
            slave.ram.write_word(base + static_cast<std::uint32_t>(i * 4), words[i]);
        }
    }
    /// 把数据（32 位字）装到 D 区
    void load_data(const std::vector<std::uint32_t> &words,
                   std::uint32_t base = kDBase) {
        for (std::size_t i = 0; i < words.size(); ++i) {
            slave.ram.write_word(base + static_cast<std::uint32_t>(i * 4), words[i]);
        }
    }
    std::uint32_t read_data(std::uint32_t addr) const {
        return slave.ram.read_word(addr);
    }

    /// 跑一拍：算 ready → 驱动 → tick → 结算 → 采样
    void step() {
        slave.begin_cycle();
        compute_ready();
        drive();
        sim->tick();
        ++cycles;
        settle(0);
        settle(1);
        sample();
    }

    /// 跑 N 拍
    void run(int n) {
        for (int i = 0; i < n; ++i) step();
    }

    /// 共享 RAM 仲裁（ADR-096 D7 R7）：
    ///   · **I 腿固定优先**：I 腿有请求 ⇒ 本拍 `d_a_ready=0`；
    ///   · 有写事务在途等 DW ⇒ 该腿本拍不接新 A（DW 优先，防死锁）。
    /// （public：供定向断言直驱 —— N / N+1 拍 ready 判据，不依赖 CPU 轨迹）
    void compute_ready() {
        for (int leg = 0; leg < 2; ++leg) {
            ready_a[leg] = false;
            ready_dw[leg] = false;
            if (in_reset) continue;
            // 写事务在途 ⇒ 本腿优先等 DW（DW ready=1），且不接新 A
            // ⚠️ 用 `active` 判定（地址 0 是合法地址 ⇒ 不用 addr 判定）
            if (slave.pending[leg].active) {
                ready_dw[leg] = !slave.stall_dw[leg];
                continue;
            }
            if (slave.stall_a[leg]) continue;
            if (leg == 0) {
                ready_a[0] = true;  // I 腿固定优先
            } else {
                ready_a[1] = !req[0].valid;  // D 腿仅在 I 腿无请求时被接受
            }
        }
    }

    /// 结算某腿的握手（委托 slave 状态机：读 / 写 A / DW / early 槽）
    void settle(int leg) {
        if (req[leg].dw_valid && ready_dw[leg]) {
            slave.on_dw_accept(leg, req[leg].dw_data, req[leg].dw_mask, req[leg].dw_tag);
        }
        if (req[leg].valid && ready_a[leg]) {
            slave.on_a_accept(leg, req[leg].addr, req[leg].opcode, req[leg].tag,
                              req[leg].mask, cycles);
        }
    }

    /// 驱动输入端口
    void drive() {
        sim->set_input_value(io().i_m.a_ready, ready_a[0] ? 1u : 0u);
        sim->set_input_value(io().d_m.a_ready, ready_a[1] ? 1u : 0u);
        sim->set_input_value(io().i_m.dw_ready, ready_dw[0] ? 1u : 0u);
        sim->set_input_value(io().d_m.dw_ready, ready_dw[1] ? 1u : 0u);

        // R 通道：跨腿全局序（最小 accept seq 优先），每拍至多驱动一笔
        int pick = -1;
        std::uint64_t best = UINT64_MAX;
        if (!in_reset) {
            for (int leg = 0; leg < 2; ++leg) {
                if (slave.rsp[leg].empty()) continue;
                const auto &r = slave.rsp[leg].front();
                if (r.seq < best) {
                    best = r.seq;
                    pick = leg;
                }
            }
        }
        driven_r_leg = -1;
        if (pick >= 0 && slave.rsp[pick].front().delay <= 0) driven_r_leg = pick;

        drive_r(0, driven_r_leg == 0, io().i_m.r_valid, io().i_m.r_data,
                io().i_m.r_mask, io().i_m.r_status, io().i_m.r_tag, io().i_m.r_bad);
        drive_r(1, driven_r_leg == 1, io().d_m.r_valid, io().d_m.r_data,
                io().d_m.r_mask, io().d_m.r_status, io().d_m.r_tag, io().d_m.r_bad);
    }

    template <typename V, typename D, typename M, typename S, typename T, typename B>
    void drive_r(int leg, bool drive_it, V &valid, D &data, M &mask, S &status,
                 T &tag, B &bad) {
        if (drive_it && !slave.rsp[leg].empty()) {
            const Response &r = slave.rsp[leg].front();
            sim->set_input_value(valid, 1u);
            sim->set_input_value(data, r.data);
            sim->set_input_value(mask, r.mask);
            sim->set_input_value(status, r.status);
            sim->set_input_value(tag, r.tag);
            sim->set_input_value(bad, r.bad ? 1u : 0u);
        } else {
            sim->set_input_value(valid, 0u);
            sim->set_input_value(data, 0u);
            sim->set_input_value(mask, 0u);
            sim->set_input_value(status, 0u);
            sim->set_input_value(tag, 0u);
            sim->set_input_value(bad, 0u);
        }
    }

    /// 采样输出（供下一拍握手判定）+ 推进响应队列
    void sample() {
        auto u64 = [&](auto &&p) {
            return static_cast<std::uint64_t>(sim->get_port_value(p));
        };
        req[0].valid = u64(io().i_m.a_valid) != 0;
        req[0].addr = static_cast<std::uint32_t>(u64(io().i_m.a_addr));
        req[0].opcode = static_cast<std::uint32_t>(u64(io().i_m.a_opcode));
        req[0].tag = static_cast<std::uint32_t>(u64(io().i_m.a_tag));
        req[0].mask = static_cast<std::uint32_t>(u64(io().i_m.a_mask));
        req[0].dw_valid = false;

        req[1].valid = u64(io().d_m.a_valid) != 0;
        req[1].addr = static_cast<std::uint32_t>(u64(io().d_m.a_addr));
        req[1].opcode = static_cast<std::uint32_t>(u64(io().d_m.a_opcode));
        req[1].tag = static_cast<std::uint32_t>(u64(io().d_m.a_tag));
        req[1].mask = static_cast<std::uint32_t>(u64(io().d_m.a_mask));
        req[1].dw_valid = u64(io().d_m.dw_valid) != 0;
        req[1].dw_data = static_cast<std::uint32_t>(u64(io().d_m.dw_data));
        req[1].dw_mask = static_cast<std::uint32_t>(u64(io().d_m.dw_mask));
        req[1].dw_tag = static_cast<std::uint32_t>(u64(io().d_m.dw_tag));

        // 响应队列推进（只对本拍**实际驱动**的腿出队 ⇒ 与 drive() 的全局序一致）
        if (driven_r_leg >= 0) {
            auto &q = slave.rsp[driven_r_leg];
            if (!q.empty()) {
                slave.served_tags[driven_r_leg].push_back(q.front().tag);
                SlaveState::ServedEvent se;
                se.leg = driven_r_leg;
                se.tag = q.front().tag;
                se.seq = q.front().seq;
                slave.served_events.push_back(se);
                q.pop_front();
            }
        }
        for (int leg = 0; leg < 2; ++leg) {
            for (auto &r : slave.rsp[leg]) {
                if (r.delay > 0) --r.delay;
            }
        }
    }
};

}  // namespace ch_cpu_tb

/**
 * examples/ch-riscv-mini/tb_ch_riscv_mini.cpp
 *
 * ch-riscv-mini 示例 TB（ADR-096 D3 / D6 / D7 R1）：
 *   · **默认模式** = 解释器路径 + 手推断言 + `RESULT: checks=N fails=0` 协议行
 *   · **`--emit-rtl --out <dir>`** = RTL 发射（复用 `rtl_emit/cli.h` 三件套）
 *
 * ⚠️ **设计头与 TB 分离**（D3）：设计在 `ch_riscv_mini_top.h`（无 main），
 *    本文件**只**是激励驱动 + 断言 + 发射入口。
 *
 * ⚠️ **slave 在 TB 内装配**（D7 R1）：顶层封装 = Core + 每腿 `ChCpuAdapter`
 *    （对外平铺标量 I/D 两腿 + `rst_n` + 观测口）；**平坦 RAM slave 由本文件装配**
 *    （共享 RAM · I 腿固定优先 · 写 DW 优先 · R 按接受顺序返回）。
 *
 * ⚠️ **期望值手推**（禁抄仿真输出）：本文件内嵌小程序 + 手推期望表（见下）。
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "ch_riscv_mini_top.h"

#include <cstdint>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

using ch_cpu_example::ChRiscvMiniTop;
using ch::core::ch_bool;
using ch::core::ch_uint;

// ── 地址常量（与 include/ch-cpu/ch_cpu_mem_map.h 同口径）────────────────
constexpr std::uint32_t kIBase = 0x80000000u;
constexpr std::uint32_t kDBase = 0x80010000u;

// ══════════════════════════════════════════════════════════════════════
// RV32I 指令编码器（自实现 · **零 `include/cpu/**` 依赖**）
// ══════════════════════════════════════════════════════════════════════
constexpr std::uint32_t enc_i(std::uint32_t op, std::uint32_t rd, std::uint32_t f3,
                              std::uint32_t rs1, std::int32_t imm) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) |
           ((static_cast<std::uint32_t>(imm) & 0xfffu) << 20);
}
constexpr std::uint32_t enc_r(std::uint32_t op, std::uint32_t rd, std::uint32_t f3,
                              std::uint32_t rs1, std::uint32_t rs2) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20);
}
constexpr std::uint32_t enc_s(std::uint32_t op, std::uint32_t f3, std::uint32_t rs1,
                              std::uint32_t rs2, std::int32_t imm) {
    const std::uint32_t u = static_cast<std::uint32_t>(imm);
    return (op & 0x7fu) | ((u & 0x1fu) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20) |
           (((u >> 5) & 0x7fu) << 25);
}
constexpr std::uint32_t enc_j(std::uint32_t rd, std::int32_t imm) {
    const std::uint32_t u = static_cast<std::uint32_t>(imm);
    return 0x6fu | ((rd & 31u) << 7) | (((u >> 12) & 0xffu) << 12) |
           (((u >> 11) & 1u) << 20) | (((u >> 1) & 0x3ffu) << 21) |
           (((u >> 20) & 1u) << 31);
}
constexpr std::uint32_t addi(std::uint32_t rd, std::uint32_t rs1, std::int32_t imm) {
    return enc_i(0x13, rd, 0, rs1, imm);
}
constexpr std::uint32_t add(std::uint32_t rd, std::uint32_t rs1, std::uint32_t rs2) {
    return enc_r(0x33, rd, 0, rs1, rs2);
}
constexpr std::uint32_t lui(std::uint32_t rd, std::uint32_t imm20) {
    return (0x37u) | ((rd & 31u) << 7) | ((imm20 & 0xfffffu) << 12);
}
constexpr std::uint32_t sw(std::uint32_t rs2, std::int32_t imm, std::uint32_t rs1) {
    return enc_s(0x23, 2, rs1, rs2, imm);
}
constexpr std::uint32_t lw(std::uint32_t rd, std::int32_t imm, std::uint32_t rs1) {
    return enc_i(0x03, rd, 2, rs1, imm);
}
constexpr std::uint32_t jal(std::uint32_t rd, std::int32_t imm) {
    return enc_j(rd, imm);
}

// ══════════════════════════════════════════════════════════════════════
// 手推小程序（**期望值全部手推** · 禁抄仿真输出）
//
// | 字 | 指令                  | 语义（手推）                       |
// |----|-----------------------|------------------------------------|
// | 0  | `addi x1, x0, 42`     | x1 = 42                            |
// | 1  | `addi x2, x0, 11`     | x2 = 11                            |
// | 2  | `add x3, x1, x2`      | x3 = 53                            |
// | 3  | `lui x6, 0x80010`     | x6 = 0x8001_0000（D 区基址）      |
// | 4  | `sw x3, 0(x6)`        | mem[0x8001_0000] = 53             |
// | 5  | `lw x4, 0(x6)`        | x4 = 53（store→load 同址）        |
// | 6  | `sw x4, 4(x6)`        | mem[0x8001_0004] = 53             |
// | 7  | `addi x5, x4, 1`      | x5 = 54                            |
// | 8  | `sw x5, 8(x6)`        | mem[0x8001_0008] = 54             |
// | 9  | `sw x0, 12(x6)`       | mem[0x8001_000c] = 0（**x0 恒零**）|
// | 10 | `jal x0, 0`           | 自环（停机）                       |
// ══════════════════════════════════════════════════════════════════════
const std::vector<std::uint32_t> kProgram = {
    addi(1, 0, 42), addi(2, 0, 11), add(3, 1, 2),
    lui(6, 0x80010),
    sw(3, 0, 6),    lw(4, 0, 6),    sw(4, 4, 6),
    addi(5, 4, 1),  sw(5, 8, 6),    sw(0, 12, 6),
    jal(0, 0),
};

/// 共享平坦 RAM（字节地址 → 字节）
class Ram {
public:
    std::unordered_map<std::uint32_t, std::uint8_t> mem;

    std::uint32_t read_word(std::uint32_t addr) const {
        std::uint32_t v = 0;
        for (int b = 0; b < 4; ++b) {
            auto it = mem.find((addr & ~3u) + static_cast<std::uint32_t>(b));
            if (it != mem.end()) {
                v |= static_cast<std::uint32_t>(it->second) << (8 * b);
            }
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
    void apply_write(std::uint32_t addr, std::uint32_t mask, std::uint32_t data) {
        for (int b = 0; b < 4; ++b) {
            if (!(mask & (1u << b))) continue;
            write_byte((addr & ~3u) + static_cast<std::uint32_t>(b),
                       static_cast<std::uint8_t>((data >> (8 * b)) & 0xffu));
        }
    }
};

/// 一笔响应
struct Response {
    std::uint32_t data = 0;
    std::uint32_t mask = 0;
    std::uint32_t status = 0;
    std::uint32_t tag = 0;
    bool bad = false;
    int delay = 2;
};

/// 共享 RAM slave（两腿：A / DW / R）
class Slave {
public:
    Ram ram;
    struct PendingWrite {
        std::uint32_t addr = 0;
        std::uint32_t mask = 0;
        std::uint32_t tag = 0;
        bool active = false;   // ⚠️ 地址 0 合法 ⇒ 不用 addr 判定在途
    };
    PendingWrite inflight[2];
    std::deque<Response> rsp[2];

    /// store 提交事件（地址 + 数据）—— 事件序列判据用
    struct StoreEvent {
        std::uint32_t addr = 0;
        std::uint32_t data = 0;
    };
    std::vector<StoreEvent> stores;
};

class Checker {
public:
    void check(bool ok, const char *what) {
        ++checks_;
        if (!ok) {
            ++fails_;
            std::cerr << "FAIL: " << what << "\n";
        }
    }
    std::size_t checks() const { return checks_; }
    std::size_t fails() const { return fails_; }

private:
    std::size_t checks_ = 0;
    std::size_t fails_ = 0;
};

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

/// 上拍采样到的请求（本拍边沿结算用）
struct SampledReq {
    bool valid = false;
    std::uint32_t addr = 0;
    std::uint32_t opcode = 0;
    std::uint32_t tag = 0;
    std::uint32_t mask = 0;
    bool dw_valid = false;
    std::uint32_t dw_data = 0;
    std::uint32_t dw_mask = 0;
};

int run_verification() {
    using namespace ch;
    Checker c;
    Slave slave;
    for (std::size_t i = 0; i < kProgram.size(); ++i) {
        slave.ram.write_word(kIBase + static_cast<std::uint32_t>(i * 4), kProgram[i]);
    }

    ch::ch_device<ChRiscvMiniTop> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    SampledReq req[2];
    bool ready_a[2] = {false, false};
    bool ready_dw[2] = {false, false};
    bool in_reset = true;

    auto drive_r = [&](int leg, auto &valid, auto &data, auto &mask, auto &status,
                       auto &tag, auto &bad) {
        const bool has = !slave.rsp[leg].empty() && slave.rsp[leg].front().delay <= 0;
        if (has) {
            const Response &r = slave.rsp[leg].front();
            sim.set_input_value(valid, 1u);
            sim.set_input_value(data, r.data);
            sim.set_input_value(mask, r.mask);
            sim.set_input_value(status, r.status);
            sim.set_input_value(tag, r.tag);
            sim.set_input_value(bad, r.bad ? 1u : 0u);
        } else {
            sim.set_input_value(valid, 0u);
            sim.set_input_value(data, 0u);
            sim.set_input_value(mask, 0u);
            sim.set_input_value(status, 0u);
            sim.set_input_value(tag, 0u);
            sim.set_input_value(bad, 0u);
        }
    };

    // 复位
    in_reset = true;
    sim.set_input_value(io.rst_n, 0u);
    for (int i = 0; i < 2; ++i) {
        sim.set_input_value(io.i_m.a_ready, 0u);
        sim.set_input_value(io.d_m.a_ready, 0u);
        sim.set_input_value(io.i_m.dw_ready, 0u);
        sim.set_input_value(io.d_m.dw_ready, 0u);
        drive_r(0, io.i_m.r_valid, io.i_m.r_data, io.i_m.r_mask, io.i_m.r_status,
                io.i_m.r_tag, io.i_m.r_bad);
        drive_r(1, io.d_m.r_valid, io.d_m.r_data, io.d_m.r_mask, io.d_m.r_status,
                io.d_m.r_tag, io.d_m.r_bad);
        sim.tick();
    }
    in_reset = false;
    sim.set_input_value(io.rst_n, 1u);

    constexpr int kMaxCycles = 600;
    for (int cycle = 0; cycle < kMaxCycles; ++cycle) {
        // ── ① 算 ready（共享 RAM 仲裁：I 腿固定优先；写 DW 优先）──
        for (int leg = 0; leg < 2; ++leg) {
            ready_a[leg] = false;
            ready_dw[leg] = false;
            if (in_reset) continue;
            if (slave.inflight[leg].active) {
                ready_dw[leg] = true;  // 写事务在途 ⇒ 优先等 DW
                continue;
            }
            if (leg == 0) {
                ready_a[0] = true;  // I 腿固定优先
            } else {
                ready_a[1] = !req[0].valid;  // D 腿仅在 I 腿无请求时被接受
            }
        }

        // ── ② 驱动 ──
        sim.set_input_value(io.i_m.a_ready, ready_a[0] ? 1u : 0u);
        sim.set_input_value(io.d_m.a_ready, ready_a[1] ? 1u : 0u);
        sim.set_input_value(io.i_m.dw_ready, ready_dw[0] ? 1u : 0u);
        sim.set_input_value(io.d_m.dw_ready, ready_dw[1] ? 1u : 0u);
        drive_r(0, io.i_m.r_valid, io.i_m.r_data, io.i_m.r_mask, io.i_m.r_status,
                io.i_m.r_tag, io.i_m.r_bad);
        drive_r(1, io.d_m.r_valid, io.d_m.r_data, io.d_m.r_mask, io.d_m.r_status,
                io.d_m.r_tag, io.d_m.r_bad);

        // ── ③ 时钟 ──
        sim.tick();

        // ── ④ 结算握手 ──
        for (int leg = 0; leg < 2; ++leg) {
            if (req[leg].dw_valid && ready_dw[leg]) {
                Slave::PendingWrite &w = slave.inflight[leg];
                slave.ram.apply_write(w.addr, req[leg].dw_mask, req[leg].dw_data);
                Slave::StoreEvent ev;
                ev.addr = w.addr;
                ev.data = req[leg].dw_data;
                slave.stores.push_back(ev);
                Response r;
                r.data = 0;  // 写事务：R.data = 0
                r.mask = 0;  // 写事务：R.mask = 0
                r.status = 0;
                r.tag = w.tag;
                slave.rsp[leg].push_back(r);
                w = Slave::PendingWrite{};
            }
            if (req[leg].valid && ready_a[leg]) {
                if (req[leg].opcode == 0) {
                    Response r;
                    r.data = slave.ram.read_word(req[leg].addr);
                    r.mask = 0xFu;  // 读：字节道全 1
                    r.status = 0;
                    r.tag = req[leg].tag;
                    slave.rsp[leg].push_back(r);
                } else {
                    Slave::PendingWrite &w = slave.inflight[leg];
                    w.addr = req[leg].addr;
                    w.mask = req[leg].mask;
                    w.tag = req[leg].tag;
                    w.active = true;
                }
            }
        }

        // ── ⑤ 采样输出 ──
        req[0].valid = u64(sim.get_port_value(io.i_m.a_valid)) != 0;
        req[0].addr = static_cast<std::uint32_t>(u64(sim.get_port_value(io.i_m.a_addr)));
        req[0].opcode = static_cast<std::uint32_t>(u64(sim.get_port_value(io.i_m.a_opcode)));
        req[0].tag = static_cast<std::uint32_t>(u64(sim.get_port_value(io.i_m.a_tag)));
        req[0].mask = static_cast<std::uint32_t>(u64(sim.get_port_value(io.i_m.a_mask)));
        req[0].dw_valid = false;

        req[1].valid = u64(sim.get_port_value(io.d_m.a_valid)) != 0;
        req[1].addr = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.a_addr)));
        req[1].opcode = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.a_opcode)));
        req[1].tag = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.a_tag)));
        req[1].mask = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.a_mask)));
        req[1].dw_valid = u64(sim.get_port_value(io.d_m.dw_valid)) != 0;
        req[1].dw_data = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.dw_data)));
        req[1].dw_mask = static_cast<std::uint32_t>(u64(sim.get_port_value(io.d_m.dw_mask)));

        // 响应队列推进
        for (int leg = 0; leg < 2; ++leg) {
            const bool had = !slave.rsp[leg].empty() && slave.rsp[leg].front().delay <= 0;
            if (had) slave.rsp[leg].pop_front();
            for (auto &r : slave.rsp[leg]) {
                if (r.delay > 0) --r.delay;
            }
        }
    }

    // ── 断言（全部手推期望）──
    c.check(slave.ram.read_word(kDBase + 0) == 53u,
            "mem[0] = 53（x3 = x1 + x2 = 42 + 11）");
    c.check(slave.ram.read_word(kDBase + 4) == 53u,
            "mem[4] = 53（lw 读回 store 的同一地址）");
    c.check(slave.ram.read_word(kDBase + 8) == 54u, "mem[8] = 54（x5 = x4 + 1）");
    c.check(slave.ram.read_word(kDBase + 12) == 0u, "mem[12] = 0（x0 恒零）");
    c.check(slave.stores.size() == 4u, "4 次 store 提交（mem[0]/[4]/[8]/[12]）");
    if (slave.stores.size() == 4) {
        c.check(slave.stores[0].addr == kDBase + 0u, "store 事件 0 地址 = D 区 0");
        c.check(slave.stores[1].addr == kDBase + 4u, "store 事件 1 地址 = D 区 4");
        c.check(slave.stores[2].addr == kDBase + 8u, "store 事件 2 地址 = D 区 8");
        c.check(slave.stores[3].addr == kDBase + 12u, "store 事件 3 地址 = D 区 12");
        c.check(slave.stores[0].data == 53u, "store 事件 0 数据 = 53");
        c.check(slave.stores[3].data == 0u, "store 事件 3 数据 = 0（x0）");
    }
    c.check(u64(sim.get_port_value(io.fetch_err)) == 0u, "无取指错误");
    c.check(u64(sim.get_port_value(io.data_err)) == 0u, "无数据错误");
    c.check(u64(sim.get_port_value(io.opcode_err)) == 0u, "无表外 opcode");
    // 终态 PC 在自环地址邻域（0x28 = jal 自身，0x2c = jal 的 pc+4 取指推进）
    const std::uint64_t end_pc = u64(sim.get_port_value(io.obs_pc));
    c.check(end_pc == kIBase + 0x28u || end_pc == kIBase + 0x2cu,
            "终态 PC 在自环 jal 邻域（前 10 条全部执行完）");
    c.check(u64(sim.get_port_value(io.obs_instret)) >= 10u,
            "退休指令数 >= 10（前 10 条退休 + 自环 jal）");

    std::cout << "RESULT: checks=" << c.checks() << " fails=" << c.fails() << "\n";
    return c.fails() == 0 ? 0 : 1;
}

std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<ChRiscvMiniTop>(nullptr, "ch_riscv_mini_top");
}

}  // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    for (int i = 1; i < argc; ++i) rest.emplace_back(argv[i]);
    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl"}, &mode_flags);
    if (!mode_flags.empty()) {
        std::string out_dir;
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, &out_dir, &error)) {
            std::cerr << "FATAL: --emit-rtl " << error << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        return ch::rtl_emit::run_emit_cli(rest, make_emit_design);
    }
    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

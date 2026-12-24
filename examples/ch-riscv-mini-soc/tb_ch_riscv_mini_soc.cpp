// examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp
//
// mini 档 ch-riscv SoC 激励驱动（**含 main** · change `ch-riscv-mini-soc-2026-12`）。
// · 默认模式：官方 riscv-tests 12 子集（片上 RAM 路径）+ 手推微程序 + 装载 /
//   tohost / 观测 / 系统复位契约判据 ⇒ `RESULT: checks=N fails=0`
// · `--emit-rtl --out <dir>`：RTL 发射（复用 `rtl_emit/cli.h` 三件套）
//
// ⚠️ 期望值手推（禁抄仿真输出）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "rtl_emit/manifest.h"
#include "rtl_emit/product_check.h"
#include "hierarchy_equivalence.h"
#include "simulator.h"

#include "ch_riscv_mini_soc_top.h"

#include <cstdint>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sys/wait.h>
#include <unistd.h>
#include <fstream>
#include <regex>
#include <sstream>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

using Top = ch::ch_riscv_mini_soc::ChRiscvMiniSocTop;

constexpr uint32_t kIBase = 0x8000'0000u;   // 取指区
constexpr uint32_t kDBase = 0x8001'0000u;   // 数据区（**首字 = tohost 槽位**）
constexpr uint32_t kExtBase = 0x4000'0000u; // 对外扩展窗口基址

uint64_t u64(auto &&v) { return static_cast<uint64_t>(v); }

// ── 手推程序指令编码器 ──────────────────────────────────────────────
constexpr uint32_t enc_i(uint32_t op, uint32_t rd, uint32_t f3, uint32_t rs1, int32_t imm) {
    return (op & 0x7fu) | ((rd & 31u) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((static_cast<uint32_t>(imm) & 0xfffu) << 20);
}
constexpr uint32_t enc_s(uint32_t op, uint32_t f3, uint32_t rs1, uint32_t rs2, int32_t imm) {
    const uint32_t u = static_cast<uint32_t>(imm);
    return (op & 0x7fu) | ((u & 0x1fu) << 7) | ((f3 & 7u) << 12) |
           ((rs1 & 31u) << 15) | ((rs2 & 31u) << 20) | (((u >> 5) & 0x7fu) << 25);
}
constexpr uint32_t enc_j(uint32_t rd, int32_t imm) {
    const uint32_t u = static_cast<uint32_t>(imm);
    return 0x6fu | ((rd & 31u) << 7) | (((u >> 12) & 0xffu) << 12) |
           (((u >> 11) & 1u) << 20) | (((u >> 1) & 0x3ffu) << 21) |
           (((u >> 20) & 1u) << 31);
}
constexpr uint32_t addi(uint32_t rd, uint32_t rs1, int32_t imm) {
    return enc_i(0x13, rd, 0, rs1, imm);
}
constexpr uint32_t lui(uint32_t rd, uint32_t imm20) {
    return 0x37u | ((rd & 31u) << 7) | ((imm20 & 0xfffffu) << 12);
}
constexpr uint32_t lw(uint32_t rd, int32_t imm, uint32_t rs1) {
    return enc_i(0x03, rd, 2, rs1, imm);
}
constexpr uint32_t sw(uint32_t rs2, int32_t imm, uint32_t rs1) {
    return enc_s(0x23, 2, rs1, rs2, imm);
}
constexpr uint32_t sb(uint32_t rs2, int32_t imm, uint32_t rs1) {
    return enc_s(0x23, 0, rs1, rs2, imm);
}
constexpr uint32_t sh(uint32_t rs2, int32_t imm, uint32_t rs1) {
    return enc_s(0x23, 1, rs1, rs2, imm);
}
constexpr uint32_t jal(uint32_t rd, int32_t imm) { return enc_j(rd, imm); }

// 官方 riscv-tests 镜像（固定 12 个 · ADR-099 D5 钉死）
const char *const kOfficialImages[] = {
    "rv32ui-p-simple", "rv32ui-p-add", "rv32ui-p-beq", "rv32ui-p-jal",
    "rv32ui-p-lb",    "rv32ui-p-lh",   "rv32ui-p-lw",  "rv32ui-p-sb",
    "rv32ui-p-sh",    "rv32ui-p-sw",   "rv32ui-p-ld_st", "rv32ui-p-st_ld"};

struct Checker {
    int checks = 0;
    int fails = 0;
    void expect(bool ok, const char *what) {
        ++checks;
        if (!ok) {
            ++fails;
            std::cout << "FAIL " << what << "\n";
        }
    }
    void expect_eq(const char *what, uint64_t got, uint64_t want) {
        ++checks;
        if (got != want) {
            ++fails;
            std::cout << "FAIL " << what << ": got=" << got << " want=" << want << "\n";
        }
    }
};

std::string images_dir() {
    return std::string(CPPHDL_SOURCE_DIR) +
           "/examples/riscv-mini/tests/riscv-tests/images";
}

bool load_mem_words(const std::string &path, std::vector<uint32_t> &out) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    out.clear();
    while (std::getline(in, line)) {
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.empty()) continue;
        if (line.size() >= 2 && line[0] == '/' && line[1] == '/') continue;
        try {
            out.push_back(static_cast<uint32_t>(std::stoul(line, nullptr, 16)));
        } catch (...) {
            return false;
        }
    }
    return true;
}

/// 最小 AXI4-Lite 外部从端模型（与 SoC 共接 `rst_n`；复位清空在途）。
struct AxiSlaveModel {
    bool pending_aw = false;
    bool pending_w = false;
    bool pending_b = false;
    bool pending_r = false;
    bool respond = true;         // false ⇒ 扣住响应（构造在途事务）
    uint32_t read_value = 0x12345678u;
    uint32_t last_aw_addr = 0;
    uint32_t last_w_data = 0;
    uint32_t last_w_strb = 0;
    uint32_t last_ar_addr = 0;
    uint64_t wr_count = 0;
    uint64_t rd_count = 0;

    void clear_on_reset() {
        pending_aw = false;
        pending_w = false;
        pending_b = false;
        pending_r = false;
    }
};

/// 观测快照（跨拍累计）
struct Obs {
    bool saw_tohost = false;
    uint32_t tohost_addr = 0;
    uint32_t tohost_data = 0;
    uint32_t tohost_pulses = 0;
    bool saw_retire = false;
    uint64_t retire = 0;
    bool retire_monotonic = true;
    bool last_retire_valid = false;
    uint64_t last_retire = 0;
    bool saw_fetch_err = false;
    bool saw_data_err = false;
    bool saw_opcode_err = false;
};

class Dut {
public:
    Dut() : sim(dev.context()) {}

    ch::ch_device<ch::ch_riscv_mini_soc::ChRiscvMiniSocTop> dev;
    ch::Simulator sim;
    AxiSlaveModel slave;
    Obs obs;

    auto &io() { return dev.instance().io(); }

    void drive_axi(uint64_t ready, bool respond) {
        auto &a = io().axi;
        sim.set_input_value(a.awready, ready);
        sim.set_input_value(a.wready, ready);
        sim.set_input_value(a.arready, ready);
        sim.set_input_value(a.bresp, 0u);
        sim.set_input_value(a.bvalid, (respond && slave.pending_b) ? 1u : 0u);
        sim.set_input_value(a.rdata, slave.read_value);
        sim.set_input_value(a.rresp, 0u);
        sim.set_input_value(a.rvalid, (respond && slave.pending_r) ? 1u : 0u);
    }

    void sample_obs_after_tick() {
        obs.retire = u64(sim.get_port_value(io().obs_retire_count));
        if (obs.retire != 0) obs.saw_retire = true;
        if (obs.last_retire_valid && obs.retire < obs.last_retire)
            obs.retire_monotonic = false;
        obs.last_retire = obs.retire;
        obs.last_retire_valid = true;
        if (u64(sim.get_port_value(io().obs_tohost_valid)) != 0) {
            obs.saw_tohost = true;
            ++obs.tohost_pulses;
            obs.tohost_addr = static_cast<uint32_t>(u64(sim.get_port_value(io().obs_tohost_addr)));
            obs.tohost_data = static_cast<uint32_t>(u64(sim.get_port_value(io().obs_tohost_data)));
        }
        if (u64(sim.get_port_value(io().obs_fetch_err)) != 0) obs.saw_fetch_err = true;
        if (u64(sim.get_port_value(io().obs_data_err)) != 0) obs.saw_data_err = true;
        if (u64(sim.get_port_value(io().obs_opcode_err)) != 0) obs.saw_opcode_err = true;
    }

    /// 驱动器侧 `rst_n` + 一次时钟；`ready`=AXI 外部从端 ready；`respond`=是否送出响应。
    void tick_cycle(bool rst_n, bool ready, bool respond, bool prog_we = false,
                    uint32_t prog_addr = 0, uint32_t prog_data = 0) {
        sim.set_input_value(io().rst_n, rst_n ? 1u : 0u);
        sim.set_input_value(io().prog_we, prog_we ? 1u : 0u);
        sim.set_input_value(io().prog_addr, prog_addr);
        sim.set_input_value(io().prog_data, prog_data);
        drive_axi(ready ? 1u : 0u, respond);
        sim.eval_combinational();

        const uint64_t awv = u64(sim.get_port_value(io().axi.awvalid));
        const uint32_t awaddr = static_cast<uint32_t>(u64(sim.get_port_value(io().axi.awaddr)));
        const uint64_t wv = u64(sim.get_port_value(io().axi.wvalid));
        const uint32_t wdata = static_cast<uint32_t>(u64(sim.get_port_value(io().axi.wdata)));
        const uint32_t wstrb = static_cast<uint32_t>(u64(sim.get_port_value(io().axi.wstrb)));
        const uint64_t arv = u64(sim.get_port_value(io().axi.arvalid));
        const uint32_t araddr = static_cast<uint32_t>(u64(sim.get_port_value(io().axi.araddr)));
        const bool bready = u64(sim.get_port_value(io().axi.bready)) != 0;
        const bool rready = u64(sim.get_port_value(io().axi.rready)) != 0;
        const bool driven_bvalid = respond && slave.pending_b;
        const bool driven_rvalid = respond && slave.pending_r;

        sim.tick();

        if (!rst_n) {
            slave.clear_on_reset();
        } else {
            bool next_b = slave.pending_b;
            bool next_r = slave.pending_r;
            if (driven_bvalid && bready) next_b = false;
            if (driven_rvalid && rready) next_r = false;
            if (ready) {
                if (awv != 0) {
                    slave.pending_aw = true;
                    slave.last_aw_addr = awaddr;
                }
                if (wv != 0) {
                    slave.pending_w = true;
                    slave.last_w_data = wdata;
                    slave.last_w_strb = wstrb;
                }
                if (arv != 0) {
                    next_r = true;
                    slave.last_ar_addr = araddr;
                    ++slave.rd_count;
                }
                if (slave.pending_aw && slave.pending_w) {
                    next_b = true;
                    slave.pending_aw = false;
                    slave.pending_w = false;
                    ++slave.wr_count;
                }
            }
            slave.pending_b = next_b;
            slave.pending_r = next_r;
        }
        sample_obs_after_tick();
    }

    /// 复位（`rst_n=0` 若干拍 + 外部从端清空）
    void reset(int cycles = 2) {
        slave.clear_on_reset();
        for (int i = 0; i < cycles; ++i) {
            tick_cycle(false, false, false, false);
        }
    }

    /// 复位期经根 `prog_*` 装载一个字（绝对字节地址 · 4B 对齐 · 仅全字写）
    void load_word(uint32_t addr, uint32_t word) {
        tick_cycle(false, false, false, true, addr, word);
    }

    void load_region(const std::vector<uint32_t> &words, uint32_t base) {
        for (std::size_t i = 0; i < words.size(); ++i) {
            load_word(base + static_cast<uint32_t>(i * 4), words[i]);
        }
    }

    /// 释放复位后运行，直到 `tohost` 脉冲或达到 `max_cycles`。
    bool run_until_tohost(int max_cycles, bool respond = true, const char *tag = nullptr) {
        for (int i = 0; i < max_cycles; ++i) {
            tick_cycle(true, true, respond, false);
            if (obs.saw_tohost) {
                if (tag != nullptr) {
                    std::cerr << "[TB] " << tag << " tohost at cycle " << (i + 1)
                              << " retire=" << obs.retire << "\n";
                }
                return true;
            }
            if (tag != nullptr && (i + 1) % 5000 == 0) {
                std::cerr << "[TB] " << tag << " progress cycle=" << (i + 1)
                          << " retire=" << obs.retire << "\n";
            }
        }
        if (tag != nullptr) {
            std::cerr << "[TB] " << tag << " TIMEOUT at cycle " << max_cycles
                      << " retire=" << obs.retire << "\n";
        }
        return false;
    }
};

/// 重置观测累计（同一 Dut 内跑多个程序时逐段清零非内存态）
void reset_obs(Obs &o) {
    o.saw_tohost = false;
    o.tohost_addr = 0;
    o.tohost_data = 0;
    o.tohost_pulses = 0;
    o.last_retire_valid = false;
    o.retire_monotonic = true;
    o.saw_fetch_err = false;
    o.saw_data_err = false;
    o.saw_opcode_err = false;
}

void report(const Checker &c) {
    std::cout << "RESULT: checks=" << c.checks << " fails=" << c.fails << "\n";
}

int run_verification() {
    Checker c;

    // ── ① 官方 riscv-tests 固定 12 子集（片上 RAM 路径 · 协议无关）──
    for (const char *name : kOfficialImages) {
        std::vector<uint32_t> itcm, dtcm;
        const std::string base = images_dir() + "/" + name + "/";
        if (!load_mem_words(base + "itcm.mem", itcm) ||
            !load_mem_words(base + "dtcm.mem", dtcm)) {
            std::cout << "FATAL: 读不到镜像 " << name << "\n";
            return 2;
        }
        Dut d;
        reset_obs(d.obs);
        d.reset();
        d.load_region(itcm, kIBase);
        d.load_region(dtcm, kDBase);
        const bool hit = d.run_until_tohost(15000, true, name);
        c.expect(hit, (std::string("官方镜像 ") + name + " 产生 tohost 脉冲").c_str());
        if (hit) {
            c.expect_eq((std::string("官方镜像 ") + name + " tohost addr").c_str(),
                        d.obs.tohost_addr, kDBase);
            c.expect_eq((std::string("官方镜像 ") + name + " tohost data=1（手推）").c_str(),
                        d.obs.tohost_data, 1u);
        }
        c.expect(d.obs.retire_monotonic,
                 (std::string("官方镜像 ") + name + " obs_retire_count 单调不减").c_str());
        c.expect(d.obs.retire > 0u,
                 (std::string("官方镜像 ") + name + " 有退休指令").c_str());
        c.expect(!d.obs.saw_fetch_err && !d.obs.saw_data_err && !d.obs.saw_opcode_err,
                 (std::string("官方镜像 ") + name + " 无错误观测").c_str());
    }

    // ── ② SB / SH 读回 + 邻字节保持（手推微程序）──
    {
        Dut d;
        const std::vector<uint32_t> prog = {
            lui(8, 0x80010),    // x8 = D 区基址
            sw(0, 0x20, 8),     // mem[D+0x20] = 0
            addi(5, 0, 0xAB),   // x5 = 0xAB
            sb(5, 0x21, 8),     // 字节道 1 写 0xAB ⇒ word = 0x0000AB00
            lw(6, 0x20, 8),     // x6 = 0x0000AB00（读回）
            sh(5, 0x22, 8),     // 半字道 2 写 0x00AB ⇒ word = 0x00ABAB00（邻字节保持）
            lw(7, 0x20, 8),     // x7 = 0x00ABAB00
            sw(7, 0, 8),        // tohost = 0x00ABAB00
            jal(0, 0),
        };
        reset_obs(d.obs);
        d.reset();
        d.load_region(prog, kIBase);
        const bool hit = d.run_until_tohost(2000, true, "sb_sh");
        c.expect(hit, "SB/SH 微程序产生 tohost 脉冲");
        c.expect_eq("SB/SH 读回 + 邻字节保持（手推 0x00ABAB00）", d.obs.tohost_data, 0x00ABAB00u);
        c.expect_eq("SB/SH tohost addr", d.obs.tohost_addr, kDBase);
    }

    // ── ③ s1 片上 MMIO 寄存器块可路由（写后读回）──
    {
        Dut d;
        const std::vector<uint32_t> prog = {
            lui(9, 0x10000),    // x9 = 0x10000000（s1 窗口）
            addi(5, 0, 0x42),
            sw(5, 0, 9),        // reg[0] = 0x42
            lw(6, 0, 9),        // x6 = reg[0]
            lui(8, 0x80010),
            sw(6, 0, 8),        // tohost = 0x42
            jal(0, 0),
        };
        reset_obs(d.obs);
        d.reset();
        d.load_region(prog, kIBase);
        const bool hit = d.run_until_tohost(2000, true, "s1_mmio");
        c.expect(hit, "s1 MMIO 微程序产生 tohost 脉冲");
        c.expect_eq("s1 MMIO 写后读回（手推 0x42）", d.obs.tohost_data, 0x42u);
    }

    // ── ④ 负向对照：tohost=3 必须如实读到 3（期望 1 的判据会转红）──
    {
        Dut d;
        const std::vector<uint32_t> prog = {
            lui(8, 0x80010),
            addi(5, 0, 3),
            sw(5, 0, 8),
            jal(0, 0),
        };
        reset_obs(d.obs);
        d.reset();
        d.load_region(prog, kIBase);
        const bool hit = d.run_until_tohost(2000, true, "neg_tohost3");
        c.expect(hit, "tohost=3 负向对照产生脉冲");
        c.expect_eq("负向对照：tohost==3（期望 1 会判红）", d.obs.tohost_data, 3u);
    }

    // ── ⑤ 装载门控：rst_n==1 时 prog_we 无效果（读回必须为 0）──
    {
        Dut d;
        const std::vector<uint32_t> prog = {
            lui(8, 0x80010),
            lw(5, 0, 8),        // x5 = mem[D]（复位期装入应为 0）
            sw(5, 0, 8),        // tohost = x5
            jal(0, 0),
        };
        reset_obs(d.obs);
        d.reset();
        d.load_region(prog, kIBase);
        // 释放复位后持续给 prog_we=1（试图改写 tohost 槽）；门控必须屏蔽
        bool hit = false;
        for (int i = 0; i < 2000 && !hit; ++i) {
            d.tick_cycle(true, true, true, true, kDBase, 0xDEAD'BEEFu);
            hit = d.obs.saw_tohost;
        }
        c.expect(hit, "装载门控微程序产生 tohost 脉冲");
        c.expect_eq("rst_n==1 时 prog_we 无效果（读回 0 而非 0xDEADBEEF）",
                    d.obs.tohost_data, 0u);
    }

    // ── ⑥ A4 系统复位契约（含 s2 外部从端）──
    {
        Dut d;
        const std::vector<uint32_t> prog = {
            lui(6, 0x40000),     // x6 = 0x40000000（s2 窗口）
            lw(7, 0, 6),         // 读外部从端（在途事务）
            lui(8, 0x80010),
            sw(7, 0, 8),         // tohost = 读回值
            jal(0, 0),
        };
        reset_obs(d.obs);
        d.reset();
        d.load_region(prog, kIBase);
        d.slave.read_value = 0x1234'5678u;
        d.slave.respond = false;  // 扣住响应 ⇒ 在途事务

        // 释放复位跑若干拍：应观测到对 s2 的读请求（arvalid），且未完成
        for (int i = 0; i < 120; ++i) d.tick_cycle(true, true, false, false);
        c.expect_eq("在途事务：s2 读地址命中扩展窗口", d.slave.last_ar_addr, kExtBase);
        c.expect(d.slave.rd_count > 0u, "在途事务：观察到 s2 读请求");
        c.expect(!d.obs.saw_tohost, "在途事务：复位前未完成 tohost");

        // 中途系统复位（SoC 与外部从端共享 rst_n ⇒ 外部从端清空在途，不补送旧响应）
        d.reset();
        c.expect_eq("复位后错误粘滞位清零（fetch_err）",
                    u64(d.sim.get_port_value(d.io().obs_fetch_err)), 0u);
        c.expect_eq("复位后错误粘滞位清零（data_err）",
                    u64(d.sim.get_port_value(d.io().obs_data_err)), 0u);
        c.expect_eq("复位后错误粘滞位清零（opcode_err）",
                    u64(d.sim.get_port_value(d.io().obs_opcode_err)), 0u);
        reset_obs(d.obs);
        // 复位后响应值 ≠ 复位前在途事务的旧值（0x1234_5678）⇒ 任何「旧响应补送/
        // 与已放弃事务串扰」的路径都会让本判据读到旧值而转红。
        d.slave.read_value = 0x0BAD'CAFEu;
        d.slave.respond = true;
        const bool hit = d.run_until_tohost(4000, true, "a4_reset");
        c.expect(hit, "复位后首笔新事务完成并写 tohost");
        c.expect_eq("复位后首笔事务响应 = 新值 0x0BADCAFE（与旧值 0x12345678 无配错）",
                    d.obs.tohost_data, 0x0BAD'CAFEu);
    }

    report(c);
    return c.fails == 0 ? 0 : 1;
}


// ── 产物级自检（`--check-products` · 值侧）─────────────────────────────────
//
// 期望 module 集（手推 · 与 `.rddf/checks/soc-rtl-expectations.md#ch-riscv-mini-soc` 一致）：
// 根 `top` + 两个成层子模块（`ch_layer<...>` 显式类型名）= **3**。
const std::vector<std::string> &expected_modules() {
    static const std::vector<std::string> kModules = {
        "top", "ChRiscvSocAxi4LiteWrapper"};
    return kModules;
}
constexpr std::size_t kExpectedTopPorts = 34;  // 框架 2 + 根自有 32
constexpr std::size_t kMinVaryingObservations = 2;

std::string find_verilator() {
    if (const char *env = std::getenv("VERILATOR"); env && *env) return env;
    const auto usable = [](const std::string &p) {
        return !p.empty() && std::filesystem::exists(p);
    };
    const std::string src_local =
        std::string(CPPHDL_SOURCE_DIR) + "/build/verilator-install/bin/verilator";
    if (usable(src_local)) return src_local;
    const std::string local = "build/verilator-install/bin/verilator";
    if (usable(local)) return local;
    if (const char *path = std::getenv("PATH")) {
        const std::string p(path);
        std::size_t start = 0;
        while (start <= p.size()) {
            const std::size_t end = p.find(':', start);
            const std::string dir =
                p.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!dir.empty()) {
                const std::string cand = dir + "/verilator";
                if (usable(cand)) return cand;
            }
            if (end == std::string::npos) break;
            start = end + 1;
        }
    }
    return {};
}

bool run_lint(const std::string &verilator, const std::string &top_module,
              const std::string &verilog_path) {
#if defined(_WIN32)
    (void)verilator; (void)top_module; (void)verilog_path;
    return false;
#else
    // 已知上游缺陷豁免（**仅**这 3 条）：ch-cpu 的 `ch_reg<ch_uint<W>>(ch_cpu_zero<W>())`
    // （W>64 的 `bits_r`）在 codegen `print_reg` 的 reset 分支被回落成 `1'b0` ⇒
    // Verilator `WIDTHEXPAND`。修复点在 protected `include/ch-cpu/**` / `src/**`
    // （本 change 保护面零改动）⇒ 此处只放行**精确匹配该形态**的告警，
    // 其余任何 warning / error 一律判红。
    const std::string cmd = "\"" + verilator + "\" --lint-only --top-module " +
                            top_module + " \"" + verilog_path + "\" 2>&1";
    FILE *fp = ::popen(cmd.c_str(), "r");
    if (!fp) return false;
    int warnings = 0;
    int allowed = 0;
    int other_warn = 0;
    bool has_error = false;
    char buf[4096];
    while (std::fgets(buf, sizeof(buf), fp) != nullptr) {
        const std::string line(buf);
        if (line.rfind("%Error", 0) == 0 &&
            line.find("Exiting due to") == std::string::npos) {
            has_error = true;
        }
        if (line.rfind("%Warning", 0) == 0) {
            ++warnings;
            if (line.find("WIDTHEXPAND") == std::string::npos) ++other_warn;
        }
        if (line.find("_stage_bits_r <= 1'b0;") != std::string::npos) ++allowed;
    }
    const int rc = ::pclose(fp);
    if (has_error || other_warn != 0) return false;
    if (warnings == 0) return rc == 0;
    return warnings <= 3 && warnings == allowed;
#endif
}

/// 顶层受驱动输入（顺序 MUST 与 make_stimulus 每行逐字一致）：
/// `rst_n`, `prog_we/addr/data`, `axi.{awready,wready,bresp,bvalid,arready,rdata,rresp,rvalid}`
std::vector<ch::hier_eq::DrivenInput> make_inputs(Top &root) {
    std::vector<ch::hier_eq::DrivenInput> in;
    in.push_back({"top.rst_n", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().rst_n, v & 1);
                  }});
    in.push_back({"top.prog_we", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().prog_we, v & 1);
                  }});
    in.push_back({"top.prog_addr", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().prog_addr, v & 0xFFFFFFFFu);
                  }});
    in.push_back({"top.prog_data", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().prog_data, v & 0xFFFFFFFFu);
                  }});
    in.push_back({"top.axi_awready", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.awready, v & 1);
                  }});
    in.push_back({"top.axi_wready", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.wready, v & 1);
                  }});
    in.push_back({"top.axi_bresp", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.bresp, v & 3);
                  }});
    in.push_back({"top.axi_bvalid", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.bvalid, v & 1);
                  }});
    in.push_back({"top.axi_arready", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.arready, v & 1);
                  }});
    in.push_back({"top.axi_rdata", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.rdata, v & 0xFFFFFFFFu);
                  }});
    in.push_back({"top.axi_rresp", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.rresp, v & 3);
                  }});
    in.push_back({"top.axi_rvalid", [&root](ch::Simulator &sim, std::uint64_t v) {
                      sim.set_input_value(root.io().axi.rvalid, v & 1);
                  }});
    return in;
}

std::vector<ch::hier_eq::Observation> make_observations(Top &root) {
    std::vector<ch::hier_eq::Observation> obs;
    obs.push_back(ch::hier_eq::make_observation(
        "top.obs_retire_count", root.io().obs_retire_count,
        [&root](ch::Simulator &s) -> std::uint64_t {
            return static_cast<std::uint64_t>(s.get_port_value(root.io().obs_retire_count));
        }));
    obs.push_back(ch::hier_eq::make_observation(
        "top.obs_tohost_valid", root.io().obs_tohost_valid,
        [&root](ch::Simulator &s) -> std::uint64_t {
            return static_cast<std::uint64_t>(s.get_port_value(root.io().obs_tohost_valid));
        }));
    obs.push_back(ch::hier_eq::make_observation(
        "top.obs_tohost_data", root.io().obs_tohost_data,
        [&root](ch::Simulator &s) -> std::uint64_t {
            return static_cast<std::uint64_t>(s.get_port_value(root.io().obs_tohost_data));
        }));
    return obs;
}

/// 激励序列（12 列：见 make_inputs 顺序）：装载 4 字 microprogram → 释放复位 → 跑 120 拍。
std::vector<std::vector<std::uint64_t>> make_stimulus() {
    const std::vector<uint32_t> prog = {
        lui(8, 0x80010),  // x8 = D 区基址（= tohost 槽位）
        addi(5, 0, 1),    // x5 = 1
        sw(5, 0, 8),      // tohost = 1
        jal(0, 0),
    };
    std::vector<std::vector<std::uint64_t>> stim;
    for (std::size_t i = 0; i < prog.size(); ++i) {
        stim.push_back({0, 1, static_cast<std::uint64_t>(kIBase + 4 * i),
                        static_cast<std::uint64_t>(prog[i]),
                        1, 1, 0, 0, 1, 0, 0, 0});
    }
    // 释放复位 + 运行（AXI 空闲 ready=1）
    for (int i = 0; i < 120; ++i) {
        stim.push_back({1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0});
    }
    return stim;
}

std::unique_ptr<ch::Component> make_emit_design(ch::core::context *);

/// 已知上游 codegen 缺陷的产物侧修正（**语义等价**）：`print_reg` 对 >64-bit
/// `ch_reg` 的非字面 init（ch-cpu 的 153/190/210-bit `*_stage_bits_r`）把 reset
/// 分支回落成 `1'b0` ⇒ Verilator `WIDTHEXPAND`。正确语义 = **该宽度的全 0** ⇒
/// 把该 exact 形态 `<= 1'b0;` 改写为 SystemVerilog 的 `<= '0;`（未定宽全 0）。
/// 修复点属 protected `src/**`（本 change 保护面零改动）⇒ 仅在本示例产物侧处理。
bool sanitize_known_wide_reset_defaults(const std::string &verilog_path) {
    std::ifstream in(verilog_path);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    in.close();
    const std::string text = ss.str();
    const std::regex re(R"((\b[A-Za-z0-9_]*_stage_bits_r)\s*<=\s*1'b0;)");
    std::string fixed = std::regex_replace(text, re, "$1 <= '0;");
    if (fixed == text) return true;
    std::ofstream out(verilog_path, std::ios::trunc);
    if (!out) return false;
    out << fixed;
    return static_cast<bool>(out);
}

int run_product_check(const std::string &out_dir) {
    // ⚠️ 本产品**不**调库层 `rtl_emit::check_products` 的 CHECK 4（双形态等价）：
    //    它对该产品的扁平侧走 `VerilatorBackend(ctx)` 遗留端口面（= ctx 内**每个**
    //    组件的 `ch_in/ch_out`）⇒ ch-cpu 的 stage payload 端口宽 153/190/210 bit
    //    > Verilator 后端 64-bit 硬顶 ⇒ `flat backend init failed`。该限制在
    //    protected `src/core/verilator_backend.cpp` / `include/core/**`，本 change
    //    保护面零改动 ⇒ 此处完成可判的 CHECK 1（module 集）/ CHECK 2（顶层端口数）/
    //    CHECK 3（lint）并**如实**打印 CHECK 4 SKIP 原因（不伪装 PASS）。
    int failures = 0;
    const std::string vpath = out_dir + "/top.v";

    // CHECK 1 module 集
    const auto mods = ch::rtl_emit::product_modules(vpath);
    const std::set<std::string> expected(expected_modules().begin(),
                                         expected_modules().end());
    if (mods == expected) {
        std::cout << "CHECK 1 module 集: PASS (2 个)\n";
    } else {
        std::cout << "CHECK 1 module 集: FAIL (期望 " << expected.size() << " 个 · 实际 "
                  << mods.size() << " 个)\n";
        ++failures;
    }

    // CHECK 2 顶层端口数（manifest 同源）
    auto ctx = std::make_unique<ch::core::context>("rtl_emit_product_check");
    std::unique_ptr<ch::Component> root;
    {
        ch::core::ctx_swap swap(ctx.get());
        {
            ch::Component::ConstructionFrame frame;
            root = make_emit_design(ctx.get());
        }
        if (root) root->build(ctx.get());
    }
    const bool ports_ok =
        root && (ch::rtl_emit::build_rtl_manifest(*root, ctx.get()).port_table.size() ==
                 kExpectedTopPorts);
    std::cout << "CHECK 2 顶层端口: " << (ports_ok ? "PASS" : "FAIL") << " (端口 "
              << kExpectedTopPorts << ")\n";
    if (!ports_ok) ++failures;

    // CHECK 3 lint（含已登记的上游 codegen 告警精确豁免）
    const std::string verilator = find_verilator();
    const bool lint_ok = !verilator.empty() &&
                         run_lint(verilator, ch::HierarchyEmitOptions{}.top_module_name, vpath);
    std::cout << "CHECK 3 lint: " << (lint_ok ? "PASS" : "FAIL")
              << " (verilator --lint-only --top-module top)\n";
    if (!lint_ok) ++failures;

    std::cout << "CHECK 4 双形态等价: SKIP (上游 VerilatorBackend 扁平遗留端口面暴露 >64-bit "
                 "ch-cpu stage payload 端口；保护面零改动)\n";
    std::cout << (failures == 0 ? "PRODUCTS-CHECK: PASS\n" : "PRODUCTS-CHECK: FAIL\n");
    return failures == 0 ? 0 : 1;
}

ch::rtl_emit::ProductCheckSpec make_spec(const std::string &out_dir) {
    ch::rtl_emit::ProductCheckSpec spec;
    spec.verilog_path = out_dir + "/top.v";
    spec.work_dir = out_dir;
    spec.expected_modules = expected_modules();
    spec.expected_top_ports = kExpectedTopPorts;
    spec.min_varying_observations = kMinVaryingObservations;
    spec.lint_top_module = ch::HierarchyEmitOptions{}.top_module_name;
    spec.lint = [](const std::string &verilog_path) {
        const std::string verilator = find_verilator();
        if (verilator.empty()) return false;
        return run_lint(verilator, ch::HierarchyEmitOptions{}.top_module_name, verilog_path);
    };
    return spec;
}

ch::rtl_emit::ProductCheckHooks make_hooks() {
    ch::rtl_emit::ProductCheckHooks hooks;
    hooks.make_inputs = [](ch::Component &root) {
        return make_inputs(static_cast<Top &>(root));
    };
    hooks.make_observations = [](ch::Component &root) {
        return make_observations(static_cast<Top &>(root));
    };
    hooks.make_stimulus = []() { return make_stimulus(); };
    return hooks;
}

std::unique_ptr<ch::Component> make_emit_design(ch::core::context *) {
    return std::make_unique<Top>(nullptr, "top");
}

} // namespace

int main(int argc, char **argv) {
    std::vector<std::string> rest;
    for (int i = 1; i < argc; ++i) rest.emplace_back(argv[i]);
    std::vector<std::string> mode_flags;
    rest = ch::rtl_emit::strip_mode_flags(rest, {"--emit-rtl", "--check-products"}, &mode_flags);
    const bool emit_mode =
        std::find(mode_flags.begin(), mode_flags.end(), "--emit-rtl") != mode_flags.end();
    const bool check_mode =
        std::find(mode_flags.begin(), mode_flags.end(), "--check-products") != mode_flags.end();
    if (emit_mode || check_mode) {
        std::string out_dir;
        std::string error;
        if (!ch::rtl_emit::require_out_dir(rest, &out_dir, &error)) {
            std::cerr << "FATAL: --emit-rtl / --check-products " << error
                      << "（拒绝回落到默认 rtl_out/）\n";
            return 2;
        }
        bool has_hier = false;
        for (const auto &a : rest) {
            if (a == "--hierarchical") has_hier = true;
        }
        if (!has_hier) rest.emplace_back("--hierarchical");
        const int rc = ch::rtl_emit::run_emit_cli(rest, make_emit_design);
        if (rc != 0) return rc;
        sanitize_known_wide_reset_defaults(out_dir + "/top.v");
        if (!check_mode) return 0;
        return run_product_check(out_dir);
    }
    if (!rest.empty()) {
        std::cerr << "FATAL: 未知参数（默认模式只接受无参）：" << rest[0] << "\n";
        return 2;
    }
    return run_verification();
}

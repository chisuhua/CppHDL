// tests/test_axi_dma.cpp
//
// `axi4::AxiDma` 的**行为**判据（change `rv32i-full-dma-boot-2026-12` · C1 批 = ADR-078 D12）
//
// ## 为什么重写
//
// 旧文件有 11 条断言，**全部只查 `name()`** ⇒ 对 FSM / burst 切分 / 长度 / 错误路径
// **零判别力**（ADR-078 事实 ⑨）。ADR-078 **R4** 明写：行为判据就位前 MUST NOT
// 把 DMA 的行为写进任何 AC ⇒ 本文件是 C-B4 其余各批的前置。
//
// ## 期望值出处（**手推** · 禁抄仿真输出）
//
// 契约 = capability `axi-dma-boot` 的「传输语义」段 + `design.md §3a/§3b`。手推要点：
//   · `beats = ceil(length / NUM_BYTES)`（NUM_BYTES = 4）
//   · `burst_len = (beats > MAX_BURST_LEN) ? MAX_BURST_LEN-1 : (beats-1) & 15`
//     ⇒ `arlen == awlen == burst_len`（AXI 的 `len` 是"拍数-1"）
//   · 每 burst 搬运 `(burst_len+1) * NUM_BYTES` 字节；地址按此累进
//   · `arsize = 2`（4 字节/拍）、`arburst = 1`（INCR）
//   · 写相位的数据序列 MUST 等于读相位的数据序列（store-and-forward）
//
// ## 驱动约定
//
// `settle()` = 同步输入 → 求值 → 同步输出（**禁** `sim.eval()`：它会翻转时钟 ⇒
// 走 sequential 路径 ⇒ 组合值读不到）；`step()` = settle → commit（推进从设备模型）→ tick → settle。
// 从设备模型**只依赖自身状态**（地址在 AR/AW 握手时捕获）⇒ 与 DUT 组合输出无环。

#include <catch_amalgamated.hpp>

#include <cstdint>
#include <vector>

#include "ch.hpp"
#include "component.h"
#include "dual_backend_fixture.h"
#include "simulator.h"

using namespace ch::core;

#include "axi4/peripherals/axi_dma.h"

namespace {

using Dma = axi4::AxiDma<32, 32, 4, 16>;

constexpr std::size_t kMemWords = 512;   // 0x0000 .. 0x07FF

/// 从设备模型：一块按**字**索引的内存 + 一个 burst 的读 / 写状态
struct Slave {
    std::vector<std::uint32_t> mem = std::vector<std::uint32_t>(kMemWords, 0u);

    // 读侧
    bool ar_busy = false;
    std::uint32_t ar_addr = 0;
    int ar_len = 0;
    int ar_i = 0;
    int r_err_beat = -1;   // 1-based；该拍 rresp = DECERR
    // 写侧
    std::uint32_t aw_addr = 0;
    int aw_len = 0;
    int aw_i = 0;
    bool b_pending = false;
    std::uint32_t bresp_v = 0;

    // 观测日志（判据用）
    std::vector<std::pair<std::uint32_t, int>> ar_log, aw_log;
    std::vector<std::uint32_t> w_log;

    std::uint32_t rd(std::uint32_t byte_addr) const { return mem.at(byte_addr >> 2); }
    void wr(std::uint32_t byte_addr, std::uint32_t v) { mem.at(byte_addr >> 2) = v; }

    bool arready() const { return !ar_busy; }
    bool rvalid() const { return ar_busy; }
    std::uint32_t rdata() const { return rd(ar_addr + 4u * static_cast<std::uint32_t>(ar_i)); }
    bool rlast() const { return ar_i == ar_len; }
    std::uint32_t rresp() const { return (r_err_beat == ar_i + 1) ? 3u : 0u; }

    bool awready() const { return !b_pending; }
    bool wready() const { return !b_pending; }
    bool bvalid() const { return b_pending; }
    std::uint32_t bresp() const { return bresp_v; }
};

inline std::uint64_t u64(const auto &v) { return static_cast<std::uint64_t>(v); }

/// 一整套「DUT + 从设备模型 + 驱动循环」
struct Bench {
    ch::Simulator &sim;
    Dma::io_type &io;
    Slave s;

    Bench(ch::Simulator &sim_, Dma::io_type &io_) : sim(sim_), io(io_) {}

    void drive() {
        sim.set_input_value(io.arready, s.arready() ? 1u : 0u);
        sim.set_input_value(io.rvalid, s.rvalid() ? 1u : 0u);
        sim.set_input_value(io.rdata, s.rdata());
        sim.set_input_value(io.rresp, s.rresp());
        sim.set_input_value(io.rlast, s.rlast() ? 1u : 0u);
        sim.set_input_value(io.rid, 0u);
        sim.set_input_value(io.awready, s.awready() ? 1u : 0u);
        sim.set_input_value(io.wready, s.wready() ? 1u : 0u);
        sim.set_input_value(io.bvalid, s.bvalid() ? 1u : 0u);
        sim.set_input_value(io.bresp, s.bresp());
        sim.set_input_value(io.bid, 0u);
    }

    void settle() {
        sim.eval_combinational();
        drive();
        sim.eval_combinational();
    }

    void commit() {
        if (u64(sim.get_port_value(io.arvalid)) && s.arready()) {
            s.ar_busy = true;
            s.ar_addr = static_cast<std::uint32_t>(u64(sim.get_port_value(io.araddr)));
            s.ar_len = static_cast<int>(u64(sim.get_port_value(io.arlen)));
            s.ar_i = 0;
            s.ar_log.emplace_back(s.ar_addr, s.ar_len);
        }
        if (s.rvalid() && u64(sim.get_port_value(io.rready))) {
            if (s.rlast()) {
                s.ar_busy = false;
            } else {
                ++s.ar_i;
            }
        }
        if (u64(sim.get_port_value(io.awvalid)) && s.awready()) {
            s.aw_addr = static_cast<std::uint32_t>(u64(sim.get_port_value(io.awaddr)));
            s.aw_len = static_cast<int>(u64(sim.get_port_value(io.awlen)));
            s.aw_i = 0;
            s.aw_log.emplace_back(s.aw_addr, s.aw_len);
        }
        if (u64(sim.get_port_value(io.wvalid)) && s.wready()) {
            const auto wdata = static_cast<std::uint32_t>(u64(sim.get_port_value(io.wdata)));
            s.w_log.push_back(wdata);
            s.wr(s.aw_addr + 4u * static_cast<std::uint32_t>(s.aw_i), wdata);
            if (u64(sim.get_port_value(io.wlast))) {
                s.b_pending = true;
            } else {
                ++s.aw_i;
            }
        }
        if (s.bvalid() && u64(sim.get_port_value(io.bready))) {
            s.b_pending = false;
        }
    }

    void step() {
        settle();
        commit();
        sim.tick();
        settle();
    }

    void reset(int cycles = 2) {
        sim.set_input_value(io.rst_n, 0u);
        for (int i = 0; i < cycles; ++i) step();
        sim.set_input_value(io.rst_n, 1u);
        step();
    }

    /// `reg_*` 全部保持为 `idle` 值（后续断言不受残留影响）
    void idle_regs() {
        sim.set_input_value(io.reg_start, 0u);
        sim.set_input_value(io.reg_stop, 0u);
        sim.set_input_value(io.reg_src_addr, 0u);
        sim.set_input_value(io.reg_dst_addr, 0u);
        sim.set_input_value(io.reg_length, 0u);
    }

    /// 拉一拍 `reg_start`（`reg_*` 必须已设置好）
    void pulse_start() {
        sim.set_input_value(io.reg_start, 1u);
        step();
        sim.set_input_value(io.reg_start, 0u);
    }

    bool run_until_done(int max_cycles = 2000) {
        for (int i = 0; i < max_cycles; ++i) {
            if (u64(sim.get_port_value(io.status_done)) ||
                u64(sim.get_port_value(io.status_error))) {
                return true;
            }
            if (u64(sim.get_port_value(io.status_busy)) == 0u && s.ar_busy == false &&
                s.b_pending == false && !u64(sim.get_port_value(io.status_done)) &&
                !u64(sim.get_port_value(io.status_error))) {
                // 既不忙也不完成 ⇒ 事务没起来（由调用方判定）
                return false;
            }
            step();
        }
        return false;
    }
};

/// 把一段模式写进源内存（字下标 = 字节地址 >> 2）
inline void fill_src(Slave &s, std::uint32_t byte_addr, std::size_t words) {
    for (std::size_t i = 0; i < words; ++i) {
        s.wr(byte_addr + static_cast<std::uint32_t>(4 * i),
             static_cast<std::uint32_t>(0xA0000000u + i * 0x01010101u));
    }
}

}  // namespace

// ============================================================================
// B1：单 burst（16 字节 = 4 拍）的完整握手序列与数据搬运
// ============================================================================
// 手推：beats = 16/4 = 4 ⇒ burst_len = (4-1)&15 = 3 ⇒ arlen = awlen = 3
//       arsize = 2 · arburst = 1 · araddr = 0x100 · awaddr = 0x200
//       wdata 序列 = 读回的 4 个字（store-and-forward）
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B1 单 burst 的完整握手与数据搬运", "[axi][dma][burst][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();

        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 1u);
        REQUIRE(b.run_until_done());

        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);

        // 读侧：1 笔 burst @ 0x100 · len = 3
        REQUIRE(b.s.ar_log.size() == 1u);
        REQUIRE(b.s.ar_log[0].first == 0x100u);
        REQUIRE(b.s.ar_log[0].second == 3);
        // 写侧：1 笔 burst @ 0x200 · len = 3
        REQUIRE(b.s.aw_log.size() == 1u);
        REQUIRE(b.s.aw_log[0].first == 0x200u);
        REQUIRE(b.s.aw_log[0].second == 3);
        // W 数据序列 == 源内存的 4 个字
        REQUIRE(b.s.w_log.size() == 4u);
        for (std::size_t i = 0; i < 4; ++i) {
            REQUIRE(b.s.w_log[i] == 0xA0000000u + static_cast<std::uint32_t>(i) * 0x01010101u);
            REQUIRE(b.s.rd(0x200u + static_cast<std::uint32_t>(4 * i)) == b.s.w_log[i]);
        }
    });

// ============================================================================
// B2：长度跨多个 burst（68 字节 = 17 拍）的切分与地址步进
// ============================================================================
// 手推：beats = 17 > 16 ⇒ 第 1 笔 burst_len = 15（16 拍 = 64 字节）@ 0x100
//       余 4 字节 ⇒ 第 2 笔 burst_len = 0（1 拍）@ 0x100 + 64 = 0x140
//       写侧同理：0x200 与 0x240
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B2 多 burst 的切分与地址步进", "[axi][dma][burst][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 17);

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 68u);
        b.pulse_start();
        REQUIRE(b.run_until_done());

        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 0u);
        REQUIRE(b.s.ar_log.size() == 2u);
        REQUIRE(b.s.ar_log[0].first == 0x100u);
        REQUIRE(b.s.ar_log[0].second == 15);
        REQUIRE(b.s.ar_log[1].first == 0x140u);
        REQUIRE(b.s.ar_log[1].second == 0);

        REQUIRE(b.s.aw_log.size() == 2u);
        REQUIRE(b.s.aw_log[0].first == 0x200u);
        REQUIRE(b.s.aw_log[0].second == 15);
        REQUIRE(b.s.aw_log[1].first == 0x240u);
        REQUIRE(b.s.aw_log[1].second == 0);

        REQUIRE(b.s.w_log.size() == 17u);
        for (std::size_t i = 0; i < 17; ++i) {
            REQUIRE(b.s.rd(0x200u + static_cast<std::uint32_t>(4 * i)) ==
                    b.s.rd(0x100u + static_cast<std::uint32_t>(4 * i)));
        }
    });

// ============================================================================
// B3：读错误 ⇒ status_error 置位且目标**未被写**
// ============================================================================
// 手推：让第 2 拍 rresp = DECERR ⇒ 整个 burst 作废（store-and-forward）
//       ⇒ aw_log 为空 · w_log 为空 · 目标区保持原值 · done = 0 · error = 1
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B3 读错误不写目标", "[axi][dma][error][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);
        b.s.r_err_beat = 2;

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();
        REQUIRE(b.run_until_done());

        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(b.s.aw_log.empty());
        REQUIRE(b.s.w_log.empty());
        for (std::size_t i = 0; i < 4; ++i) {
            REQUIRE(b.s.rd(0x200u + static_cast<std::uint32_t>(4 * i)) == 0u);
        }
    });

// ============================================================================
// B4：写错误（bresp = SLVERR）⇒ status_error 置位、事务终止
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B4 写响应错误置 status_error", "[axi][dma][error][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);
        b.s.bresp_v = 2;   // SLVERR

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();
        REQUIRE(b.run_until_done());

        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);
    });

// ============================================================================
// B5：`reg_stop` 中止事务 ⇒ 回空闲、置 error
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B5 reg_stop 中止事务", "[axi][dma][stop][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 64u);
        b.pulse_start();

        // 让事务跑两拍（进入读地址相之后）再停
        b.step();
        b.step();
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 1u);

        sim.set_input_value(b.io.reg_stop, 1u);
        b.step();
        sim.set_input_value(b.io.reg_stop, 0u);
        b.step();

        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
    });

// ============================================================================
// B6：同一实例的第二次事务 MUST 使用新的 `reg_*`
// ============================================================================
// 手推：第 1 次 src=0x100/dst=0x200/len=16；第 2 次 src=0x300/dst=0x400/len=8
//       ⇒ 第 2 次的 ar_log[0] = (0x300, 1) · aw_log[0] = (0x400, 1)
//       （len=8 ⇒ beats=2 ⇒ burst_len = 1）
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B6 第二次事务用新地址", "[axi][dma][restart][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);
        fill_src(b.s, 0x300u, 2);

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();
        REQUIRE(b.run_until_done());
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 1u);

        // 第二次：新地址 · 新长度
        b.s.ar_log.clear();
        b.s.aw_log.clear();
        b.s.w_log.clear();
        sim.set_input_value(b.io.reg_src_addr, 0x300u);
        sim.set_input_value(b.io.reg_dst_addr, 0x400u);
        sim.set_input_value(b.io.reg_length, 8u);
        b.pulse_start();

        // `reg_start` 那一拍 MUST 清掉 done（粘滞位）
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(b.run_until_done());

        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 0u);
        REQUIRE(b.s.ar_log.size() == 1u);
        REQUIRE(b.s.ar_log[0].first == 0x300u);
        REQUIRE(b.s.ar_log[0].second == 1);
        REQUIRE(b.s.aw_log.size() == 1u);
        REQUIRE(b.s.aw_log[0].first == 0x400u);
        REQUIRE(b.s.aw_log[0].second == 1);
        REQUIRE(b.s.rd(0x400u) == b.s.rd(0x300u));
        REQUIRE(b.s.rd(0x404u) == b.s.rd(0x304u));
    });

// ============================================================================
// B7：复位恢复 —— 复位把状态清干净，且之后仍能完成一次事务
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B7 复位后仍能完成事务", "[axi][dma][reset][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 64u);
        b.pulse_start();
        b.step();
        b.step();

        // 事务中途复位
        b.reset();
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_error)) == 0u);

        // 复位后重新发起一次完整事务
        b.s.ar_busy = false;
        b.s.b_pending = false;
        b.s.ar_log.clear();
        b.s.aw_log.clear();
        b.s.w_log.clear();
        b.idle_regs();
        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();
        REQUIRE(b.run_until_done());
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 1u);
        REQUIRE(b.s.w_log.size() == 4u);
    });

// ============================================================================
// B8：`status` / `irq` 的相位
// ============================================================================
// 手推：传输中 busy=1 · done=0 · irq=0；完成后 busy=0 · done=1 · irq=1；
//       下一次 `reg_start` 清 done/irq
DUAL_BACKEND_TEST_PAIR(
    Dma, "AxiDma: B8 status 与 irq 的相位", "[axi][dma][status][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.idle_regs();
        fill_src(b.s, 0x100u, 4);

        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.irq)) == 0u);

        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x200u);
        sim.set_input_value(b.io.reg_length, 16u);
        b.pulse_start();
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.irq)) == 0u);

        REQUIRE(b.run_until_done());
        REQUIRE(u64(sim.get_port_value(b.io.status_busy)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 1u);
        REQUIRE(u64(sim.get_port_value(b.io.irq)) == 1u);

        // 下一次 start 清掉
        sim.set_input_value(b.io.reg_src_addr, 0x100u);
        sim.set_input_value(b.io.reg_dst_addr, 0x300u);
        sim.set_input_value(b.io.reg_length, 4u);
        b.pulse_start();
        REQUIRE(u64(sim.get_port_value(b.io.irq)) == 0u);
        REQUIRE(u64(sim.get_port_value(b.io.status_done)) == 0u);
        REQUIRE(b.run_until_done());
    });

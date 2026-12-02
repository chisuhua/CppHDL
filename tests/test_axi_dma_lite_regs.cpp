// tests/test_axi_dma_lite_regs.cpp
//
// `axi4::AxiDmaLiteRegs` 的行为判据（change `rv32i-full-dma-boot-2026-12` · C3 批 = ADR-078 D6）
//
// 契约：capability `axi-dma-boot` 的寄存器映射表 + `axi-slave-conformance` 的通用从口形态。
// 期望值 **手推**（映射表见 `include/axi4/peripherals/axi_dma_lite_regs.h` 的文件头）：
//   0x00 CTRL（写 bit0/bit1 ⇒ 单拍脉冲；读恒 0）· 0x04 STATUS（只读）·
//   0x08 SRC_ADDR · 0x0C DST_ADDR · 0x10 LENGTH · 其它 ⇒ DECERR
//
// ## 驱动约定（**踩过的坑**）
//
// * `settle()` = `eval_combinational()`（**禁** `sim.eval()`：它会翻转时钟 ⇒ 走 sequential 路径）；
// * `step()`   = settle → tick → settle；
// * ⚠️ **`valid` MUST 在时钟沿期间保持高、沿之后再撤销**：先撤 `valid` 再 `tick()` 会让
//   沿上采样到 `valid=0` ⇒ 握手**根本没发生**（实测踩中：`aw_done` 永不置位 ⇒ `wready` 恒 0）。
//   ⇒ ⇒ 所以每个握手都按「settle → 观测 → step（沿）→ 撤销」的顺序驱动。

#include <catch_amalgamated.hpp>

#include <cstdint>

#include "ch.hpp"
#include "component.h"
#include "dual_backend_fixture.h"
#include "simulator.h"

using namespace ch::core;

#include "axi4/peripherals/axi_dma_lite_regs.h"

namespace {

using Dut = axi4::AxiDmaLiteRegs;

/// 未映射偏移（手推：0x14 起无寄存器 · `0x20` 处若「取低位比较」会别名到 `CTRL`）
constexpr std::uint32_t kUnmappedOffs[] = {0x14u, 0x18u, 0x1Cu, 0x20u, 0x40u};

inline std::uint64_t u64(const auto &v) { return static_cast<std::uint64_t>(v); }

struct Bench {
    ch::Simulator &sim;
    Dut::io_type &io;

    Bench(ch::Simulator &s, Dut::io_type &i) : sim(s), io(i) {}

    void settle() { sim.eval_combinational(); }
    void step() {
        settle();
        sim.tick();
        settle();
    }

    void idle_master() {
        sim.set_input_value(io.awvalid, 0u);
        sim.set_input_value(io.awaddr, 0u);
        sim.set_input_value(io.awprot, 0u);
        sim.set_input_value(io.wvalid, 0u);
        sim.set_input_value(io.wdata, 0u);
        sim.set_input_value(io.wstrb, 0xFu);
        sim.set_input_value(io.bready, 1u);
        sim.set_input_value(io.arvalid, 0u);
        sim.set_input_value(io.araddr, 0u);
        sim.set_input_value(io.arprot, 0u);
        sim.set_input_value(io.rready, 1u);
    }

    void idle_dma_side() {
        sim.set_input_value(io.status_busy, 0u);
        sim.set_input_value(io.status_done, 0u);
        sim.set_input_value(io.status_error, 0u);
        sim.set_input_value(io.irq, 0u);
    }

    void reset(int cycles = 2) {
        sim.set_input_value(io.rst_n, 0u);
        idle_master();
        idle_dma_side();
        for (int i = 0; i < cycles; ++i) step();
        sim.set_input_value(io.rst_n, 1u);
        step();
    }

    /// 一次完整的 AXI4-Lite 写（AW 与 W **同拍发起**；从设备可任意顺序接受）
    std::uint64_t write(std::uint32_t addr, std::uint32_t data, std::uint32_t strb = 0xFu,
                        std::uint64_t bready = 1u, std::uint64_t *resp_out = nullptr,
                        int max_cycles = 64) {
        sim.set_input_value(io.awaddr, addr);
        sim.set_input_value(io.awvalid, 1u);
        sim.set_input_value(io.wdata, data);
        sim.set_input_value(io.wstrb, strb);
        sim.set_input_value(io.wvalid, 1u);
        sim.set_input_value(io.bready, bready);

        bool aw_ok = false;
        bool w_ok = false;
        std::uint64_t resp = 0xFFFFu;
        for (int i = 0; i < max_cycles; ++i) {
            settle();
            const bool aw_now = !aw_ok && u64(sim.get_port_value(io.awready)) != 0u;
            const bool w_now = !w_ok && u64(sim.get_port_value(io.wready)) != 0u;
            const bool b_now = aw_ok && w_ok && u64(sim.get_port_value(io.bvalid)) != 0u;
            if (b_now) resp = u64(sim.get_port_value(io.bresp));
            step();   // 沿：valid 仍为高 ⇒ 握手成立
            if (aw_now) {
                aw_ok = true;
                sim.set_input_value(io.awvalid, 0u);
            }
            if (w_now) {
                w_ok = true;
                sim.set_input_value(io.wvalid, 0u);
            }
            if (b_now) break;
        }
        sim.set_input_value(io.bready, 1u);
        if (resp_out) *resp_out = resp;
        return resp;
    }

    /// 一次完整的 AXI4-Lite 读
    std::uint64_t read(std::uint32_t addr, std::uint64_t *resp_out = nullptr,
                       int max_cycles = 64) {
        sim.set_input_value(io.araddr, addr);
        sim.set_input_value(io.arvalid, 1u);
        sim.set_input_value(io.rready, 1u);
        bool ar_ok = false;
        std::uint64_t data = 0xDEADBEEFu;
        std::uint64_t resp = 0xFFFFu;
        for (int i = 0; i < max_cycles; ++i) {
            settle();
            const bool ar_now = !ar_ok && u64(sim.get_port_value(io.arready)) != 0u;
            const bool r_now = ar_ok && u64(sim.get_port_value(io.rvalid)) != 0u;
            if (r_now) {
                data = u64(sim.get_port_value(io.rdata));
                resp = u64(sim.get_port_value(io.rresp));
            }
            step();
            if (ar_now) {
                ar_ok = true;
                sim.set_input_value(io.arvalid, 0u);
            }
            if (r_now) break;
        }
        if (resp_out) *resp_out = resp;
        return data;
    }
};

}  // namespace

// ============================================================================
// L1：三个数据寄存器的写 → 读回（含 wstrb 的字节写）
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L1 数据寄存器写读回", "[axi][dma][regs][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();

        b.write(0x08u, 0x0000'1000u);   // SRC_ADDR
        b.write(0x0Cu, 0x0000'2000u);   // DST_ADDR
        b.write(0x10u, 0x0000'0040u);   // LENGTH

        CHECK(u64(sim.get_port_value(b.io.reg_src_addr)) == 0x0000'1000u);
        CHECK(u64(sim.get_port_value(b.io.reg_dst_addr)) == 0x0000'2000u);
        CHECK(u64(sim.get_port_value(b.io.reg_length)) == 0x0000'0040u);

        CHECK(b.read(0x08u) == 0x0000'1000u);
        CHECK(b.read(0x0Cu) == 0x0000'2000u);
        CHECK(b.read(0x10u) == 0x0000'0040u);

        // 字节写：只写 SRC_ADDR 的低字节（wstrb = 0b0001 ⇒ 高 3 字节保持）
        b.write(0x08u, 0x0000'00ABu, 0x1u);
        CHECK(b.read(0x08u) == 0x0000'10ABu);
    });

// ============================================================================
// L2：CTRL 的 start / stop = **单拍脉冲**，CTRL 读回恒 0，STATUS 位可读
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L2 CTRL 单拍脉冲与 STATUS 读回", "[axi][dma][regs][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();

        // 逐拍计数：写一次 CTRL（bit0+bit1）⇒ start / stop 各恰好 1 拍
        int start_hi = 0;
        int stop_hi = 0;
        sim.set_input_value(b.io.awaddr, 0x00u);
        sim.set_input_value(b.io.awvalid, 1u);
        sim.set_input_value(b.io.wdata, 0x3u);
        sim.set_input_value(b.io.wstrb, 0xFu);
        sim.set_input_value(b.io.wvalid, 1u);
        for (int i = 0; i < 32; ++i) {
            b.settle();
            if (u64(sim.get_port_value(b.io.reg_start))) ++start_hi;
            if (u64(sim.get_port_value(b.io.reg_stop))) ++stop_hi;
            const bool aw_now = u64(sim.get_port_value(b.io.awready)) != 0u;
            const bool w_now = u64(sim.get_port_value(b.io.wready)) != 0u;
            const bool b_now = u64(sim.get_port_value(b.io.bvalid)) != 0u;
            b.step();
            if (aw_now) sim.set_input_value(b.io.awvalid, 0u);
            if (w_now) sim.set_input_value(b.io.wvalid, 0u);
            if (b_now) break;
        }
        CHECK(start_hi == 1);
        CHECK(stop_hi == 1);
        CHECK(u64(sim.get_port_value(b.io.reg_start)) == 0u);

        // CTRL 读回恒 0（控制位是事件，不是状态）
        CHECK(b.read(0x00u) == 0u);

        // STATUS 的位可由 DMA 侧输入观测：busy|done|irq = 1|2|8 = 0xB
        sim.set_input_value(b.io.status_busy, 1u);
        sim.set_input_value(b.io.status_done, 1u);
        sim.set_input_value(b.io.status_error, 0u);
        sim.set_input_value(b.io.irq, 1u);
        b.settle();
        CHECK(b.read(0x04u) == 0xBu);

        // error 位单独验证：busy|error = 1|4 = 5
        sim.set_input_value(b.io.status_busy, 1u);
        sim.set_input_value(b.io.status_done, 0u);
        sim.set_input_value(b.io.status_error, 1u);
        sim.set_input_value(b.io.irq, 0u);
        b.settle();
        CHECK(b.read(0x04u) == 0x5u);

        // 写 STATUS 无副作用（回 OKAY）
        std::uint64_t wresp = 0;
        b.write(0x04u, 0xFFFF'FFFFu, 0xFu, 1u, &wresp);
        CHECK(wresp == 0u);
        CHECK(b.read(0x04u) == 0x5u);
    });

// ============================================================================
// L3：未映射偏移 ⇒ DECERR，且寄存器不变（`0x20` 别名到 CTRL 会在此暴露）
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L3 未映射偏移回 DECERR", "[axi][dma][regs][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.write(0x08u, 0x1111'2222u);

        for (std::uint32_t off : kUnmappedOffs) {
            std::uint64_t wresp = 0;
            std::uint64_t rresp = 0;
            b.write(off, 0xFFFF'FFFFu, 0xFu, 1u, &wresp);
            CHECK(wresp == 3u);
            (void)b.read(off, &rresp);
            CHECK(rresp == 3u);
        }
        // 任何寄存器都没被改
        CHECK(b.read(0x08u) == 0x1111'2222u);
        CHECK(b.read(0x10u) == 0u);
        // 0x20 的写不得触发 start（别名会在这里暴露）
        CHECK(u64(sim.get_port_value(b.io.reg_start)) == 0u);
    });

// ============================================================================
// L4：AW 与 W 相位分离（W 早于 AW 不被接受）+ B 保持到 BREADY
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L4 相位分离与响应保持", "[axi][dma][regs][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();

        // 只给 W，不给 AW ⇒ wready 必须持续为 0
        sim.set_input_value(b.io.wdata, 0x1234'5678u);
        sim.set_input_value(b.io.wstrb, 0xFu);
        sim.set_input_value(b.io.wvalid, 1u);
        for (int i = 0; i < 4; ++i) {
            b.settle();
            CHECK(u64(sim.get_port_value(b.io.wready)) == 0u);
            b.step();
        }

        // 再给 AW ⇒ 两个握手完成后 bvalid 拉高；bready=0 时 MUST 保持
        sim.set_input_value(b.io.awaddr, 0x08u);
        sim.set_input_value(b.io.awvalid, 1u);
        sim.set_input_value(b.io.bready, 0u);
        int cyc = 0;
        for (; cyc < 32; ++cyc) {
            b.settle();
            const bool aw_now = u64(sim.get_port_value(b.io.awready)) != 0u;
            const bool w_now = u64(sim.get_port_value(b.io.wready)) != 0u;
            const bool b_now = u64(sim.get_port_value(b.io.bvalid)) != 0u;
            b.step();
            if (aw_now) sim.set_input_value(b.io.awvalid, 0u);
            if (w_now) sim.set_input_value(b.io.wvalid, 0u);
            if (b_now) break;
        }
        REQUIRE(cyc < 32);
        // bready = 0 ⇒ bvalid 保持 ≥ 3 拍
        for (int i = 0; i < 3; ++i) {
            CHECK(u64(sim.get_port_value(b.io.bvalid)) == 1u);
            b.step();
        }
        // 收响应后 bvalid 掉
        sim.set_input_value(b.io.bready, 1u);
        b.step();
        b.step();
        CHECK(u64(sim.get_port_value(b.io.bvalid)) == 0u);
        CHECK(b.read(0x08u) == 0x1234'5678u);
    });

// ============================================================================
// L5：复位把寄存器清零
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L5 复位清寄存器", "[axi][dma][regs][dual]", [&]() {
        Bench b(sim, dev.instance().io());
        b.reset();
        b.write(0x08u, 0xA5A5'A5A5u);
        b.write(0x0Cu, 0x5A5A'5A5Au);
        b.write(0x10u, 0x0000'0010u);
        CHECK(b.read(0x08u) == 0xA5A5'A5A5u);

        b.reset();
        CHECK(u64(sim.get_port_value(b.io.reg_src_addr)) == 0u);
        CHECK(u64(sim.get_port_value(b.io.reg_dst_addr)) == 0u);
        CHECK(u64(sim.get_port_value(b.io.reg_length)) == 0u);
        CHECK(b.read(0x08u) == 0u);
        CHECK(u64(sim.get_port_value(b.io.reg_start)) == 0u);
    });

// ============================================================================
// L6：**基址无关**的段内偏移译码（2026-12-02 · C-B4 C6 批补的回归）
//
// 判据来源 = capability `axi-dma-boot` 的「`AxiDmaLiteRegs` MUST 满足通用 AXI4-Lite
// 从口形态」条款：上游互联（`AxiLiteCrossbar`）**不剥离基址** ⇒ 从设备看到的是**全局
// 地址** ⇒ ⇒ 同一从设备在**任意 4 KiB 对齐基址**下 MUST 命中同一组偏移。
//
// ⚠️ 本条是 C3 批缺陷（用**整条 32 位地址**与偏移全等比较 ⇒ SoC 里永不命中 ⇒ MMIO
//    写被吞、读恒 0）的**单元级**回归 —— 端到端那层由
//    `examples/riscv-full-soc/tests/test_dma_boot.cpp` 承担。
// ============================================================================
DUAL_BACKEND_TEST_PAIR(
    axi4::AxiDmaLiteRegs, "AxiDmaLiteRegs: L6 基址无关译码（段内偏移）", "[axi][dma][regs][dual]", [&]() {
        // = `riscv::kDma.base`（库层地址表 · 此处写死字面量以免 lib 测试依赖 cpu/ 层）
        constexpr std::uint32_t kBase = 0x8010'6000u;
        // 段内 `0x20` 处**无**寄存器 ⇒ MUST DECERR（「取小步长低位」的别名形态会被它抓住）
        constexpr std::uint32_t kAliasProne = kBase + 0x20u;

        Bench b(sim, dev.instance().io());
        b.reset();

        // ① 非 0 基址下的写 MUST 命中（C3 的缺陷在此必红：整地址比较 ⇒ 恒 DECERR）
        std::uint64_t resp = 0xFFFFu;
        b.write(kBase + 0x08u, 0x1234'5678u, 0xFu, 1u, &resp);
        CHECK(resp == 0u);   // OKAY
        CHECK(u64(sim.get_port_value(b.io.reg_src_addr)) == 0x1234'5678u);

        // ② 读 MUST 回最近写入值
        std::uint64_t rresp = 0xFFFFu;
        CHECK(b.read(kBase + 0x08u, &rresp) == 0x1234'5678u);
        CHECK(rresp == 0u);

        // ③ 段内 `0x20` MUST DECERR 且不改任何寄存器
        std::uint64_t bad_w = 0xFFFFu;
        b.write(kAliasProne, 0xDEAD'BEEFu, 0xFu, 1u, &bad_w);
        CHECK(bad_w == 0x3u);   // DECERR
        CHECK(u64(sim.get_port_value(b.io.reg_src_addr)) == 0x1234'5678u);

        std::uint64_t bad_r = 0xFFFFu;
        (void)b.read(kAliasProne, &bad_r);
        CHECK(bad_r == 0x3u);
    });

/**
 * @file axi_dma_lite_regs.h
 * @brief `AxiDma` 的 **AXI4-Lite 寄存器窗口**（把裸线控制面暴露成 MMIO）
 *
 * 契约：capability `axi-dma-boot` 的「`AxiDmaLiteRegs` 的寄存器映射」+「通用 AXI4-Lite 从口形态」
 * （= `axi-slave-conformance` 的五件套：AW/W 相位分离 · 地址锁存 · 响应保持 · `rst_n` · DECERR）。
 *
 * ## 寄存器映射（**手推** · 相对 `s6` 窗口基址）
 *
 * | 偏移 | 名字 | 写 | 读 |
 * |---|---|---|---|
 * | `0x00` | `CTRL` | bit0 = start（**单拍脉冲**）· bit1 = stop（单拍脉冲）· 其余忽略 | 恒 0 |
 * | `0x04` | `STATUS` | 无副作用（回 OKAY） | `{27'b0, irq, error, done, busy}` |
 * | `0x08` | `SRC_ADDR` | 32 位（按 `wstrb`） | 最近写入值 |
 * | `0x0C` | `DST_ADDR` | 32 位（按 `wstrb`） | 最近写入值 |
 * | `0x10` | `LENGTH` | 32 位（按 `wstrb`） | 最近写入值 |
 * | 其它 | — | **DECERR**（无副作用） | **DECERR** |
 *
 * ⚠️ **地址比较用「窗口内偏移」而不是「取小步长低位」**：窗口是 4 KiB，若只比
 *   `addr[4:2]` 则 `0x20` 会别名到 `CTRL` ⇒ 写 `0x20` 就意外启动了 DMA。
 *   ⇒ ⇒ 先取**窗口内偏移**（`addr & (kWindowBytes-1)`，12 位），再对偏移做**全字全等**比较：
 *   段内 `0x20` 仍**不**命中 `0x00`，其余一律 DECERR。
 *   ⚠️ **MUST NOT 用整条 32 位地址**比较 —— 上游互联（`AxiLiteCrossbar`）**不剥离基址**，
 *   从设备看到的是**全局地址**（与 `include/axi4/peripherals/axi_gpio.h` 的
 *   `(addr >> 2) & 3` 同一约定）⇒ 比整条地址会把**所有**事务判成未映射
 *   （2026-12-02 由 C6 批的端到端用例暴露：MMIO 写/读全部静默失效）。
 * ⚠️ **控制位不可回读**（`CTRL` 读恒 0）：start/stop 是**事件**不是状态
 *   ⇒ 读回 0 避免「写进去了但其实没生效」的假象（状态看 `STATUS`）。
 * ⚠️ 硬件值 MUST NOT 参与 C++ 控制流（根 `AGENTS.md` 最高频缺陷族）：本文件全部
 *   `select(...)` / `&` / `|` / `!`。
 */

#pragma once

#include "ch.hpp"
#include "component.h"
#include "axi4/byte_lane.h"

namespace axi4 {

using namespace ch::core;

class AxiDmaLiteRegs : public ch::Component {
  public:
    /// 寄存器窗口的**段大小**（字节）—— 地址解码只认「窗口内偏移」
    ///
    /// ⚠️ MUST 等于库层地址表里本外设的段大小（`riscv::kDma.size`）：
    ///    上游互联按该段做路由 ⇒ 只有落在段内的地址才会到本从设备
    ///    ⇒ ⇒ 本常量只决定「段内哪 20 字节有效」。
    static constexpr std::uint32_t kWindowBytes = 4096u;

    __io(
        // ---------------- AXI4-Lite 从口 ----------------
        ch_in<ch_uint<32>> awaddr;
        ch_in<ch_uint<2>> awprot;
        ch_in<ch_bool> awvalid;
        ch_out<ch_bool> awready;

        ch_in<ch_uint<32>> wdata;
        ch_in<ch_uint<4>> wstrb;
        ch_in<ch_bool> wvalid;
        ch_out<ch_bool> wready;

        ch_out<ch_uint<2>> bresp;
        ch_out<ch_bool> bvalid;
        ch_in<ch_bool> bready;

        ch_in<ch_uint<32>> araddr;
        ch_in<ch_uint<2>> arprot;
        ch_in<ch_bool> arvalid;
        ch_out<ch_bool> arready;

        ch_out<ch_uint<32>> rdata;
        ch_out<ch_uint<2>> rresp;
        ch_out<ch_bool> rvalid;
        ch_in<ch_bool> rready;

        // ---------------- DMA 控制面（接 `AxiDma` 的裸线）----------------
        ch_out<ch_bool> reg_start;      ///< bit0 写 ⇒ **单拍**脉冲
        ch_out<ch_bool> reg_stop;       ///< bit1 写 ⇒ **单拍**脉冲
        ch_out<ch_uint<32>> reg_src_addr;
        ch_out<ch_uint<32>> reg_dst_addr;
        ch_out<ch_uint<32>> reg_length;

        ch_in<ch_bool> status_busy;
        ch_in<ch_bool> status_done;
        ch_in<ch_bool> status_error;
        ch_in<ch_bool> irq;

        // 复位（低电平有效，在时钟沿生效）
        ch_in<ch_bool> rst_n;
    )

    AxiDmaLiteRegs(ch::Component *parent = nullptr,
                   const std::string &name = "axi_dma_lite_regs")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ---- 握手标志（`axi-slave-conformance` 的四件套）----
        ch_reg<ch_bool> busy(ch_bool(false));      // AW 或 AR 已受理，事务未完
        ch_reg<ch_bool> aw_done(ch_bool(false));   // AW 已受理，等 W
        ch_reg<ch_bool> b_valid(ch_bool(false));   // W 已受理，B 待取
        ch_reg<ch_bool> r_valid(ch_bool(false));   // AR 已受理，R 待取

        // ---- 寄存器 ----
        ch_reg<ch_uint<32>> src_addr_reg(0_d);
        ch_reg<ch_uint<32>> dst_addr_reg(0_d);
        ch_reg<ch_uint<32>> length_reg(0_d);

        // ---- 地址锁存（AW / AR 握手当拍）----
        ch_reg<ch_uint<32>> addr_reg(0_d);
        ch_reg<ch_uint<32>> ar_addr_reg(0_d);

        // ---- 地址解码：**窗口内偏移**全字比较（防 4 KiB 窗口内的别名）----
        // ⚠️ 上游互联**不剥离基址** ⇒ 本从设备看到的是全局地址 ⇒ 先取窗口内偏移
        //    （12 位 · `kWindowBytes` = 4 KiB）再比。⇒ ⇒ 段内 `0x20` **不**别名到 `CTRL`。
        auto sel_of = [](const ch_uint<32> &a, unsigned off) {
            return (a & ch_uint<32>(kWindowBytes - 1u)) == ch_uint<32>(off);
        };
        auto w_ctrl = sel_of(addr_reg, 0x00u);
        auto w_status = sel_of(addr_reg, 0x04u);
        auto w_src = sel_of(addr_reg, 0x08u);
        auto w_dst = sel_of(addr_reg, 0x0Cu);
        auto w_len = sel_of(addr_reg, 0x10u);
        auto w_mapped = w_ctrl | w_status | w_src | w_dst | w_len;

        auto r_ctrl = sel_of(ar_addr_reg, 0x00u);
        auto r_status = sel_of(ar_addr_reg, 0x04u);
        auto r_src = sel_of(ar_addr_reg, 0x08u);
        auto r_dst = sel_of(ar_addr_reg, 0x0Cu);
        auto r_len = sel_of(ar_addr_reg, 0x10u);
        auto r_mapped = r_ctrl | r_status | r_src | r_dst | r_len;

        // ---------------- 写通道（AW 与 W 相位分离）----------------
        auto aw_handshake = io().awvalid & !busy;
        io().awready = aw_handshake;
        // W 只在 AW 之后接受（AXI4-Lite 允许任意先后；本从设备选「AW 先」）
        auto w_handshake = io().wvalid & aw_done & !b_valid;
        io().wready = w_handshake;

        io().bvalid = b_valid;
        io().bresp = select(w_mapped, ch_uint<2>(0_d), ch_uint<2>(3_d));

        // 字节写（WSTRB 逐字节展开 —— 语义见 include/axi4/AGENTS.md 的字节道语义）
        const auto wstrb_mask = axi4::detail::byte_lane_mask<32>(io().wstrb);
        auto wr_src = w_handshake & w_src;
        auto wr_dst = w_handshake & w_dst;
        auto wr_len = w_handshake & w_len;
        src_addr_reg->next =
            select(!io().rst_n, ch_uint<32>(0_d),
                   select(wr_src,
                          axi4::detail::byte_lane_apply<32>(src_addr_reg, io().wdata, wstrb_mask),
                          src_addr_reg));
        dst_addr_reg->next =
            select(!io().rst_n, ch_uint<32>(0_d),
                   select(wr_dst,
                          axi4::detail::byte_lane_apply<32>(dst_addr_reg, io().wdata, wstrb_mask),
                          dst_addr_reg));
        length_reg->next =
            select(!io().rst_n, ch_uint<32>(0_d),
                   select(wr_len,
                          axi4::detail::byte_lane_apply<32>(length_reg, io().wdata, wstrb_mask),
                          length_reg));

        // CTRL 是**事件**：写 bit0 = start · bit1 = stop ⇒ 组合产 1 拍脉冲
        // （`w_handshake` 本身只在一拍为真 ⇒ 脉冲宽度天然为 1 个时钟）
        auto ctrl_write = w_handshake & w_ctrl;
        auto start_bit = (io().wdata & ch_uint<32>(1_d)) != ch_uint<32>(0_d);
        auto stop_bit = (io().wdata & ch_uint<32>(2_d)) != ch_uint<32>(0_d);
        io().reg_start = ctrl_write & start_bit;
        io().reg_stop = ctrl_write & stop_bit;

        // ---------------- 读通道 ----------------
        auto ar_handshake = io().arvalid & !busy;
        io().arready = ar_handshake;
        io().rvalid = r_valid;
        io().rresp = select(r_mapped, ch_uint<2>(0_d), ch_uint<2>(3_d));

        // ⚠️ **MUST 按位 OR 组装**（不是优先级 select 链）—— 否则多位置位时只剩最后一位
        //    （实测踩中：busy|done|irq 读回 0x8 而不是 0xB）
        auto status_word =
            select(io().status_busy, ch_uint<32>(1_d), ch_uint<32>(0_d)) |
            select(io().status_done, ch_uint<32>(2_d), ch_uint<32>(0_d)) |
            select(io().status_error, ch_uint<32>(4_d), ch_uint<32>(0_d)) |
            select(io().irq, ch_uint<32>(8_d), ch_uint<32>(0_d));

        io().rdata = select(r_src, src_addr_reg,
                    select(r_dst, dst_addr_reg,
                    select(r_len, length_reg,
                    select(r_status, status_word,
                           ch_uint<32>(0_d)))));

        // ---------------- 控制面输出 ----------------
        io().reg_src_addr = src_addr_reg;
        io().reg_dst_addr = dst_addr_reg;
        io().reg_length = length_reg;

        // ---------------- 状态迁移 ----------------
        auto write_done = b_valid & io().bready;
        auto read_done = r_valid & io().rready;

        aw_done->next = select(!io().rst_n, ch_bool(false),
                        select(aw_handshake, ch_bool(true),
                        select(write_done, ch_bool(false), aw_done)));
        b_valid->next = select(!io().rst_n, ch_bool(false),
                        select(w_handshake, ch_bool(true),
                        select(write_done, ch_bool(false), b_valid)));
        r_valid->next = select(!io().rst_n, ch_bool(false),
                        select(ar_handshake, ch_bool(true),
                        select(read_done, ch_bool(false), r_valid)));
        addr_reg->next = select(!io().rst_n, ch_uint<32>(0_d),
                         select(aw_handshake, io().awaddr, addr_reg));
        ar_addr_reg->next = select(!io().rst_n, ch_uint<32>(0_d),
                            select(ar_handshake, io().araddr, ar_addr_reg));
        busy->next = select(!io().rst_n, ch_bool(false),
                     select(aw_handshake, ch_bool(true),
                     select(ar_handshake, ch_bool(true),
                     select(write_done, ch_bool(false),
                     select(read_done, ch_bool(false), busy)))));
    }
};

}  // namespace axi4

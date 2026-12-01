/**
 * @file axi_dma.h
 * @brief AXI4 DMA 控制器 —— **单事务、store-and-forward** 的 memory→memory 搬运
 *
 * ## 契约（= capability `axi-dma-boot` 的「传输语义」段）
 *
 * 1. **地址就位**：`reg_start` 被接受那一拍，内部读 / 写地址取自**当拍**的
 *    `reg_src_addr` / `reg_dst_addr` ⇒ 首个 burst 的 `araddr` 就是配置值（不是旧值）。
 * 2. **burst 切分**：一次 burst 的字数 ≤ `MAX_BURST_LEN`，地址按**实际搬运字节数**累进。
 * 3. **无幻影**：`arvalid` 只在读地址相、`awvalid` 只在写地址相、`wvalid` 只在写数据相。
 * 4. **store-and-forward**：一个 burst 的读数据先落内部缓冲，**读完整再写**
 *    ⇒ 读错误时整个 burst **不写目标**（契约要求「出错数据 MUST NOT 写进目标」）。
 *    ⇒ 缓冲深度 = `MAX_BURST_LEN` 字（= 一个 burst 的上界）⇒ 有界、无流控依赖。
 * 5. **完成回空闲**：完成 / 出错 / `reg_stop` 后 FSM 回 `IDLE`（不是停在等响应的态）。
 * 6. **状态语义**：`status_busy` = 事务进行中；`status_done` / `status_error` 为**粘滞位**
 *    （下一次 `reg_start` 清零）；`irq` = `done | error`（电平，随 `reg_start` 清除）。
 * 7. **复位**：`rst_n` 低有效，时钟沿生效；FSM 与全部内部寄存器回复位值。
 *
 * ⚠️ **为什么是 store-and-forward 而不是逐拍流水**：逐拍流水在「一个 burst 中途读错误」时
 *   已经发出了 `AW`（burst 长度已声明）⇒ 只能要么写脏数据、要么让从设备等不到的 W
 *   ⇒ 两者都破坏契约。先收完整 burst 再写 ⇒ 出错时**根本没有发起写**。
 *
 * ⚠️ 硬件值 MUST NOT 参与 C++ 控制流（根 `AGENTS.md` 的最高频缺陷族）：本文件全部用
 *   `select(...)` / `&` / `|` / `!`，无 `if` / `?:`。
 */

#pragma once

#include "ch.hpp"
#include "component.h"
#include "../axi4_full.h"

namespace axi4 {

using namespace ch::core;

template <unsigned ADDR_WIDTH = 32, unsigned DATA_WIDTH = 32, unsigned ID_WIDTH = 4,
          unsigned MAX_BURST_LEN = 16>
class AxiDma : public ch::Component {
  public:
    static constexpr unsigned NUM_BYTES = DATA_WIDTH / 8;
    static constexpr unsigned MAX_BURST_BYTES = NUM_BYTES * MAX_BURST_LEN;
    /// 地址低位宽度（`NUM_BYTES` = 2^N ⇒ N）
    static constexpr unsigned ADDR_LSB =
        (NUM_BYTES == 1) ? 0 : (NUM_BYTES == 2 ? 1 : (NUM_BYTES == 4 ? 2 : (NUM_BYTES == 8 ? 3 : 4)));
    /// burst 内节拍索引的位宽（容纳 `0..MAX_BURST_LEN-1`）
    static constexpr unsigned BUF_AW =
        (MAX_BURST_LEN <= 1) ? 1
                             : ((MAX_BURST_LEN <= 2) ? 1
                                                     : ((MAX_BURST_LEN <= 4) ? 2
                                                                             : ((MAX_BURST_LEN <= 8) ? 3 : 4)));

    __io(
        ch_out<ch_uint<ADDR_WIDTH>> araddr; ch_out<ch_uint<ID_WIDTH>> arid;
        ch_out<ch_uint<4>> arlen; ch_out<ch_uint<3>> arsize; ch_out<ch_uint<2>> arburst;
        ch_out<ch_bool> arlock; ch_out<ch_uint<4>> arcache; ch_out<ch_uint<2>> arprot;
        ch_out<ch_bool> arvalid; ch_in<ch_bool> arready;
        ch_in<ch_uint<DATA_WIDTH>> rdata; ch_in<ch_uint<ID_WIDTH>> rid;
        ch_in<ch_uint<2>> rresp; ch_in<ch_bool> rlast; ch_in<ch_bool> rvalid; ch_out<ch_bool> rready;
        ch_out<ch_uint<ADDR_WIDTH>> awaddr; ch_out<ch_uint<ID_WIDTH>> awid;
        ch_out<ch_uint<4>> awlen; ch_out<ch_uint<3>> awsize; ch_out<ch_uint<2>> awburst;
        ch_out<ch_bool> awlock; ch_out<ch_uint<4>> awcache; ch_out<ch_uint<2>> awprot;
        ch_out<ch_bool> awvalid; ch_in<ch_bool> awready;
        ch_out<ch_uint<DATA_WIDTH>> wdata; ch_out<ch_uint<ID_WIDTH>> wid;
        ch_out<ch_uint<NUM_BYTES>> wstrb; ch_out<ch_bool> wlast; ch_out<ch_bool> wvalid; ch_in<ch_bool> wready;
        ch_in<ch_uint<ID_WIDTH>> bid; ch_in<ch_uint<2>> bresp; ch_in<ch_bool> bvalid; ch_out<ch_bool> bready;
        ch_in<ch_bool> reg_start; ch_in<ch_bool> reg_stop;
        ch_in<ch_uint<ADDR_WIDTH>> reg_src_addr; ch_in<ch_uint<ADDR_WIDTH>> reg_dst_addr;
        ch_in<ch_uint<32>> reg_length;
        ch_out<ch_bool> status_busy; ch_out<ch_bool> status_done;
        ch_out<ch_bool> status_error; ch_out<ch_bool> irq;
        // 复位（低电平有效，在时钟沿生效）：复位对象是 master 自身的 FSM 状态
        ch_in<ch_bool> rst_n;
    )

    AxiDma(ch::Component* parent = nullptr, const std::string& name = "axi_dma")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ---- FSM（7 态 · 3 bit）----
        ch_reg<ch_uint<3>> state(0_d);
        auto is_idle = (state == ch_uint<3>(0_d));
        auto is_rd_addr = (state == ch_uint<3>(1_d));
        auto is_rd_data = (state == ch_uint<3>(2_d));
        auto is_wr_addr = (state == ch_uint<3>(3_d));
        auto is_wr_data = (state == ch_uint<3>(4_d));
        auto is_wr_resp = (state == ch_uint<3>(5_d));
        auto is_done_st = (state == ch_uint<3>(6_d));

        // ---- 状态寄存器 ----
        ch_reg<ch_uint<ADDR_WIDTH>> curr_raddr(0_d), curr_waddr(0_d);
        ch_reg<ch_uint<32>> bytes_rem(0_d);
        ch_reg<ch_uint<BUF_AW>> beat_idx(0_d);
        ch_reg<ch_bool> err_flag(ch_bool(false)), done_flag(ch_bool(false));
        ch_reg<ch_uint<ID_WIDTH>> id_reg(0_d);

        // ---- 一个 burst 的暂存（store-and-forward）----
        ch_mem<ch_uint<DATA_WIDTH>, MAX_BURST_LEN> buf("dma_burst_buf");

        // ---- burst 参数（派生自剩余字节数）----
        auto beats = (bytes_rem + ch_uint<32>(NUM_BYTES - 1)) >> ch_uint<32>(ADDR_LSB);
        auto burst_len = select(beats > ch_uint<32>(MAX_BURST_LEN),
                                ch_uint<4>(MAX_BURST_LEN - 1),
                                ch_uint<4>((beats - ch_uint<32>(1_d)) & ch_uint<32>(15_d)));
        auto bytes_in_burst = (burst_len + ch_uint<4>(1_d)) * ch_uint<32>(NUM_BYTES);
        auto more_data = bytes_rem > bytes_in_burst;

        // ---- 握手 ----
        // ⚠️ `reg_start` 在 **`DONE` 态也接受**：`DONE` 只停 1 拍，若上位机在看到
        //    `status_done` 的同一拍发出 start（MMIO 写时序重合）⇒ 否则会被**静默丢弃**。
        auto start_req = io().reg_start & (is_idle | is_done_st) & (io().reg_length != ch_uint<32>(0_d));
        auto stop_req = io().reg_stop & !is_idle & !is_done_st;
        auto ar_hs = is_rd_addr & io().arready;
        auto r_hs = is_rd_data & io().rvalid;   // rready == is_rd_data
        auto aw_hs = is_wr_addr & io().awready;
        auto w_hs = is_wr_data & io().wvalid & io().wready;
        auto b_hs = is_wr_resp & io().bvalid;   // bready == is_wr_resp

        auto rd_complete = r_hs & io().rlast;
        auto wr_complete = w_hs & io().wlast;
        auto rd_err_now = r_hs & (io().rresp != ch_uint<2>(0_d));
        auto wr_err_now = b_hs & (io().bresp != ch_uint<2>(0_d));

        auto err_next = select(!io().rst_n, ch_bool(false),
                                select(start_req, ch_bool(false),
                                       select(rd_err_now | wr_err_now | stop_req,
                                              ch_bool(true), err_flag)));

        // ---- 次态 ----
        auto next_state =
            select(is_idle, select(start_req, ch_uint<3>(1_d), ch_uint<3>(0_d)),
            select(is_rd_addr, select(ar_hs, ch_uint<3>(2_d), ch_uint<3>(1_d)),
            select(is_rd_data,
                   select(rd_complete,
                          select(err_next, ch_uint<3>(6_d), ch_uint<3>(3_d)),
                          ch_uint<3>(2_d)),
            select(is_wr_addr, select(aw_hs, ch_uint<3>(4_d), ch_uint<3>(3_d)),
            select(is_wr_data, select(wr_complete, ch_uint<3>(5_d), ch_uint<3>(4_d)),
            select(is_wr_resp,
                   select(b_hs,
                          select(err_next | !more_data, ch_uint<3>(6_d), ch_uint<3>(1_d)),
                          ch_uint<3>(5_d)),
                   /* is_done_st */ select(start_req, ch_uint<3>(1_d), ch_uint<3>(0_d))))))));

        auto entering_done = (next_state == ch_uint<3>(6_d));

        // ---- 复位 / 迁移 ----
        auto addr_inc = ch_uint<ADDR_WIDTH>(MAX_BURST_BYTES);
        curr_raddr->next = select(!io().rst_n, ch_uint<ADDR_WIDTH>(0_d),
                                   select(start_req, io().reg_src_addr,
                                          select(ar_hs, curr_raddr + addr_inc, curr_raddr)));
        curr_waddr->next = select(!io().rst_n, ch_uint<ADDR_WIDTH>(0_d),
                                   select(start_req, io().reg_dst_addr,
                                          select(aw_hs, curr_waddr + addr_inc, curr_waddr)));
        bytes_rem->next = select(!io().rst_n, ch_uint<32>(0_d),
                                  select(start_req, io().reg_length,
                                         select(b_hs, bytes_rem - bytes_in_burst, bytes_rem)));
        beat_idx->next =
            select(!io().rst_n, ch_uint<BUF_AW>(0_d),
            select(start_req | is_done_st, ch_uint<BUF_AW>(0_d),
            select(r_hs, select(rd_complete, ch_uint<BUF_AW>(0_d), beat_idx + ch_uint<BUF_AW>(1_d)),
            select(w_hs, select(wr_complete, ch_uint<BUF_AW>(0_d), beat_idx + ch_uint<BUF_AW>(1_d)),
                   beat_idx))));
        err_flag->next = err_next;
        done_flag->next = select(!io().rst_n, ch_bool(false),
                                  select(start_req, ch_bool(false),
                                         select(entering_done & !err_next, ch_bool(true), done_flag)));
        id_reg->next = select(!io().rst_n, ch_uint<ID_WIDTH>(0_d),
                               select(start_req, id_reg + ch_uint<ID_WIDTH>(1_d), id_reg));
        state->next = select(!io().rst_n, ch_uint<3>(0_d),
                              select(stop_req, ch_uint<3>(6_d), next_state));

        // ---- burst 缓冲：读相写入 · 写相组合读出 ----
        buf.write(beat_idx, io().rdata, r_hs);
        auto buf_rd = buf.aread(beat_idx);

        // ---- AXI 读通道 ----
        auto aligned_raddr = curr_raddr & ~ch_uint<ADDR_WIDTH>(NUM_BYTES - 1);
        auto aligned_waddr = curr_waddr & ~ch_uint<ADDR_WIDTH>(NUM_BYTES - 1);
        io().araddr = select(is_rd_addr, aligned_raddr, ch_uint<ADDR_WIDTH>(0_d));
        io().arid = id_reg;
        io().arlen = burst_len;
        io().arsize = ch_uint<3>(ADDR_LSB);
        io().arburst = ch_uint<2>(1_d);   // INCR
        io().arlock = ch_bool(false);
        io().arcache = ch_uint<4>(3_d);
        io().arprot = ch_uint<2>(0_d);
        io().arvalid = is_rd_addr;
        io().rready = is_rd_data;

        // ---- AXI 写通道 ----
        io().awaddr = select(is_wr_addr, aligned_waddr, ch_uint<ADDR_WIDTH>(0_d));
        io().awid = id_reg;
        io().awlen = burst_len;
        io().awsize = ch_uint<3>(ADDR_LSB);
        io().awburst = ch_uint<2>(1_d);
        io().awlock = ch_bool(false);
        io().awcache = ch_uint<4>(3_d);
        io().awprot = ch_uint<2>(0_d);
        io().awvalid = is_wr_addr;

        io().wdata = buf_rd;
        io().wid = id_reg;
        io().wstrb = ch_uint<NUM_BYTES>((1ull << NUM_BYTES) - 1ull);
        io().wlast = (beat_idx == bits<BUF_AW - 1, 0>(burst_len));
        io().wvalid = is_wr_data;
        io().bready = is_wr_resp;

        // ---- 状态 / 中断 ----
        io().status_busy = !(is_idle | is_done_st);
        io().status_done = done_flag;
        io().status_error = err_flag;
        io().irq = done_flag | err_flag;
    }
};

}  // namespace axi4

#pragma once
// examples/stream-full-soc/src/stream_full_soc_top.h
//
// **StreamFullSocTop** —— stream-bus 产品线的 SoC 顶层（ADR-088 D2/D4 · 并行轨）。
//
// 与 legacy `Rv32iFullSocTop`（examples/riscv-full-soc/，冻结 golden）的关系：
//   · 核复合体 / TCM+slave / L2 / DMA 三件套 / trace 计数 = **复用既有 IP，零内部改动**；
//   · 互连替换 = `StreamFullIc`（EngineMS + FullAdapter/LiteAdapter）单引擎；
//     legacy 的 `AxiLiteCrossbar`（MMIO）被吸收（kDma 段进 full 引擎表 · 差异②）；
//   · `kReserved` 不进表 ⇒ DECERR（差异① · 与 legacy 挂死**故意不同**）；
//   · 根面 = 声明 7 + 框架 2 = 9（对齐 legacy）；**line_id = 3**（未用序号）。
//
// 复位链：`ext_rst`（高有效）→ 本层**单次取反** → 全部子件（含 ic 根级 rst_n · D6）。
// DMA 数据面不上引擎（ADR-084 D1=B）：写 → core.dma_*（核内共口 mux），读 → srcslave 直连。

#include "axi4/byte_lane.h"
#include "axi4/peripherals/axi_dma.h"
#include "axi4/peripherals/axi_dma_lite_regs.h"
#include "axi4/tcm_axi_slave.h"
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "rv32i_full_core_top.h"                        // CMake 注入 examples/riscv-full/src
#include "../../riscv-soc/src/soc_trace_counter.h"      // 跨线复用观测基建（同 legacy 先例）
#include "full_soc_l2.h"                                // 复用 legacy 线的 L2（只读复用）
#include "stream_full_ic.h"
#include "stream_full_soc_map.h"

#include <cstdint>
#include <string>
#include <vector>

namespace stream_full_soc {

using namespace ch::core;

/// 产品线序号：stream full SoC = 3（mini=1 · legacy full=2 · 未用值 · ADR-046 D10 口径）
inline constexpr uint32_t kStreamFullSocLineId = 3u;

class StreamFullSocTop : public ch::Component {
public:
    __io(ch_in<ch_bool>      ext_rst{"ext_rst"};      // 高有效复位（根口语义同 legacy）
         ch_in<ch_bool>      prog_we{"prog_we"};
         ch_in<ch_uint<32>>  prog_addr{"prog_addr"};  // **绝对字节地址**（Q1=①′ 语义沿用）
         ch_in<ch_uint<32>>  prog_data{"prog_data"};
         ch_out<ch_uint<16>> store_count{"store_count"};
         ch_out<ch_uint<16>> writeback_count{"writeback_count"};
         ch_out<ch_uint<32>> line_id{"line_id"};)

    explicit StreamFullSocTop(ch::Component *parent = nullptr,
                              const std::string &name = "stream_full_soc_top",
                              const std::vector<uint32_t> &itcm_init = {},
                              const std::vector<uint32_t> &dtcm_init = {},
                              const std::vector<uint32_t> &src_init = {},
                              const std::vector<uint32_t> &dram_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init), dtcm_init_(dtcm_init),
          src_init_(src_init), dram_init_(dram_init) {}

    std::vector<uint32_t> itcm_init_, dtcm_init_, src_init_, dram_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 子件（全部复用既有 IP · D4 薄装配）──
        ch::ch_layer<riscv_full::Rv32iFullCoreTop> core{"core", "Rv32iFullCoreTop"};
        ch::ch_layer<riscv_soc::SocTraceCounter> trace{"trace", "SocTraceCounter"};
        ch::ch_layer<StreamFullIc> ic{"ic", "StreamFullIc"};
        ch::ch_layer<axi4::AxiDmaLiteRegs> dma_regs{"dma_regs", "AxiDmaLiteRegs"};
        ch::ch_layer<axi4::AxiDma<32, 32, 4, 16>> dma{"dma", "AxiDma"};
        using SlaveT = axi4::TcmAxiSlave<32, 32, riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>;
        ch::ch_layer<SlaveT> itcm_slave{"itcm_slave", "TcmAxiSlave"};
        ch::ch_layer<SlaveT> dtcm_slave{"dtcm_slave", "TcmAxiSlave"};
        ch::ch_layer<SlaveT> srcslave{"srcslave", "TcmAxiSlave"};
        // TCM 存储 = 本层内联 ch_mem（**不是**子件 —— legacy 同款教训：子件 TCM 打坏层次化发射器）
        constexpr unsigned TW = 1u << riscv_full::Rv32iFullCoreTop::kTcmAddrWidth;
        ch_mem<ch_uint<32>, TW> itcm_mem(itcm_init_, "itcm_mem");
        ch_mem<ch_uint<32>, TW> dtcm_mem(dtcm_init_, "dtcm_mem");
        ch_mem<ch_uint<32>, TW> src_mem(src_init_, "src_mem");
        constexpr unsigned kDramWords = riscv::kDram.size / 4u;
        static_assert(kDramWords == 4096u, "DRAM MUST be 4096 words（16 KiB · 同 legacy Q3）");
        ch_mem<ch_uint<32>, kDramWords> dram_mem(dram_init_, "dram_mem");
        ch::ch_layer<riscv_full_soc::FullSocL2> l2{"l2", "FullSocL2"};

        // ── 复位：单次取反在本层（D6）；ic 根级 rst_n 与全部 slave **同窗**（I3）──
        ch_bool rst_n = !io().ext_rst;
        ic.io().rst_n        <<= rst_n;
        itcm_slave.io().rst_n <<= rst_n;
        dtcm_slave.io().rst_n <<= rst_n;
        srcslave.io().rst_n  <<= rst_n;
        dma.io().rst_n       <<= rst_n;
        dma_regs.io().rst_n  <<= rst_n;
        l2.io().rst_n        <<= rst_n;

        // ── core.axil_*（MMIO pre-cache 分流）→ ic.m2 Lite 腿 ──
        ic.io().m2.awaddr  <<= core.io().axil_awaddr;
        ic.io().m2.awprot  <<= core.io().axil_awprot;   // 2b↔2b 同宽口对口（层次化发射合法）
        ic.io().m2.awvalid <<= core.io().axil_awvalid;
        core.io().axil_awready <<= ic.io().m2.awready;
        ic.io().m2.wdata   <<= core.io().axil_wdata;
        ic.io().m2.wstrb   <<= core.io().axil_wstrb;
        ic.io().m2.wvalid  <<= core.io().axil_wvalid;
        core.io().axil_wready <<= ic.io().m2.wready;
        core.io().axil_bresp  <<= ic.io().m2.bresp;
        core.io().axil_bvalid <<= ic.io().m2.bvalid;
        ic.io().m2.bready  <<= core.io().axil_bready;
        ic.io().m2.araddr  <<= core.io().axil_araddr;
        ic.io().m2.arprot  <<= core.io().axil_arprot;
        ic.io().m2.arvalid <<= core.io().axil_arvalid;
        core.io().axil_arready <<= ic.io().m2.arready;
        core.io().axil_rdata   <<= ic.io().m2.rdata;
        core.io().axil_rresp   <<= ic.io().m2.rresp;
        core.io().axil_rvalid  <<= ic.io().m2.rvalid;
        ic.io().m2.rready  <<= core.io().axil_rready;

        // ── core D 侧（22 根 · 无 ID 无 B）→ ic.m0：转接 + 契约 tie（设计 §3.1）──
        ic.io().m0.awaddr <<= core.io().d_awaddr;
        ic.io().m0.awid   <<= ch_uint<4>(0_d);          // D-L1 无 ID
        ic.io().m0.awlen  <<= core.io().d_awlen;        // ⚠ 转接（IP 输出常量 0）
        ic.io().m0.awsize <<= core.io().d_awsize;
        ic.io().m0.awburst <<= core.io().d_awburst;
        ic.io().m0.awvalid <<= core.io().d_awvalid;
        ic.io().m0.wdata  <<= core.io().d_wdata;
        ic.io().m0.wid    <<= ch_uint<4>(0_d);
        ic.io().m0.wstrb  <<= core.io().d_wstrb;
        ic.io().m0.wlast  <<= core.io().d_wlast;
        ic.io().m0.wvalid <<= core.io().d_wvalid;
        ic.io().m0.bready <<= ch_bool(true);            // ⚠ MUST tie 1：无 B 通道（mapped act + ERR ew_bpend 双清）
        ic.io().m0.araddr <<= core.io().d_araddr;
        ic.io().m0.arid   <<= ch_uint<4>(0_d);
        ic.io().m0.arlen  <<= core.io().d_arlen;        // ⚠ 转接（=3 · 4 beat）误 tie ⇒ 行填充退化
        ic.io().m0.arsize <<= core.io().d_arsize;
        ic.io().m0.arburst <<= core.io().d_arburst;
        ic.io().m0.arvalid <<= core.io().d_arvalid;
        ic.io().m0.rready <<= core.io().d_rready;
        core.io().d_awready <<= ic.io().m0.awready;
        core.io().d_wready  <<= ic.io().m0.wready;
        core.io().d_arready <<= ic.io().m0.arready;
        core.io().d_rdata   <<= ic.io().m0.rdata;
        core.io().d_rresp   <<= ic.io().m0.rresp;
        core.io().d_rlast   <<= ic.io().m0.rlast;
        core.io().d_rvalid  <<= ic.io().m0.rvalid;
        // m0.bid/bresp/bvalid/rid 无消费者 ⇒ 不接

        // ── core I 侧（29 根 · 共口 mux s 面）→ ic.m1：含 ID/B 全转接（设计 §3.2）──
        ic.io().m1.awaddr <<= core.io().i_awaddr;
        ic.io().m1.awid   <<= core.io().i_awid;
        ic.io().m1.awlen  <<= core.io().i_awlen;
        ic.io().m1.awsize <<= core.io().i_awsize;
        ic.io().m1.awburst <<= core.io().i_awburst;
        ic.io().m1.awvalid <<= core.io().i_awvalid;
        ic.io().m1.wdata  <<= core.io().i_wdata;
        ic.io().m1.wid    <<= ch_uint<4>(0_d);          // mux s 面无 W 数据 ID
        ic.io().m1.wstrb  <<= core.io().i_wstrb;
        ic.io().m1.wlast  <<= core.io().i_wlast;
        ic.io().m1.wvalid <<= core.io().i_wvalid;
        ic.io().m1.bready <<= core.io().i_bready;        // I 侧有 B 通道 ⇒ 转接
        ic.io().m1.araddr <<= core.io().i_araddr;
        ic.io().m1.arid   <<= core.io().i_arid;
        ic.io().m1.arlen  <<= core.io().i_arlen;
        ic.io().m1.arsize <<= core.io().i_arsize;
        ic.io().m1.arburst <<= core.io().i_arburst;
        ic.io().m1.arvalid <<= core.io().i_arvalid;
        ic.io().m1.rready <<= core.io().i_rready;
        core.io().i_awready <<= ic.io().m1.awready;
        core.io().i_wready  <<= ic.io().m1.wready;
        core.io().i_bid     <<= ic.io().m1.bid;
        core.io().i_bresp   <<= ic.io().m1.bresp;
        core.io().i_bvalid  <<= ic.io().m1.bvalid;
        core.io().i_arready <<= ic.io().m1.arready;
        core.io().i_rdata   <<= ic.io().m1.rdata;
        core.io().i_rid     <<= ic.io().m1.rid;
        core.io().i_rresp   <<= ic.io().m1.rresp;
        core.io().i_rlast   <<= ic.io().m1.rlast;
        core.io().i_rvalid  <<= ic.io().m1.rvalid;

        // ── ic.s0 → itcm_slave（29 总线根 · 下划线名域）──
        itcm_slave.io().aw_addr <<= ic.io().s0.awaddr;
        itcm_slave.io().aw_id   <<= ic.io().s0.awid;
        itcm_slave.io().aw_len  <<= ic.io().s0.awlen;
        itcm_slave.io().aw_size <<= ic.io().s0.awsize;
        itcm_slave.io().aw_burst <<= ic.io().s0.awburst;
        itcm_slave.io().aw_valid <<= ic.io().s0.awvalid;
        itcm_slave.io().w_data  <<= ic.io().s0.wdata;
        itcm_slave.io().w_strb  <<= ic.io().s0.wstrb;
        itcm_slave.io().w_last  <<= ic.io().s0.wlast;
        itcm_slave.io().w_valid <<= ic.io().s0.wvalid;
        itcm_slave.io().bready  <<= ic.io().s0.bready;
        itcm_slave.io().ar_addr <<= ic.io().s0.araddr;
        itcm_slave.io().ar_id   <<= ic.io().s0.arid;
        itcm_slave.io().ar_len  <<= ic.io().s0.arlen;
        itcm_slave.io().ar_size <<= ic.io().s0.arsize;
        itcm_slave.io().ar_burst <<= ic.io().s0.arburst;
        itcm_slave.io().ar_valid <<= ic.io().s0.arvalid;
        itcm_slave.io().r_ready <<= ic.io().s0.rready;
        ic.io().s0.awready <<= itcm_slave.io().aw_ready;
        ic.io().s0.wready  <<= itcm_slave.io().w_ready;
        ic.io().s0.bid     <<= itcm_slave.io().bid;
        ic.io().s0.bresp   <<= itcm_slave.io().bresp;
        ic.io().s0.bvalid  <<= itcm_slave.io().bvalid;
        ic.io().s0.arready <<= itcm_slave.io().ar_ready;
        ic.io().s0.rdata   <<= itcm_slave.io().r_data;
        ic.io().s0.rid     <<= itcm_slave.io().r_id;
        ic.io().s0.rresp   <<= itcm_slave.io().r_resp;
        ic.io().s0.rlast   <<= itcm_slave.io().r_last;
        ic.io().s0.rvalid  <<= itcm_slave.io().r_valid;

        // ── ic.s1 → dtcm_slave ──
        dtcm_slave.io().aw_addr <<= ic.io().s1.awaddr;
        dtcm_slave.io().aw_id   <<= ic.io().s1.awid;
        dtcm_slave.io().aw_len  <<= ic.io().s1.awlen;
        dtcm_slave.io().aw_size <<= ic.io().s1.awsize;
        dtcm_slave.io().aw_burst <<= ic.io().s1.awburst;
        dtcm_slave.io().aw_valid <<= ic.io().s1.awvalid;
        dtcm_slave.io().w_data  <<= ic.io().s1.wdata;
        dtcm_slave.io().w_strb  <<= ic.io().s1.wstrb;
        dtcm_slave.io().w_last  <<= ic.io().s1.wlast;
        dtcm_slave.io().w_valid <<= ic.io().s1.wvalid;
        dtcm_slave.io().bready  <<= ic.io().s1.bready;
        dtcm_slave.io().ar_addr <<= ic.io().s1.araddr;
        dtcm_slave.io().ar_id   <<= ic.io().s1.arid;
        dtcm_slave.io().ar_len  <<= ic.io().s1.arlen;
        dtcm_slave.io().ar_size <<= ic.io().s1.arsize;
        dtcm_slave.io().ar_burst <<= ic.io().s1.arburst;
        dtcm_slave.io().ar_valid <<= ic.io().s1.arvalid;
        dtcm_slave.io().r_ready <<= ic.io().s1.rready;
        ic.io().s1.awready <<= dtcm_slave.io().aw_ready;
        ic.io().s1.wready  <<= dtcm_slave.io().w_ready;
        ic.io().s1.bid     <<= dtcm_slave.io().bid;
        ic.io().s1.bresp   <<= dtcm_slave.io().bresp;
        ic.io().s1.bvalid  <<= dtcm_slave.io().bvalid;
        ic.io().s1.arready <<= dtcm_slave.io().ar_ready;
        ic.io().s1.rdata   <<= dtcm_slave.io().r_data;
        ic.io().s1.rid     <<= dtcm_slave.io().r_id;
        ic.io().s1.rresp   <<= dtcm_slave.io().r_resp;
        ic.io().s1.rlast   <<= dtcm_slave.io().r_last;
        ic.io().s1.rvalid  <<= dtcm_slave.io().r_valid;

        // ── ic.s2 → FullSocL2 上游 ──
        l2.io().aw_addr <<= ic.io().s2.awaddr;
        l2.io().aw_id   <<= ic.io().s2.awid;
        l2.io().aw_len  <<= ic.io().s2.awlen;
        l2.io().aw_size <<= ic.io().s2.awsize;
        l2.io().aw_burst <<= ic.io().s2.awburst;
        l2.io().aw_valid <<= ic.io().s2.awvalid;
        l2.io().w_data  <<= ic.io().s2.wdata;
        l2.io().w_strb  <<= ic.io().s2.wstrb;
        l2.io().w_last  <<= ic.io().s2.wlast;
        l2.io().w_valid <<= ic.io().s2.wvalid;
        l2.io().bready  <<= ic.io().s2.bready;
        l2.io().ar_addr <<= ic.io().s2.araddr;
        l2.io().ar_id   <<= ic.io().s2.arid;
        l2.io().ar_len  <<= ic.io().s2.arlen;
        l2.io().ar_size <<= ic.io().s2.arsize;
        l2.io().ar_burst <<= ic.io().s2.arburst;
        l2.io().ar_valid <<= ic.io().s2.arvalid;
        l2.io().r_ready <<= ic.io().s2.rready;
        ic.io().s2.awready <<= l2.io().aw_ready;
        ic.io().s2.wready  <<= l2.io().w_ready;
        ic.io().s2.bid     <<= l2.io().bid;
        ic.io().s2.bresp   <<= l2.io().bresp;
        ic.io().s2.bvalid  <<= l2.io().bvalid;
        ic.io().s2.arready <<= l2.io().ar_ready;
        ic.io().s2.rdata   <<= l2.io().r_data;
        ic.io().s2.rid     <<= l2.io().r_id;
        ic.io().s2.rresp   <<= l2.io().r_resp;
        ic.io().s2.rlast   <<= l2.io().r_last;
        ic.io().s2.rvalid  <<= l2.io().r_valid;

        // ── ic.s3 → AxiDmaLiteRegs（Lite 从腿 · 差异②：MMIO 段经引擎）──
        dma_regs.io().awaddr <<= ic.io().s3.awaddr;
        dma_regs.io().awprot <<= ic.io().s3.awprot;
        dma_regs.io().awvalid <<= ic.io().s3.awvalid;
        ic.io().s3.awready <<= dma_regs.io().awready;
        dma_regs.io().wdata <<= ic.io().s3.wdata;
        dma_regs.io().wstrb <<= ic.io().s3.wstrb;
        dma_regs.io().wvalid <<= ic.io().s3.wvalid;
        ic.io().s3.wready  <<= dma_regs.io().wready;
        ic.io().s3.bresp   <<= dma_regs.io().bresp;
        ic.io().s3.bvalid  <<= dma_regs.io().bvalid;
        dma_regs.io().bready <<= ic.io().s3.bready;
        dma_regs.io().araddr <<= ic.io().s3.araddr;
        dma_regs.io().arprot <<= ic.io().s3.arprot;
        dma_regs.io().arvalid <<= ic.io().s3.arvalid;
        ic.io().s3.arready <<= dma_regs.io().arready;
        ic.io().s3.rdata   <<= dma_regs.io().rdata;
        ic.io().s3.rresp   <<= dma_regs.io().rresp;
        ic.io().s3.rvalid  <<= dma_regs.io().rvalid;
        dma_regs.io().rready <<= ic.io().s3.rready;

        // ── DMA 三件套（不上引擎 · ADR-084 不变；逐字沿用 legacy 语义）──
        dma.io().reg_start    <<= dma_regs.io().reg_start;
        dma.io().reg_stop     <<= dma_regs.io().reg_stop;
        dma.io().reg_src_addr <<= dma_regs.io().reg_src_addr;
        dma.io().reg_dst_addr <<= dma_regs.io().reg_dst_addr;
        dma.io().reg_length   <<= dma_regs.io().reg_length;
        dma_regs.io().status_busy  <<= dma.io().status_busy;
        dma_regs.io().status_done  <<= dma.io().status_done;
        dma_regs.io().status_error <<= dma.io().status_error;
        dma_regs.io().irq          <<= dma.io().irq;
        // 写通道 → core.dma_*（核内共口 mux）
        core.io().dma_aw_addr  <<= dma.io().awaddr;
        core.io().dma_aw_id    <<= dma.io().awid;
        core.io().dma_aw_len   <<= dma.io().awlen;
        core.io().dma_aw_size  <<= dma.io().awsize;
        core.io().dma_aw_burst <<= dma.io().awburst;
        core.io().dma_aw_valid <<= dma.io().awvalid;
        dma.io().awready       <<= core.io().dma_aw_ready;
        core.io().dma_w_data   <<= dma.io().wdata;
        core.io().dma_w_strb   <<= dma.io().wstrb;
        core.io().dma_w_last   <<= dma.io().wlast;
        core.io().dma_w_valid  <<= dma.io().wvalid;
        dma.io().wready        <<= core.io().dma_w_ready;
        dma.io().bid           <<= core.io().dma_b_id;
        dma.io().bresp         <<= core.io().dma_b_resp;
        dma.io().bvalid        <<= core.io().dma_b_valid;
        core.io().dma_b_ready  <<= dma.io().bready;
        // 读通道 → srcslave 直连
        srcslave.io().ar_addr  <<= dma.io().araddr;
        srcslave.io().ar_id    <<= dma.io().arid;
        srcslave.io().ar_len   <<= dma.io().arlen;
        srcslave.io().ar_size  <<= dma.io().arsize;
        srcslave.io().ar_burst <<= dma.io().arburst;
        srcslave.io().ar_valid <<= dma.io().arvalid;
        dma.io().arready       <<= srcslave.io().ar_ready;
        dma.io().rdata         <<= srcslave.io().r_data;
        dma.io().rid           <<= srcslave.io().r_id;
        dma.io().rresp         <<= srcslave.io().r_resp;
        dma.io().rlast         <<= srcslave.io().r_last;
        dma.io().rvalid        <<= srcslave.io().r_valid;
        srcslave.io().r_ready  <<= dma.io().rready;
        // srcslave 写侧本单元不用（DMA 只读源）⇒ 全部输入显式 tie（legacy 纪律）
        srcslave.io().aw_addr  <<= ch_uint<32>(0_d);
        srcslave.io().aw_id    <<= ch_uint<4>(0_d);
        srcslave.io().aw_len   <<= ch_uint<4>(0_d);
        srcslave.io().aw_size  <<= ch_uint<3>(0_d);
        srcslave.io().aw_burst <<= ch_uint<2>(0_d);
        srcslave.io().aw_valid <<= ch_bool(false);
        srcslave.io().w_data   <<= ch_uint<32>(0_d);
        srcslave.io().w_strb   <<= ch_uint<4>(0_d);
        srcslave.io().w_last   <<= ch_bool(false);
        srcslave.io().w_valid  <<= ch_bool(false);
        srcslave.io().bready   <<= ch_bool(true);
        {
            auto src_word_addr = bits<riscv_full::Rv32iFullCoreTop::kTcmAddrWidth - 1, 0>(
                srcslave.io().tcm_addr);
            auto src_rd = src_mem.sread(src_word_addr,
                                        ch_bool(srcslave.io().tcm_valid.impl()));
            srcslave.io().tcm_rdata <<= src_rd;
        }

        // ── I-TCM：装载 mux（prog 优先 · Q1=①′ · I4 契约）+ RMW + sread ──
        ch_bool prog_active(io().prog_we.impl());
        auto prog_in_itcm = (io().prog_addr >= ch_uint<32>(riscv::kItcm.base)) &
                            (io().prog_addr <
                             ch_uint<32>(riscv::kItcm.base + riscv::kItcm.size));
        auto prog_itcm_word = bits<riscv::kTcmAddrWidth + 1, 2>(
            io().prog_addr - ch_uint<32>(riscv::kItcm.base));
        auto itcm_waddr = select(prog_active, prog_itcm_word, itcm_slave.io().tcm_addr);
        auto itcm_wwrite = select(prog_active, prog_in_itcm, itcm_slave.io().tcm_write);
        auto itcm_wdata = select(prog_active, io().prog_data, itcm_slave.io().tcm_wdata);
        auto itcm_wstrbe = select(prog_active, ch_uint<4>(0xF_h), itcm_slave.io().tcm_strbe);
        auto itcm_wvalid = select(prog_active, ch_bool(true), itcm_slave.io().tcm_valid);
        ch_uint<32> itcm_old;
        itcm_old <<= itcm_mem.aread(itcm_waddr);
        auto itcm_lane = axi4::detail::byte_lane_mask<32>(itcm_wstrbe);
        auto itcm_merge =
            axi4::detail::byte_lane_apply<32, 32>(itcm_old, itcm_wdata, itcm_lane);
        itcm_mem.write(itcm_waddr, itcm_merge, itcm_wvalid & itcm_wwrite);
        auto itcm_rd = itcm_mem.sread(itcm_waddr, ch_bool(itcm_wvalid.impl()));
        itcm_slave.io().tcm_rdata <<= itcm_rd;

        // ── D-TCM：纯 AXI（无装载口 · legacy 同型）──
        ch_uint<32> dtcm_old;
        dtcm_old <<= dtcm_mem.aread(dtcm_slave.io().tcm_addr);
        auto dtcm_lane = axi4::detail::byte_lane_mask<32>(dtcm_slave.io().tcm_strbe);
        auto dtcm_merge = axi4::detail::byte_lane_apply<32, 32>(
            dtcm_old, dtcm_slave.io().tcm_wdata, dtcm_lane);
        dtcm_mem.write(dtcm_slave.io().tcm_addr, dtcm_merge,
                       dtcm_slave.io().tcm_valid & dtcm_slave.io().tcm_write);
        auto dtcm_rd =
            dtcm_mem.sread(dtcm_slave.io().tcm_addr, ch_bool(dtcm_slave.io().tcm_valid.impl()));
        dtcm_slave.io().tcm_rdata <<= dtcm_rd;

        // ── DRAM（私有于 L2）+ 装载通道（ADR-086 D4 机制沿用）──
        auto prog_in_dram = (io().prog_addr >= ch_uint<32>(riscv::kDram.base)) &
                            (io().prog_addr <
                             ch_uint<32>(riscv::kDram.base + riscv::kDram.size));
        auto prog_dram_word = bits<13, 2>(io().prog_addr - ch_uint<32>(riscv::kDram.base));
        auto l2_word   = bits<13, 2>(l2.io().mem_addr);
        auto dram_word = select(prog_active, prog_dram_word, l2_word);
        auto dram_wdata = select(prog_active, io().prog_data, l2.io().mem_wdata);
        auto dram_wstrbe = select(prog_active, ch_uint<4>(0xF_h), l2.io().mem_wstrb);
        auto dram_we = select(prog_active, prog_in_dram, l2.io().mem_we);
        ch_uint<32> dram_old;
        dram_old <<= dram_mem.aread(dram_word);
        l2.io().mem_rdata <<= dram_old;
        auto dram_lane = axi4::detail::byte_lane_mask<32>(dram_wstrbe);
        auto dram_merge =
            axi4::detail::byte_lane_apply<32, 32>(dram_old, dram_wdata, dram_lane);
        dram_mem.write(dram_word, dram_merge, dram_we);

        // ── 核自有输入 ──
        core.io().ext_rst <<= io().ext_rst;

        // ── 根自有语义：计数 + 产品线身份（line_id = 3 · legacy==2 不动）──
        trace.io().store_event   <<= core.io().obs_data_write_en;
        trace.io().retire_event  <<= core.io().dbg_wb_write_en;
        io().store_count     <<= trace.io().store_count;
        io().writeback_count <<= trace.io().writeback_count;
        io().line_id <<= ch_uint<32>(kStreamFullSocLineId);
    }
};

}  // namespace stream_full_soc

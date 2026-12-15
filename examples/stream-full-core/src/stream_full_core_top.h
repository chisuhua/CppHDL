#pragma once
// examples/stream-full-core/src/stream_full_core_top.h
//
// **StreamFullCoreTop** —— stream-bus 产品线 **IP 级第二形态**（ADR-090 D1–D4）。
//
// 形态：原样复用的 `Rv32iFullCoreTop`（117 端口 · 零改动）+ 内部 I/D-TCM
// （`TcmAxiSlave<32,32,kTcmAddrWidth>` + inline `ch_mem`）+ 薄 wrapper `StreamFullCoreIc`
// （`EngineMS<2,2,32,4,32,4,StreamFullCoreDesc>` · M={m0=D 腿, m1=I 腿} · S={s0=I-TCM, s1=D-TCM}）。
//
// 根端口面 = **自有 67 / 产物 69**（框架 2）：
//   `ext_rst`(1) + `prog_we/prog_addr/prog_data`(3 · 写内部 I-TCM · `prog_addr` = **字索引**低
//   `kTcmAddrWidth` 位、高位截断回绕 · 优先于 AXI 写 · 装载期 `ext_rst=1`) + `obs_*`(11) +
//   `dbg_*`(17) 直通 + `axil_*`(19 直通根口 · 不进引擎) + `dma_*`(16 直通根口 → 核共口 mux m1)；
//   去掉 `d_*`/`i_*` 根口；不新增 `line_id`/`store_count`/`writeback_count`。
//
// 边界（ADR-090 D2/D3）：
//   · 程序级 MMIO 经核 pre-cache 直送 `axil_*` 根口（不进引擎）；IP 级无 MMIO 从设备 ⇒
//     参考 TB / 集成方 MUST tie `axil_*` 8 输入 0 且程序 MUST NOT 访问 MMIO（否则静默冻结）；
//   · 无 DMA 时 `dma_*` 11 输入 MUST tie 0；
//   · `StreamFullCoreMap` 仅 `{kItcm,kDtcm}` ⇒ 经 m0/m1 到达引擎的表外地址 ⇒ 引擎 ERR ⇒ DECERR；
//   · 复位：`ext_rst` 高有效 → 本层**单次取反** `rst_n = !ext_rst`，同一表达式喂 ic 根级 `rst_n`
//     与两个 TCM 从口的 `rst_n`（同窗）；wrapper 内不再次取反。
//   · 构造参数可选 `itcm_init`/`dtcm_init`（默认空 = 零初值；`dtcm_init` 是 D-TCM 唯一预装载路径）。

#include "axi4/byte_lane.h"
#include "axi4/tcm_axi_slave.h"
#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "rv32i_full_core_top.h"   // CMake 注入 examples/riscv-full/src
#include "stream_full_core_ic.h"
#include "stream_full_core_map.h"

#include <cstdint>
#include <string>
#include <vector>

namespace stream_full_core {

using namespace ch::core;

class StreamFullCoreTop : public ch::Component {
public:
    __io(
        // ---- 复位 / 固件装载（字索引 · 写内部 I-TCM）----
        ch_in<ch_bool>      ext_rst{"ext_rst"};
        ch_in<ch_bool>      prog_we{"prog_we"};
        ch_in<ch_uint<32>>  prog_addr{"prog_addr"};
        ch_in<ch_uint<32>>  prog_data{"prog_data"};

        // ---- 观测输出（与核同名同义直通）----
        ch_out<ch_uint<32>> obs_instr_addr{"obs_instr_addr"};
        ch_out<ch_uint<32>> obs_data_addr{"obs_data_addr"};
        ch_out<ch_uint<32>> obs_data_write_data{"obs_data_write_data"};
        ch_out<ch_bool>     obs_data_write_en{"obs_data_write_en"};
        ch_out<ch_uint<48>> obs_perf_cycles{"obs_perf_cycles"};
        ch_out<ch_uint<48>> obs_perf_instructions{"obs_perf_instructions"};
        ch_out<ch_uint<32>> obs_perf_branch_count{"obs_perf_branch_count"};
        ch_out<ch_uint<32>> obs_perf_branch_mispredict{"obs_perf_branch_mispredict"};
        ch_out<ch_uint<32>> obs_perf_load_use_stalls{"obs_perf_load_use_stalls"};
        ch_out<ch_uint<32>> obs_perf_control_stalls{"obs_perf_control_stalls"};
        ch_out<ch_uint<32>> obs_data_rdata{"obs_data_rdata"};

        // ---- 诊断输出（与核同名同义直通）----
        ch_out<ch_uint<32>> dbg_id_instr{"dbg_id_instr"};
        ch_out<ch_uint<32>> dbg_id_pc{"dbg_id_pc"};
        ch_out<ch_bool>     dbg_id_valid{"dbg_id_valid"};
        ch_out<ch_bool>     dbg_id_is_branch{"dbg_id_is_branch"};
        ch_out<ch_bool>     dbg_id_is_load{"dbg_id_is_load"};
        ch_out<ch_bool>     dbg_id_is_store{"dbg_id_is_store"};
        ch_out<ch_bool>     dbg_branch_taken{"dbg_branch_taken"};
        ch_out<ch_bool>     dbg_wb_write_en{"dbg_wb_write_en"};
        ch_out<ch_uint<32>> dbg_wb_write_data{"dbg_wb_write_data"};
        ch_out<ch_uint<5>>  dbg_wb_rd_addr{"dbg_wb_rd_addr"};
        ch_out<ch_uint<32>> dbg_exmem_alu_result{"dbg_exmem_alu_result"};
        ch_out<ch_uint<32>> dbg_exmem_imm{"dbg_exmem_imm"};
        ch_out<ch_uint<32>> dbg_exmem_rs2_data{"dbg_exmem_rs2_data"};
        ch_out<ch_bool>     dbg_exmem_valid{"dbg_exmem_valid"};
        ch_out<ch_bool>     dbg_mem_valid_out{"dbg_mem_valid_out"};
        ch_out<ch_bool>     dbg_load_use_detected{"dbg_load_use_detected"};
        ch_out<ch_uint<2>>  dbg_illegal_reason{"dbg_illegal_reason"};

        // ---- AXI4-Lite MMIO 主口（19 根 · 直通根口 · 不进引擎）----
        ch_out<ch_uint<32>> axil_awaddr{"axil_awaddr"};
        ch_out<ch_uint<2>>  axil_awprot{"axil_awprot"};
        ch_out<ch_bool>     axil_awvalid{"axil_awvalid"};
        ch_in<ch_bool>      axil_awready{"axil_awready"};

        ch_out<ch_uint<32>> axil_wdata{"axil_wdata"};
        ch_out<ch_uint<4>>  axil_wstrb{"axil_wstrb"};
        ch_out<ch_bool>     axil_wvalid{"axil_wvalid"};
        ch_in<ch_bool>      axil_wready{"axil_wready"};

        ch_in<ch_uint<2>>   axil_bresp{"axil_bresp"};
        ch_in<ch_bool>      axil_bvalid{"axil_bvalid"};
        ch_out<ch_bool>     axil_bready{"axil_bready"};

        ch_out<ch_uint<32>> axil_araddr{"axil_araddr"};
        ch_out<ch_uint<2>>  axil_arprot{"axil_arprot"};
        ch_out<ch_bool>     axil_arvalid{"axil_arvalid"};
        ch_in<ch_bool>      axil_arready{"axil_arready"};

        ch_in<ch_uint<32>>  axil_rdata{"axil_rdata"};
        ch_in<ch_uint<2>>   axil_rresp{"axil_rresp"};
        ch_in<ch_bool>      axil_rvalid{"axil_rvalid"};
        ch_out<ch_bool>     axil_rready{"axil_rready"};

        // ---- DMA 写通道（16 根 · 直通根口 → 核内共口 mux m1）----
        ch_in<ch_uint<32>>  dma_aw_addr{"dma_aw_addr"};
        ch_in<ch_uint<4>>   dma_aw_id{"dma_aw_id"};
        ch_in<ch_uint<4>>   dma_aw_len{"dma_aw_len"};
        ch_in<ch_uint<3>>   dma_aw_size{"dma_aw_size"};
        ch_in<ch_uint<2>>   dma_aw_burst{"dma_aw_burst"};
        ch_in<ch_bool>      dma_aw_valid{"dma_aw_valid"};
        ch_out<ch_bool>     dma_aw_ready{"dma_aw_ready"};

        ch_in<ch_uint<32>>  dma_w_data{"dma_w_data"};
        ch_in<ch_uint<4>>   dma_w_strb{"dma_w_strb"};
        ch_in<ch_bool>      dma_w_last{"dma_w_last"};
        ch_in<ch_bool>      dma_w_valid{"dma_w_valid"};
        ch_out<ch_bool>     dma_w_ready{"dma_w_ready"};

        ch_out<ch_uint<4>>  dma_b_id{"dma_b_id"};
        ch_out<ch_uint<2>>  dma_b_resp{"dma_b_resp"};
        ch_out<ch_bool>     dma_b_valid{"dma_b_valid"};
        ch_in<ch_bool>      dma_b_ready{"dma_b_ready"};
    )

    explicit StreamFullCoreTop(ch::Component *parent = nullptr,
                               const std::string &name = "stream_full_core_top",
                               const std::vector<uint32_t> &itcm_init = {},
                               const std::vector<uint32_t> &dtcm_init = {})
        : ch::Component(parent, name), itcm_init_(itcm_init), dtcm_init_(dtcm_init) {}

    std::vector<uint32_t> itcm_init_, dtcm_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        using Core = riscv_full::Rv32iFullCoreTop;
        constexpr unsigned kAw = Core::kTcmAddrWidth;

        // ── 子件（IP 本体零改动 · D4 薄装配）──
        ch::ch_layer<Core> core{"core", "Rv32iFullCoreTop"};
        ch::ch_layer<StreamFullCoreIc> ic{"ic", "StreamFullCoreIc"};
        using SlaveT = axi4::TcmAxiSlave<32, 32, kAw>;
        ch::ch_layer<SlaveT> itcm_slave{"itcm_slave", "TcmAxiSlave"};
        ch::ch_layer<SlaveT> dtcm_slave{"dtcm_slave", "TcmAxiSlave"};
        // TCM 存储 = 本层内联 ch_mem（子件 TCM 会打坏层次化发射器 · 同 SoC 先例）
        ch_mem<ch_uint<32>, 1u << kAw> itcm_mem(itcm_init_, "itcm_mem");
        ch_mem<ch_uint<32>, 1u << kAw> dtcm_mem(dtcm_init_, "dtcm_mem");

        // ── 复位：单次取反在本层（D4）；ic 根级 rst_n 与两从口同窗（同一表达式）──
        ch_bool rst_n = !io().ext_rst;
        ic.io().rst_n        <<= rst_n;
        itcm_slave.io().rst_n <<= rst_n;
        dtcm_slave.io().rst_n <<= rst_n;

        // ── core.axil_*（MMIO pre-cache 分流）→ 根口直通（不进引擎）──
        core.io().axil_awready <<= io().axil_awready;
        core.io().axil_wready  <<= io().axil_wready;
        core.io().axil_bresp   <<= io().axil_bresp;
        core.io().axil_bvalid  <<= io().axil_bvalid;
        core.io().axil_arready <<= io().axil_arready;
        core.io().axil_rdata   <<= io().axil_rdata;
        core.io().axil_rresp   <<= io().axil_rresp;
        core.io().axil_rvalid  <<= io().axil_rvalid;
        io().axil_awaddr  <<= core.io().axil_awaddr;
        io().axil_awprot  <<= core.io().axil_awprot;
        io().axil_awvalid <<= core.io().axil_awvalid;
        io().axil_wdata   <<= core.io().axil_wdata;
        io().axil_wstrb   <<= core.io().axil_wstrb;
        io().axil_wvalid  <<= core.io().axil_wvalid;
        io().axil_bready  <<= core.io().axil_bready;
        io().axil_araddr  <<= core.io().axil_araddr;
        io().axil_arprot  <<= core.io().axil_arprot;
        io().axil_arvalid <<= core.io().axil_arvalid;
        io().axil_rready  <<= core.io().axil_rready;

        // ── core.dma_* → 根口直通（ADR-084 D1=B 不变；数据面腿不上引擎）──
        core.io().dma_aw_addr  <<= io().dma_aw_addr;
        core.io().dma_aw_id    <<= io().dma_aw_id;
        core.io().dma_aw_len   <<= io().dma_aw_len;
        core.io().dma_aw_size  <<= io().dma_aw_size;
        core.io().dma_aw_burst <<= io().dma_aw_burst;
        core.io().dma_aw_valid <<= io().dma_aw_valid;
        io().dma_aw_ready      <<= core.io().dma_aw_ready;
        core.io().dma_w_data   <<= io().dma_w_data;
        core.io().dma_w_strb   <<= io().dma_w_strb;
        core.io().dma_w_last   <<= io().dma_w_last;
        core.io().dma_w_valid  <<= io().dma_w_valid;
        io().dma_w_ready       <<= core.io().dma_w_ready;
        io().dma_b_id          <<= core.io().dma_b_id;
        io().dma_b_resp        <<= core.io().dma_b_resp;
        io().dma_b_valid       <<= core.io().dma_b_valid;
        core.io().dma_b_ready  <<= io().dma_b_ready;

        // ── core D 侧（22 根 · 无 ID 无 B）→ ic.m0：转接 + 契约 tie（ADR-090 D3）──
        ic.io().m0.awaddr  <<= core.io().d_awaddr;
        ic.io().m0.awid    <<= ch_uint<4>(0_d);          // D-L1 无 ID
        ic.io().m0.awlen   <<= core.io().d_awlen;
        ic.io().m0.awsize  <<= core.io().d_awsize;
        ic.io().m0.awburst <<= core.io().d_awburst;
        ic.io().m0.awvalid <<= core.io().d_awvalid;
        ic.io().m0.wdata   <<= core.io().d_wdata;
        ic.io().m0.wid     <<= ch_uint<4>(0_d);
        ic.io().m0.wstrb   <<= core.io().d_wstrb;
        ic.io().m0.wlast   <<= core.io().d_wlast;
        ic.io().m0.wvalid  <<= core.io().d_wvalid;
        ic.io().m0.bready  <<= ch_bool(true);            // write-through · 无 B 通道
        ic.io().m0.araddr  <<= core.io().d_araddr;
        ic.io().m0.arid    <<= ch_uint<4>(0_d);
        ic.io().m0.arlen   <<= core.io().d_arlen;
        ic.io().m0.arsize  <<= core.io().d_arsize;
        ic.io().m0.arburst <<= core.io().d_arburst;
        ic.io().m0.arvalid <<= core.io().d_arvalid;
        ic.io().m0.rready  <<= core.io().d_rready;
        core.io().d_awready <<= ic.io().m0.awready;
        core.io().d_wready  <<= ic.io().m0.wready;
        core.io().d_arready <<= ic.io().m0.arready;
        core.io().d_rdata   <<= ic.io().m0.rdata;
        core.io().d_rresp   <<= ic.io().m0.rresp;
        core.io().d_rlast   <<= ic.io().m0.rlast;
        core.io().d_rvalid  <<= ic.io().m0.rvalid;
        // m0.bid/bresp/bvalid/rid 无消费者 ⇒ 不接

        // ── core I 侧（29 根 · 共口 mux s 面）→ ic.m1：含 ID/B 全转接 ──
        ic.io().m1.awaddr  <<= core.io().i_awaddr;
        ic.io().m1.awid    <<= core.io().i_awid;
        ic.io().m1.awlen   <<= core.io().i_awlen;
        ic.io().m1.awsize  <<= core.io().i_awsize;
        ic.io().m1.awburst <<= core.io().i_awburst;
        ic.io().m1.awvalid <<= core.io().i_awvalid;
        ic.io().m1.wdata   <<= core.io().i_wdata;
        ic.io().m1.wid     <<= ch_uint<4>(0_d);          // mux s 面无 W 数据 ID
        ic.io().m1.wstrb   <<= core.io().i_wstrb;
        ic.io().m1.wlast   <<= core.io().i_wlast;
        ic.io().m1.wvalid  <<= core.io().i_wvalid;
        ic.io().m1.bready  <<= core.io().i_bready;
        ic.io().m1.araddr  <<= core.io().i_araddr;
        ic.io().m1.arid    <<= core.io().i_arid;
        ic.io().m1.arlen   <<= core.io().i_arlen;
        ic.io().m1.arsize  <<= core.io().i_arsize;
        ic.io().m1.arburst <<= core.io().i_arburst;
        ic.io().m1.arvalid <<= core.io().i_arvalid;
        ic.io().m1.rready  <<= core.io().i_rready;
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

        // ── ic.s0 → itcm_slave（I-TCM）──
        itcm_slave.io().aw_addr  <<= ic.io().itcm.awaddr;
        itcm_slave.io().aw_id    <<= ic.io().itcm.awid;
        itcm_slave.io().aw_len   <<= ic.io().itcm.awlen;
        itcm_slave.io().aw_size  <<= ic.io().itcm.awsize;
        itcm_slave.io().aw_burst <<= ic.io().itcm.awburst;
        itcm_slave.io().aw_valid <<= ic.io().itcm.awvalid;
        ic.io().itcm.awready <<= itcm_slave.io().aw_ready;
        itcm_slave.io().w_data   <<= ic.io().itcm.wdata;
        itcm_slave.io().w_strb   <<= ic.io().itcm.wstrb;
        itcm_slave.io().w_last   <<= ic.io().itcm.wlast;
        itcm_slave.io().w_valid  <<= ic.io().itcm.wvalid;
        ic.io().itcm.wready  <<= itcm_slave.io().w_ready;
        ic.io().itcm.bid     <<= itcm_slave.io().bid;
        ic.io().itcm.bresp   <<= itcm_slave.io().bresp;
        ic.io().itcm.bvalid  <<= itcm_slave.io().bvalid;
        itcm_slave.io().bready   <<= ic.io().itcm.bready;
        itcm_slave.io().ar_addr  <<= ic.io().itcm.araddr;
        itcm_slave.io().ar_id    <<= ic.io().itcm.arid;
        itcm_slave.io().ar_len   <<= ic.io().itcm.arlen;
        itcm_slave.io().ar_size  <<= ic.io().itcm.arsize;
        itcm_slave.io().ar_burst <<= ic.io().itcm.arburst;
        itcm_slave.io().ar_valid <<= ic.io().itcm.arvalid;
        ic.io().itcm.arready <<= itcm_slave.io().ar_ready;
        ic.io().itcm.rdata   <<= itcm_slave.io().r_data;
        ic.io().itcm.rid     <<= itcm_slave.io().r_id;
        ic.io().itcm.rresp   <<= itcm_slave.io().r_resp;
        ic.io().itcm.rlast   <<= itcm_slave.io().r_last;
        ic.io().itcm.rvalid  <<= itcm_slave.io().r_valid;
        itcm_slave.io().r_ready  <<= ic.io().itcm.rready;

        // ── ic.s1 → dtcm_slave（D-TCM）──
        dtcm_slave.io().aw_addr  <<= ic.io().dtcm.awaddr;
        dtcm_slave.io().aw_id    <<= ic.io().dtcm.awid;
        dtcm_slave.io().aw_len   <<= ic.io().dtcm.awlen;
        dtcm_slave.io().aw_size  <<= ic.io().dtcm.awsize;
        dtcm_slave.io().aw_burst <<= ic.io().dtcm.awburst;
        dtcm_slave.io().aw_valid <<= ic.io().dtcm.awvalid;
        ic.io().dtcm.awready <<= dtcm_slave.io().aw_ready;
        dtcm_slave.io().w_data   <<= ic.io().dtcm.wdata;
        dtcm_slave.io().w_strb   <<= ic.io().dtcm.wstrb;
        dtcm_slave.io().w_last   <<= ic.io().dtcm.wlast;
        dtcm_slave.io().w_valid  <<= ic.io().dtcm.wvalid;
        ic.io().dtcm.wready  <<= dtcm_slave.io().w_ready;
        ic.io().dtcm.bid     <<= dtcm_slave.io().bid;
        ic.io().dtcm.bresp   <<= dtcm_slave.io().bresp;
        ic.io().dtcm.bvalid  <<= dtcm_slave.io().bvalid;
        dtcm_slave.io().bready   <<= ic.io().dtcm.bready;
        dtcm_slave.io().ar_addr  <<= ic.io().dtcm.araddr;
        dtcm_slave.io().ar_id    <<= ic.io().dtcm.arid;
        dtcm_slave.io().ar_len   <<= ic.io().dtcm.arlen;
        dtcm_slave.io().ar_size  <<= ic.io().dtcm.arsize;
        dtcm_slave.io().ar_burst <<= ic.io().dtcm.arburst;
        dtcm_slave.io().ar_valid <<= ic.io().dtcm.arvalid;
        ic.io().dtcm.arready <<= dtcm_slave.io().ar_ready;
        ic.io().dtcm.rdata   <<= dtcm_slave.io().r_data;
        ic.io().dtcm.rid     <<= dtcm_slave.io().r_id;
        ic.io().dtcm.rresp   <<= dtcm_slave.io().r_resp;
        ic.io().dtcm.rlast   <<= dtcm_slave.io().r_last;
        ic.io().dtcm.rvalid  <<= dtcm_slave.io().r_valid;
        dtcm_slave.io().r_ready  <<= ic.io().dtcm.rready;

        // ── I-TCM：`prog_*` 装载 mux（字索引 · 优先于 AXI 写 · byte RMW/sread）──
        ch_bool prog_active(io().prog_we.impl());
        auto itcm_waddr = select(prog_active, bits<kAw - 1, 0>(io().prog_addr),
                                 itcm_slave.io().tcm_addr);
        auto itcm_wwrite = select(prog_active, ch_bool(true), itcm_slave.io().tcm_write);
        auto itcm_wdata = select(prog_active, io().prog_data, itcm_slave.io().tcm_wdata);
        auto itcm_wstrbe = select(prog_active, ch_uint<4>(0xF_h), itcm_slave.io().tcm_strbe);
        auto itcm_wvalid = select(prog_active, ch_bool(true), itcm_slave.io().tcm_valid);
        ch_uint<32> itcm_old;
        itcm_old <<= itcm_mem.aread(itcm_waddr);
        auto itcm_lane = axi4::detail::byte_lane_mask<32>(itcm_wstrbe);
        auto itcm_merge =
            axi4::detail::byte_lane_apply<32, 32>(itcm_old, itcm_wdata, itcm_lane);
        itcm_mem.write(itcm_waddr, itcm_merge, itcm_wvalid & itcm_wwrite);
        // ⚠️ 读口用从口自己的地址/使能（与写口独立端口）：prog_we 活跃期间若同时发生
        //    从口读，读数据仍来自从口地址（不被装载口改写）⇒ 装载优先只作用于**写**。
        auto itcm_rd = itcm_mem.sread(itcm_slave.io().tcm_addr,
                                      ch_bool(itcm_slave.io().tcm_valid.impl()));
        itcm_slave.io().tcm_rdata <<= itcm_rd;

        // ── D-TCM：纯 AXI（`dtcm_init` 是唯一预装载路径）──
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

        // ── 核的复位 ──
        core.io().ext_rst <<= io().ext_rst;

        // ── 观测 / 诊断直通根口 ──
        io().obs_instr_addr <<= core.io().obs_instr_addr;
        io().obs_data_addr <<= core.io().obs_data_addr;
        io().obs_data_write_data <<= core.io().obs_data_write_data;
        io().obs_data_write_en <<= core.io().obs_data_write_en;
        io().obs_perf_cycles <<= core.io().obs_perf_cycles;
        io().obs_perf_instructions <<= core.io().obs_perf_instructions;
        io().obs_perf_branch_count <<= core.io().obs_perf_branch_count;
        io().obs_perf_branch_mispredict <<= core.io().obs_perf_branch_mispredict;
        io().obs_perf_load_use_stalls <<= core.io().obs_perf_load_use_stalls;
        io().obs_perf_control_stalls <<= core.io().obs_perf_control_stalls;
        io().obs_data_rdata <<= core.io().obs_data_rdata;
        io().dbg_id_instr <<= core.io().dbg_id_instr;
        io().dbg_id_pc <<= core.io().dbg_id_pc;
        io().dbg_id_valid <<= core.io().dbg_id_valid;
        io().dbg_id_is_branch <<= core.io().dbg_id_is_branch;
        io().dbg_id_is_load <<= core.io().dbg_id_is_load;
        io().dbg_id_is_store <<= core.io().dbg_id_is_store;
        io().dbg_branch_taken <<= core.io().dbg_branch_taken;
        io().dbg_wb_write_en <<= core.io().dbg_wb_write_en;
        io().dbg_wb_write_data <<= core.io().dbg_wb_write_data;
        io().dbg_wb_rd_addr <<= core.io().dbg_wb_rd_addr;
        io().dbg_exmem_alu_result <<= core.io().dbg_exmem_alu_result;
        io().dbg_exmem_imm <<= core.io().dbg_exmem_imm;
        io().dbg_exmem_rs2_data <<= core.io().dbg_exmem_rs2_data;
        io().dbg_exmem_valid <<= core.io().dbg_exmem_valid;
        io().dbg_mem_valid_out <<= core.io().dbg_mem_valid_out;
        io().dbg_load_use_detected <<= core.io().dbg_load_use_detected;
        io().dbg_illegal_reason <<= core.io().dbg_illegal_reason;
    }
};

}  // namespace stream_full_core

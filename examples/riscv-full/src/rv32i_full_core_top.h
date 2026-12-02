// examples/riscv-full/src/rv32i_full_core_top.h
//
// RV32I **full 线**核 IP 顶层（pipeline fork + I-L1 + 共口 mux + **对外内存总线面**）。
//
// ⚠️ **TCM 已移出核**（C-B5a a1 批 · change `rv32i-full-interconnect-2026-12` · 用户裁决
//    2026-12-02「**完整核纯化**」）⇒ ⇒ 核 = **流水线 + I-L1 + 共口 mux + D-L1 + MMIO 主口**
//    ⇒ ⇒ **零 TCM**（I-TCM / D-TCM 归 **SoC 级**，成为 SoC 的从口件）。
//
// ⚠️ **与 mini 线核顶层的关系**（ADR-078 D14 / ADR-079 D1）：
//   · **流水线** = `riscv::Rv32iFullPipeline`（fork · 取指组件 = `FullIfStage` · 真反压）
//     ⇒ ⇒ 共享件 `stages/if_stage.h` / `rv32i_pipeline.h` **一字不改**。
//   · **I 侧** = `ICacheSync` → `TcmAxiPortMux`(m0) → **核端口 `i_*`（30 根）**
//     ⇒ ⇒ 取指走 **AXI4-full 读通道**（mini 线是「TCM 直连」）⇒ ⇒ SoC 级互连把
//     `i_*` 路由到 SoC 级 I-TCM 从口。
//   · **共口** = ADR-084 D1 = **B**（2:1 单事务串行 mux）：m0 = 取指（只读）· m1 = DMA。
//   · **D 侧** = `DCacheSync` → **核端口 `d_*`（22 根）** ⇒ ⇒ SoC 级互连把 `d_*`
//     路由到 SoC 级 D-TCM 从口。
//
// ⚠️ **D 侧无 ID、无 B 通道**（`DCacheSync` 的 AXI4 面本来就没有）⇒ ⇒ D-L1 是
//    **write-through**（不等写响应）⇒ ⇒ SoC 侧 MUST 把互连 m0 面的 `bready` **tie 1**
//    （否则从口的写响应永不被消费 ⇒ 写通道挂死）。
//
// ⚠️ **固件装载（`prog_*`）已移出核**：TCM 归 SoC 级 ⇒ ⇒ 装载口在 **SoC 根**
//    （**根端口面仍 9** · ADR-077 D3）⇒ ⇒ 核**不再**有 `prog_we` / `prog_addr` /
//    `prog_data` 三根端口 ⇒ ⇒ **固件 MUST 在 `ext_rst` 释放前装载完**（与 mini 同约束）。
//
// ⚠️ **地址单位**：`ICacheSync` 的 AR 地址是**字节地址**（I-L1 发的是 16 B line 基址
//   `addr & ~0xF`，4 beat × 4 B）⇒ ⇒ **本层不做**任何地址换算（换算在 SoC 级的
//   `TcmAxiSlave` 内部：字节地址 → TCM 字地址）。

#pragma once

#include "ch.hpp"
#include "component.h"
#include "cpu/pipeline/rv32i_full_pipeline.h"
#include "cpu/pipeline/rv32i_tcm.h"
#include "cpu/cache/d_cache_sync.h"
#include "cpu/cache/i_cache_sync.h"
#include "axi4/tcm_axi_slave.h"
#include "axi4/tcm_axi_port_mux.h"
#include "cpu/riscv/rv32i_mem_map.h"     // MMIO 段边界（分流判据派生自库层表）
#include "axi4/axil_mmio_master.h"       // 核侧 AXI4-Lite 主设备（C4 批 · 两线共用）

#include <cstdint>
#include <vector>

namespace riscv_full {

using namespace ch::core;
using namespace riscv;

/// **full 线**核 IP 顶层（IP 级 · ADR-077 D1 的「核复合体」层）
class Rv32iFullCoreTop : public ch::Component {
public:
    /// TCM 规模（**字**地址宽度 · 与 mini 线同值 ⇒ 16 KB）
    static constexpr unsigned kTcmAddrWidth = riscv::kTcmAddrWidth;

    __io(
        // ---- 时钟 / 复位（**高有效** · 与 mini 同极性）----
        ch_in<ch_bool>     ext_rst{"ext_rst"};

        // ---- 观测输出（与 mini 线**同名同义** ⇒ 两条线可直接对比）----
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

        // ---- 诊断输出（与 mini 线同名同义）----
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
        ch_out<ch_uint<32>> obs_data_rdata{"obs_data_rdata"};
        ch_out<ch_bool>     dbg_exmem_valid{"dbg_exmem_valid"};
        ch_out<ch_bool>     dbg_mem_valid_out{"dbg_mem_valid_out"};
        ch_out<ch_bool>     dbg_load_use_detected{"dbg_load_use_detected"};
        ch_out<ch_uint<2>>  dbg_illegal_reason{"dbg_illegal_reason"};

        // ==================================================================
        // **AXI4-Lite 主口**（19 根 · C4 批 · change `rv32i-full-dma-boot-2026-12`）
        // ==================================================================
        //
        // **G-9 裁决在 full 线的落地**：外设住 SoC 层 ⇒ 核只引一条 AXI4-Lite 主口作为
        // **MMIO 通道** ⇒ 核端口面 34 → **53**。端口集合与 SoC 侧 `AxiLiteCrossbar`
        // 的 m0 面**同型**（接线无适配层）。
        //
        // ⚠️ **核级 TB MUST 把这 8 根输入显式 tie 0**（核级程序 MUST NOT 做 MMIO 访问）。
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

        // ==================================================================
        // **DMA 写通道**（16 根 · C5 批 · change `rv32i-full-dma-boot-2026-12`）
        // ==================================================================
        //
        // 面向**共口 mux 的 m1 面**：DMA 把镜像写进 **I-TCM**（ADR-084 Q0「写目标 I-TCM」）
        // ⇒ ⇒ 写通道 MUST 跨过核边界（DMA 是 **SoC 级**外设，I-TCM 是**核内**存储）
        // ⇒ ⇒ 本组 16 根 = mux `m1` 的 AW(7) + W(5) + B(4)
        //   （mux 的 m1 **没有** AR/R 面 ⇒ DMA 的读源不指向 I-TCM ⇒ 那 13 根仍核内 tie-off）
        //
        // ⚠️ 这是 **full 线**的端口面：mini 线**无** DMA ⇒ mini 零回归不受影响。
        ch_in<ch_uint<32>> dma_aw_addr{"dma_aw_addr"};
        ch_in<ch_uint<4>>  dma_aw_id{"dma_aw_id"};
        ch_in<ch_uint<4>>  dma_aw_len{"dma_aw_len"};
        ch_in<ch_uint<3>>  dma_aw_size{"dma_aw_size"};
        ch_in<ch_uint<2>>  dma_aw_burst{"dma_aw_burst"};
        ch_in<ch_bool>     dma_aw_valid{"dma_aw_valid"};
        ch_out<ch_bool>    dma_aw_ready{"dma_aw_ready"};

        ch_in<ch_uint<32>> dma_w_data{"dma_w_data"};
        ch_in<ch_uint<4>>  dma_w_strb{"dma_w_strb"};
        ch_in<ch_bool>     dma_w_last{"dma_w_last"};
        ch_in<ch_bool>     dma_w_valid{"dma_w_valid"};
        ch_out<ch_bool>    dma_w_ready{"dma_w_ready"};

        ch_out<ch_uint<4>> dma_b_id{"dma_b_id"};
        ch_out<ch_uint<2>> dma_b_resp{"dma_b_resp"};
        ch_out<ch_bool>    dma_b_valid{"dma_b_valid"};
        ch_in<ch_bool>     dma_b_ready{"dma_b_ready"};

        // ==================================================================
        // **D 侧 AXI4-full 主口**（22 根 · C-B5a a1 批 · change
        // `rv32i-full-interconnect-2026-12`）
        // ==================================================================
        //
        // D-L1（`DCacheSync`）的 AXI4 面**引出成核端口** ⇒ ⇒ 核**不再持有 D-TCM**
        // （TCM 归 SoC 级 · 用户裁决 2026-12-02「完整核纯化」）⇒ ⇒ SoC 级互连
        // 把这条通道路由到 SoC 级的 D-TCM 从口。
        //
        // ⚠️ **无 ID**（D-L1 本来就没有 ID 字段）· ⚠️ **无 B 通道**
        //    （D-L1 是 **write-through** ⇒ 不等写响应）⇒ ⇒ SoC 侧 MUST 把互连的
        //    `bready` tie 1（否则从口的写响应永不被消费 ⇒ 写通道挂死）。
        ch_out<ch_uint<32>> d_araddr{"d_araddr"};
        ch_out<ch_uint<4>>  d_arlen{"d_arlen"};
        ch_out<ch_uint<3>>  d_arsize{"d_arsize"};
        ch_out<ch_uint<2>>  d_arburst{"d_arburst"};
        ch_out<ch_bool>     d_arvalid{"d_arvalid"};
        ch_in<ch_bool>      d_arready{"d_arready"};

        ch_out<ch_uint<32>> d_awaddr{"d_awaddr"};
        ch_out<ch_uint<4>>  d_awlen{"d_awlen"};
        ch_out<ch_uint<3>>  d_awsize{"d_awsize"};
        ch_out<ch_uint<2>>  d_awburst{"d_awburst"};
        ch_out<ch_bool>     d_awvalid{"d_awvalid"};
        ch_in<ch_bool>      d_awready{"d_awready"};

        ch_out<ch_uint<32>> d_wdata{"d_wdata"};
        ch_out<ch_uint<4>>  d_wstrb{"d_wstrb"};
        ch_out<ch_bool>     d_wlast{"d_wlast"};
        ch_out<ch_bool>     d_wvalid{"d_wvalid"};
        ch_in<ch_bool>      d_wready{"d_wready"};

        ch_in<ch_uint<32>>  d_rdata{"d_rdata"};
        ch_in<ch_uint<2>>   d_rresp{"d_rresp"};
        ch_in<ch_bool>      d_rlast{"d_rlast"};
        ch_in<ch_bool>      d_rvalid{"d_rvalid"};
        ch_out<ch_bool>     d_rready{"d_rready"};

        // ==================================================================
        // **I 侧 AXI4-full 主口**（29 根 · C-B5a a1 批）
        // ==================================================================
        //
        // = **共口 mux 的 s 面**（取指与 DMA 写**共用**这一路 · 由 mux 单事务串行化
        //   ⇒ ADR-084 D1 = B）⇒ ⇒ **含 4 位 ID**（mux 的 m1 = DMA 侧带 ID）。
        //
        // ⚠️ I-TCM 也归 SoC 级 ⇒ ⇒ 这 29 根由 SoC 级互连路由到 SoC 级 I-TCM 从口。
        ch_out<ch_uint<32>> i_awaddr{"i_awaddr"};
        ch_out<ch_uint<4>>  i_awid{"i_awid"};
        ch_out<ch_uint<4>>  i_awlen{"i_awlen"};
        ch_out<ch_uint<3>>  i_awsize{"i_awsize"};
        ch_out<ch_uint<2>>  i_awburst{"i_awburst"};
        ch_out<ch_bool>     i_awvalid{"i_awvalid"};
        ch_in<ch_bool>      i_awready{"i_awready"};

        ch_out<ch_uint<32>> i_wdata{"i_wdata"};
        ch_out<ch_uint<4>>  i_wstrb{"i_wstrb"};
        ch_out<ch_bool>     i_wlast{"i_wlast"};
        ch_out<ch_bool>     i_wvalid{"i_wvalid"};
        ch_in<ch_bool>      i_wready{"i_wready"};

        ch_in<ch_uint<4>>   i_bid{"i_bid"};
        ch_in<ch_uint<2>>   i_bresp{"i_bresp"};
        ch_in<ch_bool>      i_bvalid{"i_bvalid"};
        ch_out<ch_bool>     i_bready{"i_bready"};

        ch_out<ch_uint<32>> i_araddr{"i_araddr"};
        ch_out<ch_uint<4>>  i_arid{"i_arid"};
        ch_out<ch_uint<4>>  i_arlen{"i_arlen"};
        ch_out<ch_uint<3>>  i_arsize{"i_arsize"};
        ch_out<ch_uint<2>>  i_arburst{"i_arburst"};
        ch_out<ch_bool>     i_arvalid{"i_arvalid"};
        ch_in<ch_bool>      i_arready{"i_arready"};

        ch_in<ch_uint<32>>  i_rdata{"i_rdata"};
        ch_in<ch_uint<4>>   i_rid{"i_rid"};
        ch_in<ch_uint<2>>   i_rresp{"i_rresp"};
        ch_in<ch_bool>      i_rlast{"i_rlast"};
        ch_in<ch_bool>      i_rvalid{"i_rvalid"};
        ch_out<ch_bool>     i_rready{"i_rready"};
    )

    /// ⚠️ **TCM 已移出核**（C-B5a a1 批 · 用户裁决 2026-12-02「完整核纯化」）⇒ ⇒
    ///    核**不再**持有 `itcm_init` / `dtcm_init`（初值随 TCM 一起归 SoC 级）
    Rv32iFullCoreTop(ch::Component* parent = nullptr,
                      const std::string& name = "rv32i_full_core_top")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // =====================================================================
        // 实例化
        // =====================================================================
        ch::ch_module<Rv32iFullPipeline> pipeline{"pipeline"};
        // I-L1（**ε 形态**：`ready` = 本拍请求已被接受 · `data` = `ready` + 1）
        ch::ch_module<chlib::ICacheSync> icache{"icache"};
        // 共口 mux（ADR-084 D1 = B）
        ch::ch_module<axi4::TcmAxiPortMux<32, 32, 4>> mux{"imux"};
        // D 侧：D-L1（**AXI4 面引出成核端口** ⇒ TCM 归 SoC 级 · C-B5a a1 批）
        ch::ch_module<chlib::DCacheSync> dcache{"dcache"};
        // MMIO 通道的**核内一端**（请求面 ← 流水线 MEM 级 · AXI 主口 → 顶层）
        ch::ch_module<AxilMmioMaster> mmio_master{"mmio_master"};

        // =====================================================================
        // I 侧：流水线 → I-L1 → mux(m0) → mux(s) → TcmAxiSlave → I-TCM
        // =====================================================================
        // ---- 流水线 ↔ I-L1 ----
        icache.io().addr <<= pipeline.io().instr_addr;
        // ⚠️ **`req` 的口径**（三处论证 ⇒ MUST NOT 改成「按流水线停顿门控」）：
        //   ① **复位期 MUST 为 0**：装载期若发 AR ⇒ I-L1 会把「装载前的 I-TCM 内容」
        //      缓存下来 ⇒ ⇒ 固件**永远看不见**（陈旧 line）⇒ ⇒ 用 `!ext_rst` 屏蔽。
        //   ② **MUST NOT 用「流水线停顿」门控**：停顿（如 hazard / 访存等待）时
        //      当前 line 仍可能 miss ⇒ ⇒ 此时若 `req = 0` ⇒ **不发 AR** ⇒
        //      ⇒ 流水线等的那条指令**永远不来** ⇒ ⇒ **死锁**。
        //   ③ 「按呈现地址取指」即可：流水线停顿时地址**冻结** ⇒ ⇒ 同一 line ⇒
        //      ⇒ `fill_active` 期间**不会**重复发 AR ⇒ ⇒ 无「停顿期 AR 风暴」。
        icache.io().req <<= !io().ext_rst;
        pipeline.io().instr_data  <<= icache.io().data;
        pipeline.io().instr_ready <<= icache.io().ready;

        // ---- I-L1 → mux 的 m0（**只读**侧）----
        mux.io().m0_ar_addr  <<= icache.io().ar_addr;
        mux.io().m0_ar_id    <<= ch_uint<4>(0_d);   // I-L1 无 ID（只读 · 单 master）
        mux.io().m0_ar_len   <<= icache.io().ar_len;
        mux.io().m0_ar_size  <<= icache.io().ar_size;
        mux.io().m0_ar_burst <<= icache.io().ar_burst;
        mux.io().m0_ar_valid <<= icache.io().ar_valid;
        icache.io().ar_ready <<= mux.io().m0_ar_ready;
        icache.io().r_data  <<= mux.io().m0_r_data;
        icache.io().r_resp  <<= mux.io().m0_r_resp;
        icache.io().r_last  <<= mux.io().m0_r_last;
        icache.io().r_valid <<= mux.io().m0_r_valid;
        mux.io().m0_r_ready <<= icache.io().r_ready;
        // ⚠️ `m0_r_id` 无消费者（I-L1 无 ID 字段）⇒ **不接**（保持 mux 内部驱动）

        // ---- mux 的 m1（DMA 侧）= **DMA 写通道**（C5 批 · ADR-084 Q0）----
        // ⚠️ m1 的 **AR/R 面仍 tie-off**：DMA 的**读源**不是 I-TCM（ADR-084 Q0「源在
        //    I-TCM 之外」）⇒ ⇒ mux 的 m1 只有 AW/W/B 三个通道被真实使用。
        mux.io().m1_aw_addr  <<= io().dma_aw_addr;
        mux.io().m1_aw_id    <<= io().dma_aw_id;
        mux.io().m1_aw_len   <<= io().dma_aw_len;
        mux.io().m1_aw_size  <<= io().dma_aw_size;
        mux.io().m1_aw_burst <<= io().dma_aw_burst;
        mux.io().m1_aw_valid <<= io().dma_aw_valid;
        io().dma_aw_ready    <<= mux.io().m1_aw_ready;
        mux.io().m1_w_data   <<= io().dma_w_data;
        mux.io().m1_w_strb   <<= io().dma_w_strb;
        mux.io().m1_w_last   <<= io().dma_w_last;
        mux.io().m1_w_valid  <<= io().dma_w_valid;
        io().dma_w_ready     <<= mux.io().m1_w_ready;
        io().dma_b_id        <<= mux.io().m1_b_id;
        io().dma_b_resp      <<= mux.io().m1_b_resp;
        io().dma_b_valid     <<= mux.io().m1_b_valid;
        mux.io().m1_b_ready  <<= io().dma_b_ready;
        mux.io().m1_ar_addr  <<= ch_uint<32>(0_d);
        mux.io().m1_ar_id    <<= ch_uint<4>(0_d);
        mux.io().m1_ar_len   <<= ch_uint<4>(0_d);
        mux.io().m1_ar_size  <<= ch_uint<3>(0_d);
        mux.io().m1_ar_burst <<= ch_uint<2>(0_d);
        mux.io().m1_ar_valid <<= ch_bool(false);
        mux.io().m1_r_ready  <<= ch_bool(false);

        // ---- mux 的共享侧 → **核端口 `i_*`**（29 根 · C-B5a a1 批）----
        // ⚠️ I-TCM 已归 SoC 级 ⇒ ⇒ 这条路在 SoC 级互连的 m1 → s0 上落地。
        io().i_awaddr  <<= mux.io().s_aw_addr;
        io().i_awid    <<= mux.io().s_aw_id;
        io().i_awlen   <<= mux.io().s_aw_len;
        io().i_awsize  <<= mux.io().s_aw_size;
        io().i_awburst <<= mux.io().s_aw_burst;
        io().i_awvalid <<= mux.io().s_aw_valid;
        mux.io().s_aw_ready <<= io().i_awready;

        io().i_wdata  <<= mux.io().s_w_data;
        io().i_wstrb  <<= mux.io().s_w_strb;
        io().i_wlast  <<= mux.io().s_w_last;
        io().i_wvalid <<= mux.io().s_w_valid;
        mux.io().s_w_ready <<= io().i_wready;

        mux.io().s_b_id    <<= io().i_bid;
        mux.io().s_b_resp  <<= io().i_bresp;
        mux.io().s_b_valid <<= io().i_bvalid;
        io().i_bready <<= mux.io().s_b_ready;

        io().i_araddr  <<= mux.io().s_ar_addr;
        io().i_arid    <<= mux.io().s_ar_id;
        io().i_arlen   <<= mux.io().s_ar_len;
        io().i_arsize  <<= mux.io().s_ar_size;
        io().i_arburst <<= mux.io().s_ar_burst;
        io().i_arvalid <<= mux.io().s_ar_valid;
        mux.io().s_ar_ready <<= io().i_arready;

        mux.io().s_r_data  <<= io().i_rdata;
        mux.io().s_r_id    <<= io().i_rid;
        mux.io().s_r_resp  <<= io().i_rresp;
        mux.io().s_r_last  <<= io().i_rlast;
        mux.io().s_r_valid <<= io().i_rvalid;
        io().i_rready <<= mux.io().s_r_ready;

        // ---- 复位（**低有效** · 与 mux 同窗口）----
        // ⚠️ ADR-084 §2.2：mux 与被共享的从口 MUST **同窗口**复位
        //    ⇒ ⇒ 两者都由 `!ext_rst` 驱动（同一表达式 ⇒ 不可能错位）
        //    （从口已移出核 ⇒ 它在 SoC 级由 SoC 用**同一** `!ext_rst` 驱动）
        mux.io().rst_n <<= !io().ext_rst;

        // D 侧：流水线 → D-L1 → AXI4 full → **核端口 `d_*`**（TCM 归 SoC 级 · C-B5a a1 批）
        // =====================================================================
        // ---- **pre-cache MMIO 分流**（C4 批 · 与 mini 的 G-9 同契约）----
        // 判据方向 = 「**∈ MMIO 段 ⇒ 旁路**」（**不是**「∈ D-TCM ⇒ 走 cache」）：
        // 字节地址 0（程序里的 `sw x3, 0(x0)`）不在 D-TCM 窗口内 ⇒ 取反形式会把它
        // 推进 MMIO 旁路 ⇒ 核级 TB 无 MMIO 从设备 ⇒ **永久挂死**。
        static constexpr std::uint32_t kMmioLo = static_cast<std::uint32_t>(riscv::kMmioBase);
        static constexpr std::uint32_t kMmioHi =
            static_cast<std::uint32_t>(riscv::kMmioBase + riscv::kMmioBytes);
        auto addr_in_mmio = (pipeline.io().data_addr >= ch_uint<32>(kMmioLo)) &
                            (pipeline.io().data_addr < ch_uint<32>(kMmioHi));

        dcache.io().addr  <<= pipeline.io().data_addr;
        dcache.io().wdata <<= pipeline.io().data_write_data;
        // ⚠️ **MMIO 请求 MUST NOT 进 D-L1**：否则 store-to-MMIO 会在 D-TCM 的 AXI 从口上
        //    发起一次**别名地址**的写（`aw_addr = addr & ~3`，而 `TcmAxiSlave` 只看低
        //    `kTcmAddrWidth` 位）⇒ **静默污染 D-TCM**。
        dcache.io().req   <<= pipeline.io().data_req & !addr_in_mmio;
        dcache.io().we    <<= pipeline.io().data_write_en;
        dcache.io().strbe <<= pipeline.io().data_strbe;
        // ⚠️ `data_ready` = 两条路径 mux 后的**同一个**表达式节点（空闲拍视为就绪）
        auto data_ready_calc = (!pipeline.io().data_req) |
            select(addr_in_mmio, mmio_master.io().ready, dcache.io().ready);
        pipeline.io().data_ready <<= data_ready_calc;

        // ---- 读数据 mux（⚠️ 选择线 MUST 与**消费拍**对齐 · mini 2026-11-24 critic BLOCKER 的结论）----
        // `data_read_data` 在 M2 级**组合**消费，而消费那一拍的 `data_addr` 已是**后继**
        // 指令的地址 ⇒ 用当拍 `addr_in_mmio` 会两向选到陈旧值（静默错值）。
        // ⇒ 选择线 MUST 是**与 M2 元数据同门控锁存**的寄存器（门控 = `!data_ready`）。
        ch_reg<ch_bool> rd_path_mmio(ch_bool(false));
        auto mem_stall_now = !data_ready_calc;
        rd_path_mmio->next = select(mem_stall_now, rd_path_mmio, addr_in_mmio);
        pipeline.io().data_read_data <<=
            select(rd_path_mmio, mmio_master.io().prdata, dcache.io().rdata);

        // ---- 核侧 MMIO 主设备接线（请求面 ← 流水线 MEM 级 · 只在 MMIO 段取请求）----
        mmio_master.io().preq   <<= pipeline.io().data_req & addr_in_mmio;
        mmio_master.io().pwe    <<= pipeline.io().data_write_en;
        mmio_master.io().paddr  <<= pipeline.io().data_addr;
        mmio_master.io().pwdata <<= pipeline.io().data_write_data;
        mmio_master.io().pstrbe <<= pipeline.io().data_strbe;
        mmio_master.io().rst    <<= io().ext_rst;

        // ---- AXI4-Lite 主口 → 核顶层端口（19 根 · 直连，无适配层）----
        io().axil_awaddr  <<= mmio_master.io().awaddr;
        io().axil_awprot  <<= mmio_master.io().awprot;
        io().axil_awvalid <<= mmio_master.io().awvalid;
        mmio_master.io().awready <<= io().axil_awready;
        io().axil_wdata   <<= mmio_master.io().wdata;
        io().axil_wstrb   <<= mmio_master.io().wstrb;
        io().axil_wvalid  <<= mmio_master.io().wvalid;
        mmio_master.io().wready <<= io().axil_wready;
        mmio_master.io().bresp  <<= io().axil_bresp;
        mmio_master.io().bvalid <<= io().axil_bvalid;
        io().axil_bready  <<= mmio_master.io().bready;
        io().axil_araddr  <<= mmio_master.io().araddr;
        io().axil_arprot  <<= mmio_master.io().arprot;
        io().axil_arvalid <<= mmio_master.io().arvalid;
        mmio_master.io().arready <<= io().axil_arready;
        mmio_master.io().rdata  <<= io().axil_rdata;
        mmio_master.io().rresp  <<= io().axil_rresp;
        mmio_master.io().rvalid <<= io().axil_rvalid;
        io().axil_rready  <<= mmio_master.io().rready;

        // ---- D-L1 的 AXI4 面 → **核端口 `d_*`**（22 根 · C-B5a a1 批）----
        // ⚠️ D-TCM 已归 SoC 级 ⇒ ⇒ 这条路在 SoC 级互连的 m0 → s1 上落地。
        // ⚠️ **无 ID**（D-L1 无 ID 字段）· ⚠️ **无 B 通道**（D-L1 是 write-through
        //    ⇒ 不等写响应）⇒ ⇒ SoC 侧 MUST 把互连的 `bready` tie 1。
        io().d_araddr  <<= dcache.io().ar_addr;
        io().d_arlen   <<= dcache.io().ar_len;
        io().d_arsize  <<= dcache.io().ar_size;
        io().d_arburst <<= dcache.io().ar_burst;
        io().d_arvalid <<= dcache.io().ar_valid;
        dcache.io().ar_ready <<= io().d_arready;

        dcache.io().r_data  <<= io().d_rdata;
        dcache.io().r_resp  <<= io().d_rresp;
        dcache.io().r_last  <<= io().d_rlast;
        dcache.io().r_valid <<= io().d_rvalid;
        io().d_rready <<= dcache.io().r_ready;

        io().d_awaddr  <<= dcache.io().aw_addr;
        io().d_awlen   <<= dcache.io().aw_len;
        io().d_awsize  <<= dcache.io().aw_size;
        io().d_awburst <<= dcache.io().aw_burst;
        io().d_awvalid <<= dcache.io().aw_valid;
        dcache.io().aw_ready <<= io().d_awready;

        io().d_wdata  <<= dcache.io().w_data;
        io().d_wstrb  <<= dcache.io().w_strb;
        io().d_wlast  <<= dcache.io().w_last;
        io().d_wvalid <<= dcache.io().w_valid;
        dcache.io().w_ready <<= io().d_wready;

        // ⚠️ **B 通道在核边界上被丢弃**（`d_*` 里没有 b_*）：D-L1 是 **write-through**
        //    ⇒ 它**从不读** `b_resp` / `b_valid`（`d_cache_sync.h` 内零读取点）
        //    ⇒ ⇒ 但从口侧必须有确值（否则是**未驱动输入** ⇒ 分层发射器直接拒收
        //    ⇒ ADR-072 D1-f）⇒ ⇒ 显式 tie 0 / false。
        //    ⚠️ SoC 侧对应地把互连的 `m0_bready` tie 1（否则从口的写响应永不被消费）。
        dcache.io().b_resp  <<= ch_uint<2>(0_d);
        dcache.io().b_valid <<= ch_bool(false);


        // =====================================================================
        // 复位 / 观测 / 诊断
        // =====================================================================
        pipeline.io().rst <<= io().ext_rst;

        io().obs_instr_addr <<= pipeline.io().instr_addr;
        io().obs_data_addr <<= pipeline.io().data_addr;
        io().obs_data_write_data <<= pipeline.io().data_write_data;
        // ⚠️ store 提交事件 = 「写地址握手那一拍」（与 mini 同口径 ⇒ 事件次数 = store 条数）
        io().obs_data_write_en <<= pipeline.io().data_write_en & data_ready_calc;
        io().obs_perf_cycles <<= pipeline.io().perf_cycles;
        io().obs_perf_instructions <<= pipeline.io().perf_instructions;
        io().obs_perf_branch_count <<= pipeline.io().perf_branch_count;
        io().obs_perf_branch_mispredict <<= pipeline.io().perf_branch_mispredict;
        io().obs_perf_load_use_stalls <<= pipeline.io().perf_load_use_stalls;
        io().obs_perf_control_stalls <<= pipeline.io().perf_control_stalls;

        io().dbg_id_instr <<= pipeline.io().dbg_id_instr;
        io().dbg_id_pc <<= pipeline.io().dbg_id_pc;
        io().dbg_id_valid <<= pipeline.io().dbg_id_valid;
        io().dbg_id_is_branch <<= pipeline.io().dbg_id_is_branch;
        io().dbg_id_is_load <<= pipeline.io().dbg_id_is_load;
        io().dbg_id_is_store <<= pipeline.io().dbg_id_is_store;
        io().dbg_branch_taken <<= pipeline.io().dbg_branch_taken;
        io().dbg_wb_write_en <<= pipeline.io().dbg_wb_write_en;
        io().dbg_wb_write_data <<= pipeline.io().dbg_wb_write_data;
        io().dbg_wb_rd_addr <<= pipeline.io().dbg_wb_rd_addr;
        io().dbg_exmem_alu_result <<= pipeline.io().dbg_exmem_alu_result;
        io().dbg_exmem_imm <<= pipeline.io().dbg_exmem_imm;
        io().dbg_exmem_rs2_data <<= pipeline.io().dbg_exmem_rs2_data;
        // ⚠️ **取源随 D-TCM 移出而改道**（C-B5a a1 批）：D-L1 的**寄存**读回数据
        //    （`DCacheSync` 在完成拍捕获 ⇒ 与旧语义「D-TCM 的读出值」同义）
        io().obs_data_rdata <<= dcache.io().rdata;
        io().dbg_exmem_valid <<= pipeline.io().dbg_exmem_valid;
        io().dbg_mem_valid_out <<= pipeline.io().dbg_mem_valid_out;
        io().dbg_load_use_detected <<= pipeline.io().dbg_load_use_detected;
        io().dbg_illegal_reason <<= pipeline.io().dbg_illegal_reason;
    }
};

}  // namespace riscv_full

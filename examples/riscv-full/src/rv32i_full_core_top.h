// examples/riscv-full/src/rv32i_full_core_top.h
//
// RV32I **full 线**核 IP 顶层（pipeline fork + I-L1 + 共口 mux + I/D-TCM）。
//
// ⚠️ **与 mini 线核顶层的关系**（ADR-078 D14 / ADR-079 D1）：
//   · **流水线** = `riscv::Rv32iFullPipeline`（fork · 取指组件 = `FullIfStage` · 真反压）
//     ⇒ ⇒ 共享件 `stages/if_stage.h` / `rv32i_pipeline.h` **一字不改**。
//   · **I 侧** = `ICacheSync` → `TcmAxiPortMux`(m0) → `TcmAxiSlave`(I) → I-TCM
//     ⇒ ⇒ 取指走 **AXI4-full 读通道**（mini 线是「TCM 直连」）。
//   · **共口** = ADR-084 D1 = **B**（2:1 单事务串行 mux）：m0 = 取指（只读）·
//     m1 = DMA（**本批核内 tie-off** ⇒ 真实接入 = C-B4）。
//   · **D 侧** = `DCacheSync` → `TcmAxiSlave`(D) → D-TCM（与 mini 同型）。
//
// ⚠️ **I-TCM 用 `DataTCM` 而不是 `InstrTCM`**（**full 线专有选择**）：
//   · `InstrTCM` 只有「读 + 固件装载写」两个口，**没有 AXI 写口**
//     ⇒ ⇒ ADR-078 D11 / ADR-084 Q0（「DMA 写目标 = I-TCM」）**无落点**。
//   · `DataTCM` 有 AXI 侧写口（addr / write / wdata / strbe / valid）⇒ ⇒ C-B4 的
//     DMA boot 有落点；本批 DMA 侧 tie-off ⇒ 该写口暂时无人用（**不是死代码**：
//     它是 `TcmAxiSlave` 的标准 TCM 接口，两侧共用）。
//   ⇒ ⇒ **与 mini 线的差异是「有意的」**：mini 的 I-TCM = `InstrTCM`（只读 + 装载）。
//
// ⚠️ **固件装载与 AXI 写共用 I-TCM 的写口**（`DataTCM` 的 addr 口读写共用）：
//   · 装载（`prog_*`）**优先**；AXI 写（未来 = DMA boot）在装载期被**背压**
//     （`tcm_ready` 拉低 ⇒ slave 侧不推进）。
//   · 装载期（`ext_rst = 1`）I 侧 AXI 路径**完全静止**（mux 在复位 · I-L1 的
//     `req` 被复位屏蔽）⇒ ⇒ 装载与取指**不会**争用 I-TCM。
//     ⇒ ⇒ **固件 MUST 在 `ext_rst` 释放前装载完**（与 mini 同约束）。
//
// ⚠️ **MMIO 通道本批不存在**（与 mini 的差异 · **如实登记**）：
//   mini 线的 D 侧有「地址 ∈ MMIO 段 ⇒ 旁路到 AXI4-Lite 主口」的分支，
//   而 full 线**还没有外设**（ADR-078 D8：S4c-2 = DMA boot · S4c-3 = full 互连 +
//   L2/DRAM）⇒ ⇒ 本批 D 侧**全部访问走 D-L1 → D-TCM**（无 MMIO 窗口 ⇒ 无误路由）。
//   ⇒ ⇒ 接入外设的批次 MUST 补 MMIO 旁路 + 核级 AXI4-Lite 主口（**不得**沿用
//   mini 的 `examples/riscv-mini/src/axil_mmio_master.h` —— 那是 mini 线的 example-only 头）。
//
// ⚠️ **地址单位**：`ICacheSync` / `TcmAxiSlave` 的 AR 地址是**字节地址**
//   （I-L1 发的是 16 B line 基址 `addr & ~0xF`，4 beat × 4 B）；
//   `TcmAxiSlave` 内部把字节地址换算成 **TCM 字地址**（`addr >> 2`）⇒ ⇒ 本层
//   **不做**任何地址换算（与 mini 的 I 侧直连 TCM 不同）。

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

        // ---- 固件装载（写 I-TCM · **字地址**）----
        // ⚠️ MUST 在 `ext_rst` 释放前装载完（见文件头「固件装载与 AXI 写共用」）
        ch_in<ch_bool>     prog_we{"prog_we"};
        ch_in<ch_uint<32>> prog_addr{"prog_addr"};
        ch_in<ch_uint<32>> prog_data{"prog_data"};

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
    )

    Rv32iFullCoreTop(ch::Component* parent = nullptr,
                      const std::string& name = "rv32i_full_core_top",
                      const std::vector<uint32_t>& itcm_init = {},
                      const std::vector<uint32_t>& dtcm_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init),
          dtcm_init_(dtcm_init) {}

    /// 初值字镜像（**空 = 无初值** ⇒ 与 mini 同语义）
    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;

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
        // I 侧从口 + I-TCM（**`DataTCM`**：带 AXI 写口 ⇒ C-B4 的 DMA boot 有落点）
        ch::ch_module<axi4::TcmAxiSlave<32, 32, kTcmAddrWidth>> islave{"islave"};
        ch::ch_module<DataTCM<kTcmAddrWidth, 32>, const std::vector<uint32_t> &>
            itcm{"itcm", itcm_init_};
        // D 侧：D-L1 + 从口 + D-TCM（与 mini 同型）
        ch::ch_module<chlib::DCacheSync> dcache{"dcache"};
        // MMIO 通道的**核内一端**（请求面 ← 流水线 MEM 级 · AXI 主口 → 顶层）
        ch::ch_module<AxilMmioMaster> mmio_master{"mmio_master"};
        ch::ch_module<axi4::TcmAxiSlave<32, 32, kTcmAddrWidth>> dslave{"dslave"};
        ch::ch_module<DataTCM<kTcmAddrWidth, 32>, const std::vector<uint32_t> &>
            dtcm{"dtcm", dtcm_init_};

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

        // ---- mux 的共享侧 → I 侧从口 ----
        islave.io().ar_addr  <<= mux.io().s_ar_addr;
        islave.io().ar_id    <<= mux.io().s_ar_id;
        islave.io().ar_len   <<= mux.io().s_ar_len;
        islave.io().ar_size  <<= mux.io().s_ar_size;
        islave.io().ar_burst <<= mux.io().s_ar_burst;
        islave.io().ar_valid <<= mux.io().s_ar_valid;
        mux.io().s_ar_ready  <<= islave.io().ar_ready;

        mux.io().s_r_id    <<= islave.io().r_id;
        mux.io().s_r_data  <<= islave.io().r_data;
        mux.io().s_r_resp  <<= islave.io().r_resp;
        mux.io().s_r_last  <<= islave.io().r_last;
        mux.io().s_r_valid <<= islave.io().r_valid;
        islave.io().r_ready <<= mux.io().s_r_ready;

        // 写通道（共享侧）：本批 DMA tie-off ⇒ 恒无请求 ⇒ 从口侧同样无请求
        islave.io().aw_addr  <<= mux.io().s_aw_addr;
        islave.io().aw_id    <<= mux.io().s_aw_id;
        islave.io().aw_len   <<= mux.io().s_aw_len;
        islave.io().aw_size  <<= mux.io().s_aw_size;
        islave.io().aw_burst <<= mux.io().s_aw_burst;
        islave.io().aw_valid <<= mux.io().s_aw_valid;
        mux.io().s_aw_ready  <<= islave.io().aw_ready;

        islave.io().w_data  <<= mux.io().s_w_data;
        islave.io().w_strb  <<= mux.io().s_w_strb;
        islave.io().w_last  <<= mux.io().s_w_last;
        islave.io().w_valid <<= mux.io().s_w_valid;
        mux.io().s_w_ready  <<= islave.io().w_ready;

        mux.io().s_b_id    <<= islave.io().bid;
        mux.io().s_b_resp  <<= islave.io().bresp;
        mux.io().s_b_valid <<= islave.io().bvalid;
        islave.io().bready  <<= mux.io().s_b_ready;

        // ---- 复位（**低有效** · 与 mux / 从口同窗口）----
        // ⚠️ ADR-084 §2.2：mux 与被共享的 slave MUST **同窗口**复位
        //    ⇒ ⇒ 两者都由 `!ext_rst` 驱动（同一表达式 ⇒ 不可能错位）
        mux.io().rst_n    <<= !io().ext_rst;
        islave.io().rst_n <<= !io().ext_rst;

        // ---- 从口 → I-TCM（**字地址**由从口内部换算）----
        // ⚠️ 固件装载**优先**（`prog_*`）；AXI 写（未来 = DMA boot）在装载期被背压
        ch_bool prog_active(io().prog_we.impl());
        itcm.io().addr  <<= select(prog_active,
                                   bits<kTcmAddrWidth - 1, 0>(io().prog_addr),
                                   islave.io().tcm_addr);
        itcm.io().write <<= select(prog_active, ch_bool(true), islave.io().tcm_write);
        itcm.io().wdata <<= select(prog_active, io().prog_data, islave.io().tcm_wdata);
        itcm.io().strbe <<= select(prog_active, ch_uint<4>(0xF_h), islave.io().tcm_strbe);
        itcm.io().valid <<= select(prog_active, ch_bool(true), islave.io().tcm_valid);
        // ⚠️ 装载期把从口的 TCM 侧**背压**（`tcm_ready` = 0）⇒ ⇒ 从口不推进
        islave.io().tcm_ready <<= select(prog_active, ch_bool(false), itcm.io().ready);
        islave.io().tcm_rdata <<= itcm.io().rdata;

        // =====================================================================
        // D 侧：流水线 → D-L1 → AXI4 full → TcmAxiSlave → D-TCM（与 mini 同型）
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

        dslave.io().rst_n    <<= !io().ext_rst;
        dslave.io().ar_addr  <<= dcache.io().ar_addr;
        dslave.io().ar_id    <<= ch_uint<4>(0_d);
        dslave.io().ar_len   <<= dcache.io().ar_len;
        dslave.io().ar_size  <<= dcache.io().ar_size;
        dslave.io().ar_burst <<= dcache.io().ar_burst;
        dslave.io().ar_valid <<= dcache.io().ar_valid;
        dcache.io().ar_ready <<= dslave.io().ar_ready;

        dcache.io().r_data  <<= dslave.io().r_data;
        dcache.io().r_resp  <<= dslave.io().r_resp;
        dcache.io().r_last  <<= dslave.io().r_last;
        dcache.io().r_valid <<= dslave.io().r_valid;
        dslave.io().r_ready <<= dcache.io().r_ready;

        dslave.io().aw_addr  <<= dcache.io().aw_addr;
        dslave.io().aw_id    <<= ch_uint<4>(0_d);
        dslave.io().aw_len   <<= dcache.io().aw_len;
        dslave.io().aw_size  <<= dcache.io().aw_size;
        dslave.io().aw_burst <<= dcache.io().aw_burst;
        dslave.io().aw_valid <<= dcache.io().aw_valid;
        dcache.io().aw_ready <<= dslave.io().aw_ready;

        dslave.io().w_data  <<= dcache.io().w_data;
        dslave.io().w_strb  <<= dcache.io().w_strb;
        dslave.io().w_last  <<= dcache.io().w_last;
        dslave.io().w_valid <<= dcache.io().w_valid;
        dcache.io().w_ready <<= dslave.io().w_ready;

        dcache.io().b_resp  <<= dslave.io().bresp;
        dcache.io().b_valid <<= dslave.io().bvalid;
        dslave.io().bready  <<= dcache.io().b_ready;

        dtcm.io().addr  <<= dslave.io().tcm_addr;
        dtcm.io().write <<= dslave.io().tcm_write;
        dtcm.io().wdata <<= dslave.io().tcm_wdata;
        dtcm.io().strbe <<= dslave.io().tcm_strbe;
        dtcm.io().valid <<= dslave.io().tcm_valid;
        dslave.io().tcm_ready <<= dtcm.io().ready;
        dslave.io().tcm_rdata <<= dtcm.io().rdata;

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
        io().obs_data_rdata <<= dtcm.io().rdata;
        io().dbg_exmem_valid <<= pipeline.io().dbg_exmem_valid;
        io().dbg_mem_valid_out <<= pipeline.io().dbg_mem_valid_out;
        io().dbg_load_use_detected <<= pipeline.io().dbg_load_use_detected;
        io().dbg_illegal_reason <<= pipeline.io().dbg_illegal_reason;
    }
};

}  // namespace riscv_full

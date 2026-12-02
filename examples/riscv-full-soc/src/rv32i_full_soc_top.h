// examples/riscv-full-soc/src/rv32i_full_soc_top.h
//
// **full 产品线的 SoC 级顶层**（ADR-077 D1 两级顶层 · ADR-078 · change
// `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// 两级顶层分工（ADR-077 D1）：
//   · **IP 级**（核复合体）= `examples/riscv-full/src/rv32i_full_core_top.h`
//     （`Rv32iFullPipeline` + I-L1 + 共口 mux + I/D-TCM）
//   · **SoC 级**（本文件）= 把核复合体与观测 IP 装配成 SoC 根
//
// ⚠️ **本文件 MUST NOT 复制任何微架构实现**（ADR-077 D1）⇒ 只做实例化 + 连线。
//
// ⚠️ **根端口面**（ADR-072 D1 / ADR-077 V1）= 框架 2（`default_clock` / `default_reset`）
//   + **根自有 7** = **9**：
//   `ext_rst` · `prog_we` / `prog_addr` / `prog_data`（固件装载后门 · ADR-077 D3）·
//   `store_count` / `writeback_count`（**根自有语义**的两个计数）· `line_id`（产品线身份）
//
// ⚠️ **空壳期已结束**（S4c-0 的 `line_ready` 已删）：`line_ready` 的语义是「空壳就绪」，
//   本批接入真核后它会是**假话** ⇒ ⇒ 删除（而不是保留一根恒 1 的死端口）。
//   ⚠️ 核的诊断面（`dbg_*` / `obs_*`，28 根）**不是**顶层端口 ⇒ ⇒ SoC 级观测只能靠
//   **根自有**的语义（两个计数）—— 与 mini 线同一纪律。
//
// ⚠️ **跨线复用 `SocTraceCounter`**（`examples/riscv-soc/src/soc_trace_counter.h`）：
//   它是**通用 SoC 观测基建**（不是微架构）⇒ ⇒ 用**相对路径**显式复用（**不加**
//   `-I examples/riscv-soc/src` ⇒ 不建立跨线 include 路径耦合）。
//   若将来出现**第二处**复用 ⇒ MUST 上移到 `include/chlib/`（不在本批）。

#pragma once

#include "ch.hpp"
#include "component.h"

#include <cstdint>
#include <string>
#include <vector>

// 核复合体住在 `examples/riscv-full/src/`（ADR-078 D14 的 fork 落点）
// ⇒ ⇒ CMake 侧以 target_include_directories 注入该目录（本文件不带 examples/ 前缀）。
#include "rv32i_full_core_top.h"
// 通用 SoC 观测基建（见文件头「跨线复用」）
#include "../../riscv-soc/src/soc_trace_counter.h"
#include "axi4/axi_lite_crossbar.h"      // 2×7 Lite 互联（C-B4 C5 批 · ADR-078 D10）
#include "axi4/peripherals/axi_dma.h"     // AXI4 full master（D11 · 数据面）
#include "axi4/peripherals/axi_dma_lite_regs.h"  // DMA 的 AXI4-Lite 寄存器面（D6）
#include "axi4/tcm_axi_slave.h"            // 源内存的 AXI4 从口

namespace riscv_full_soc {

using namespace ch::core;

/// **full-soc 的 Lite 窗口表**（C-B4 C5 批 · ADR-078 **D10**）
///
/// 8 个窗口 = **库层地址表的 8 个 MMIO 段**（单一真相 ⇒ 不手写基址）⇒ 本批只有
/// **`kDma` 段**指向 **s6**（= `AxiDmaLiteRegs` 的寄存器面）；其余 7 段指向 `kErr`
/// （**互连自应答 DECERR**）—— 本批 SoC 里**只有 DMA 一个外设**。
struct FullSocCrossbarMap {
    static constexpr axi4::AxiLiteMapWindow windows[8] = {
        {riscv::kClint.base, riscv::kClint.size, axi4::kErr},
        {riscv::kUart.base, riscv::kUart.size, axi4::kErr},
        {riscv::kGpio.base, riscv::kGpio.size, axi4::kErr},
        {riscv::kSpi.base, riscv::kSpi.size, axi4::kErr},
        {riscv::kI2c.base, riscv::kI2c.size, axi4::kErr},
        {riscv::kPwm.base, riscv::kPwm.size, axi4::kErr},
        {riscv::kDma.base, riscv::kDma.size, 6u},
        {riscv::kTimer.base, riscv::kTimer.size, axi4::kErr},
    };
};

// 逐段钉死「窗口 == 库层表」（**编译期** ⇒ 换基址即编译失败）
static_assert(FullSocCrossbarMap::windows[6].base == riscv::kDma.base &&
                  FullSocCrossbarMap::windows[6].size == riscv::kDma.size,
              "窗口 6 MUST 等于库层表 kDma");
static_assert(FullSocCrossbarMap::windows[6].target == 6u,
              "DMA 段 MUST 指向 s6（= DMA 寄存器面）");
// 寄存器面的「段内偏移」掩码 MUST 与库层段的**大小**一致（否则段内偏移比较会错位）
static_assert(axi4::AxiDmaLiteRegs::kWindowBytes == riscv::kDma.size,
              "AxiDmaLiteRegs 的窗口大小 MUST 等于库层表 kDma.size");

/// **产品线序号**（本线的稳定标识 · 根端口 `line_id` 的值）
///
/// ⚠️ `riscv-mini` 线 = 1 · `riscv-full` 线 = 2 ⇒ ⇒ 序号是**产品线身份**的一部分 ⇒ ⇒
/// 未来新增产品线时 MUST 取**未用过的**序号（不得复用）。
inline constexpr uint32_t kFullLineId = 2u;

/// **顶层端口数** = 框架 2（`default_clock` / `default_reset`）+ 根自有 **7** = **9**
///
/// ⚠️ 框架 2 **不在** `__io` 里（由框架提供）⇒ ⇒ 根端口面 = 框架 2 + 本类的 `__io`。
inline constexpr std::size_t kFullSocTopPorts = 9;

/// 根的**实例名**（≠ 产物 module 名 `top` —— 后者由发射入口配置决定）。
inline constexpr const char *kFullSocRootName = "top";

/// **full 产品线的 SoC 级顶层**（两级顶层的 SoC 层 · ADR-077 D1 形态）
class Rv32iFullSocTop : public ch::Component {
public:
    __io(
        /// 核自有复位（**高有效** · 与核顶层同极性）
        ch_in<ch_bool>      ext_rst{"ext_rst"};
        /// 固件装载后门（**字地址** · ADR-077 D3：长期保留）
        ch_in<ch_bool>      prog_we{"prog_we"};
        ch_in<ch_uint<32>>  prog_addr{"prog_addr"};
        ch_in<ch_uint<32>>  prog_data{"prog_data"};
        /// 根自有语义：store 提交事件计数（16 bit 饱和）
        ch_out<ch_uint<16>> store_count{"store_count"};
        /// 根自有语义：写回（退休且写寄存器）计数（16 bit 饱和）
        ch_out<ch_uint<16>> writeback_count{"writeback_count"};
        /// 产品线标识（常量 · 见 `kFullLineId`）
        ch_out<ch_uint<32>> line_id{"line_id"};
    )

    /// ⚠️ **固件初值透传**（路线 A · 与 mini 同型）：走构造参数 ⇒ 核复合体的
    ///    `ch_mem::init_data` ⇒ **零端口变更**；空（默认）⇒ 与无初值**逐字节等价**。
    /// ⚠️ `src_init` = **DMA 的读源镜像**（C-B4 C5 批）
    ///    ⇒ ⇒ 装进 SoC 内的「源内存」（`TcmAxiSlave` + `DataTCM`）⇒ ⇒ DMA 从那里读、
    ///    写进 I-TCM ⇒ ⇒ **根端口面不变**（9）。
    explicit Rv32iFullSocTop(ch::Component *parent = nullptr,
                             const std::string &name = kFullSocRootName,
                             const std::vector<uint32_t> &itcm_init = {},
                             const std::vector<uint32_t> &dtcm_init = {},
                             const std::vector<uint32_t> &src_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init),
          dtcm_init_(dtcm_init),
          src_init_(src_init) {}

    /// 初值字镜像（**空 = 无初值** ⇒ 零行为变化）
    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;
    /// **DMA 读源的初值镜像**（C-B4 C5 批）
    std::vector<uint32_t> src_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 两个成层 IP（实例处给模块类型名 ⇒ 层次化产物里可辨识）──
        // ⚠️ **初值透传**：`ch_layer<T, Args…>` 的 `Args…` MUST **显式**给出
        //    （类模板参数不对构造函数实参做推导）⇒ ⇒ 只写 `ch_layer<T>` = 零参。
        ch::ch_layer<riscv_full::Rv32iFullCoreTop, const std::vector<uint32_t> &,
                     const std::vector<uint32_t> &>
            core{"core", "Rv32iFullCoreTop", itcm_init_, dtcm_init_};
        ch::ch_layer<riscv_soc::SocTraceCounter> trace{"trace", "SocTraceCounter"};
        // ── C-B4 C5 批：DMA boot 的三件套 + 源内存 ──
        //   · `lite`   = 2×7 Lite 互联（**s6** = DMA 寄存器面）
        //   · `dma_regs`= DMA 的 AXI4-Lite 寄存器窗口（D6）
        //   · `dma`    = AXI4 **full** master（数据面写 I-TCM · D11）
        //   · `srcslave` + `srcmem` = **DMA 的读源**（源在 I-TCM 之外 · ADR-084 Q0）
        ch::ch_layer<axi4::AxiLiteCrossbar<FullSocCrossbarMap>>
            lite{"lite", "AxiLiteCrossbar"};
        ch::ch_layer<axi4::AxiDmaLiteRegs> dma_regs{"dma_regs", "AxiDmaLiteRegs"};
        ch::ch_layer<axi4::AxiDma<32, 32, 4, 16>> dma{"dma", "AxiDma"};
        ch::ch_layer<axi4::TcmAxiSlave<32, 32, riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>>
            srcslave{"srcslave", "TcmAxiSlave"};
        // ⚠️ **源记忆体放在 SoC 自己的 describe 里**（`ch_mem`，**不是**子组件）：
        //   `DataTCM` 作为 SoC 的**直接子件**会打坏层次化发射器 —— ① `ch_module` 子件的
        //   端口**不可**由父层驱动（6 条 `<<=` 报「receiver must be a port of the
        //   current module」）② 改成 `ch_layer` 后又是 `DataTCM` 内部局部 `<<=` 的归属问题
        //   ⇒ ⇒ 故用 SoC 内联的 `ch_mem`（**局部对象** ⇒ 端口是 SoC 模块的内部信号）
        //   + 一个 `ch_layer<TcmAxiSlave>` 从口来服务它（**从口的端口可由父层驱动**
        //   —— mini 线的 6 个外设同型）。
        ch_mem<ch_uint<32>, 1u << riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>
            src_mem(src_init_, "src_mem");

        // ── 复位（低有效）：`ext_rst` 高有效 ⇒ 取反 ──
        lite.io().rst_n      <<= !io().ext_rst;
        dma_regs.io().rst_n  <<= !io().ext_rst;
        dma.io().rst_n       <<= !io().ext_rst;
        srcslave.io().rst_n  <<= !io().ext_rst;

        // ── 核的 AXI4-Lite 主口 → 互联的 m0 面（**19 根直连 · 无适配层**）──
        lite.io().m0_awaddr  <<= core.io().axil_awaddr;
        lite.io().m0_awprot  <<= core.io().axil_awprot;
        lite.io().m0_awvalid <<= core.io().axil_awvalid;
        core.io().axil_awready <<= lite.io().m0_awready;
        lite.io().m0_wdata   <<= core.io().axil_wdata;
        lite.io().m0_wstrb   <<= core.io().axil_wstrb;
        lite.io().m0_wvalid  <<= core.io().axil_wvalid;
        core.io().axil_wready <<= lite.io().m0_wready;
        core.io().axil_bresp  <<= lite.io().m0_bresp;
        core.io().axil_bvalid <<= lite.io().m0_bvalid;
        lite.io().m0_bready  <<= core.io().axil_bready;
        lite.io().m0_araddr  <<= core.io().axil_araddr;
        lite.io().m0_arprot  <<= core.io().axil_arprot;
        lite.io().m0_arvalid <<= core.io().axil_arvalid;
        core.io().axil_arready <<= lite.io().m0_arready;
        core.io().axil_rdata  <<= lite.io().m0_rdata;
        core.io().axil_rresp  <<= lite.io().m0_rresp;
        core.io().axil_rvalid <<= lite.io().m0_rvalid;
        lite.io().m0_rready  <<= core.io().axil_rready;

        // ── **零未驱动**：m1 面（本批无第二个 master）显式 tie 0 ──
        lite.io().m1_awaddr  <<= ch_uint<32>(0_d);
        lite.io().m1_awprot  <<= ch_uint<2>(0_d);
        lite.io().m1_awvalid <<= ch_bool(false);
        lite.io().m1_wdata   <<= ch_uint<32>(0_d);
        lite.io().m1_wstrb   <<= ch_uint<4>(0_d);
        lite.io().m1_wvalid  <<= ch_bool(false);
        lite.io().m1_bready  <<= ch_bool(false);
        lite.io().m1_araddr  <<= ch_uint<32>(0_d);
        lite.io().m1_arprot  <<= ch_uint<2>(0_d);
        lite.io().m1_arvalid <<= ch_bool(false);
        lite.io().m1_rready  <<= ch_bool(false);

        // ── s0..s5 面（**本批无外设**）显式 tie 0（8 根输入；11 根输出无消费者 ⇒ 不接）──
        //   ⚠️ **s6 面**才是 DMA 寄存器面（下面接 `dma_regs`）⇒ ⇒ 这 6 个面永远无事务。
        lite.io().s0_awready <<= ch_bool(false); lite.io().s0_wready <<= ch_bool(false);
        lite.io().s0_bresp   <<= ch_uint<2>(0_d); lite.io().s0_bvalid  <<= ch_bool(false);
        lite.io().s0_arready <<= ch_bool(false); lite.io().s0_rdata   <<= ch_uint<32>(0_d);
        lite.io().s0_rresp   <<= ch_uint<2>(0_d); lite.io().s0_rvalid  <<= ch_bool(false);
        lite.io().s1_awready <<= ch_bool(false); lite.io().s1_wready <<= ch_bool(false);
        lite.io().s1_bresp   <<= ch_uint<2>(0_d); lite.io().s1_bvalid  <<= ch_bool(false);
        lite.io().s1_arready <<= ch_bool(false); lite.io().s1_rdata   <<= ch_uint<32>(0_d);
        lite.io().s1_rresp   <<= ch_uint<2>(0_d); lite.io().s1_rvalid  <<= ch_bool(false);
        lite.io().s2_awready <<= ch_bool(false); lite.io().s2_wready <<= ch_bool(false);
        lite.io().s2_bresp   <<= ch_uint<2>(0_d); lite.io().s2_bvalid  <<= ch_bool(false);
        lite.io().s2_arready <<= ch_bool(false); lite.io().s2_rdata   <<= ch_uint<32>(0_d);
        lite.io().s2_rresp   <<= ch_uint<2>(0_d); lite.io().s2_rvalid  <<= ch_bool(false);
        lite.io().s3_awready <<= ch_bool(false); lite.io().s3_wready <<= ch_bool(false);
        lite.io().s3_bresp   <<= ch_uint<2>(0_d); lite.io().s3_bvalid  <<= ch_bool(false);
        lite.io().s3_arready <<= ch_bool(false); lite.io().s3_rdata   <<= ch_uint<32>(0_d);
        lite.io().s3_rresp   <<= ch_uint<2>(0_d); lite.io().s3_rvalid  <<= ch_bool(false);
        lite.io().s4_awready <<= ch_bool(false); lite.io().s4_wready <<= ch_bool(false);
        lite.io().s4_bresp   <<= ch_uint<2>(0_d); lite.io().s4_bvalid  <<= ch_bool(false);
        lite.io().s4_arready <<= ch_bool(false); lite.io().s4_rdata   <<= ch_uint<32>(0_d);
        lite.io().s4_rresp   <<= ch_uint<2>(0_d); lite.io().s4_rvalid  <<= ch_bool(false);
        lite.io().s5_awready <<= ch_bool(false); lite.io().s5_wready <<= ch_bool(false);
        lite.io().s5_bresp   <<= ch_uint<2>(0_d); lite.io().s5_bvalid  <<= ch_bool(false);
        lite.io().s5_arready <<= ch_bool(false); lite.io().s5_rdata   <<= ch_uint<32>(0_d);
        lite.io().s5_rresp   <<= ch_uint<2>(0_d); lite.io().s5_rvalid  <<= ch_bool(false);

        // ── s6 面 ↔ `AxiDmaLiteRegs`（**19 根直连**）──
        dma_regs.io().awaddr  <<= lite.io().s6_awaddr;
        dma_regs.io().awprot  <<= lite.io().s6_awprot;
        dma_regs.io().awvalid <<= lite.io().s6_awvalid;
        lite.io().s6_awready <<= dma_regs.io().awready;
        dma_regs.io().wdata   <<= lite.io().s6_wdata;
        dma_regs.io().wstrb   <<= lite.io().s6_wstrb;
        dma_regs.io().wvalid  <<= lite.io().s6_wvalid;
        lite.io().s6_wready  <<= dma_regs.io().wready;
        lite.io().s6_bresp   <<= dma_regs.io().bresp;
        lite.io().s6_bvalid  <<= dma_regs.io().bvalid;
        dma_regs.io().bready  <<= lite.io().s6_bready;
        dma_regs.io().araddr  <<= lite.io().s6_araddr;
        dma_regs.io().arprot  <<= lite.io().s6_arprot;
        dma_regs.io().arvalid <<= lite.io().s6_arvalid;
        lite.io().s6_arready <<= dma_regs.io().arready;
        lite.io().s6_rdata   <<= dma_regs.io().rdata;
        lite.io().s6_rresp   <<= dma_regs.io().rresp;
        lite.io().s6_rvalid  <<= dma_regs.io().rvalid;
        dma_regs.io().rready  <<= lite.io().s6_rready;

        // ── `AxiDmaLiteRegs` ↔ `AxiDma` 的控制面（**9 根**）──
        dma.io().reg_start    <<= dma_regs.io().reg_start;
        dma.io().reg_stop     <<= dma_regs.io().reg_stop;
        dma.io().reg_src_addr <<= dma_regs.io().reg_src_addr;
        dma.io().reg_dst_addr <<= dma_regs.io().reg_dst_addr;
        dma.io().reg_length   <<= dma_regs.io().reg_length;
        dma_regs.io().status_busy  <<= dma.io().status_busy;
        dma_regs.io().status_done  <<= dma.io().status_done;
        dma_regs.io().status_error <<= dma.io().status_error;
        dma_regs.io().irq          <<= dma.io().irq;

        // ── `AxiDma` 的**写通道** → 核的 DMA 口（→ 共口 mux 的 m1 → I-TCM）──
        core.io().dma_aw_addr  <<= dma.io().awaddr;
        core.io().dma_aw_id    <<= dma.io().awid;
        core.io().dma_aw_len   <<= dma.io().awlen;
        core.io().dma_aw_size  <<= dma.io().awsize;
        core.io().dma_aw_burst <<= dma.io().awburst;
        core.io().dma_aw_valid <<= dma.io().awvalid;
        dma.io().awready        <<= core.io().dma_aw_ready;
        core.io().dma_w_data    <<= dma.io().wdata;
        core.io().dma_w_strb    <<= dma.io().wstrb;
        core.io().dma_w_last    <<= dma.io().wlast;
        core.io().dma_w_valid   <<= dma.io().wvalid;
        dma.io().wready         <<= core.io().dma_w_ready;
        dma.io().bid           <<= core.io().dma_b_id;
        dma.io().bresp         <<= core.io().dma_b_resp;
        dma.io().bvalid        <<= core.io().dma_b_valid;
        core.io().dma_b_ready  <<= dma.io().bready;

        // ── `AxiDma` 的**读通道** → 源内存的 AXI4 从口（**源在 I-TCM 之外**）──
        srcslave.io().ar_addr  <<= dma.io().araddr;
        srcslave.io().ar_id    <<= dma.io().arid;
        srcslave.io().ar_len   <<= dma.io().arlen;
        srcslave.io().ar_size  <<= dma.io().arsize;
        srcslave.io().ar_burst <<= dma.io().arburst;
        srcslave.io().ar_valid <<= dma.io().arvalid;
        dma.io().arready        <<= srcslave.io().ar_ready;
        dma.io().rdata         <<= srcslave.io().r_data;
        dma.io().rid           <<= srcslave.io().r_id;
        dma.io().rresp         <<= srcslave.io().r_resp;
        dma.io().rlast         <<= srcslave.io().r_last;
        dma.io().rvalid        <<= srcslave.io().r_valid;
        srcslave.io().r_ready  <<= dma.io().rready;

        // ── 源内存从口的**写侧**本批不用（DMA 只读源）⇒ **全部**输入显式 tie ──
        //   ⚠️ 只 tie `aw_valid`/`w_valid` **不够**：地址/数据/拍数/尺寸/burst 也是输入端口
        //   ⇒ ⇒ 未驱动会读到**未定义值**，且层次化发射器直接判红
        //   （`undriven descendant input`，ADR-072 D1-f）⇒ ⇒ 8 根 MUST 逐个 tie。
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

        // ── 源记忆体（SoC 内联 `ch_mem`）↔ 源内存从口的 **TCM 侧**（**字地址**）──
        //   读：`sread` = **1 拍**（与从口的 `r_pending` 对齐 ⇒ 数据在 valid 后 1 拍到）
        //   写：本批**不用**（DMA 只读源）⇒ 从口的写侧已 tie ⇒ 记忆体写口也不驱动
        auto src_word_addr =
            bits<riscv_full::Rv32iFullCoreTop::kTcmAddrWidth - 1, 0>(srcslave.io().tcm_addr);
        auto src_rd = src_mem.sread(src_word_addr,
                                   ch_bool(srcslave.io().tcm_valid.impl()));
        srcslave.io().tcm_rdata <<= src_rd;
        srcslave.io().tcm_ready <<= ch_bool(true);   // 记忆体恒就绪

        // ── 核自有输入 ──
        core.io().ext_rst   <<= io().ext_rst;
        core.io().prog_we   <<= io().prog_we;
        core.io().prog_addr <<= io().prog_addr;
        core.io().prog_data <<= io().prog_data;

        // ── 根自有语义：两个计数（**不是** 后代信号直通）──
        // ⚠️ `obs_data_write_en` 是**单拍脉冲**（store 提交事件 ·
        //    `rv32i-commit-event-pulse-2026-11` 的口径）⇒ ⇒ 计数 == store 条数
        trace.io().store_event  <<= core.io().obs_data_write_en;
        trace.io().retire_event <<= core.io().dbg_wb_write_en;
        io().store_count     <<= trace.io().store_count;
        io().writeback_count <<= trace.io().writeback_count;

        // ── 产品线标识 ──
        io().line_id <<= ch_uint<32>(kFullLineId);
    }
};

} // namespace riscv_full_soc

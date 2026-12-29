// examples/riscv-full-soc/src/rv32i_full_soc_top.h
//
// **full 产品线的 SoC 级顶层**（ADR-077 D1 两级顶层 · ADR-078 · change
// `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// 两级顶层分工（ADR-077 D1）：
//   · **IP 级**（核复合体）= `examples/riscv-full/src/rv32i_full_core_top.h`
//     （`Rv32iFullPipeline` + I-L1 + 共口 mux + D-L1 + MMIO master · **零 TCM**）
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
#include "interconnect/fabric/mem_mapped_fabric.h"   // 2×**7** MemMapped 装配层（fabric · ADR-101 D4 继任者）
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/window_desc.h"     // RoutedWindowDesc + kErr（ADR-103）
#include "axi4/peripherals/axi_dma.h"     // AXI4 full master（D11 · 数据面）
#include "axi4/peripherals/axi_dma_lite_regs.h"  // DMA 的 AXI4-Lite 寄存器面（D6）
#include "axi4/tcm_axi_slave.h"            // 源内存 / I-TCM / D-TCM 的 AXI4 从口
#include "axi4/axi_interconnect_4x4.h"     // **SoC 级 full 互连**（C-B5a a1 批）
#include "full_soc_interconnect_map.h"    // **full 互连的窗口表**（独立成头 · a2 批：判据探针共用）
#include "axi4/byte_lane.h"                // 字节写 = 读-改-写（`ch_mem` 无字节使能写）
#include "full_soc_l2.h"                   // **SoC 级 L2**（C-B5b b2/b3 批 · ADR-086）

namespace riscv_full_soc {

using namespace ch::core;

/// **full-soc 的 Lite 窗口表**（C-B4 C5 批 · ADR-078 **D10**）
///
/// 8 个窗口 = **库层地址表的 8 个 MMIO 段**（单一真相 ⇒ 不手写基址）⇒ 本批只有
/// **`kDma` 段**指向 **s6**（= `AxiDmaLiteRegs` 的寄存器面）；其余 7 段指向 `kErr`
/// （**互连自应答 DECERR**）—— 本批 SoC 里**只有 DMA 一个外设**。
///
/// ⚠️ **窗口数 N=8 ≠ 从口数 S=7**（ADR-103 的 N≠S 形态 ⇒ fabric 侧合法）
struct FullSocCrossbarMap {
    static constexpr ch::interconnect::RoutedWindowDesc windows[8] = {
        {riscv::kClint.base, riscv::kClint.size, ch::interconnect::kErr},
        {riscv::kUart.base, riscv::kUart.size, ch::interconnect::kErr},
        {riscv::kGpio.base, riscv::kGpio.size, ch::interconnect::kErr},
        {riscv::kSpi.base, riscv::kSpi.size, ch::interconnect::kErr},
        {riscv::kI2c.base, riscv::kI2c.size, ch::interconnect::kErr},
        {riscv::kPwm.base, riscv::kPwm.size, ch::interconnect::kErr},
        {riscv::kDma.base, riscv::kDma.size, 6u},
        {riscv::kTimer.base, riscv::kTimer.size, ch::interconnect::kErr},
    };
};

/// **本 SoC 的互连类型**（**命名空间级** ⇒ 判据侧可直接引用 ⇒ 类型漂移 ⇒ 编译红）
///
/// ⚠️ 互连 = **通用互连装配层**（fabric · ADR-101 D4 指定的 `AxiLiteCrossbar` 继任者）
///   ⇒ 产物 module 名 = `sanitize_verilog_name("MemMappedFabric<2,7,32,1,32,4>")`
///   = `MemMappedFabric_2_7_32_1_32_4_`
using FullSocFabric = ch::interconnect::fabric::MemMappedFabric<
    2, 7, 32, 1, 32, 4, FullSocCrossbarMap,
    ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>>;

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
                             const std::vector<uint32_t> &src_init = {},
                             const std::vector<uint32_t> &dram_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init),
          dtcm_init_(dtcm_init),
          src_init_(src_init),
          dram_init_(dram_init) {}

    /// 初值字镜像（**空 = 无初值** ⇒ 零行为变化）
    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;
    /// **DMA 读源的初值镜像**（C-B4 C5 批）
    std::vector<uint32_t> src_init_;
    /// **DRAM 的初值镜像**（C-B5b b2 批 · ADR-086 D2）——空 = 无初值（由装载通道 `prog_*` 装载）
    std::vector<uint32_t> dram_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 两个成层 IP（实例处给模块类型名 ⇒ 层次化产物里可辨识）──
        // ⚠️ **初值透传**：`ch_layer<T, Args…>` 的 `Args…` MUST **显式**给出
        //    （类模板参数不对构造函数实参做推导）⇒ ⇒ 只写 `ch_layer<T>` = 零参。
        // ⚠️ **核零 TCM**（C-B5a a1 批）⇒ ⇒ 构造**无**初值实参（初值随 TCM 归本层）
        ch::ch_layer<riscv_full::Rv32iFullCoreTop>
            core{"core", "Rv32iFullCoreTop"};
        ch::ch_layer<riscv_soc::SocTraceCounter> trace{"trace", "SocTraceCounter"};
        // ── C-B4 C5 批：DMA boot 的三件套 + 源内存 ──
        //   · `lite`   = 2×7 MemMapped 互连（**s6** = DMA 寄存器面）
        //   · `dma_regs`= DMA 的 AXI4-Lite 寄存器窗口（D6）
        //   · `dma`    = AXI4 **full** master（数据面写 I-TCM · D11）
        //   · `srcslave` + `srcmem` = **DMA 的读源**（源在 I-TCM 之外 · ADR-084 Q0）
        // ⚠️ 互连类型别名 `FullSocFabric` 在**命名空间级**（见上）⇒ 判据侧可直接引用。
        ch::ch_layer<FullSocFabric> lite{"lite", "MemMappedFabric<2,7,32,1,32,4>"};
        ch::ch_layer<axi4::AxiDmaLiteRegs> dma_regs{"dma_regs", "AxiDmaLiteRegs"};
        ch::ch_layer<axi4::AxiDma<32, 32, 4, 16>> dma{"dma", "AxiDma"};
        // ── C-B5a a1 批：**SoC 级 full 互连** + **SoC 级 I/D-TCM**（核零 TCM 的落点）──
        ch::ch_layer<axi4::AxiInterconnect4x4<32, 32, 4, FullSocInterconnectMap>>
            xbar{"xbar", "AxiInterconnect4x4"};
        ch::ch_layer<axi4::TcmAxiSlave<32, 32, riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>>
            itcm_slave{"itcm_slave", "TcmAxiSlave"};
        ch::ch_layer<axi4::TcmAxiSlave<32, 32, riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>>
            dtcm_slave{"dtcm_slave", "TcmAxiSlave"};
        // ⚠️ TCM 存储是本层的**内联 `ch_mem`**（不是子组件）：`ch_layer<DataTCM>` 会打坏
        //    层次化发射器（内部局部 `<<=` 的归属问题 ⇒ C-B4 C5 批已在 `src_mem` 记过）
        ch_mem<ch_uint<32>, 1u << riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>
            itcm_mem(itcm_init_, "itcm_mem");
        ch_mem<ch_uint<32>, 1u << riscv_full::Rv32iFullCoreTop::kTcmAddrWidth>
            dtcm_mem(dtcm_init_, "dtcm_mem");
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

        // ── C-B5b b2/b3 批：**SoC 级 DRAM（私有于 L2）+ SoC 级 L2**（ADR-086 D2）──
        //   · `dram_mem` = **DRAM 记忆体**（SoC 内联 `ch_mem` · 4096 字 = 16 KiB · Q3）——
        //     **私有于 L2**（不经互连 m2/m3）⇒ ⇒ 只有 L2 的私有下游口 + 装载通道能写它；
        //   · `l2` = `FullSocL2`（ch_layer）——上游 = 互连的 **s3**（内存段 w3）；
        //     下游 = `dram_mem` 的私有读-改-写口。
        //   ⚠️ 记忆体容量 = `riscv::kDram.size / 4`（16 KiB / 4 = 4096 字）⇒ ⇒ 与段**等容**（Q3）。
        constexpr unsigned kDramWords = riscv::kDram.size / 4u;
        static_assert(kDramWords == 4096u, "DRAM MUST be 4096 words (16 KiB · Q3)");
        ch_mem<ch_uint<32>, kDramWords> dram_mem(dram_init_, "dram_mem");
        ch::ch_layer<FullSocL2> l2{"l2", "FullSocL2"};

        // ── 复位（低有效）：`ext_rst` 高有效 ⇒ 取反 ──
        lite.io().rst_n      <<= !io().ext_rst;
        dma_regs.io().rst_n  <<= !io().ext_rst;
        dma.io().rst_n       <<= !io().ext_rst;
        srcslave.io().rst_n  <<= !io().ext_rst;

        // ── 核的 AXI4-Lite 主口 → 互联的 m0 面（**19 根直连 · 无适配层**）──
        // ---- fabric 的端口面（结构体形态 · ADR-087 D3）----
        // ⚠️ 真实路径是 `io().ports.master<0>()` / `io().ports.slave<j>()`，
        //   而**注册的端口名**仍是平铺具名的 `m0_*` / `s0_*`（实例前缀 + 成员名）。
        auto &m0 = lite.io().ports.master<0>();
        auto &m1 = lite.io().ports.master<1>();
        auto &s0 = lite.io().ports.slave<0>();
        auto &s1 = lite.io().ports.slave<1>();
        auto &s2 = lite.io().ports.slave<2>();
        auto &s3 = lite.io().ports.slave<3>();
        auto &s4 = lite.io().ports.slave<4>();
        auto &s5 = lite.io().ports.slave<5>();
        auto &s6 = lite.io().ports.slave<6>();

        // ── 核的 AXI4-Lite 主口 → 互连的 m0 面 ──
        // ⚠️ **端口面差异**（legacy crossbar → fabric · 按侧钉死）：
        //   · `awsize` / `arsize` 是 **fabric 侧新增的输入**（3 bit）⇒ MUST 显式驱动
        //     ⇒ 32 bit 数据 · 4 字节访问 ⇒ SIZE = 2（= log2(DW/8) ⇒ 适配器不判非法）
        //   · `awprot` / `arprot` 是 **3 bit**（legacy 是 2 bit）⇒ L2 适配器**丢弃** master 侧 prot
        //     ⇒ ⇒ 核侧 prot **恒 0**（`axil_mmio_master.h` 的 `= ch_uint<2>(0_d)`）⇒ tie 0 即 0→0 保值
        m0.awaddr  <<= core.io().axil_awaddr;
        m0.awsize  <<= ch_uint<3>(2_d);
        m0.awprot  <<= ch_uint<3>(0_d);
        m0.awvalid <<= core.io().axil_awvalid;
        core.io().axil_awready <<= m0.awready;
        m0.wdata   <<= core.io().axil_wdata;
        m0.wstrb   <<= core.io().axil_wstrb;
        m0.wvalid  <<= core.io().axil_wvalid;
        core.io().axil_wready <<= m0.wready;
        core.io().axil_bresp  <<= m0.bresp;
        core.io().axil_bvalid <<= m0.bvalid;
        m0.bready  <<= core.io().axil_bready;
        m0.araddr  <<= core.io().axil_araddr;
        m0.arsize  <<= ch_uint<3>(2_d);
        m0.arprot  <<= ch_uint<3>(0_d);
        m0.arvalid <<= core.io().axil_arvalid;
        core.io().axil_arready <<= m0.arready;
        core.io().axil_rdata  <<= m0.rdata;
        core.io().axil_rresp  <<= m0.rresp;
        core.io().axil_rvalid <<= m0.rvalid;
        m0.rready  <<= core.io().axil_rready;

        // ── **零未驱动**：m1 面（本批无第二个 master）显式 tie 0 ──
        m1.awaddr  <<= ch_uint<32>(0_d);
        m1.awsize  <<= ch_uint<3>(2_d);
        m1.awprot  <<= ch_uint<3>(0_d);
        m1.awvalid <<= ch_bool(false);
        m1.wdata   <<= ch_uint<32>(0_d);
        m1.wstrb   <<= ch_uint<4>(0_d);
        m1.wvalid  <<= ch_bool(false);
        m1.bready  <<= ch_bool(false);
        m1.araddr  <<= ch_uint<32>(0_d);
        m1.arsize  <<= ch_uint<3>(2_d);
        m1.arprot  <<= ch_uint<3>(0_d);
        m1.arvalid <<= ch_bool(false);
        m1.rready  <<= ch_bool(false);

        // ── s0..s5 面（**本批无外设**）显式 tie 0（8 根输入；11 根输出无消费者 ⇒ 不接）──
        //   ⚠️ **s6 面**才是 DMA 寄存器面（下面接 `dma_regs`）⇒ ⇒ 这 6 个面永远无事务。
        s0.awready <<= ch_bool(false); s0.wready <<= ch_bool(false);
        s0.bresp   <<= ch_uint<2>(0_d); s0.bvalid  <<= ch_bool(false);
        s0.arready <<= ch_bool(false); s0.rdata   <<= ch_uint<32>(0_d);
        s0.rresp   <<= ch_uint<2>(0_d); s0.rvalid  <<= ch_bool(false);
        s1.awready <<= ch_bool(false); s1.wready <<= ch_bool(false);
        s1.bresp   <<= ch_uint<2>(0_d); s1.bvalid  <<= ch_bool(false);
        s1.arready <<= ch_bool(false); s1.rdata   <<= ch_uint<32>(0_d);
        s1.rresp   <<= ch_uint<2>(0_d); s1.rvalid  <<= ch_bool(false);
        s2.awready <<= ch_bool(false); s2.wready <<= ch_bool(false);
        s2.bresp   <<= ch_uint<2>(0_d); s2.bvalid  <<= ch_bool(false);
        s2.arready <<= ch_bool(false); s2.rdata   <<= ch_uint<32>(0_d);
        s2.rresp   <<= ch_uint<2>(0_d); s2.rvalid  <<= ch_bool(false);
        s3.awready <<= ch_bool(false); s3.wready <<= ch_bool(false);
        s3.bresp   <<= ch_uint<2>(0_d); s3.bvalid  <<= ch_bool(false);
        s3.arready <<= ch_bool(false); s3.rdata   <<= ch_uint<32>(0_d);
        s3.rresp   <<= ch_uint<2>(0_d); s3.rvalid  <<= ch_bool(false);
        s4.awready <<= ch_bool(false); s4.wready <<= ch_bool(false);
        s4.bresp   <<= ch_uint<2>(0_d); s4.bvalid  <<= ch_bool(false);
        s4.arready <<= ch_bool(false); s4.rdata   <<= ch_uint<32>(0_d);
        s4.rresp   <<= ch_uint<2>(0_d); s4.rvalid  <<= ch_bool(false);
        s5.awready <<= ch_bool(false); s5.wready <<= ch_bool(false);
        s5.bresp   <<= ch_uint<2>(0_d); s5.bvalid  <<= ch_bool(false);
        s5.arready <<= ch_bool(false); s5.rdata   <<= ch_uint<32>(0_d);
        s5.rresp   <<= ch_uint<2>(0_d); s5.rvalid  <<= ch_bool(false);

        // ── s6 面 ↔ `AxiDmaLiteRegs`（**19 根直连**）──
        dma_regs.io().awaddr  <<= s6.awaddr;
        dma_regs.io().awprot  <<= ch::core::bits<1, 0>(s6.awprot);  // 3→2 显式 slice（禁隐式截断）
        dma_regs.io().awvalid <<= s6.awvalid;
        s6.awready <<= dma_regs.io().awready;
        dma_regs.io().wdata   <<= s6.wdata;
        dma_regs.io().wstrb   <<= s6.wstrb;
        dma_regs.io().wvalid  <<= s6.wvalid;
        s6.wready  <<= dma_regs.io().wready;
        s6.bresp   <<= dma_regs.io().bresp;
        s6.bvalid  <<= dma_regs.io().bvalid;
        dma_regs.io().bready  <<= s6.bready;
        dma_regs.io().araddr  <<= s6.araddr;
        dma_regs.io().arprot  <<= ch::core::bits<1, 0>(s6.arprot);  // 3→2 显式 slice（禁隐式截断）
        dma_regs.io().arvalid <<= s6.arvalid;
        s6.arready <<= dma_regs.io().arready;
        s6.rdata   <<= dma_regs.io().rdata;
        s6.rresp   <<= dma_regs.io().rresp;
        s6.rvalid  <<= dma_regs.io().rvalid;
        dma_regs.io().rready  <<= s6.rready;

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

        // ── 核自有输入（⚠️ `prog_*` **不再**进核：TCM 归本层）──
        core.io().ext_rst <<= io().ext_rst;

        // ── **SoC 级 I-TCM 的 TCM 侧**（装载 `prog_*` **优先** · 装载期背压 AXI 写）──
        //   语义与「TCM 在核内」时**逐字相同**（`prog_*` 仍是 **SoC 根**端口 · ADR-077 D3）
        //
        // ⚠️ **装载语义（Q1 = ①′ · 2026-12-06 · change `rv32i-full-l2-dram-2026-12` · b1 批）**：
        //   `prog_addr` = **绝对字节地址**（**不再**是 I-TCM 内的**字索引**）⇒ ⇒ 装载目标
        //   由**同一张地址表**（`riscv::rv32i_mem_map.h`）译码 ⇒ ⇒ 根端口面 **9 不变**
        //   （不触 ADR-077 D3）⇒ ⇒ **本批只接 I-TCM 段**：主存段（`riscv::kDram`）的目标随
        //   **DRAM 记忆体**在 **b2** 批接上（ADR-086 D4「装载期 L2 复位 ⇒ **直写 DRAM 记忆体**」）
        //   ⇒ ⇒ **非 I-TCM 段的地址 ⇒ 不写**（fail-closed：装载静默丢弃 ⇒ 判据读回 != 装载值 ⇒ 红）。
        ch_bool prog_active(io().prog_we.impl());
        // ⚠️ **硬件值 MUST NOT 参与 C++ 控制流** ⇒ ⇒ 段命中判定是**硬件节点**（`&`），
        //   不是 `if` ⇒ ⇒ 命中与否在**运行期**才成立（装载期的地址是 TB 驱动的）。
        auto prog_in_itcm = (io().prog_addr >= ch_uint<32>(riscv::kItcm.base)) &
                            (io().prog_addr <
                             ch_uint<32>(riscv::kItcm.base + riscv::kItcm.size));
        // 段内**字索引** = (字节地址 − 段基址) >> 2（`kTcmAddrWidth + 1 : 2` ⇒ 12 位
        // ⇒ ⇒ 与 TCM 的容量（2^12 字）**逐字对齐** · 禁手写字面量）
        auto prog_itcm_word = bits<riscv::kTcmAddrWidth + 1, 2>(
            io().prog_addr - ch_uint<32>(riscv::kItcm.base));
        auto itcm_waddr = select(prog_active, prog_itcm_word, itcm_slave.io().tcm_addr);
        auto itcm_wwrite = select(prog_active, prog_in_itcm, itcm_slave.io().tcm_write);
        auto itcm_wdata = select(prog_active, io().prog_data, itcm_slave.io().tcm_wdata);
        auto itcm_wstrbe = select(prog_active, ch_uint<4>(0xF_h), itcm_slave.io().tcm_strbe);
        auto itcm_wvalid = select(prog_active, ch_bool(true), itcm_slave.io().tcm_valid);
        // 字节写 = **读-改-写**（`ch_mem::write` 只写整字 · 无字节使能 API）
        ch_uint<32> itcm_old;
        itcm_old <<= itcm_mem.aread(itcm_waddr);
        auto itcm_lane = axi4::detail::byte_lane_mask<32>(itcm_wstrbe);
        auto itcm_merge =
            axi4::detail::byte_lane_apply<32, 32>(itcm_old, itcm_wdata, itcm_lane);
        itcm_mem.write(itcm_waddr, itcm_merge, itcm_wvalid & itcm_wwrite);
        auto itcm_rd = itcm_mem.sread(itcm_waddr, ch_bool(itcm_wvalid.impl()));
        itcm_slave.io().tcm_rdata <<= itcm_rd;
        // ⚠️ 装载优先**由上面的写口 mux 表达**（`prog_active` 选装载的地址/数据/使能）
        //    ⇒ ⇒ 从口的 TCM 侧**没有** backpressure 输入（2026-12-03 · C-B8 c2 移除了
        //    从不被读取的 `tcm_ready` 死输入）⇒ ⇒ 装载期到达的 AXI 写会被 mux **屏蔽**
        //    （不是被背压）⇒ ⇒ 固件 MUST 在 `ext_rst` 释放前装载完。

        // ── **DRAM（私有于 L2）+ 装载通道**（C-B5b b2 批 · ADR-086 D2 / D4）──
        //   · 主存段（`riscv::kDram`）命中 ⇒ 装载进 **DRAM 记忆体**（绝对字节地址 ⇒ 段内字索引）；
        //   · 其它段 ⇒ **不写** DRAM（fail-closed）；
        //   · 装载期 L2 处于**复位**（`ext_rst` 高 ⇒ `l2.rst_n=0`）⇒ ⇒ L2 无写请求
        //     ⇒ ⇒ 装载写口独占 DRAM ⇒ ⇒ 装载后**无陈旧行**（复位代机制，见 `full_soc_l2.h`）。
        auto prog_in_dram = (io().prog_addr >= ch_uint<32>(riscv::kDram.base)) &
                            (io().prog_addr <
                             ch_uint<32>(riscv::kDram.base + riscv::kDram.size));
        auto prog_dram_word =
            bits<13, 2>(io().prog_addr - ch_uint<32>(riscv::kDram.base));
        // 写口 mux：装载期选装载地址/数据/使能，否则选 L2 的私有写
        auto l2_word     = bits<13, 2>(l2.io().mem_addr);
        auto dram_word   = select(prog_active, prog_dram_word, l2_word);
        auto dram_wdata  = select(prog_active, io().prog_data, l2.io().mem_wdata);
        auto dram_wstrbe = select(prog_active, ch_uint<4>(0xF_h), l2.io().mem_wstrb);
        auto dram_we     = select(prog_active, prog_in_dram, l2.io().mem_we);
        // 读 = `aread`（0 拍组合）：同时供 L2 供数（`mem_rdata`）与写旁路 RMW（`dram_old`）
        ch_uint<32> dram_old;
        dram_old <<= dram_mem.aread(dram_word);
        l2.io().mem_rdata <<= dram_old;
        // 字节写 = 读-改-写（`ch_mem` 只写整字）
        auto dram_lane = axi4::detail::byte_lane_mask<32>(dram_wstrbe);
        auto dram_merge =
            axi4::detail::byte_lane_apply<32, 32>(dram_old, dram_wdata, dram_lane);
        dram_mem.write(dram_word, dram_merge, dram_we);

        // ── **SoC 级 D-TCM 的 TCM 侧**（无装载口 ⇒ 纯 AXI）──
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

        // ── **SoC 级 full 互连 + SoC 级 I/D-TCM**（C-B5a a1 批 · change `rv32i-full-interconnect-2026-12`）──
        //   · 复核：核**零 TCM** ⇒ ⇒ 它的 D 侧 / I 侧主口由本层的互连路由到 SoC 级 TCM 从口
        //   · 窗口表 = `FullSocInterconnectMap`（4 窗口 · **下标 == 从口下标** · 逐段派生自库层表）
        xbar.io().rst_n       <<= !io().ext_rst;
        itcm_slave.io().rst_n <<= !io().ext_rst;
        dtcm_slave.io().rst_n <<= !io().ext_rst;

        // ── **核 D 侧（22 根 · 无 ID · 无 B 通道）→ xbar m0** ──
        //   ⚠️ D-L1 是 **write-through** ⇒ ⇒ **无 B 通道** ⇒ ⇒ `m0_bready` MUST tie **1**
        //      （否则从口的写响应永不被消费 ⇒ 写通道挂死）
        xbar.io().m0_awaddr <<= core.io().d_awaddr;
        xbar.io().m0_awid <<= ch_uint<4>(0_d);   // D-L1 无 ID ⇒ 恒 0
        xbar.io().m0_awlen <<= core.io().d_awlen;
        xbar.io().m0_awsize <<= core.io().d_awsize;
        xbar.io().m0_awburst <<= core.io().d_awburst;
        xbar.io().m0_awvalid <<= core.io().d_awvalid;
        xbar.io().m0_wdata <<= core.io().d_wdata;
        xbar.io().m0_wid <<= ch_uint<4>(0_d);   // D-L1 无 ID ⇒ 恒 0
        xbar.io().m0_wstrb <<= core.io().d_wstrb;
        xbar.io().m0_wlast <<= core.io().d_wlast;
        xbar.io().m0_wvalid <<= core.io().d_wvalid;
        xbar.io().m0_bready <<= ch_bool(true);   // ⚠️ 丢弃写响应（write-through）
        xbar.io().m0_araddr <<= core.io().d_araddr;
        xbar.io().m0_arid <<= ch_uint<4>(0_d);   // D-L1 无 ID ⇒ 恒 0
        xbar.io().m0_arlen <<= core.io().d_arlen;
        xbar.io().m0_arsize <<= core.io().d_arsize;
        xbar.io().m0_arburst <<= core.io().d_arburst;
        xbar.io().m0_arvalid <<= core.io().d_arvalid;
        xbar.io().m0_rready <<= core.io().d_rready;
        core.io().d_awready <<= xbar.io().m0_awready;
        core.io().d_wready <<= xbar.io().m0_wready;
        core.io().d_arready <<= xbar.io().m0_arready;
        core.io().d_rdata <<= xbar.io().m0_rdata;
        core.io().d_rresp <<= xbar.io().m0_rresp;
        core.io().d_rlast <<= xbar.io().m0_rlast;
        core.io().d_rvalid <<= xbar.io().m0_rvalid;
        // ⚠️ `m0_bid` / `m0_bresp` / `m0_bvalid` / `m0_rid` **不被核消费**（D-L1 无 ID · 不吃写响应）
        //    ⇒ ⇒ 不接到核端口；`bready` 已 tie 1 ⇒ 从口的写响应被互连自己消费掉

        // ── **核 I 侧（29 根 · 含 ID · = 共口 mux 的 s 面）→ xbar m1** ──
        //   ⚠️ 核的 I 侧**没有 `w_id`**（mux 的 s 面不带 W 数据 ID）⇒ ⇒ `m1_wid` tie 0
        xbar.io().m1_awaddr <<= core.io().i_awaddr;
        xbar.io().m1_awid <<= core.io().i_awid;
        xbar.io().m1_awlen <<= core.io().i_awlen;
        xbar.io().m1_awsize <<= core.io().i_awsize;
        xbar.io().m1_awburst <<= core.io().i_awburst;
        xbar.io().m1_awvalid <<= core.io().i_awvalid;
        xbar.io().m1_wdata <<= core.io().i_wdata;
        xbar.io().m1_wid   <<= ch_uint<4>(0_d);   // 核 I 侧无 W 数据 ID
        xbar.io().m1_wstrb <<= core.io().i_wstrb;
        xbar.io().m1_wlast <<= core.io().i_wlast;
        xbar.io().m1_wvalid <<= core.io().i_wvalid;
        xbar.io().m1_bready <<= core.io().i_bready;
        xbar.io().m1_araddr <<= core.io().i_araddr;
        xbar.io().m1_arid <<= core.io().i_arid;
        xbar.io().m1_arlen <<= core.io().i_arlen;
        xbar.io().m1_arsize <<= core.io().i_arsize;
        xbar.io().m1_arburst <<= core.io().i_arburst;
        xbar.io().m1_arvalid <<= core.io().i_arvalid;
        xbar.io().m1_rready <<= core.io().i_rready;
        core.io().i_awready <<= xbar.io().m1_awready;
        core.io().i_wready <<= xbar.io().m1_wready;
        core.io().i_bid <<= xbar.io().m1_bid;
        core.io().i_bresp <<= xbar.io().m1_bresp;
        core.io().i_bvalid <<= xbar.io().m1_bvalid;
        core.io().i_arready <<= xbar.io().m1_arready;
        core.io().i_rdata <<= xbar.io().m1_rdata;
        core.io().i_rid   <<= xbar.io().m1_rid;   // mux 的 `s_r_id` 消费它（核没接 ⇒ 该输入未驱动）
        core.io().i_rresp <<= xbar.io().m1_rresp;
        core.io().i_rlast <<= xbar.io().m1_rlast;
        core.io().i_rvalid <<= xbar.io().m1_rvalid;

        // ── xbar m2 未用（b 批的 L2 / DRAM 预留）⇒ 输入全 tie ──
        xbar.io().m2_awaddr <<= ch_uint<32>(0_d);
        xbar.io().m2_awid <<= ch_uint<4>(0_d);
        xbar.io().m2_awlen <<= ch_uint<4>(0_d);
        xbar.io().m2_awsize <<= ch_uint<3>(0_d);
        xbar.io().m2_awburst <<= ch_uint<2>(0_d);
        xbar.io().m2_awvalid <<= ch_bool(false);
        xbar.io().m2_wdata <<= ch_uint<32>(0_d);
        xbar.io().m2_wid <<= ch_uint<4>(0_d);
        xbar.io().m2_wstrb <<= ch_uint<4>(0_d);
        xbar.io().m2_wlast <<= ch_bool(false);
        xbar.io().m2_wvalid <<= ch_bool(false);
        xbar.io().m2_bready <<= ch_bool(false);
        xbar.io().m2_araddr <<= ch_uint<32>(0_d);
        xbar.io().m2_arid <<= ch_uint<4>(0_d);
        xbar.io().m2_arlen <<= ch_uint<4>(0_d);
        xbar.io().m2_arsize <<= ch_uint<3>(0_d);
        xbar.io().m2_arburst <<= ch_uint<2>(0_d);
        xbar.io().m2_arvalid <<= ch_bool(false);
        xbar.io().m2_rready <<= ch_bool(false);

        // ── xbar m3 未用（b 批的 L2 / DRAM 预留）⇒ 输入全 tie ──
        xbar.io().m3_awaddr <<= ch_uint<32>(0_d);
        xbar.io().m3_awid <<= ch_uint<4>(0_d);
        xbar.io().m3_awlen <<= ch_uint<4>(0_d);
        xbar.io().m3_awsize <<= ch_uint<3>(0_d);
        xbar.io().m3_awburst <<= ch_uint<2>(0_d);
        xbar.io().m3_awvalid <<= ch_bool(false);
        xbar.io().m3_wdata <<= ch_uint<32>(0_d);
        xbar.io().m3_wid <<= ch_uint<4>(0_d);
        xbar.io().m3_wstrb <<= ch_uint<4>(0_d);
        xbar.io().m3_wlast <<= ch_bool(false);
        xbar.io().m3_wvalid <<= ch_bool(false);
        xbar.io().m3_bready <<= ch_bool(false);
        xbar.io().m3_araddr <<= ch_uint<32>(0_d);
        xbar.io().m3_arid <<= ch_uint<4>(0_d);
        xbar.io().m3_arlen <<= ch_uint<4>(0_d);
        xbar.io().m3_arsize <<= ch_uint<3>(0_d);
        xbar.io().m3_arburst <<= ch_uint<2>(0_d);
        xbar.io().m3_arvalid <<= ch_bool(false);
        xbar.io().m3_rready <<= ch_bool(false);

        // ── **xbar s0 → SoC 级 I-TCM 从口**（29 根 · 其 `s0_wid` 无对应 ⇒ 丢弃）──
        itcm_slave.io().aw_addr <<= xbar.io().s0_awaddr;
        itcm_slave.io().aw_id <<= xbar.io().s0_awid;
        itcm_slave.io().aw_len <<= xbar.io().s0_awlen;
        itcm_slave.io().aw_size <<= xbar.io().s0_awsize;
        itcm_slave.io().aw_burst <<= xbar.io().s0_awburst;
        itcm_slave.io().aw_valid <<= xbar.io().s0_awvalid;
        itcm_slave.io().w_data <<= xbar.io().s0_wdata;
        itcm_slave.io().w_strb <<= xbar.io().s0_wstrb;
        itcm_slave.io().w_last <<= xbar.io().s0_wlast;
        itcm_slave.io().w_valid <<= xbar.io().s0_wvalid;
        itcm_slave.io().ar_addr <<= xbar.io().s0_araddr;
        itcm_slave.io().ar_id <<= xbar.io().s0_arid;
        itcm_slave.io().ar_len <<= xbar.io().s0_arlen;
        itcm_slave.io().ar_size <<= xbar.io().s0_arsize;
        itcm_slave.io().ar_burst <<= xbar.io().s0_arburst;
        itcm_slave.io().ar_valid <<= xbar.io().s0_arvalid;
        itcm_slave.io().r_ready <<= xbar.io().s0_rready;
        itcm_slave.io().bready <<= xbar.io().s0_bready;
        xbar.io().s0_awready <<= itcm_slave.io().aw_ready;
        xbar.io().s0_wready  <<= itcm_slave.io().w_ready;
        xbar.io().s0_bid     <<= itcm_slave.io().bid;
        xbar.io().s0_bresp   <<= itcm_slave.io().bresp;
        xbar.io().s0_bvalid  <<= itcm_slave.io().bvalid;
        xbar.io().s0_arready <<= itcm_slave.io().ar_ready;
        xbar.io().s0_rdata   <<= itcm_slave.io().r_data;
        xbar.io().s0_rid     <<= itcm_slave.io().r_id;
        xbar.io().s0_rresp   <<= itcm_slave.io().r_resp;
        xbar.io().s0_rlast   <<= itcm_slave.io().r_last;
        xbar.io().s0_rvalid  <<= itcm_slave.io().r_valid;
        // ⚠️ `s0_wid` 无对应（`TcmAxiSlave` 没有 W 数据 ID 输出）⇒ 不接

        // ── **xbar s1 → SoC 级 D-TCM 从口**（同上 29 根）──
        dtcm_slave.io().aw_addr <<= xbar.io().s1_awaddr;
        dtcm_slave.io().aw_id <<= xbar.io().s1_awid;
        dtcm_slave.io().aw_len <<= xbar.io().s1_awlen;
        dtcm_slave.io().aw_size <<= xbar.io().s1_awsize;
        dtcm_slave.io().aw_burst <<= xbar.io().s1_awburst;
        dtcm_slave.io().aw_valid <<= xbar.io().s1_awvalid;
        dtcm_slave.io().w_data <<= xbar.io().s1_wdata;
        dtcm_slave.io().w_strb <<= xbar.io().s1_wstrb;
        dtcm_slave.io().w_last <<= xbar.io().s1_wlast;
        dtcm_slave.io().w_valid <<= xbar.io().s1_wvalid;
        dtcm_slave.io().ar_addr <<= xbar.io().s1_araddr;
        dtcm_slave.io().ar_id <<= xbar.io().s1_arid;
        dtcm_slave.io().ar_len <<= xbar.io().s1_arlen;
        dtcm_slave.io().ar_size <<= xbar.io().s1_arsize;
        dtcm_slave.io().ar_burst <<= xbar.io().s1_arburst;
        dtcm_slave.io().ar_valid <<= xbar.io().s1_arvalid;
        dtcm_slave.io().r_ready <<= xbar.io().s1_rready;
        dtcm_slave.io().bready <<= xbar.io().s1_bready;
        xbar.io().s1_awready <<= dtcm_slave.io().aw_ready;
        xbar.io().s1_wready  <<= dtcm_slave.io().w_ready;
        xbar.io().s1_bid     <<= dtcm_slave.io().bid;
        xbar.io().s1_bresp   <<= dtcm_slave.io().bresp;
        xbar.io().s1_bvalid  <<= dtcm_slave.io().bvalid;
        xbar.io().s1_arready <<= dtcm_slave.io().ar_ready;
        xbar.io().s1_rdata   <<= dtcm_slave.io().r_data;
        xbar.io().s1_rid     <<= dtcm_slave.io().r_id;
        xbar.io().s1_rresp   <<= dtcm_slave.io().r_resp;
        xbar.io().s1_rlast   <<= dtcm_slave.io().r_last;
        xbar.io().s1_rvalid  <<= dtcm_slave.io().r_valid;

        // ── xbar s2 未用（b 批的 DRAM / L2 预留）⇒ 输入全 tie ──
        // ⚠️ **宽度 MUST 逐口对齐**（`AxiInterconnect4x4<32, 32, 4, Map>` ⇒
        //    ID = 4 位 · 响应码 = 2 位 · 数据 = 32 位）—— 平铺仿真**读 0 不报错**
        //    ⇒ ⇒ 只有**产物面的宽度判据**（Verilator `WIDTHEXPAND`）能抓到
        //    ⇒ ⇒ tie-off MUST 用**该口的真实位宽**，不能用统一的 `ch_bool(false)`。
        xbar.io().s2_awready <<= ch_bool(false);        // 1 位
        xbar.io().s2_wready <<= ch_bool(false);         // 1 位
        xbar.io().s2_bid <<= ch_uint<4>(0_d);           // 4 位（ID_WIDTH）
        xbar.io().s2_bresp <<= ch_uint<2>(0_d);         // 2 位（AXI 响应码）
        xbar.io().s2_bvalid <<= ch_bool(false);        // 1 位
        xbar.io().s2_arready <<= ch_bool(false);       // 1 位
        xbar.io().s2_rdata <<= ch_uint<32>(0_d);       // 32 位（DATA_WIDTH）
        xbar.io().s2_rid <<= ch_uint<4>(0_d);           // 4 位（ID_WIDTH）
        xbar.io().s2_rresp <<= ch_uint<2>(0_d);         // 2 位（AXI 响应码）
        xbar.io().s2_rlast <<= ch_bool(false);         // 1 位
        xbar.io().s2_rvalid <<= ch_bool(false);        // 1 位

        // ── **xbar s3 → SoC 级 L2**（内存段 w3 · ADR-086 D1/D2 · C-B5b b2/b3 批）──
        //   · w3（`riscv::kDram` · 16 KiB）在窗口表里指向 s3 ⇒ ⇒ 内存段访问路由到这里；
        //   · L2 下游 = **私有** DRAM（不经互连 m2/m3）⇒ ⇒ 与互连**无**其它连接。
        //   ⚠️ `s3_wid`（xbar 的 W 数据 ID 输出）在 L2 侧**无对应**（L2 只有 `w_strb`）⇒ 不接。
        l2.io().aw_addr  <<= xbar.io().s3_awaddr;
        l2.io().aw_id    <<= xbar.io().s3_awid;
        l2.io().aw_len   <<= xbar.io().s3_awlen;
        l2.io().aw_size  <<= xbar.io().s3_awsize;
        l2.io().aw_burst <<= xbar.io().s3_awburst;
        l2.io().aw_valid <<= xbar.io().s3_awvalid;
        xbar.io().s3_awready <<= l2.io().aw_ready;
        l2.io().w_data  <<= xbar.io().s3_wdata;
        l2.io().w_strb  <<= xbar.io().s3_wstrb;
        l2.io().w_last  <<= xbar.io().s3_wlast;
        l2.io().w_valid <<= xbar.io().s3_wvalid;
        xbar.io().s3_wready <<= l2.io().w_ready;
        xbar.io().s3_bid    <<= l2.io().bid;
        xbar.io().s3_bresp  <<= l2.io().bresp;
        xbar.io().s3_bvalid <<= l2.io().bvalid;
        l2.io().bready <<= xbar.io().s3_bready;
        l2.io().ar_addr  <<= xbar.io().s3_araddr;
        l2.io().ar_id    <<= xbar.io().s3_arid;
        l2.io().ar_len   <<= xbar.io().s3_arlen;
        l2.io().ar_size  <<= xbar.io().s3_arsize;
        l2.io().ar_burst <<= xbar.io().s3_arburst;
        l2.io().ar_valid <<= xbar.io().s3_arvalid;
        xbar.io().s3_arready <<= l2.io().ar_ready;
        xbar.io().s3_rdata  <<= l2.io().r_data;
        xbar.io().s3_rid    <<= l2.io().r_id;
        xbar.io().s3_rresp  <<= l2.io().r_resp;
        xbar.io().s3_rlast  <<= l2.io().r_last;
        xbar.io().s3_rvalid <<= l2.io().r_valid;
        l2.io().r_ready <<= xbar.io().s3_rready;
        // 复位：与 DRAM / 互连**同窗口**（`ext_rst` 高有效 ⇒ 取反）
        l2.io().rst_n <<= !io().ext_rst;

        // ⚠️ **L2 ↔ 私有 DRAM 记忆体**的接线在下方「装载通道」段与装载口**合并**驱动
        //    （同一个 `ch_mem` 写口只能有一个驱动者 ⇒ ⇒ mux 后再驱动）。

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

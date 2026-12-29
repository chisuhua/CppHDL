// examples/riscv-soc/src/rv32i_soc_top.h
//
// **SoC 级顶层**（ADR-077 D1 · change `riscv-soc-skeleton-2026-11`）。
//
// 两级顶层分工（ADR-077 D1）：
//   · **IP 级**（核复合体）= `examples/riscv-mini/src/rv32i_core_top.h`
//     （pipeline + I-TCM + D-TCM · 53 端口 · 一字不改）
//   · **SoC 级**（本文件）= 把核复合体与观测 IP 装配成 SoC 根
//
// ⚠️ **本文件 MUST NOT 复制任何微架构实现**（ADR-077 D1）⇒ 只做实例化 + 连线。
//
// ⚠️ **产品端口面**（ADR-072 D1）= 框架 2（`default_clock` / `default_reset`）
//   + 根自有 8 ⇒ ⇒ **10** 根（ADR-077 V1 · 含 wb_count 与 gpio_in/out）。
//   后代的 `dbg_*` / `obs_*` **不是**顶层端口 ⇒ ⇒ SoC 级观测面只能靠**根自有**语义。
//
// ⚠️ **根自有输出 = 两个计数**（不是后代信号直通）：`SocTraceCounter` 自己累计后
//   由根本身输出 ⇒ 符合 ADR-077 D1 的「根自有语义」要求。

#pragma once

#include "ch.hpp"
#include "component.h"
#include "soc_trace_counter.h"
#include "cpu/riscv/rv32i_mem_map.h"      // MMIO 段基址（单一真相 · G-6）
// 通用互连装配层（fabric · ADR-101 D4 指定的 `AxiLiteCrossbar` 继任者）
// ⇒ 2×**6** MemMapped 形态（s0..s5 = 6 个 MMIO 外设；s6 = full 线的 DMA 面，mini 线无窗口命中）
#include "interconnect/fabric/mem_mapped_fabric.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/window_desc.h"     // RoutedWindowDesc + kErr（ADR-103）
#include "axi4/peripherals/axi_gpio.h"    // MMIO 外设（6 个 · S4b 全接）
#include "axi4/peripherals/axi_uart.h"
#include "axi4/peripherals/axi_timer.h"
#include "axi4/peripherals/axi_spi.h"
#include "axi4/peripherals/axi_i2c.h"
#include "axi4/peripherals/axi_pwm.h"

// 核复合体住在 `examples/riscv-mini/src/`（ADR-046 / ADR-077 D1）
// ⇒ CMake 侧以 target_include_directories 注入该目录（本文件不带 examples/ 前缀）。
#include "rv32i_core_top.h"

#include <cstdint>
#include <string>
#include <vector>

namespace riscv_soc {

using namespace ch::core;

/// **Lite 互联的地址映射**（S4b · G-6/D-1：基址与容量**全部派生**自库层地址表）
///
/// ⚠️ **8 个窗口 = 库层表的 8 段**（`kClint`/`kUart`/`kGpio`/`kSpi`/`kI2c`/`kPwm`/
///   `kDma`/`kTimer`）⇒ ⇒ **禁手写基地址字面量**（禁手写 ⇒ 由下面的 `static_assert` 钉住）。
///
/// · `target` = **从口索引**（0..5）或 `ch::interconnect::kErr`（⇒ 互连层自应答 DECERR）
/// · 从口编号（G-6 的 SoC 装配口径）：
///   `s0` = GPIO · `s1` = UART · `s2` = TIMER · `s3` = SPI · `s4` = I2C · `s5` = PWM
/// · **CLINT 段**（设备在 S5）与 **DMA 段**（设备在 S4c）⇒ ⇒ 映射到 `kErr`
///   ⇒ ⇒ **不留死从口**（不留「有窗口无设备」的洞 ⇒ 访问得到 DECERR 而非挂死）
/// · ⚠️ **窗口数 N=8 ≠ 从口数 S=6**（ADR-103 的 N≠S 形态 ⇒ fabric 侧合法）
struct SocCrossbarMap {
    static constexpr ch::interconnect::RoutedWindowDesc windows[8] = {
        {riscv::kClint.base, riscv::kClint.size, ch::interconnect::kErr},
        {riscv::kUart.base, riscv::kUart.size, 1u},
        {riscv::kGpio.base, riscv::kGpio.size, 0u},
        {riscv::kSpi.base, riscv::kSpi.size, 3u},
        {riscv::kI2c.base, riscv::kI2c.size, 4u},
        {riscv::kPwm.base, riscv::kPwm.size, 5u},
        {riscv::kDma.base, riscv::kDma.size, ch::interconnect::kErr},
        {riscv::kTimer.base, riscv::kTimer.size, 2u},
    };
};

/// **本 SoC 的互连类型**（**命名空间级** ⇒ 判据侧可直接引用 ⇒ 类型漂移 ⇒ 编译红）
///
/// ⚠️ 互连 = **通用互连装配层**（fabric · ADR-101 D4 指定的 `AxiLiteCrossbar` 继任者）
///   ⇒ 2×**6** MemMapped 形态（s0..s5 = 6 个 MMIO 外设；s6 = full 线的 DMA 面，
///   mini 线无窗口命中 ⇒ 本层不设 s6）
///   ⇒ 产物 module 名 = `sanitize_verilog_name("MemMappedFabric<2,6,32,1,32,4>")`
///   = `MemMappedFabric_2_6_32_1_32_4_`
using SocFabric = ch::interconnect::fabric::MemMappedFabric<
    2, 6, 32, 1, 32, 4, SocCrossbarMap,
    ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>>;

// ⚠️ **8 条 `static_assert` 逐段钉住「窗口 == 库层表」**（G-6 的**单一真相**护栏）
//   ⇒ ⇒ 若有人把上面的派生基址换成**手写字面量**（例如 `0x80102000`）⇒ ⇒ **编译失败**
//   ⇒ ⇒ 而不是「编译通过但地址路由错位」的静默漂移。
static_assert(SocCrossbarMap::windows[0].base == riscv::kClint.base &&
                  SocCrossbarMap::windows[0].size == riscv::kClint.size,
              "窗口 0 MUST 等于库层表 kClint");
static_assert(SocCrossbarMap::windows[1].base == riscv::kUart.base &&
                  SocCrossbarMap::windows[1].size == riscv::kUart.size,
              "窗口 1 MUST 等于库层表 kUart");
static_assert(SocCrossbarMap::windows[2].base == riscv::kGpio.base &&
                  SocCrossbarMap::windows[2].size == riscv::kGpio.size,
              "窗口 2 MUST 等于库层表 kGpio");
static_assert(SocCrossbarMap::windows[3].base == riscv::kSpi.base &&
                  SocCrossbarMap::windows[3].size == riscv::kSpi.size,
              "窗口 3 MUST 等于库层表 kSpi");
static_assert(SocCrossbarMap::windows[4].base == riscv::kI2c.base &&
                  SocCrossbarMap::windows[4].size == riscv::kI2c.size,
              "窗口 4 MUST 等于库层表 kI2c");
static_assert(SocCrossbarMap::windows[5].base == riscv::kPwm.base &&
                  SocCrossbarMap::windows[5].size == riscv::kPwm.size,
              "窗口 5 MUST 等于库层表 kPwm");
static_assert(SocCrossbarMap::windows[6].base == riscv::kDma.base &&
                  SocCrossbarMap::windows[6].size == riscv::kDma.size,
              "窗口 6 MUST 等于库层表 kDma");
static_assert(SocCrossbarMap::windows[7].base == riscv::kTimer.base &&
                  SocCrossbarMap::windows[7].size == riscv::kTimer.size,
              "窗口 7 MUST 等于库层表 kTimer");

// ⚠️ **target 映射的意图钉死**（编译期 ⇒ ⇒ 段序写错 / 从口错位必红）
static_assert(SocCrossbarMap::windows[0].target == ch::interconnect::kErr,
              "CLINT 段（设备在 S5）MUST 指向 kErr（互连自应答 DECERR）");
static_assert(SocCrossbarMap::windows[6].target == ch::interconnect::kErr,
              "DMA 段（设备在 S4c）MUST 指向 kErr（互连自应答 DECERR）");
static_assert(SocCrossbarMap::windows[2].target == 0u, "GPIO MUST 落 s0");
static_assert(SocCrossbarMap::windows[1].target == 1u, "UART MUST 落 s1");
static_assert(SocCrossbarMap::windows[7].target == 2u, "TIMER MUST 落 s2");
static_assert(SocCrossbarMap::windows[3].target == 3u, "SPI MUST 落 s3");
static_assert(SocCrossbarMap::windows[4].target == 4u, "I2C MUST 落 s4");
static_assert(SocCrossbarMap::windows[5].target == 5u, "PWM MUST 落 s5");

/// 根的**实例名**（≠ 产物 module 名 `top` —— 后者由发射入口配置决定）。
inline constexpr const char *kSocRootName = "top";

class Rv32iSocTop : public ch::Component {
public:
    __io(
        ch_in<ch_bool>      ext_rst{"ext_rst"};        // 核自有复位（高有效）
        ch_in<ch_bool>      prog_we{"prog_we"};        // 固件装载后门（ADR-077 D3：长期保留）
        ch_in<ch_uint<32>>  prog_addr{"prog_addr"};    // 字地址
        ch_in<ch_uint<32>>  prog_data{"prog_data"};
        ch_out<ch_uint<16>> store_count{"store_count"};
        ch_out<ch_uint<16>> writeback_count{"writeback_count"};
        // ── S4a：首个 MMIO 外设（GPIO）的**根端口**（ADR-077 D1「根自有语义」）──
        ch_out<ch_uint<8>>  gpio_out{"gpio_out"};
        ch_in<ch_uint<8>>   gpio_in{"gpio_in"};
    )

    /// ⚠️ **固件初值透传**（`firmware-load-chain` L2 路线 A · **方案 a**）
    ///
    /// ⇒ ⇒ 走**构造参数** ⇒ ⇒ 核复合体的 `ch_mem::init_data`
    /// ⇒ ⇒ **零端口变更**（`__io` 一字未动 ⇒ ⇒ 根端口表与基线产物逐字相同）
    /// ⇒ ⇒ 空（默认）⇒ ⇒ 与基线**逐字节等价**
    ///
    /// ⚠️ 此前 SoC 级**整级没有**路线 A ⇒ ⇒ 产品单元只能跑纯 `.text` 程序
    /// ⇒ ⇒ 有初始化 `.data` 的固件**装不进去** ⇒ ⇒ 本参数补掉这一点。
    explicit Rv32iSocTop(ch::Component *parent = nullptr,
                         const std::string &name = kSocRootName,
                         const std::vector<uint32_t> &itcm_init = {},
                         const std::vector<uint32_t> &dtcm_init = {})
        : ch::Component(parent, name),
          itcm_init_(itcm_init),
          dtcm_init_(dtcm_init) {}

    /// 初值字镜像（**空 = 无初值** ⇒ ⇒ 零行为变化）
    std::vector<uint32_t> itcm_init_;
    std::vector<uint32_t> dtcm_init_;

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 两个成层 IP（档 ③：实例处给模块类型名 —— 两个类都**没有**
        //    `CH_HIERARCHY_LAYER` ⇒ 两参数形态是唯一可用重载）──
        // ⚠️ **初值透传**：`ch_layer<T, Args…>` 的 `Args…` MUST **显式**给出
        //    （类模板参数**不**对构造函数实参做推导）⇒ ⇒ 只写 `ch_layer<T>`
        //    = 零参 ⇒ ⇒ 初值传不进去。
        ch::ch_layer<Rv32iCoreTop, const std::vector<uint32_t> &,
                     const std::vector<uint32_t> &>
            core{"core", "Rv32iCoreTop", itcm_init_, dtcm_init_};
        ch::ch_layer<SocTraceCounter> trace{"trace", "SocTraceCounter"};
        // ── S4b（G-9）：MMIO 通道的 SoC 侧 = **2×6 Lite 互联** + **6 个外设**──
        // ⚠️ 成层 IP ⇒ 实例处给**模块类型名**（层次化产物里可辨识）
        // ⚠️ 互连 = **通用互连装配层**（fabric · ADR-101 D4 指定的 `AxiLiteCrossbar` 继任者）
        //    ⇒ 数据面 = `MemMappedCore`（canonical 流）+ L2 AXI4-Lite 适配器
        //    ⇒ ⇒ SoC 侧**只做装配**，不碰反压转发。
        // ⚠️ **成层声明用档 ③**（实例处给模块类型名）⇒ ⇒ 产物 module 名 =
        //    `sanitize_verilog_name("MemMappedFabric<2,6,32,1,32,4>")` = `MemMappedFabric_2_6_32_1_32_4_`
        ch::ch_layer<SocFabric> lite{"lite", "MemMappedFabric<2,6,32,1,32,4>"};
        ch::ch_layer<axi4::AxiLiteGpio<8>> gpio{"gpio", "AxiLiteGpio"};
        ch::ch_layer<axi4::AxiLiteUart<>> uart{"uart", "AxiLiteUart"};
        ch::ch_layer<axi4::AxiLiteTimer<>> timer{"timer", "AxiLiteTimer"};
        ch::ch_layer<axi4::AxiLiteSpi<>> spi{"spi", "AxiLiteSpi"};
        ch::ch_layer<axi4::AxiLiteI2c<>> i2c{"i2c", "AxiLiteI2c"};
        ch::ch_layer<axi4::AxiLitePwm<>> pwm{"pwm", "AxiLitePwm"};

        // 复位（低有效）⇒ ⇒ 由高有效的 `ext_rst` 取反
        lite.io().rst_n <<= !io().ext_rst;
        gpio.io().rst_n <<= !io().ext_rst;
        uart.io().rst_n <<= !io().ext_rst;
        timer.io().rst_n <<= !io().ext_rst;
        spi.io().rst_n <<= !io().ext_rst;
        i2c.io().rst_n <<= !io().ext_rst;
        pwm.io().rst_n <<= !io().ext_rst;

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

        // ── 核的 AXI4-Lite 主口 → 互连的 m0 面 ──
        // ⚠️ **端口面差异**（legacy crossbar → fabric · 按侧钉死）：
        //   · `awsize` / `arsize` 是 **fabric 侧新增的输入**（3 bit）⇒ MUST 显式驱动
        //     ⇒ 32 bit 数据 · 4 字节访问 ⇒ SIZE = 2（= log2(DW/8) ⇒ 适配器不判非法）
        //   · `awprot` / `arprot` 是 **3 bit**（legacy 是 2 bit）⇒ L2 适配器**丢弃** master 侧 prot
        //     ⇒ ⇒ 核侧 prot **恒 0**（`axil_mmio_master.h` 的 `= ch_uint<2>(0_d)`）⇒ tie 0 即 0→0 保值
        m0.awaddr <<= core.io().axil_awaddr;
        m0.awsize <<= ch_uint<3>(2_d);
        m0.awprot <<= ch_uint<3>(0_d);
        m0.awvalid <<= core.io().axil_awvalid;
        core.io().axil_awready <<= m0.awready;
        m0.wdata <<= core.io().axil_wdata;
        m0.wstrb <<= core.io().axil_wstrb;
        m0.wvalid <<= core.io().axil_wvalid;
        core.io().axil_wready <<= m0.wready;
        core.io().axil_bresp <<= m0.bresp;
        core.io().axil_bvalid <<= m0.bvalid;
        m0.bready <<= core.io().axil_bready;
        m0.araddr <<= core.io().axil_araddr;
        m0.arsize <<= ch_uint<3>(2_d);
        m0.arprot <<= ch_uint<3>(0_d);
        m0.arvalid <<= core.io().axil_arvalid;
        core.io().axil_arready <<= m0.arready;
        core.io().axil_rdata <<= m0.rdata;
        core.io().axil_rresp <<= m0.rresp;
        core.io().axil_rvalid <<= m0.rvalid;
        m0.rready <<= core.io().axil_rready;

        // ── s0 面 ↔ GPIO（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        gpio.io().awaddr  <<= s0.awaddr;
        gpio.io().awprot  <<= ch::core::bits<1, 0>(s0.awprot);  // 3→2 显式 slice（禁隐式截断）
        gpio.io().awvalid <<= s0.awvalid;
        s0.awready <<= gpio.io().awready;
        gpio.io().wdata   <<= s0.wdata;
        gpio.io().wstrb   <<= s0.wstrb;
        gpio.io().wvalid  <<= s0.wvalid;
        s0.wready <<= gpio.io().wready;
        s0.bresp  <<= gpio.io().bresp;
        s0.bvalid <<= gpio.io().bvalid;
        gpio.io().bready  <<= s0.bready;
        gpio.io().araddr  <<= s0.araddr;
        gpio.io().arprot  <<= ch::core::bits<1, 0>(s0.arprot);  // 3→2 显式 slice（禁隐式截断）
        gpio.io().arvalid <<= s0.arvalid;
        s0.arready <<= gpio.io().arready;
        s0.rdata   <<= gpio.io().rdata;
        s0.rresp   <<= gpio.io().rresp;
        s0.rvalid  <<= gpio.io().rvalid;
        gpio.io().rready  <<= s0.rready;
        // ── s1 面 ↔ UART（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        uart.io().awaddr  <<= s1.awaddr;
        uart.io().awprot  <<= ch::core::bits<1, 0>(s1.awprot);  // 3→2 显式 slice（禁隐式截断）
        uart.io().awvalid <<= s1.awvalid;
        s1.awready <<= uart.io().awready;
        uart.io().wdata   <<= s1.wdata;
        uart.io().wstrb   <<= s1.wstrb;
        uart.io().wvalid  <<= s1.wvalid;
        s1.wready <<= uart.io().wready;
        s1.bresp  <<= uart.io().bresp;
        s1.bvalid <<= uart.io().bvalid;
        uart.io().bready  <<= s1.bready;
        uart.io().araddr  <<= s1.araddr;
        uart.io().arprot  <<= ch::core::bits<1, 0>(s1.arprot);  // 3→2 显式 slice（禁隐式截断）
        uart.io().arvalid <<= s1.arvalid;
        s1.arready <<= uart.io().arready;
        s1.rdata   <<= uart.io().rdata;
        s1.rresp   <<= uart.io().rresp;
        s1.rvalid  <<= uart.io().rvalid;
        uart.io().rready  <<= s1.rready;
        // ── s2 面 ↔ TIMER（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        timer.io().awaddr  <<= s2.awaddr;
        timer.io().awprot  <<= ch::core::bits<1, 0>(s2.awprot);  // 3→2 显式 slice（禁隐式截断）
        timer.io().awvalid <<= s2.awvalid;
        s2.awready <<= timer.io().awready;
        timer.io().wdata   <<= s2.wdata;
        timer.io().wstrb   <<= s2.wstrb;
        timer.io().wvalid  <<= s2.wvalid;
        s2.wready <<= timer.io().wready;
        s2.bresp  <<= timer.io().bresp;
        s2.bvalid <<= timer.io().bvalid;
        timer.io().bready  <<= s2.bready;
        timer.io().araddr  <<= s2.araddr;
        timer.io().arprot  <<= ch::core::bits<1, 0>(s2.arprot);  // 3→2 显式 slice（禁隐式截断）
        timer.io().arvalid <<= s2.arvalid;
        s2.arready <<= timer.io().arready;
        s2.rdata   <<= timer.io().rdata;
        s2.rresp   <<= timer.io().rresp;
        s2.rvalid  <<= timer.io().rvalid;
        timer.io().rready  <<= s2.rready;
        // ── s3 面 ↔ SPI（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        spi.io().awaddr  <<= s3.awaddr;
        spi.io().awprot  <<= ch::core::bits<1, 0>(s3.awprot);  // 3→2 显式 slice（禁隐式截断）
        spi.io().awvalid <<= s3.awvalid;
        s3.awready <<= spi.io().awready;
        spi.io().wdata   <<= s3.wdata;
        spi.io().wstrb   <<= s3.wstrb;
        spi.io().wvalid  <<= s3.wvalid;
        s3.wready <<= spi.io().wready;
        s3.bresp  <<= spi.io().bresp;
        s3.bvalid <<= spi.io().bvalid;
        spi.io().bready  <<= s3.bready;
        spi.io().araddr  <<= s3.araddr;
        spi.io().arprot  <<= ch::core::bits<1, 0>(s3.arprot);  // 3→2 显式 slice（禁隐式截断）
        spi.io().arvalid <<= s3.arvalid;
        s3.arready <<= spi.io().arready;
        s3.rdata   <<= spi.io().rdata;
        s3.rresp   <<= spi.io().rresp;
        s3.rvalid  <<= spi.io().rvalid;
        spi.io().rready  <<= s3.rready;
        // ── s4 面 ↔ I2C（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        i2c.io().awaddr  <<= s4.awaddr;
        i2c.io().awprot  <<= ch::core::bits<1, 0>(s4.awprot);  // 3→2 显式 slice（禁隐式截断）
        i2c.io().awvalid <<= s4.awvalid;
        s4.awready <<= i2c.io().awready;
        i2c.io().wdata   <<= s4.wdata;
        i2c.io().wstrb   <<= s4.wstrb;
        i2c.io().wvalid  <<= s4.wvalid;
        s4.wready <<= i2c.io().wready;
        s4.bresp  <<= i2c.io().bresp;
        s4.bvalid <<= i2c.io().bvalid;
        i2c.io().bready  <<= s4.bready;
        i2c.io().araddr  <<= s4.araddr;
        i2c.io().arprot  <<= ch::core::bits<1, 0>(s4.arprot);  // 3→2 显式 slice（禁隐式截断）
        i2c.io().arvalid <<= s4.arvalid;
        s4.arready <<= i2c.io().arready;
        s4.rdata   <<= i2c.io().rdata;
        s4.rresp   <<= i2c.io().rresp;
        s4.rvalid  <<= i2c.io().rvalid;
        i2c.io().rready  <<= s4.rready;
        // ── s5 面 ↔ PWM（**19 根** · 从口编号见 `SocCrossbarMap`）──
        // ⚠️ **方向 MUST 按 AXI4-Lite 的角色**（本批踩过一次 ⇒ 写进注释）：
        //   · **主 → 从**（互联驱动）：awaddr/awprot/awvalid · wdata/wstrb/wvalid ·
        //     **bready** · araddr/arprot/arvalid · **rready**
        //   · **从 → 主**（从设备驱动）：**awready** · **wready** · **bresp/bvalid** ·
        //     **arready** · **rdata/rresp/rvalid**
        pwm.io().awaddr  <<= s5.awaddr;
        pwm.io().awprot  <<= ch::core::bits<1, 0>(s5.awprot);  // 3→2 显式 slice（禁隐式截断）
        pwm.io().awvalid <<= s5.awvalid;
        s5.awready <<= pwm.io().awready;
        pwm.io().wdata   <<= s5.wdata;
        pwm.io().wstrb   <<= s5.wstrb;
        pwm.io().wvalid  <<= s5.wvalid;
        s5.wready <<= pwm.io().wready;
        s5.bresp  <<= pwm.io().bresp;
        s5.bvalid <<= pwm.io().bvalid;
        pwm.io().bready  <<= s5.bready;
        pwm.io().araddr  <<= s5.araddr;
        pwm.io().arprot  <<= ch::core::bits<1, 0>(s5.arprot);  // 3→2 显式 slice（禁隐式截断）
        pwm.io().arvalid <<= s5.arvalid;
        s5.arready <<= pwm.io().arready;
        s5.rdata   <<= pwm.io().rdata;
        s5.rresp   <<= pwm.io().rresp;
        s5.rvalid  <<= pwm.io().rvalid;
        pwm.io().rready  <<= s5.rready;
        // ── 物理面（D-3 · 2026-11-27 用户裁决 = **本批不引**）──
        //
        // ⚠️ **GPIO 的两根引脚是 S4a 已有的根端口** ⇒ ⇒ **保持不动**
        //    （`gpio_in` / `gpio_out` ⇒ 根端口面不变 ⇒ D-8 成立）。
        gpio.io().gpio_in <<= io().gpio_in;
        io().gpio_out <<= gpio.io().gpio_out;
        //
        // ⚠️ **其余 5 个外设的物理引脚本批不引** ⇒ ⇒
        //    ① **物理输入** MUST 显式 tie 常量（未驱动输入 = 未定义值 ⇒ 跨后端漂移）
        //    ② **物理输出**（`uart_tx` / `spi_*` / `i2c_*` / `pwm_out_*` / `irq`）
        //       不接根 ⇒ ⇒ 产物卫生发射器按「零引用」剪除 ⇒ ⇒ lint 干净。
        uart.io().uart_rx <<= ch_bool(false);   // 无外部设备 ⇒ 永远「无数据」
        spi.io().spi_miso <<= ch_bool(false);
        i2c.io().i2c_sda_in <<= ch_bool(false);
        i2c.io().i2c_scl_in <<= ch_bool(false);
        // （`gpio_dir` / 各外设 `irq` 本批**不引出** · G-5 归 S5）

        // ── **零未驱动**：m1 面（DMA 预留 · **13 根**）**显式 tie 0** ──
        //   m1 是 **DMA 预留**（设备在 S4c 接入）⇒ ⇒ 本批根只有一个 master（核）
        //   ⇒ ⇒ m1 永不发请求 ⇒ ⇒ tie 0 是**可证明的**死接线。
        // ⚠️ **tie-off MUST 用该口的真实位宽**（fabric 侧 `awsize/arsize/awprot/arprot`
        //   是 **3 bit** ⇒ 写 `ch_uint<2>` 会触发产物面 `WIDTHEXPAND` ⇒ Verilator lint 红）。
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

        // ── **s6 面已消失**（2026-12-29 · change `axilite-crossbar-fabric-migration-2026-12`）──
        //   ⚠️ legacy 的 2×7 形态里 s6 是 **DMA 预留面**（mini 线无窗口命中 ⇒ 响应侧 8 根 tie 0），
        //   而 fabric 侧本 SoC 是 **2×6**（s0..s5 = 6 个 MMIO 外设）⇒ ⇒ **s6 面不再存在**
        //   ⇒ ⇒ 旧的 8 根 tie 全部删除（**删掉的是死接线，不是行为**）。
        //   ⚠️ **窗口数 N=8 ≠ 从口数 S=6**（ADR-103 的 N≠S 形态）⇒ `kErr` 段与未命中地址
        //   统一映射到错误档 `S` ⇒ 互连层自应答 DECERR ⇒ **不留死从口**（访问得到 DECERR 而非挂死）。

        // ── 核的 4 个输入全由根驱动（ADR-073 D2：零未驱动后代输入）──
        core.io().ext_rst <<= io().ext_rst;
        core.io().prog_we <<= io().prog_we;
        core.io().prog_addr <<= io().prog_addr;
        core.io().prog_data <<= io().prog_data;

        // ── 两条**兄弟边**（child → child · ADR-070 D4 条件③）──
        trace.io().store_event <<= core.io().obs_data_write_en;
        trace.io().retire_event <<= core.io().dbg_wb_write_en;

        // ── 根 only 输出（ADR-066 ① · 根自有语义）──
        io().store_count <<= trace.io().store_count;
        io().writeback_count <<= trace.io().writeback_count;
    }
};

} // namespace riscv_soc

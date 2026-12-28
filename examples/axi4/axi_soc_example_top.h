// examples/axi4/axi_soc_example_top.h
//
// AXI4-Lite SoC 示例的**顶层组件**与**测试主设备**（从
// `examples/axi4/axi_soc_example.cpp` 抽出 · `rtl-verification-single-source` C1）。
//
// ⚠️ **`AxiSocTop` 的 12 个端口 MUST 具名**（ADR-075 E1）⇒ ⇒ 验证源与 TB 生成
//   都按名寻址。⚠️ **`AxiLiteTestMaster` 的 23 个端口本次不具名**（它是**成层后的
//   子 module 端口**，不属产品顶层 ⇒ ⇒ 具名化属另一类产品可见变更 ⇒ ⇒ 不在本 change）。
//
// ⚠️ **住址变更**（2026-11-18 · `example-file-boundary-2026-11` A1/A2）：本头**从
//   `include/axi4/` 搬到 `examples/axi4/`** ⇒ ⇒ 理由 = 它是 **example 专属设计**
//   （库 `include/` 不装 example 设计）⇒ ⇒ 公开面移除登记 =
//   `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」章。
//   ⇒ ⇒ 消费者**只有** `examples/**`（`tests/**` 不反向 include examples —— 护栏 C3）。

#pragma once

#include "axi4/axi4_lite_slave.h"
#include "axi4/peripherals/axi_gpio.h"
#include "axi4/peripherals/axi_uart.h"
#include "ch.hpp"
#include "component.h"
#include "interconnect/fabric/mem_mapped_fabric.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"

#include <memory>
#include <string>

namespace axi4 {
namespace example {

using namespace ch::core; // ch_uint / ch_bool / ch_reg / select / 0_d 等

// ============================================================================
// 通用互连装配层（fabric）—— AXI4-Lite 2×2 形态
// ============================================================================
//
// ⚠️ **这是 legacy `axi4::AxiLiteMatrix2x2` 的继任者**（ADR-101 D4 指定的继任关系；
//   逐拍等价证据 = `tests/test_interconnect_fabric.cpp` 内同 `TEST_CASE` 双跑
//   legacy golden ⇒ ⇒ 本 SoC 示例**不再**实例化 `include/axi4/axi4_lite_matrix.h`）。
//
// ⚠️ **端口面差异**（legacy matrix → fabric · 接线 MUST 逐条对上）：
//   · `awsize` / `arsize` 是 **fabric 侧新增的输入**（AXI4-Lite 传输大小）⇒ MUST 显式驱动
//     ⇒ 32 bit 数据 + 4 字节访问 ⇒ SIZE = 2（SIZE ≠ log2(DW/8) ⇒ 适配器判 `SlaveErr`）。
//   · `awprot` / `arprot` 是 **3 bit**（legacy 是 2 bit）⇒ 从设备侧 MUST 用**显式 slice**
//     （3→2）⇒ 禁隐式截断。
//   · fabric 的**从设备侧** `awsize` / `arsize` 是**输出** ⇒ GPIO / UART 无对应端口 ⇒ 不接
//     （⇒ 接给 UART 的仍是 19 根）。
using LiteFabric = ch::interconnect::fabric::MemMappedFabric<
    2, 2, 32, 1, 32, 4, ch::interconnect::fabric::FabricLite2x2Map,
    ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>>;

// ============================================================================
// 测试主设备 (简化版)
// ============================================================================

class AxiLiteTestMaster : public ch::Component {
public:
    __io(
        ch_in<ch_bool> start;
        ch_in<ch_bool> write;
        ch_in<ch_uint<32>> addr;
        ch_in<ch_uint<32>> wdata;
        // 从设备复位 (低电平有效) —— 透传给 gpio / uart
        ch_in<ch_bool> rst_n;
        ch_out<ch_uint<32>> rdata;
        ch_out<ch_bool> done;

        // AXI 主设备接口 (简化)
        ch_out<ch_uint<32>> awaddr;
        ch_out<ch_bool> awvalid;
        ch_in<ch_bool> awready;

        ch_out<ch_uint<32>> wdata_axi;
        ch_out<ch_bool> wvalid;
        ch_in<ch_bool> wready;

        ch_in<ch_uint<2>> bresp;
        ch_in<ch_bool> bvalid;
        ch_out<ch_bool> bready;

        ch_out<ch_uint<32>> araddr;
        ch_out<ch_bool> arvalid;
        ch_in<ch_bool> arready;

        ch_in<ch_uint<32>> rdata_axi;
        ch_in<ch_uint<2>> rresp;
        ch_in<ch_bool> rvalid;
        ch_out<ch_bool> rready;
    )

    AxiLiteTestMaster(ch::Component *parent = nullptr,
                      const std::string &name = "test_master")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 状态：0=idle, 1=write, 2=read
        ch_reg<ch_uint<2>> state(0_d);
        // 各通道的握手完成标志 —— AXI4-Lite 允许 AW 与 W **相隔任意周期**
        // （slave 侧是相位分离的），因此 master 的 AWVALID / WVALID 必须
        // 各自保持到对应握手完成，不能只拉一拍。
        ch_reg<ch_bool> aw_done(ch_bool(false));
        ch_reg<ch_bool> w_done(ch_bool(false));
        ch_reg<ch_bool> ar_done(ch_bool(false));
        // 读数据在 R 握手时捕获（slave 的 RDATA 在后续事务中可能变化）
        ch_reg<ch_uint<32>> rdata_reg(0_d);
        // 完成脉冲（注册一拍）—— 组合单拍脉冲在读事务上必然丢失：
        // 读完成那一拍 state 与 read_done 同拍归位（见下方 state->next），
        // 组合派生的 done 随之消失，而测试台是在 tick() **之后**采样 done。
        // 写事务只是"侥幸"可见（完成拍 state 仍为 1）。
        ch_reg<ch_bool> done_reg(ch_bool(false));

        auto is_idle = (state == ch_uint<2>(0_d));
        auto is_write = (state == ch_uint<2>(1_d));
        auto is_read = (state == ch_uint<2>(2_d));

        auto start_and_write = select(io().start, io().write, ch_bool(false));
        auto not_write = select(io().write, ch_bool(false), ch_bool(true));
        auto start_and_not_write = select(io().start, not_write, ch_bool(false));

        auto write_start = select(start_and_write, is_idle, ch_bool(false));
        auto read_start = select(start_and_not_write, is_idle, ch_bool(false));

        // ---------------- 写通道 ----------------
        // VALID 由**自身状态**驱动 —— 不得用从设备的 ready gate 自己的 valid
        // （AXI 禁止；且 slave 侧是相位分离的，W 会在 AW 之后一拍才被接受）
        auto aw_active = select(write_start, ch_bool(true),
                                 select(is_write, select(aw_done, ch_bool(false), ch_bool(true)), ch_bool(false)));
        auto w_active = select(write_start, ch_bool(true),
                                select(is_write, select(w_done, ch_bool(false), ch_bool(true)), ch_bool(false)));
        io().awvalid = aw_active;
        io().awaddr = io().addr;      // 事务期间保持稳定
        io().wvalid = w_active;
        io().wdata_axi = io().wdata;  // 事务期间保持稳定
        io().bready = is_write;       // 写事务期间恒拉高（B 响应随时可能到）

        auto aw_hs = select(io().awvalid, io().awready, ch_bool(false));
        auto w_hs = select(io().wvalid, io().wready, ch_bool(false));
        auto write_done = select(io().bvalid, is_write, ch_bool(false));  // bvalid && bready

        // ---------------- 读通道 ----------------
        auto ar_active = select(read_start, ch_bool(true),
                                 select(is_read, select(ar_done, ch_bool(false), ch_bool(true)), ch_bool(false)));
        io().arvalid = ar_active;
        io().araddr = io().addr;
        io().rready = is_read;
        auto ar_hs = select(io().arvalid, io().arready, ch_bool(false));
        auto read_done = select(io().rvalid, is_read, ch_bool(false));    // rvalid && rready

        // ---------------- 握手标志 ----------------
        aw_done->next = select(aw_hs, ch_bool(true), select(write_start, ch_bool(false), aw_done));
        w_done->next = select(w_hs, ch_bool(true), select(write_start, ch_bool(false), w_done));
        ar_done->next = select(ar_hs, ch_bool(true), select(read_start, ch_bool(false), ar_done));
        rdata_reg->next = select(read_done, io().rdata_axi, rdata_reg);

        // ---------------- 状态更新 ----------------
        state->next = select(write_start, ch_uint<2>(1_d),
                             select(read_start, ch_uint<2>(2_d),
                                    select(write_done, ch_uint<2>(0_d),
                                           select(read_done, ch_uint<2>(0_d), state))));

        io().rdata = rdata_reg;
        // done 由寄存器打一拍 —— 保证在 tick() 之后仍可被采样到
        done_reg->next = select(write_done, ch_bool(true),
                                select(read_done, ch_bool(true), done_reg));
        io().done = done_reg;
    }
};

// ============================================================================
// 顶层 SoC
// ============================================================================

/// **根组件名**（**单一真相源** · 2026-11-18）—— 发射 factory 与产品自检的
/// owner 基准**共用**此常量 ⇒ ⇒ 消除「三处字面量恰好一致」的巧合。
inline constexpr const char *kSocRootName = "top";

class AxiSocTop : public ch::Component {
public:
    __io(
        ch_in<ch_bool> start{"start"};
        ch_in<ch_bool> write{"write"};
        ch_in<ch_uint<32>> addr{"addr"};
        ch_in<ch_uint<32>> wdata{"wdata"};
        // 从设备复位 (低电平有效) —— 透传给 gpio / uart
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_out<ch_uint<32>> rdata{"rdata"};
        ch_out<ch_bool> done{"done"};

        // GPIO 物理接口
        ch_out<ch_uint<8>> gpio_out{"gpio_out"};
        ch_in<ch_uint<8>> gpio_in{"gpio_in"};

        // UART 物理接口
        ch_out<ch_bool> uart_tx{"uart_tx"};
        ch_in<ch_bool> uart_rx{"uart_rx"};
        // ⚠️ 原根自有的 `timer_irq` 输入端口（**零消费**死端口 · ADR-073 事实⑭）
        //    已于 2026-11-21 **物理删除**（台账 id=27 · ADR-074 §7.7 裁决 = 删
        //    ⇒ 用户 2026-11-20 追认）⇒ ⇒ 根自有 `__io` = 11（7 in + 4 out）· 顶层端口 = 13。
    )

    AxiSocTop(ch::Component *parent = nullptr, const std::string &name = "axi_soc_top")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 测试主设备
        // ⚠️ **成层声明用档 ③**（实例处给模块类型名）—— 4 个 IP 均无类级 CH_HIERARCHY_LAYER
        // ⇒ ⇒ 模块类型名**一次定死**（ADR-073 T1）⇒ ⇒ 改名会改结构判据（J-2 的期望 module 数）
        ch::ch_layer<AxiLiteTestMaster> master{"master", "AxiLiteTestMaster"};

        // AXI4 矩阵（通用互连装配层 · MemMapped 家族 Lite 2×2）
        // ⚠️ **成层声明用档 ③**（实例处给模块类型名）⇒ ⇒ 模块类型名**一次定死**
        //   （ADR-073 T1）⇒ ⇒ 改名会改结构判据（J-2 的期望 module 数）
        ch::ch_layer<LiteFabric> matrix{"matrix", "MemMappedFabric<2,2,32,1,32,4>"};

        // 外设：GPIO (从设备 0)
        ch::ch_layer<AxiLiteGpio<8>> gpio{"gpio", "AxiLiteGpio<8>"};

        // 外设：UART (从设备 1)
        ch::ch_layer<AxiLiteUart<16>> uart{"uart", "AxiLiteUart<16>"};

        // ---- fabric 的端口面（结构体形态 · ADR-087 D3）----
        // ⚠️ 真实路径是 `io().ports.master<0>()` / `io().ports.slave<0>()`，
        //   而**注册的端口名**仍是平铺具名的 `m0_*` / `s0_*`（实例前缀 + 成员名）。
        auto &m0 = matrix.io().ports.master<0>();
        auto &m1 = matrix.io().ports.master<1>();
        auto &s0 = matrix.io().ports.slave<0>();
        auto &s1 = matrix.io().ports.slave<1>();

        // 连接主设备到矩阵（m0）
        m0.awaddr <<= master.io().awaddr;
        m0.awsize <<= ch_uint<3>(2_d);   // 32 bit 数据 · 4 字节访问 ⇒ AWSIZE = 2
        m0.awprot <<= ch_uint<3>(0_d);   // prot 被 L2 适配器丢弃 ⇒ tie 0
        m0.awvalid <<= master.io().awvalid;
        master.io().awready <<= m0.awready;

        m0.wdata <<= master.io().wdata_axi;
        m0.wstrb <<= ch_uint<4>(0xF_h);
        m0.wvalid <<= master.io().wvalid;
        master.io().wready <<= m0.wready;

        master.io().bresp <<= m0.bresp;
        master.io().bvalid <<= m0.bvalid;
        m0.bready <<= master.io().bready;

        m0.araddr <<= master.io().araddr;
        m0.arsize <<= ch_uint<3>(2_d);   // 4 字节访问 ⇒ ARSIZE = 2
        m0.arprot <<= ch_uint<3>(0_d);   // prot 被 L2 适配器丢弃 ⇒ tie 0
        m0.arvalid <<= master.io().arvalid;
        master.io().arready <<= m0.arready;

        master.io().rdata_axi <<= m0.rdata;
        master.io().rresp <<= m0.rresp;
        master.io().rvalid <<= m0.rvalid;
        m0.rready <<= master.io().rready;

        // 连接矩阵到 GPIO (从设备 0)
        gpio.io().awaddr <<= s0.awaddr;
        gpio.io().awprot <<= ch::core::bits<1, 0>(s0.awprot);  // 3→2 显式 slice（禁隐式截断）
        gpio.io().awvalid <<= s0.awvalid;
        s0.awready <<= gpio.io().awready;

        gpio.io().wdata <<= s0.wdata;
        gpio.io().wstrb <<= s0.wstrb;
        gpio.io().wvalid <<= s0.wvalid;
        s0.wready <<= gpio.io().wready;

        s0.bresp <<= gpio.io().bresp;
        s0.bvalid <<= gpio.io().bvalid;
        gpio.io().bready <<= s0.bready;

        gpio.io().araddr <<= s0.araddr;
        gpio.io().arprot <<= ch::core::bits<1, 0>(s0.arprot);
        gpio.io().arvalid <<= s0.arvalid;
        s0.arready <<= gpio.io().arready;

        s0.rdata <<= gpio.io().rdata;
        s0.rresp <<= gpio.io().rresp;
        s0.rvalid <<= gpio.io().rvalid;
        gpio.io().rready <<= s0.rready;

        // GPIO 物理接口
        io().gpio_out <<= gpio.io().gpio_out;
        gpio.io().gpio_in <<= io().gpio_in;

        // 连接矩阵从设备 1 口 (s1_*) 到 UART（AXI4-Lite 从设备）
        // —— 请求侧 11 根（矩阵 ch_out → uart ch_in）
        uart.io().awaddr <<= s1.awaddr;
        uart.io().awprot <<= ch::core::bits<1, 0>(s1.awprot);
        uart.io().awvalid <<= s1.awvalid;
        uart.io().wdata <<= s1.wdata;
        uart.io().wstrb <<= s1.wstrb;
        uart.io().wvalid <<= s1.wvalid;
        uart.io().bready <<= s1.bready;
        uart.io().araddr <<= s1.araddr;
        uart.io().arprot <<= ch::core::bits<1, 0>(s1.arprot);
        uart.io().arvalid <<= s1.arvalid;
        uart.io().rready <<= s1.rready;
        // 响应侧 8 根（uart ch_out → 矩阵 ch_in）
        s1.awready <<= uart.io().awready;
        s1.wready <<= uart.io().wready;
        s1.bresp <<= uart.io().bresp;
        s1.bvalid <<= uart.io().bvalid;
        s1.arready <<= uart.io().arready;
        s1.rdata <<= uart.io().rdata;
        s1.rresp <<= uart.io().rresp;
        s1.rvalid <<= uart.io().rvalid;

        // 主设备 1 接口未使用 —— tie-off
        // （惯用法照 `examples/axi4/phase3a_top.h` 的 `describe()`：握手信号接常量）
        m1.awvalid <<= ch_bool(false);
        m1.wvalid <<= ch_bool(false);
        m1.bready <<= ch_bool(false);
        m1.arvalid <<= ch_bool(false);
        m1.rready <<= ch_bool(false);
        // ⚠️ payload 也 MUST tie —— 否则它们仍是**未驱动的后代输入** ⇒ ⇒ 发射 fail-closed
        m1.awaddr <<= ch_uint<32>(0_d);
        m1.awsize <<= ch_uint<3>(2_d);
        m1.awprot <<= ch_uint<3>(0_d);
        m1.wdata <<= ch_uint<32>(0_d);
        m1.wstrb <<= ch_uint<4>(0_d);
        m1.araddr <<= ch_uint<32>(0_d);
        m1.arsize <<= ch_uint<3>(2_d);
        m1.arprot <<= ch_uint<3>(0_d);

        // UART 物理接口
        io().uart_tx <<= uart.io().uart_tx;
        uart.io().uart_rx <<= io().uart_rx;

        // 从设备复位 (低电平有效) —— 由顶层 rst_n 透传
        // （不接则从设备会被永久按住复位：未驱动的 ch_in 读出为 0）
        gpio.io().rst_n <<= io().rst_n;
        uart.io().rst_n <<= io().rst_n;
        // 互连层是 rst_n 链路的**中间节点**：MUST 透传父级复位源
        // （MUST NOT tie 常量 —— 那会永久掩盖复位路径）
        matrix.io().rst_n <<= io().rst_n;
        // 主设备的 rst_n 同样透传（此前声明但零驱动 ⇒ 未驱动后代输入）
        // ⚠️ AxiLiteTestMaster::describe() **不消费** rst_n ⇒ 纯发射前置，无行为影响
        master.io().rst_n <<= io().rst_n;

        // 主设备控制接口
        master.io().start <<= io().start;
        master.io().write <<= io().write;
        master.io().addr <<= io().addr;
        master.io().wdata <<= io().wdata;
        io().rdata <<= master.io().rdata;
        io().done <<= master.io().done;
    }
};

} // namespace example
} // namespace axi4

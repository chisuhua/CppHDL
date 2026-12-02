// examples/riscv-full-soc/tests/full_interconnect_probe.h
//
// **full 互连的 test-only 探针**（change `rv32i-full-interconnect-2026-12` · a2 批）
//
// ⚠️ **为什么需要它**（a2 批的判据要求）：SoC 顶层的**根端口面只有 9**（框架 2 +
//   根自有 7 · ADR-072 D1 ⇒ 后代信号**不得**成为顶层端口）⇒ ⇒ SoC 级**看不到**
//   互连的内部行为（哪个从口被选中 / 未映射时是否回 DECERR）⇒ ⇒ 判据 MUST 落在
//   **互连层** ⇒ ⇒ 本探针 = 「互连 + 一个可观测的边」。
//
// ⚠️ **它测的是「SoC 的窗口表」**（`FullSocInterconnectMap`）⇒ ⇒ 与 SoC 顶层
//   **共用同一份窗口表**（`src/full_soc_interconnect_map.h`）⇒ ⇒ 改表即改判据
//   ⇒ ⇒ 不存在「探针与产品各持一份表」的漂移。
//
// ⚠️ **从口侧一律 tie 0（无响应）**：本探针**不模拟**从口 ⇒ ⇒ 访问**已映射**地址时
//   从口会看到请求但**永不应答**（`arready`/`awready` = 0）⇒ ⇒ 判据只能观测
//   「**哪一路被选中**」；而访问**未映射**地址时 ⇒ ⇒ 互连的**自带 error responder**
//   直接应答 DECERR ⇒ ⇒ 判据观测「**无路被选中 + 收到 DECERR**」。
//   ⇒ ⇒ 这正是本 SoC 的两种真实形态（TCM 从口会应答；未映射地址由互连应答）。
//
// ⚠️ **它不是产品的一部分**（只在 `tests/` 里被 include）⇒ 不进 RTL 产物面
//   ⇒ 不影响 `examples-rtl-expectations.md` 的 module 集与根端口面。

#pragma once

#include "ch.hpp"
#include "component.h"

#include "axi4/axi_interconnect_4x4.h"
#include "full_soc_interconnect_map.h"

#include <cstdint>

namespace full_probe {

using namespace ch::core;

/// **互连探针**：把互连的「主口 m0 请求面」与「从口请求面 + 主口响应面」透出来
class InterconnectProbe : public ch::Component {
public:
    /// 被测件 = **SoC 真实用的那一个**（窗口表同源 ⇒ 判据即产品的判据）
    using Xbar = axi4::AxiInterconnect4x4<32, 32, 4, riscv_full_soc::FullSocInterconnectMap>;

    __io(
        // ── 主口 m0 的请求面（**测试驱动** ⇒ 本组件的输入）──
        ch_in<ch_uint<32>> m0_awaddr{"m0_awaddr"};
        ch_in<ch_uint<4>>  m0_awid{"m0_awid"};
        ch_in<ch_uint<4>>  m0_awlen{"m0_awlen"};
        ch_in<ch_uint<3>>  m0_awsize{"m0_awsize"};
        ch_in<ch_uint<2>>  m0_awburst{"m0_awburst"};
        ch_in<ch_bool>     m0_awvalid{"m0_awvalid"};
        ch_in<ch_uint<32>> m0_wdata{"m0_wdata"};
        ch_in<ch_uint<4>>  m0_wid{"m0_wid"};
        ch_in<ch_uint<4>>  m0_wstrb{"m0_wstrb"};
        ch_in<ch_bool>     m0_wlast{"m0_wlast"};
        ch_in<ch_bool>     m0_wvalid{"m0_wvalid"};
        ch_in<ch_bool>     m0_bready{"m0_bready"};
        ch_in<ch_uint<32>> m0_araddr{"m0_araddr"};
        ch_in<ch_uint<4>>  m0_arid{"m0_arid"};
        ch_in<ch_uint<4>>  m0_arlen{"m0_arlen"};
        ch_in<ch_uint<3>>  m0_arsize{"m0_arsize"};
        ch_in<ch_uint<2>>  m0_arburst{"m0_arburst"};
        ch_in<ch_bool>     m0_arvalid{"m0_arvalid"};
        ch_in<ch_bool>     m0_rready{"m0_rready"};

        // ── 主口 m0 的响应面（**观测** ⇒ 本组件的输出）──
        ch_out<ch_bool>     m0_awready{"m0_awready"};
        ch_out<ch_bool>     m0_wready{"m0_wready"};
        ch_out<ch_uint<4>>  m0_bid{"m0_bid"};
        ch_out<ch_uint<2>>  m0_bresp{"m0_bresp"};
        ch_out<ch_bool>     m0_bvalid{"m0_bvalid"};
        ch_out<ch_bool>     m0_arready{"m0_arready"};
        ch_out<ch_uint<32>> m0_rdata{"m0_rdata"};
        ch_out<ch_uint<4>>  m0_rid{"m0_rid"};
        ch_out<ch_uint<2>>  m0_rresp{"m0_rresp"};
        ch_out<ch_bool>     m0_rlast{"m0_rlast"};
        ch_out<ch_bool>     m0_rvalid{"m0_rvalid"};

        // ── 从口的请求面（**观测**：哪一路被选中）──
        ch_out<ch_bool> s0_awvalid{"s0_awvalid"};
        ch_out<ch_bool> s0_wvalid{"s0_wvalid"};
        ch_out<ch_bool> s0_arvalid{"s0_arvalid"};
        ch_out<ch_bool> s1_awvalid{"s1_awvalid"};
        ch_out<ch_bool> s1_wvalid{"s1_wvalid"};
        ch_out<ch_bool> s1_arvalid{"s1_arvalid"};
        ch_out<ch_bool> s2_awvalid{"s2_awvalid"};
        ch_out<ch_bool> s2_wvalid{"s2_wvalid"};
        ch_out<ch_bool> s2_arvalid{"s2_arvalid"};
        ch_out<ch_bool> s3_awvalid{"s3_awvalid"};
        ch_out<ch_bool> s3_wvalid{"s3_wvalid"};
        ch_out<ch_bool> s3_arvalid{"s3_arvalid"};
    )

    InterconnectProbe(ch::Component *parent = nullptr,
                      const std::string &name = "interconnect_probe")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_layer<Xbar> xbar{"xbar", "AxiInterconnect4x4"};
        xbar.io().rst_n <<= ch_bool(true);   // 探针不测复位 ⇒ 恒不复位

        // ---- 主口 m0：探针的请求面 → 互连 ----
        xbar.io().m0_awaddr  <<= io().m0_awaddr;
        xbar.io().m0_awid    <<= io().m0_awid;
        xbar.io().m0_awlen   <<= io().m0_awlen;
        xbar.io().m0_awsize  <<= io().m0_awsize;
        xbar.io().m0_awburst <<= io().m0_awburst;
        xbar.io().m0_awvalid <<= io().m0_awvalid;
        xbar.io().m0_wdata   <<= io().m0_wdata;
        xbar.io().m0_wid     <<= io().m0_wid;
        xbar.io().m0_wstrb   <<= io().m0_wstrb;
        xbar.io().m0_wlast   <<= io().m0_wlast;
        xbar.io().m0_wvalid  <<= io().m0_wvalid;
        xbar.io().m0_bready  <<= io().m0_bready;
        xbar.io().m0_araddr  <<= io().m0_araddr;
        xbar.io().m0_arid    <<= io().m0_arid;
        xbar.io().m0_arlen   <<= io().m0_arlen;
        xbar.io().m0_arsize  <<= io().m0_arsize;
        xbar.io().m0_arburst <<= io().m0_arburst;
        xbar.io().m0_arvalid <<= io().m0_arvalid;
        xbar.io().m0_rready  <<= io().m0_rready;

        // ---- 主口 m0 的响应面：互连 → 探针 ----
        io().m0_awready <<= xbar.io().m0_awready;
        io().m0_wready  <<= xbar.io().m0_wready;
        io().m0_bid     <<= xbar.io().m0_bid;
        io().m0_bresp   <<= xbar.io().m0_bresp;
        io().m0_bvalid  <<= xbar.io().m0_bvalid;
        io().m0_arready <<= xbar.io().m0_arready;
        io().m0_rdata   <<= xbar.io().m0_rdata;
        io().m0_rid     <<= xbar.io().m0_rid;
        io().m0_rresp   <<= xbar.io().m0_rresp;
        io().m0_rlast   <<= xbar.io().m0_rlast;
        io().m0_rvalid  <<= xbar.io().m0_rvalid;

        // ---- 从口的请求面：互连 → 探针（**观测哪一路被选中**）----
        io().s0_awvalid <<= xbar.io().s0_awvalid;
        io().s0_wvalid  <<= xbar.io().s0_wvalid;
        io().s0_arvalid <<= xbar.io().s0_arvalid;
        io().s1_awvalid <<= xbar.io().s1_awvalid;
        io().s1_wvalid  <<= xbar.io().s1_wvalid;
        io().s1_arvalid <<= xbar.io().s1_arvalid;
        io().s2_awvalid <<= xbar.io().s2_awvalid;
        io().s2_wvalid  <<= xbar.io().s2_wvalid;
        io().s2_arvalid <<= xbar.io().s2_arvalid;
        io().s3_awvalid <<= xbar.io().s3_awvalid;
        io().s3_wvalid  <<= xbar.io().s3_wvalid;
        io().s3_arvalid <<= xbar.io().s3_arvalid;

        // ---- 未用的主口 m1 / m2 / m3：输入全 tie（与 SoC 侧同型）----
        xbar.io().m1_awaddr  <<= ch_uint<32>(0_d);
        xbar.io().m1_awid    <<= ch_uint<4>(0_d);
        xbar.io().m1_awlen   <<= ch_uint<4>(0_d);
        xbar.io().m1_awsize  <<= ch_uint<3>(0_d);
        xbar.io().m1_awburst <<= ch_uint<2>(0_d);
        xbar.io().m1_awvalid <<= ch_bool(false);
        xbar.io().m1_wdata   <<= ch_uint<32>(0_d);
        xbar.io().m1_wid     <<= ch_uint<4>(0_d);
        xbar.io().m1_wstrb   <<= ch_uint<4>(0_d);
        xbar.io().m1_wlast   <<= ch_bool(false);
        xbar.io().m1_wvalid  <<= ch_bool(false);
        xbar.io().m1_bready  <<= ch_bool(false);
        xbar.io().m1_araddr  <<= ch_uint<32>(0_d);
        xbar.io().m1_arid    <<= ch_uint<4>(0_d);
        xbar.io().m1_arlen   <<= ch_uint<4>(0_d);
        xbar.io().m1_arsize  <<= ch_uint<3>(0_d);
        xbar.io().m1_arburst <<= ch_uint<2>(0_d);
        xbar.io().m1_arvalid <<= ch_bool(false);
        xbar.io().m1_rready  <<= ch_bool(false);
        xbar.io().m2_awaddr  <<= ch_uint<32>(0_d);
        xbar.io().m2_awid    <<= ch_uint<4>(0_d);
        xbar.io().m2_awlen   <<= ch_uint<4>(0_d);
        xbar.io().m2_awsize  <<= ch_uint<3>(0_d);
        xbar.io().m2_awburst <<= ch_uint<2>(0_d);
        xbar.io().m2_awvalid <<= ch_bool(false);
        xbar.io().m2_wdata   <<= ch_uint<32>(0_d);
        xbar.io().m2_wid     <<= ch_uint<4>(0_d);
        xbar.io().m2_wstrb   <<= ch_uint<4>(0_d);
        xbar.io().m2_wlast   <<= ch_bool(false);
        xbar.io().m2_wvalid  <<= ch_bool(false);
        xbar.io().m2_bready  <<= ch_bool(false);
        xbar.io().m2_araddr  <<= ch_uint<32>(0_d);
        xbar.io().m2_arid    <<= ch_uint<4>(0_d);
        xbar.io().m2_arlen   <<= ch_uint<4>(0_d);
        xbar.io().m2_arsize  <<= ch_uint<3>(0_d);
        xbar.io().m2_arburst <<= ch_uint<2>(0_d);
        xbar.io().m2_arvalid <<= ch_bool(false);
        xbar.io().m2_rready  <<= ch_bool(false);
        xbar.io().m3_awaddr  <<= ch_uint<32>(0_d);
        xbar.io().m3_awid    <<= ch_uint<4>(0_d);
        xbar.io().m3_awlen   <<= ch_uint<4>(0_d);
        xbar.io().m3_awsize  <<= ch_uint<3>(0_d);
        xbar.io().m3_awburst <<= ch_uint<2>(0_d);
        xbar.io().m3_awvalid <<= ch_bool(false);
        xbar.io().m3_wdata   <<= ch_uint<32>(0_d);
        xbar.io().m3_wid     <<= ch_uint<4>(0_d);
        xbar.io().m3_wstrb   <<= ch_uint<4>(0_d);
        xbar.io().m3_wlast   <<= ch_bool(false);
        xbar.io().m3_wvalid  <<= ch_bool(false);
        xbar.io().m3_bready  <<= ch_bool(false);
        xbar.io().m3_araddr  <<= ch_uint<32>(0_d);
        xbar.io().m3_arid    <<= ch_uint<4>(0_d);
        xbar.io().m3_arlen   <<= ch_uint<4>(0_d);
        xbar.io().m3_arsize  <<= ch_uint<3>(0_d);
        xbar.io().m3_arburst <<= ch_uint<2>(0_d);
        xbar.io().m3_arvalid <<= ch_bool(false);
        xbar.io().m3_rready  <<= ch_bool(false);

        // ---- 从口的响应面：**一律 tie 0**（无应答 ⇒ 「已映射」只表现为「某路被选中」）----
        // ⚠️ **位宽 MUST 逐口对齐**（ID = 4 位 · 响应码 = 2 位 · 数据 = 32 位）——
        //    平铺仿真对位宽不敏感 ⇒ 位宽错只在**产物面**（Verilator WIDTHEXPAND）暴露。
        xbar.io().s0_awready <<= ch_bool(false);
        xbar.io().s0_wready  <<= ch_bool(false);
        xbar.io().s0_bid     <<= ch_uint<4>(0_d);
        xbar.io().s0_bresp   <<= ch_uint<2>(0_d);
        xbar.io().s0_bvalid  <<= ch_bool(false);
        xbar.io().s0_arready <<= ch_bool(false);
        xbar.io().s0_rdata   <<= ch_uint<32>(0_d);
        xbar.io().s0_rid     <<= ch_uint<4>(0_d);
        xbar.io().s0_rresp   <<= ch_uint<2>(0_d);
        xbar.io().s0_rlast   <<= ch_bool(false);
        xbar.io().s0_rvalid  <<= ch_bool(false);
        xbar.io().s1_awready <<= ch_bool(false);
        xbar.io().s1_wready  <<= ch_bool(false);
        xbar.io().s1_bid     <<= ch_uint<4>(0_d);
        xbar.io().s1_bresp   <<= ch_uint<2>(0_d);
        xbar.io().s1_bvalid  <<= ch_bool(false);
        xbar.io().s1_arready <<= ch_bool(false);
        xbar.io().s1_rdata   <<= ch_uint<32>(0_d);
        xbar.io().s1_rid     <<= ch_uint<4>(0_d);
        xbar.io().s1_rresp   <<= ch_uint<2>(0_d);
        xbar.io().s1_rlast   <<= ch_bool(false);
        xbar.io().s1_rvalid  <<= ch_bool(false);
        xbar.io().s2_awready <<= ch_bool(false);
        xbar.io().s2_wready  <<= ch_bool(false);
        xbar.io().s2_bid     <<= ch_uint<4>(0_d);
        xbar.io().s2_bresp   <<= ch_uint<2>(0_d);
        xbar.io().s2_bvalid  <<= ch_bool(false);
        xbar.io().s2_arready <<= ch_bool(false);
        xbar.io().s2_rdata   <<= ch_uint<32>(0_d);
        xbar.io().s2_rid     <<= ch_uint<4>(0_d);
        xbar.io().s2_rresp   <<= ch_uint<2>(0_d);
        xbar.io().s2_rlast   <<= ch_bool(false);
        xbar.io().s2_rvalid  <<= ch_bool(false);
        xbar.io().s3_awready <<= ch_bool(false);
        xbar.io().s3_wready  <<= ch_bool(false);
        xbar.io().s3_bid     <<= ch_uint<4>(0_d);
        xbar.io().s3_bresp   <<= ch_uint<2>(0_d);
        xbar.io().s3_bvalid  <<= ch_bool(false);
        xbar.io().s3_arready <<= ch_bool(false);
        xbar.io().s3_rdata   <<= ch_uint<32>(0_d);
        xbar.io().s3_rid     <<= ch_uint<4>(0_d);
        xbar.io().s3_rresp   <<= ch_uint<2>(0_d);
        xbar.io().s3_rlast   <<= ch_bool(false);
        xbar.io().s3_rvalid  <<= ch_bool(false);
    }
};

}  // namespace full_probe

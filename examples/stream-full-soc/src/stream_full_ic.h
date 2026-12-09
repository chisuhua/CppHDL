#pragma once
// examples/stream-full-soc/src/stream_full_ic.h
//
// **StreamFullIc** —— stream-bus 产品线的互连薄 wrapper（ADR-087 D3.1 · ADR-088 D4）。
//
// 形态（T0 spike 实证 · 设计 §7）：
//   · `__io` 内含全部 (M,S) 腿的**端口结构体**（具名前缀 `m0_/m1_/axil_/itcm_/dtcm_/l2_/dma_`）
//     + 根级 `rst_n` ⇒ 端口命名 / rst_n 接线 / 必需端口登记等文本护栏**逐根可见**；
//   · describe() 内：腿端口 → `Full*Signals`（Full 腿 `FullAdapter` · Lite 腿 `LiteAdapter`）
//     → `EngineMS::build(ma, sa, desc, rst_n)` → signals 回绑腿输出侧；
//   · **时序铁律**：input 侧 MUST 在 build 前（signals `=` 是节点 rebind），
//     output 侧 MUST 在 build 后（读 `fs.x.impl()` 取 rebind 后的终节点）。
//
// ⚠️ 本组件 MUST 以 `ch::ch_layer<StreamFullIc>` 实例化（父层驱动其 `__io` 腿端口；
//   `ch_module` 子件端口不可由父层驱动 —— legacy SoC 同源教训）。
// ⚠️ 引擎零行为改动：仅消费其既有 `build` 签名 + `kS` 编译期常量（N==S 断言在
//   `stream_full_soc_map.h`）。
// ⚠️ rst_n 语义：本层**不再取反**——父层（SoC 顶层）单次 `rst_n <<= !ext_rst` 后传入
//   （ADR-088 D6 链路口径；本层 `rst_n` 直接喂 `build`，与全部 slave 同窗复位 · I3）。

#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_full.h"
#include "axi4/stream_interconnect_lite.h"
#include "axi4/stream_interconnect_s6.h"
#include "stream_full_soc_map.h"

#include "ch.hpp"
#include "component.h"

#include <array>

namespace stream_full_soc {

using namespace ch::core;

// ── 产品面 Lite 腿（prot = **2 位**，与 Rv32iFullCoreTop.axil_* / AxiDmaLiteRegs 逐位同宽）──
// ⚠️ 库层 `LiteMasterPorts/LiteSlavePorts` 的 prot 是 3 位 ⇒ 直连会在层次化发射器上产生
//   sibling 跨宽边（ADR-060 W1 拒收 · 实测）⇒ 产品面用本结构，**位宽转换吸收进 wrapper 内部**
//   （fs.awprot = ch_uint<3>(端口.impl()) 读自身端口 = 合法 landing net · ADR-066 判据 1）。
//   MMIO 语义无损：引擎/LiteAdapter 侧 prot 无消费者（`if constexpr(requires)` 守卫）。
template <unsigned AW, unsigned DW, unsigned NB>
struct AxilMasterFace {
    ch_in<ch_uint<AW>> awaddr;  ch_in<ch_uint<2>> awprot;  ch_in<ch_bool> awvalid;
    ch_out<ch_bool> awready;
    ch_in<ch_uint<DW>> wdata;   ch_in<ch_uint<NB>> wstrb;  ch_in<ch_bool> wvalid;
    ch_out<ch_bool> wready;
    ch_out<ch_uint<2>> bresp;   ch_out<ch_bool> bvalid;    ch_in<ch_bool> bready;
    ch_in<ch_uint<AW>> araddr;  ch_in<ch_uint<2>> arprot;  ch_in<ch_bool> arvalid;
    ch_out<ch_bool> arready;
    ch_out<ch_uint<DW>> rdata;  ch_out<ch_uint<2>> rresp;  ch_out<ch_bool> rvalid;
    ch_in<ch_bool> rready;
    explicit AxilMasterFace(const std::string &p)
        : awaddr{p + "awaddr"}, awprot{p + "awprot"}, awvalid{p + "awvalid"},
          awready{p + "awready"}, wdata{p + "wdata"}, wstrb{p + "wstrb"},
          wvalid{p + "wvalid"}, wready{p + "wready"}, bresp{p + "bresp"},
          bvalid{p + "bvalid"}, bready{p + "bready"}, araddr{p + "araddr"},
          arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"},
          rready{p + "rready"} {}
};

template <unsigned AW, unsigned DW, unsigned NB>
struct AxilSlaveFace {
    ch_out<ch_uint<AW>> awaddr;  ch_out<ch_uint<2>> awprot;  ch_out<ch_bool> awvalid;
    ch_in<ch_bool> awready;
    ch_out<ch_uint<DW>> wdata;   ch_out<ch_uint<NB>> wstrb;  ch_out<ch_bool> wvalid;
    ch_in<ch_bool> wready;
    ch_in<ch_uint<2>> bresp;     ch_in<ch_bool> bvalid;      ch_out<ch_bool> bready;
    ch_out<ch_uint<AW>> araddr;  ch_out<ch_uint<2>> arprot;  ch_out<ch_bool> arvalid;
    ch_in<ch_bool> arready;
    ch_in<ch_uint<DW>> rdata;    ch_in<ch_uint<2>> rresp;    ch_in<ch_bool> rvalid;
    ch_out<ch_bool> rready;
    explicit AxilSlaveFace(const std::string &p)
        : awaddr{p + "awaddr"}, awprot{p + "awprot"}, awvalid{p + "awvalid"},
          awready{p + "awready"}, wdata{p + "wdata"}, wstrb{p + "wstrb"},
          wvalid{p + "wvalid"}, wready{p + "wready"}, bresp{p + "bresp"},
          bvalid{p + "bvalid"}, bready{p + "bready"}, araddr{p + "araddr"},
          arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"},
          rready{p + "rready"} {}
};

/// AxilMasterFace ↔ FullMasterSignals（照 LiteAdapter 时序纪律：inputs build 前 / outputs build 后）
template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct AxilLegAdapter {
    using LFA = AxilMasterFace<AW, DW, NB>;
    static void master_in(LFA &lp, axi4::FullMasterSignals<AW, IDW, DW, NB> &fs) {
        fs.awaddr = ch_uint<AW>(lp.awaddr.impl());
        fs.awid = ch_uint<IDW>(0_d); fs.awlen = ch_uint<4>(0_d);
        fs.awsize = kSize(); fs.awburst = kIncr();
        fs.awprot = ch_uint<3>(lp.awprot.impl());   // 2→3 位宽转换在 wrapper 内（合法）
        fs.awvalid = ch_bool(lp.awvalid.impl());
        fs.wdata = ch_uint<DW>(lp.wdata.impl()); fs.wid = ch_uint<IDW>(0_d);
        fs.wstrb = ch_uint<NB>(lp.wstrb.impl()); fs.wlast = ch_bool(true);
        fs.wvalid = ch_bool(lp.wvalid.impl());
        fs.bready = ch_bool(lp.bready.impl());
        fs.araddr = ch_uint<AW>(lp.araddr.impl()); fs.arid = ch_uint<IDW>(0_d);
        fs.arlen = ch_uint<4>(0_d); fs.arsize = kSize(); fs.arburst = kIncr();
        fs.arprot = ch_uint<3>(lp.arprot.impl());
        fs.arvalid = ch_bool(lp.arvalid.impl());
        fs.rready = ch_bool(lp.rready.impl());
    }
    static void master_out(LFA &lp, axi4::FullMasterSignals<AW, IDW, DW, NB> &fs) {
        lp.awready <<= ch_bool(fs.awready.impl());
        lp.wready <<= ch_bool(fs.wready.impl());
        lp.bresp <<= ch_uint<2>(fs.bresp.impl());      // 3→2 由 signals 值恒 ≤3（DECERR/OKAY）截回
        lp.bvalid <<= ch_bool(fs.bvalid.impl());
        lp.arready <<= ch_bool(fs.arready.impl());
        lp.rdata <<= ch_uint<DW>(fs.rdata.impl());
        lp.rresp <<= ch_uint<2>(fs.rresp.impl());
        lp.rvalid <<= ch_bool(fs.rvalid.impl());
    }
    static void slave_in(AxilSlaveFace<AW, DW, NB> &lp, axi4::FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        fs.awready = ch_bool(lp.awready.impl());
        fs.wready = ch_bool(lp.wready.impl());
        fs.bid = ch_uint<IDW>(0_d);
        fs.bresp = ch_uint<2>(lp.bresp.impl());   // 读 2-bit 端口 → signals 的 ch_uint<2> 同宽
        fs.bvalid = ch_bool(lp.bvalid.impl());
        fs.arready = ch_bool(lp.arready.impl());
        fs.rdata = ch_uint<DW>(lp.rdata.impl());
        fs.rid = ch_uint<IDW>(0_d);
        fs.rresp = ch_uint<2>(lp.rresp.impl());
        fs.rlast = ch_bool(true);  // Lite 单拍
        fs.rvalid = ch_bool(lp.rvalid.impl());
    }
    static void slave_out(AxilSlaveFace<AW, DW, NB> &lp, axi4::FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        lp.awaddr <<= ch_uint<AW>(fs.awaddr.impl());
        lp.awprot <<= ch::core::bits<1, 0>(fs.awprot);   // 3→2 显式 slice（禁隐式截断）
        lp.awvalid <<= ch_bool(fs.awvalid.impl());
        lp.wdata <<= ch_uint<DW>(fs.wdata.impl());
        lp.wstrb <<= ch_uint<NB>(fs.wstrb.impl());
        lp.wvalid <<= ch_bool(fs.wvalid.impl());
        lp.bready <<= ch_bool(fs.bready.impl());
        lp.araddr <<= ch_uint<AW>(fs.araddr.impl());
        lp.arprot <<= ch::core::bits<1, 0>(fs.arprot);
        lp.arvalid <<= ch_bool(fs.arvalid.impl());
        lp.rready <<= ch_bool(fs.rready.impl());
    }

private:
    static ch_uint<3> kSize() {
        return ch_uint<3>(static_cast<uint64_t>([] { unsigned w = DW / 8, r = 0;
            while (w > 1) { w >>= 1; ++r; } return r; }()));
    }
    static ch_uint<2> kIncr() { return ch_uint<2>(1_d); }
};

/// M=3 {m0=D-L1 腿 · m1=I 腿(mux s 面) · m2=axil(MMIO) Lite 腿}
/// S=4 {s0=I-TCM · s1=D-TCM · s2=L2 · s3=AxiDmaLiteRegs Lite 从腿}
/// 位宽：AW=32 · IDW=4 · DW=32 · NB=4（与 StreamFullSocEngine/表同源）
struct StreamFullIc : public ch::Component {
    using Adapter = axi4::FullAdapter<32, 4, 32, 4>;
    using Eng = StreamFullSocEngine;
    using MP = axi4::FullMasterPorts<32, 4, 32, 4>;
    using SP = axi4::FullSlavePorts<32, 4, 32, 4>;
    using LMF = AxilMasterFace<32, 32, 4>;
    using LSF = AxilSlaveFace<32, 32, 4>;
    using Leg = AxilLegAdapter<32, 4, 32, 4>;
    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"};
         MP m0{"m0_"}; MP m1{"m1_"}; LMF m2{"axil_"};
         SP s0{"itcm_"}; SP s1{"dtcm_"}; SP s2{"l2_"}; LSF s3{"dma_"};)

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── signals 局部（不进 __io：腿端口已提供文本护栏可见面）────────
        axi4::FullMasterSignals<32, 4, 32, 4> fd{}, fi{};
        axi4::FullMasterSignals<32, 4, 32, 4> faxil{};
        axi4::FullSlaveSignals<32, 4, 32, 4> sitcm{}, sdtcm{}, sl2{};
        axi4::FullSlaveSignals<32, 4, 32, 4> sdma{};

        // ── input 侧（build 前）──
        Adapter::master_in(io().m0, fd);
        Adapter::master_in(io().m1, fi);
        Leg::master_in(io().m2, faxil);
        Adapter::slave_in(io().s0, sitcm);
        Adapter::slave_in(io().s1, sdtcm);
        Adapter::slave_in(io().s2, sl2);
        Leg::slave_in(io().s3, sdma);
        std::array<axi4::FullMasterSignals<32, 4, 32, 4> *, 3> ma = {&fd, &fi, &faxil};
        std::array<axi4::FullSlaveSignals<32, 4, 32, 4> *, 4> sa = {&sitcm, &sdtcm, &sl2, &sdma};

        // ── 引擎装配（显式 rst_n · compliance AC12 义务：默认 true ≠ 复位安全）──
        Eng::build(ma, sa, StreamFullSocDesc{}, ch::core::ch_bool(io().rst_n.impl()));

        // ── output 侧（build 后）──
        Adapter::master_out(io().m0, fd);
        Adapter::master_out(io().m1, fi);
        Leg::master_out(io().m2, faxil);
        Adapter::slave_out(io().s0, sitcm);
        Adapter::slave_out(io().s1, sdtcm);
        Adapter::slave_out(io().s2, sl2);
        Leg::slave_out(io().s3, sdma);
    }

    StreamFullIc(ch::Component *parent = nullptr, const std::string &name = "stream_full_ic")
        : ch::Component(parent, name) {}
};

}  // namespace stream_full_soc

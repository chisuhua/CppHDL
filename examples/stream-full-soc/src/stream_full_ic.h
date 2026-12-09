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

/// M=3 {m0=D-L1 腿 · m1=I 腿(mux s 面) · m2=axil(MMIO) Lite 腿}
/// S=4 {s0=I-TCM · s1=D-TCM · s2=L2 · s3=AxiDmaLiteRegs Lite 从腿}
/// 位宽：AW=32 · IDW=4 · DW=32 · NB=4（与 StreamFullSocEngine/表同源）
struct StreamFullIc : public ch::Component {
    using Adapter = axi4::FullAdapter<32, 4, 32, 4>;
    using LAdapter = axi4::LiteAdapter<32, 4, 32, 4>;
    using Eng = StreamFullSocEngine;
    using MP = axi4::FullMasterPorts<32, 4, 32, 4>;
    using SP = axi4::FullSlavePorts<32, 4, 32, 4>;
    using LMP = axi4::LiteMasterPorts<32, 32, 4>;
    using LSP = axi4::LiteSlavePorts<32, 32, 4>;
    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"};
         MP m0{"m0_"}; MP m1{"m1_"}; LMP m2{"axil_"};
         SP s0{"itcm_"}; SP s1{"dtcm_"}; SP s2{"l2_"}; LSP s3{"dma_"};)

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
        LAdapter::master_in(io().m2, faxil);
        Adapter::slave_in(io().s0, sitcm);
        Adapter::slave_in(io().s1, sdtcm);
        Adapter::slave_in(io().s2, sl2);
        LAdapter::slave_in(io().s3, sdma);
        std::array<axi4::FullMasterSignals<32, 4, 32, 4> *, 3> ma = {&fd, &fi, &faxil};
        std::array<axi4::FullSlaveSignals<32, 4, 32, 4> *, 4> sa = {&sitcm, &sdtcm, &sl2, &sdma};

        // ── 引擎装配（显式 rst_n · compliance AC12 义务：默认 true ≠ 复位安全）──
        Eng::build(ma, sa, StreamFullSocDesc{}, ch::core::ch_bool(io().rst_n.impl()));

        // ── output 侧（build 后）──
        Adapter::master_out(io().m0, fd);
        Adapter::master_out(io().m1, fi);
        LAdapter::master_out(io().m2, faxil);
        Adapter::slave_out(io().s0, sitcm);
        Adapter::slave_out(io().s1, sdtcm);
        Adapter::slave_out(io().s2, sl2);
        LAdapter::slave_out(io().s3, sdma);
    }

    StreamFullIc(ch::Component *parent = nullptr, const std::string &name = "stream_full_ic")
        : ch::Component(parent, name) {}
};

}  // namespace stream_full_soc

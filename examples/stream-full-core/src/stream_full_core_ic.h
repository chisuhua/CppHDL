#pragma once
// examples/stream-full-core/src/stream_full_core_ic.h
//
// **StreamFullCoreIc** —— stream-bus 产品线 IP 级第二形态的互连薄 wrapper（ADR-090 D3）。
//
// 形态（与 `StreamFullIc`/`StreamMiniIc` 同型 · ADR-088 D4）：
//   · `__io` = 根级 `rst_n`(1) + `FullMasterPorts` `m0{"m0_"}`（D 腿）· `m1{"m1_"}`（I 腿）
//     + `FullSlavePorts` `itcm{"itcm_"}` · `dtcm{"dtcm_"}`（各 30 字段；`FullSlavePorts`
//     不含 `rst_n` —— slave 的 `rst_n` 由顶层以同一 `!ext_rst` 表达式单独驱动）；
//   · 引擎 = `EngineMS<2,2,32,4,32,4,StreamFullCoreDesc>` + `FullAdapter`（**无新适配器类型**）；
//   · inputs build 前 / outputs build 后（signals `=` 是节点 rebind）；
//   · 引擎/适配器零行为改动；本 wrapper **不**取反复位（父层 `rst_n <<= !ext_rst` 单次取反）。

#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_full.h"
#include "axi4/stream_interconnect_s6.h"
#include "stream_full_core_map.h"

#include "ch.hpp"
#include "component.h"

#include <array>

namespace stream_full_core {

using namespace ch::core;

struct StreamFullCoreIc : public ch::Component {
    using Adapter = axi4::FullAdapter<32, 4, 32, 4>;
    using Eng = StreamFullCoreEngine;
    using MP = axi4::FullMasterPorts<32, 4, 32, 4>;
    using SP = axi4::FullSlavePorts<32, 4, 32, 4>;

    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"};
         MP m0{"m0_"}; MP m1{"m1_"};
         SP itcm{"itcm_"}; SP dtcm{"dtcm_"};)

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── signals 局部（不进 __io：腿端口已提供文本护栏可见面）────────
        axi4::FullMasterSignals<32, 4, 32, 4> fd{}, fi{};
        axi4::FullSlaveSignals<32, 4, 32, 4> sitcm{}, sdtcm{};

        // ── input 侧（build 前）──
        Adapter::master_in(io().m0, fd);
        Adapter::master_in(io().m1, fi);
        Adapter::slave_in(io().itcm, sitcm);
        Adapter::slave_in(io().dtcm, sdtcm);
        std::array<axi4::FullMasterSignals<32, 4, 32, 4> *, 2> ma = {&fd, &fi};
        std::array<axi4::FullSlaveSignals<32, 4, 32, 4> *, 2> sa = {&sitcm, &sdtcm};

        // ── 引擎装配（显式 rst_n · 本层不再取反）──
        Eng::build(ma, sa, StreamFullCoreDesc{}, ch_bool(io().rst_n.impl()));

        // ── output 侧（build 后）──
        Adapter::master_out(io().m0, fd);
        Adapter::master_out(io().m1, fi);
        Adapter::slave_out(io().itcm, sitcm);
        Adapter::slave_out(io().dtcm, sdtcm);
    }

    StreamFullCoreIc(ch::Component *parent = nullptr,
                     const std::string &name = "stream_full_core_ic")
        : ch::Component(parent, name) {}
};

}  // namespace stream_full_core

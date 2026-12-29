#pragma once
// examples/interconnect/axi4_full/axi4_full_example_top.h
//
// AXI4 Full 新层适配器最小端到端示例（ADR-094 D1/D2 · ADR-095 D1）。
// 设计定义（**无 `main`**）：外部 AXI4 Full master（`m_*`）→ 本层适配器 →
// L1 MemMappedCore → 本层适配器 → 外部 AXI4 Full slave（`s_*`）。
// 端口具名平铺（ADR-042 D5）；`rst_n` 留 wrapper 根级；不使用旧 `include/axi4/**`。
#pragma once

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
#include "interconnect/window_desc.h"
#include <array>
#include <string>

namespace axi4_full_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

inline constexpr const char *kAxi4FullRootName = "top";

struct Axi4FullWinMap {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using FMP = Axi4FullMasterPorts<32, 4, 32, 4>;
using FSP = Axi4FullSlavePorts<32, 4, 32, 4>;
using FAdapter = Axi4FullAdapter<32, 4, 32, 4>;
using FMSig = MemMappedMasterSignals<32, 4, 32, 4>;
using FSSig = MemMappedSlaveSignals<32, 4, 32, 4>;

class Axi4FullExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; FMP m{"m_"}; FSP s{"s_"};)
    Axi4FullExampleTop(ch::Component *parent = nullptr,
                       const std::string &name = "axi4_full_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        FMSig raw, core, out;
        FAdapter::master_in(io().m, raw);
        typename FAdapter::template WSkid<1> wskid(io().m, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<32, 4, 32, 4> mgate(rst);
        ch_bool bad_rd = FAdapter::bad_rd(raw);
        ch_bool bad_wr = FAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);

        FSSig sraw, score, sout;
        FAdapter::slave_in(io().s, sraw);
        MemMappedSlaveErrGate<32, 4, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<FMSig *, 1> ma = {&core};
        std::array<FSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 4, 32, 4, Axi4FullWinMap>::build(
            ma, sa, Axi4FullWinMap{}, rst);

        mgate.gate_out(raw, core, out);
        FAdapter::master_out(io().m, out);
        FMSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m, skid_view);

        ch_bool sbad_rd = FAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = FAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        FAdapter::slave_out(io().s, sout);
    }
};

} // namespace axi4_full_example

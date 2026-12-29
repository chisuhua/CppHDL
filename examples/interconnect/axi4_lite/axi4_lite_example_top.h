#pragma once
// examples/interconnect/axi4_lite/axi4_lite_example_top.h
//
// AXI4-Lite 新层适配器最小端到端示例（ADR-094 D2 · ADR-095 D1）。
// 设计定义（**无 `main`**）；端口具名平铺；`rst_n` 留 wrapper 根级。
#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "interconnect/window_desc.h"
#include <array>
#include <string>

namespace axi4_lite_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

inline constexpr const char *kAxi4LiteRootName = "top";

struct Axi4LiteWinMap {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using LMP = Axi4LiteMasterPorts<32, 32, 4>;
using LSP = Axi4LiteSlavePorts<32, 32, 4>;
using LAdapter = Axi4LiteAdapter<32, 32, 4>;
using LMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using LSSig = MemMappedSlaveSignals<32, 1, 32, 4>;

class Axi4LiteExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; LMP m{"m_"}; LSP s{"s_"};)
    Axi4LiteExampleTop(ch::Component *parent = nullptr,
                       const std::string &name = "axi4_lite_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        LMSig raw, core, out;
        LAdapter::master_in(io().m, raw);
        typename LAdapter::template WSkid<1> wskid(io().m, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<32, 1, 32, 4> mgate(rst);
        ch_bool bad_rd = LAdapter::bad_rd(raw);
        ch_bool bad_wr = LAdapter::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);

        LSSig sraw, score, sout;
        LAdapter::slave_in(io().s, sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<LMSig *, 1> ma = {&core};
        std::array<LSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, Axi4LiteWinMap>::build(
            ma, sa, Axi4LiteWinMap{}, rst);

        mgate.gate_out(raw, core, out);
        LAdapter::master_out(io().m, out);
        LMSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m, skid_view);

        ch_bool sbad_rd = LAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = LAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        LAdapter::slave_out(io().s, sout);
    }
};

} // namespace axi4_lite_example

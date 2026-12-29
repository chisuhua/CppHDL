#pragma once
// examples/interconnect/wishbone_pipelined/wishbone_pipelined_example_top.h
// wishbone_pipelined 新层适配器最小端到端示例（ADR-094 · ADR-095 D1）。
// 设计定义（**无 `main`**）；端口具名平铺；`rst_n` 留 wrapper 根级。
#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_ports.h"
#include "interconnect/window_desc.h"
#include <array>
#include <string>

namespace wishbone_pipelined_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

inline constexpr const char *kWishbonePipelinedRootName = "top";

struct WishbonePipelinedWinMap {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using EXMP = WishbonePipelinedMasterPorts<32, 32, 4>;
using EXSP = WishbonePipelinedSlavePorts<32, 32, 4>;
using EXAdapter = WishbonePipelinedAdapter<32, 32, 4>;
using EXMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using EXSSig = MemMappedSlaveSignals<32, 1, 32, 4>;

class WishbonePipelinedExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; EXMP m{"m_"}; EXSP s{"s_"};)
    WishbonePipelinedExampleTop(ch::Component *parent = nullptr,
                    const std::string &name = "wishbone_pipelined_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        EXMSig ms;
        typename EXAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        EXSSig sraw, score, sout;
        typename EXAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<EXMSig *, 1> ma = {&ms};
        std::array<EXSSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, WishbonePipelinedWinMap>::build(ma, sa, WishbonePipelinedWinMap{}, rst);
        mside.drive_out(io().m, ms);
        ch_bool sbad_rd = EXAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = EXAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s, sout);
    }
};

} // namespace wishbone_pipelined_example

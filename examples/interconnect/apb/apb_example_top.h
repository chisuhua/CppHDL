#pragma once
// examples/interconnect/apb/apb_example_top.h
//
// APB 新层适配器最小端到端示例（ADR-094 D2 · ADR-095 D1）。
// APB 归 MemMapped 单拍（共享总线 · SETUP→ACCESS 两相 · 响应保持）。
// 设计定义（**无 `main`**）；端口具名平铺；`rst_n` 留 wrapper 根级。
#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/apb/apb_adapter.h"
#include "interconnect/proto/apb/apb_ports.h"
#include "interconnect/window_desc.h"
#include <array>
#include <string>

namespace apb_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

inline constexpr const char *kApbRootName = "top";

struct ApbWinMap {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using AMP = ApbMasterPorts<32, 32, 4>;
using ASP = ApbSlavePorts<32, 32, 4>;
using AAdapter = ApbAdapter<32, 32, 4>;
using AMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using ASSig = MemMappedSlaveSignals<32, 1, 32, 4>;

class ApbExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; AMP m{"m_"}; ASP s{"s_"};)
    ApbExampleTop(ch::Component *parent = nullptr,
                  const std::string &name = "apb_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        AMSig ms;
        typename AAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);

        ASSig sraw, score, sout;
        typename AAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<AMSig *, 1> ma = {&ms};
        std::array<ASSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, ApbWinMap>::build(ma, sa, ApbWinMap{}, rst);

        mside.drive_out(io().m, ms);
        ch_bool sbad_rd = AAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = AAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s, sout);
    }
};

} // namespace apb_example

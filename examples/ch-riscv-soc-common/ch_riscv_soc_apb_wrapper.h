#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_apb_wrapper.h
//
// APB 协议薄 wrapper（**组件级变体** · ADR-099 D1/D6）。
// 结构同 AXI4-Lite 薄 wrapper：canonical 从端侧接口 + ApbSlavePorts + 错误门；
// APB 适配器 slave 侧为两相 FSM（SETUP → ACCESS），故用 `SlaveSide`。
// · MUST NOT 实例化核 / fabric / cache
#include "ch_riscv_soc_compat.h"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/apb/apb_adapter.h"
#include "interconnect/proto/apb/apb_ports.h"
#include "ch_riscv_soc_port_wiring.h"

#include <string>
#include <type_traits>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

class ChRiscvSocApbWrapper : public ch::Component {
    using Adapter = ch::interconnect::proto::ApbAdapter<32, 32, 4>;
    using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<32, 1, 32, 4>;
    using CorePorts = ch::interconnect::canonical::MemMappedMasterPorts<32, 1, 32, 4>;
    using ApbPorts = ch::interconnect::proto::ApbSlavePorts<32, 32, 4>;

    static_assert(std::is_same_v<typename Adapter::SSig, SSig>,
                  "ch_riscv_soc_wrapper_idw_mismatch: APB adapter canonical IDW MUST be 1");

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        CorePorts core_side{"core_"};
        ApbPorts apb{"apb_"};
    )

    ChRiscvSocApbWrapper(ch::Component *parent = nullptr,
                         const std::string &name = "ch_riscv_soc_apb_wrapper")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        SSig sraw, score, sout;
        typename Adapter::SlaveSide sside(rst_n);
        sside.drive_core_in(sraw);
        ch::interconnect::MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst_n);
        sgate.prepare(score, sraw);

        // canonical 从端请求面 ← 本 wrapper 的 canonical 端口（请求入）
        detail::load_slave_request_fields_from_master_ports(score, io().core_side);

        const ch_bool sbad_rd = Adapter::slave_bad_rd(score);
        const ch_bool sbad_wr = Adapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().apb, sout);

        // canonical 应答面 → io().core_side 应答输出
        detail::drive_master_port_responses_from_slave_fields(score, io().core_side);
    }
};

} // namespace ch::ch_riscv_soc

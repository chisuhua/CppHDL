#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_axi4_lite_wrapper.h
//
// AXI4-Lite 协议薄 wrapper（**产品面** · ADR-099 D1/D6）。
// · canonical 侧 = 从端侧接口（请求入 / 应答出）
// · 协议侧     = Axi4LiteSlavePorts（SoC 作主端 ⇒ 请求 ch_out）
// · MUST NOT 实例化核 / fabric / cache
#include "ch_riscv_soc_compat.h"
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "ch_riscv_soc_port_wiring.h"

#include <string>
#include <type_traits>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

class ChRiscvSocAxi4LiteWrapper : public ch::Component {
    using Adapter = ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>;
    using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<32, 1, 32, 4>;
    using CorePorts = ch::interconnect::canonical::MemMappedMasterPorts<32, 1, 32, 4>;
    using AxiPorts = ch::interconnect::proto::Axi4LiteSlavePorts<32, 32, 4>;

    static_assert(std::is_same_v<typename Adapter::SSig, SSig>,
                  "ch_riscv_soc_wrapper_idw_mismatch: AXI4-Lite adapter canonical IDW MUST be 1");

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        CorePorts core_side{"core_"};
        AxiPorts axi{"axi_"};
    )

    ChRiscvSocAxi4LiteWrapper(ch::Component *parent = nullptr,
                              const std::string &name = "ch_riscv_soc_axi4_lite_wrapper")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        SSig sraw, score, sout;
        Adapter::slave_in(io().axi, sraw);
        ch::interconnect::MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst_n);
        sgate.prepare(score, sraw);

        // canonical 从端请求面 ← 本 wrapper 的 canonical 端口（请求入）
        detail::load_slave_request_fields_from_master_ports(score, io().core_side);

        const ch_bool sbad_rd = Adapter::slave_bad_rd(score);
        const ch_bool sbad_wr = Adapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        Adapter::slave_out(io().axi, sout);

        // canonical 应答面 → io().core_side 应答输出
        detail::drive_master_port_responses_from_slave_fields(score, io().core_side);
    }
};

} // namespace ch::ch_riscv_soc

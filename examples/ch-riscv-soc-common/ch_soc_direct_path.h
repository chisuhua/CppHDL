#pragma once
// examples/ch-riscv-soc-common/ch_soc_direct_path.h
//
// cache 接缝的 **mini 变体**（ADR-099 D3）：字段逐字直通组件。
// 端口面与 `include/ch-cache/ch_stream_d_cache.h` **逐字同型**
// （`rst_n` + `up` = MemMappedMasterPorts + `down` = MemMappedSlavePorts）。
// ⚠ 不得命名为 shim / passthrough_stub（ADR-098 D4）。
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"

#include <string>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChSocDirectPath : public ch::Component {
    using UpPorts = ch::interconnect::canonical::MemMappedMasterPorts<AW, IDW, DW, SW>;
    using DownPorts = ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        UpPorts up{"up_"};        // 从端侧：收请求 / 发应答
        DownPorts down{"down_"};  // 主端侧：发请求 / 收应答
    )

    ChSocDirectPath(ch::Component *parent = nullptr,
                    const std::string &name = "ch_soc_direct_path")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 字段逐字直通（请求面 up→down · 应答面 down→up）
        io().down.rd_req_addr <<= ch_uint<AW>(io().up.rd_req_addr.impl());
        io().down.rd_req_opcode <<= ch_uint<4>(io().up.rd_req_opcode.impl());
        io().down.rd_req_size <<= ch_uint<3>(io().up.rd_req_size.impl());
        io().down.rd_req_len <<= ch_uint<4>(io().up.rd_req_len.impl());
        io().down.rd_req_burst <<= ch_uint<2>(io().up.rd_req_burst.impl());
        io().down.rd_req_id <<= ch_uint<IDW>(io().up.rd_req_id.impl());
        io().down.rd_req_valid <<= ch_bool(io().up.rd_req_valid.impl());
        io().up.rd_req_ready <<= ch_bool(io().down.rd_req_ready.impl());

        io().up.rd_beat_data <<= ch_uint<DW>(io().down.rd_beat_data.impl());
        io().up.rd_beat_resp <<= ch_uint<3>(io().down.rd_beat_resp.impl());
        io().up.rd_beat_corrupt <<= ch_bool(io().down.rd_beat_corrupt.impl());
        io().up.rd_beat_id <<= ch_uint<IDW>(io().down.rd_beat_id.impl());
        io().up.rd_beat_last <<= ch_bool(io().down.rd_beat_last.impl());
        io().up.rd_beat_valid <<= ch_bool(io().down.rd_beat_valid.impl());
        io().down.rd_beat_ready <<= ch_bool(io().up.rd_beat_ready.impl());

        io().down.wr_addr_addr <<= ch_uint<AW>(io().up.wr_addr_addr.impl());
        io().down.wr_addr_opcode <<= ch_uint<4>(io().up.wr_addr_opcode.impl());
        io().down.wr_addr_size <<= ch_uint<3>(io().up.wr_addr_size.impl());
        io().down.wr_addr_len <<= ch_uint<4>(io().up.wr_addr_len.impl());
        io().down.wr_addr_burst <<= ch_uint<2>(io().up.wr_addr_burst.impl());
        io().down.wr_addr_id <<= ch_uint<IDW>(io().up.wr_addr_id.impl());
        io().down.wr_addr_valid <<= ch_bool(io().up.wr_addr_valid.impl());
        io().up.wr_addr_ready <<= ch_bool(io().down.wr_addr_ready.impl());

        io().down.wr_beat_data <<= ch_uint<DW>(io().up.wr_beat_data.impl());
        io().down.wr_beat_wstrb <<= ch_uint<SW>(io().up.wr_beat_wstrb.impl());
        io().down.wr_beat_last <<= ch_bool(io().up.wr_beat_last.impl());
        io().down.wr_beat_valid <<= ch_bool(io().up.wr_beat_valid.impl());
        io().up.wr_beat_ready <<= ch_bool(io().down.wr_beat_ready.impl());

        io().up.wr_resp_resp <<= ch_uint<3>(io().down.wr_resp_resp.impl());
        io().up.wr_resp_corrupt <<= ch_bool(io().down.wr_resp_corrupt.impl());
        io().up.wr_resp_id <<= ch_uint<IDW>(io().down.wr_resp_id.impl());
        io().up.wr_resp_valid <<= ch_bool(io().down.wr_resp_valid.impl());
        io().down.wr_resp_ready <<= ch_bool(io().up.wr_resp_ready.impl());
    }
};

} // namespace ch::ch_riscv_soc

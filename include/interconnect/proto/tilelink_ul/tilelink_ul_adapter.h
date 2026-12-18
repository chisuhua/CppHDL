#pragma once
// ────────────────────────────────────────────────────────────────
// proto/tilelink_ul/tilelink_ul_adapter.h —— tilelink_ul ↔ MemMapped（L2）
// 实现见 `proto/tilelink_mm_core.h`（MULTI_BEAT=false）；ADR-094 D2/D2b/§6.1/§6.3/§6.4。
// 闭集拒收：表外 A opcode / 非法 a_size / 非对齐 ⇒ `Denied`（TL 线 `d_denied=1`）。
// ────────────────────────────────────────────────────────────────
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/proto/tilelink_mm_core.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_ports.h"

namespace ch::interconnect::proto {

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkUlAdapter
    : TileLinkMmCore<TileLinkUlMasterPorts<AW, IDW, DW, SW>,
                     TileLinkUlSlavePorts<AW, IDW, DW, SW>, AW, IDW, DW, SW, false> {
    using Base = TileLinkMmCore<TileLinkUlMasterPorts<AW, IDW, DW, SW>,
                                TileLinkUlSlavePorts<AW, IDW, DW, SW>, AW, IDW, DW, SW, false>;
    using MP = TileLinkUlMasterPorts<AW, IDW, DW, SW>;
    using SP = TileLinkUlSlavePorts<AW, IDW, DW, SW>;
    using MSig = typename Base::MSig;
    using SSig = typename Base::SSig;
    using MasterSide = typename Base::MasterSide;
    using SlaveSide = typename Base::SlaveSide;
    static ch_bool slave_bad_rd(const SSig &s) { return Base::slave_bad_rd(s); }
    static ch_bool slave_bad_wr(const SSig &s) { return Base::slave_bad_wr(s); }
};

} // namespace ch::interconnect::proto

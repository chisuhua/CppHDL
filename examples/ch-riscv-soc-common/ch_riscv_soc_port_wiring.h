#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_port_wiring.h
//
// 装配层内部接线助手：canonical Ports 结构体 ↔ `MemMapped*Signals` / 对端 Ports。
// ⚠️ 仅字段搬运 · 不含任何协议语义（协议名只出现在协议薄 wrapper）。
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"

namespace ch::ch_riscv_soc {
namespace detail {

using ch::core::ch_bool;
using ch::core::ch_uint;
namespace canonical = ch::interconnect::canonical;

/// 把「本端为 slave 侧端口」（请求 ch_out / 应答 ch_in）接到「对端为 master 侧端口」。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void wire_slave_ports_to_master_ports(
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &s,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &m) {
    // 请求：s（out）→ m（in）
    m.rd_req_addr <<= ch_uint<AW>(s.rd_req_addr.impl());
    m.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(s.rd_req_opcode.impl());
    m.rd_req_size <<= ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl());
    m.rd_req_len <<= ch_uint<canonical::kLenWidth>(s.rd_req_len.impl());
    m.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(s.rd_req_burst.impl());
    m.rd_req_id <<= ch_uint<IDW>(s.rd_req_id.impl());
    m.rd_req_valid <<= ch_bool(s.rd_req_valid.impl());
    m.rd_beat_ready <<= ch_bool(s.rd_beat_ready.impl());
    m.wr_addr_addr <<= ch_uint<AW>(s.wr_addr_addr.impl());
    m.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(s.wr_addr_opcode.impl());
    m.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl());
    m.wr_addr_len <<= ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl());
    m.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(s.wr_addr_burst.impl());
    m.wr_addr_id <<= ch_uint<IDW>(s.wr_addr_id.impl());
    m.wr_addr_valid <<= ch_bool(s.wr_addr_valid.impl());
    m.wr_beat_data <<= ch_uint<DW>(s.wr_beat_data.impl());
    m.wr_beat_wstrb <<= ch_uint<SW>(s.wr_beat_wstrb.impl());
    m.wr_beat_last <<= ch_bool(s.wr_beat_last.impl());
    m.wr_beat_valid <<= ch_bool(s.wr_beat_valid.impl());
    m.wr_resp_ready <<= ch_bool(s.wr_resp_ready.impl());
    // 应答：m（out）→ s（in）
    s.rd_req_ready <<= ch_bool(m.rd_req_ready.impl());
    s.rd_beat_data <<= ch_uint<DW>(m.rd_beat_data.impl());
    s.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(m.rd_beat_resp.impl());
    s.rd_beat_corrupt <<= ch_bool(m.rd_beat_corrupt.impl());
    s.rd_beat_id <<= ch_uint<IDW>(m.rd_beat_id.impl());
    s.rd_beat_last <<= ch_bool(m.rd_beat_last.impl());
    s.rd_beat_valid <<= ch_bool(m.rd_beat_valid.impl());
    s.wr_addr_ready <<= ch_bool(m.wr_addr_ready.impl());
    s.wr_beat_ready <<= ch_bool(m.wr_beat_ready.impl());
    s.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(m.wr_resp_resp.impl());
    s.wr_resp_corrupt <<= ch_bool(m.wr_resp_corrupt.impl());
    s.wr_resp_id <<= ch_uint<IDW>(m.wr_resp_id.impl());
    s.wr_resp_valid <<= ch_bool(m.wr_resp_valid.impl());
}

/// 同向 pass-through：把内部 slave 侧端口（`inner`）透传到外露的 slave 侧端口
/// （`outer`）。两侧方向一致：请求 outer←inner · 应答/ready inner←outer。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void pass_slave_ports(
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &inner,
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &outer) {
    // 请求 out（inner 驱动 → outer 输出）
    outer.rd_req_addr <<= ch_uint<AW>(inner.rd_req_addr.impl());
    outer.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(inner.rd_req_opcode.impl());
    outer.rd_req_size <<= ch_uint<canonical::kSizeWidth>(inner.rd_req_size.impl());
    outer.rd_req_len <<= ch_uint<canonical::kLenWidth>(inner.rd_req_len.impl());
    outer.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(inner.rd_req_burst.impl());
    outer.rd_req_id <<= ch_uint<IDW>(inner.rd_req_id.impl());
    outer.rd_req_valid <<= ch_bool(inner.rd_req_valid.impl());
    outer.rd_beat_ready <<= ch_bool(inner.rd_beat_ready.impl());
    outer.wr_addr_addr <<= ch_uint<AW>(inner.wr_addr_addr.impl());
    outer.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(inner.wr_addr_opcode.impl());
    outer.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(inner.wr_addr_size.impl());
    outer.wr_addr_len <<= ch_uint<canonical::kLenWidth>(inner.wr_addr_len.impl());
    outer.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(inner.wr_addr_burst.impl());
    outer.wr_addr_id <<= ch_uint<IDW>(inner.wr_addr_id.impl());
    outer.wr_addr_valid <<= ch_bool(inner.wr_addr_valid.impl());
    outer.wr_beat_data <<= ch_uint<DW>(inner.wr_beat_data.impl());
    outer.wr_beat_wstrb <<= ch_uint<SW>(inner.wr_beat_wstrb.impl());
    outer.wr_beat_last <<= ch_bool(inner.wr_beat_last.impl());
    outer.wr_beat_valid <<= ch_bool(inner.wr_beat_valid.impl());
    outer.wr_resp_ready <<= ch_bool(inner.wr_resp_ready.impl());
    // 应答 in（outer 输入 → inner 输入）
    inner.rd_req_ready <<= ch_bool(outer.rd_req_ready.impl());
    inner.rd_beat_data <<= ch_uint<DW>(outer.rd_beat_data.impl());
    inner.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(outer.rd_beat_resp.impl());
    inner.rd_beat_corrupt <<= ch_bool(outer.rd_beat_corrupt.impl());
    inner.rd_beat_id <<= ch_uint<IDW>(outer.rd_beat_id.impl());
    inner.rd_beat_last <<= ch_bool(outer.rd_beat_last.impl());
    inner.rd_beat_valid <<= ch_bool(outer.rd_beat_valid.impl());
    inner.wr_addr_ready <<= ch_bool(outer.wr_addr_ready.impl());
    inner.wr_beat_ready <<= ch_bool(outer.wr_beat_ready.impl());
    inner.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(outer.wr_resp_resp.impl());
    inner.wr_resp_corrupt <<= ch_bool(outer.wr_resp_corrupt.impl());
    inner.wr_resp_id <<= ch_uint<IDW>(outer.wr_resp_id.impl());
    inner.wr_resp_valid <<= ch_bool(outer.wr_resp_valid.impl());
}

/// 同向 pass-through（**给片上从端用的字对齐视图**）：
/// · 读请求地址按字对齐（低 2 位清 0）—— RV32I `LB/LH/LW` 的字节/半字偏移由 CPU 侧
///   lane 选择与 `mask` 承担（ADR-096 R4），而 `ch-dev` 从端按 D4 拒绝未对齐请求；
/// · 写请求：**部分写**（`wr_beat_wstrb != 全 1`，即 `SB/SH`）同样清低 2 位
///   （列由 `wstrb` 选道）；**整字写**保留原地址（未对齐整字写交给从端显式拒绝 ⇒
///   「未对齐写不触发 tohost」成立）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void pass_slave_ports_aligned(
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &inner,
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &outer) {
    const ch_uint<AW> word_mask = ch_uint<AW>(~static_cast<uint64_t>(DW / 8 - 1));
    const ch_uint<SW> all_lanes = ch_uint<SW>((uint64_t{1} << SW) - 1);
    const ch_uint<AW> r_addr = ch_uint<AW>(inner.rd_req_addr.impl());
    const ch_uint<AW> w_addr = ch_uint<AW>(inner.wr_addr_addr.impl());
    const ch_uint<SW> wstrb = ch_uint<SW>(inner.wr_beat_wstrb.impl());

    outer.rd_req_addr <<= ch_uint<AW>(r_addr & word_mask);
    outer.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(inner.rd_req_opcode.impl());
    outer.rd_req_size <<= ch_uint<canonical::kSizeWidth>(inner.rd_req_size.impl());
    outer.rd_req_len <<= ch_uint<canonical::kLenWidth>(inner.rd_req_len.impl());
    outer.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(inner.rd_req_burst.impl());
    outer.rd_req_id <<= ch_uint<IDW>(inner.rd_req_id.impl());
    outer.rd_req_valid <<= ch_bool(inner.rd_req_valid.impl());
    outer.rd_beat_ready <<= ch_bool(inner.rd_beat_ready.impl());
    outer.wr_addr_addr <<= ch::core::select(
        (wstrb == all_lanes), w_addr, ch_uint<AW>(w_addr & word_mask));
    outer.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(inner.wr_addr_opcode.impl());
    outer.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(inner.wr_addr_size.impl());
    outer.wr_addr_len <<= ch_uint<canonical::kLenWidth>(inner.wr_addr_len.impl());
    outer.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(inner.wr_addr_burst.impl());
    outer.wr_addr_id <<= ch_uint<IDW>(inner.wr_addr_id.impl());
    outer.wr_addr_valid <<= ch_bool(inner.wr_addr_valid.impl());
    outer.wr_beat_data <<= ch_uint<DW>(inner.wr_beat_data.impl());
    outer.wr_beat_wstrb <<= ch_uint<SW>(inner.wr_beat_wstrb.impl());
    outer.wr_beat_last <<= ch_bool(inner.wr_beat_last.impl());
    outer.wr_beat_valid <<= ch_bool(inner.wr_beat_valid.impl());
    outer.wr_resp_ready <<= ch_bool(inner.wr_resp_ready.impl());
    inner.rd_req_ready <<= ch_bool(outer.rd_req_ready.impl());
    inner.rd_beat_data <<= ch_uint<DW>(outer.rd_beat_data.impl());
    inner.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(outer.rd_beat_resp.impl());
    inner.rd_beat_corrupt <<= ch_bool(outer.rd_beat_corrupt.impl());
    inner.rd_beat_id <<= ch_uint<IDW>(outer.rd_beat_id.impl());
    inner.rd_beat_last <<= ch_bool(outer.rd_beat_last.impl());
    inner.rd_beat_valid <<= ch_bool(outer.rd_beat_valid.impl());
    inner.wr_addr_ready <<= ch_bool(outer.wr_addr_ready.impl());
    inner.wr_beat_ready <<= ch_bool(outer.wr_beat_ready.impl());
    inner.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(outer.wr_resp_resp.impl());
    inner.wr_resp_corrupt <<= ch_bool(outer.wr_resp_corrupt.impl());
    inner.wr_resp_id <<= ch_uint<IDW>(outer.wr_resp_id.impl());
    inner.wr_resp_valid <<= ch_bool(outer.wr_resp_valid.impl());
}

/// 读「slave 侧端口」（请求 ch_out / 应答 ch_in）→ master signals 的输入面。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_master_inputs_from_slave_ports(
    canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m,
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &s) {
    m.rd_req_addr = ch_uint<AW>(s.rd_req_addr.impl());
    m.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(s.rd_req_opcode.impl());
    m.rd_req_size = ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl());
    m.rd_req_len = ch_uint<canonical::kLenWidth>(s.rd_req_len.impl());
    m.rd_req_burst = ch_uint<canonical::kBurstWidth>(s.rd_req_burst.impl());
    m.rd_req_id = ch_uint<IDW>(s.rd_req_id.impl());
    m.rd_req_valid = ch_bool(s.rd_req_valid.impl());
    m.rd_beat_ready = ch_bool(s.rd_beat_ready.impl());
    m.wr_addr_addr = ch_uint<AW>(s.wr_addr_addr.impl());
    m.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(s.wr_addr_opcode.impl());
    m.wr_addr_size = ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl());
    m.wr_addr_len = ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl());
    m.wr_addr_burst = ch_uint<canonical::kBurstWidth>(s.wr_addr_burst.impl());
    m.wr_addr_id = ch_uint<IDW>(s.wr_addr_id.impl());
    m.wr_addr_valid = ch_bool(s.wr_addr_valid.impl());
    m.wr_beat_data = ch_uint<DW>(s.wr_beat_data.impl());
    m.wr_beat_wstrb = ch_uint<SW>(s.wr_beat_wstrb.impl());
    m.wr_beat_last = ch_bool(s.wr_beat_last.impl());
    m.wr_beat_valid = ch_bool(s.wr_beat_valid.impl());
    m.wr_resp_ready = ch_bool(s.wr_resp_ready.impl());
}

/// slave signals 的输出面 → 驱动「slave 侧端口」的输出（请求 + ready）——
/// 用于对端是外部主端视角（如共享 core 的 s2 端）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_slave_ports_from_slave_outputs(
    const canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &s) {
    s.rd_req_addr <<= ch_uint<AW>(ss.rd_req_addr.impl());
    s.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.rd_req_opcode.impl());
    s.rd_req_size <<= ch_uint<canonical::kSizeWidth>(ss.rd_req_size.impl());
    s.rd_req_len <<= ch_uint<canonical::kLenWidth>(ss.rd_req_len.impl());
    s.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(ss.rd_req_burst.impl());
    s.rd_req_id <<= ch_uint<IDW>(ss.rd_req_id.impl());
    s.rd_req_valid <<= ch_bool(ss.rd_req_valid.impl());
    s.rd_beat_ready <<= ch_bool(ss.rd_beat_ready.impl());
    s.wr_addr_addr <<= ch_uint<AW>(ss.wr_addr_addr.impl());
    s.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.wr_addr_opcode.impl());
    s.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(ss.wr_addr_size.impl());
    s.wr_addr_len <<= ch_uint<canonical::kLenWidth>(ss.wr_addr_len.impl());
    s.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(ss.wr_addr_burst.impl());
    s.wr_addr_id <<= ch_uint<IDW>(ss.wr_addr_id.impl());
    s.wr_addr_valid <<= ch_bool(ss.wr_addr_valid.impl());
    s.wr_beat_data <<= ch_uint<DW>(ss.wr_beat_data.impl());
    s.wr_beat_wstrb <<= ch_uint<SW>(ss.wr_beat_wstrb.impl());
    s.wr_beat_last <<= ch_bool(ss.wr_beat_last.impl());
    s.wr_beat_valid <<= ch_bool(ss.wr_beat_valid.impl());
    s.wr_resp_ready <<= ch_bool(ss.wr_resp_ready.impl());
}

/// master signals 的输出面 → 驱动「slave 侧端口」的输入（应答 + ready）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_slave_ports_from_master_outputs(
    const canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m,
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &s) {
    s.rd_req_ready <<= ch_bool(m.rd_req_ready.impl());
    s.rd_beat_data <<= ch_uint<DW>(m.rd_beat_data.impl());
    s.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(m.rd_beat_resp.impl());
    s.rd_beat_corrupt <<= ch_bool(m.rd_beat_corrupt.impl());
    s.rd_beat_id <<= ch_uint<IDW>(m.rd_beat_id.impl());
    s.rd_beat_last <<= ch_bool(m.rd_beat_last.impl());
    s.rd_beat_valid <<= ch_bool(m.rd_beat_valid.impl());
    s.wr_addr_ready <<= ch_bool(m.wr_addr_ready.impl());
    s.wr_beat_ready <<= ch_bool(m.wr_beat_ready.impl());
    s.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(m.wr_resp_resp.impl());
    s.wr_resp_corrupt <<= ch_bool(m.wr_resp_corrupt.impl());
    s.wr_resp_id <<= ch_uint<IDW>(m.wr_resp_id.impl());
    s.wr_resp_valid <<= ch_bool(m.wr_resp_valid.impl());
}

/// 「master 侧端口」（请求 ch_in / 应答 ch_out）的请求输入 → slave signals 的请求输出面。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void load_slave_request_fields_from_master_ports(
    canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &p) {
    ss.rd_req_addr = ch_uint<AW>(p.rd_req_addr.impl());
    ss.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(p.rd_req_opcode.impl());
    ss.rd_req_size = ch_uint<canonical::kSizeWidth>(p.rd_req_size.impl());
    ss.rd_req_len = ch_uint<canonical::kLenWidth>(p.rd_req_len.impl());
    ss.rd_req_burst = ch_uint<canonical::kBurstWidth>(p.rd_req_burst.impl());
    ss.rd_req_id = ch_uint<IDW>(p.rd_req_id.impl());
    ss.rd_req_valid = ch_bool(p.rd_req_valid.impl());
    ss.rd_beat_ready = ch_bool(p.rd_beat_ready.impl());
    ss.wr_addr_addr = ch_uint<AW>(p.wr_addr_addr.impl());
    ss.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(p.wr_addr_opcode.impl());
    ss.wr_addr_size = ch_uint<canonical::kSizeWidth>(p.wr_addr_size.impl());
    ss.wr_addr_len = ch_uint<canonical::kLenWidth>(p.wr_addr_len.impl());
    ss.wr_addr_burst = ch_uint<canonical::kBurstWidth>(p.wr_addr_burst.impl());
    ss.wr_addr_id = ch_uint<IDW>(p.wr_addr_id.impl());
    ss.wr_addr_valid = ch_bool(p.wr_addr_valid.impl());
    ss.wr_beat_data = ch_uint<DW>(p.wr_beat_data.impl());
    ss.wr_beat_wstrb = ch_uint<SW>(p.wr_beat_wstrb.impl());
    ss.wr_beat_last = ch_bool(p.wr_beat_last.impl());
    ss.wr_beat_valid = ch_bool(p.wr_beat_valid.impl());
    ss.wr_resp_ready = ch_bool(p.wr_resp_ready.impl());
}

/// slave signals 的应答输入面 → 驱动「master 侧端口」的应答输出（ch_out）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_master_port_responses_from_slave_fields(
    const canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &p) {
    p.rd_req_ready <<= ch_bool(ss.rd_req_ready.impl());
    p.rd_beat_data <<= ch_uint<DW>(ss.rd_beat_data.impl());
    p.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(ss.rd_beat_resp.impl());
    p.rd_beat_corrupt <<= ch_bool(ss.rd_beat_corrupt.impl());
    p.rd_beat_id <<= ch_uint<IDW>(ss.rd_beat_id.impl());
    p.rd_beat_last <<= ch_bool(ss.rd_beat_last.impl());
    p.rd_beat_valid <<= ch_bool(ss.rd_beat_valid.impl());
    p.wr_addr_ready <<= ch_bool(ss.wr_addr_ready.impl());
    p.wr_beat_ready <<= ch_bool(ss.wr_beat_ready.impl());
    p.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(ss.wr_resp_resp.impl());
    p.wr_resp_corrupt <<= ch_bool(ss.wr_resp_corrupt.impl());
    p.wr_resp_id <<= ch_uint<IDW>(ss.wr_resp_id.impl());
    p.wr_resp_valid <<= ch_bool(ss.wr_resp_valid.impl());
}

/// 读「master 侧端口」（请求 ch_in / 应答 ch_out）→ slave signals 的输入面。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_slave_inputs_from_master_ports(
    canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &p) {
    ss.rd_req_ready = ch_bool(p.rd_req_ready.impl());
    ss.rd_beat_data = ch_uint<DW>(p.rd_beat_data.impl());
    ss.rd_beat_resp = ch_uint<canonical::kRespWidth>(p.rd_beat_resp.impl());
    ss.rd_beat_corrupt = ch_bool(p.rd_beat_corrupt.impl());
    ss.rd_beat_id = ch_uint<IDW>(p.rd_beat_id.impl());
    ss.rd_beat_last = ch_bool(p.rd_beat_last.impl());
    ss.rd_beat_valid = ch_bool(p.rd_beat_valid.impl());
    ss.wr_addr_ready = ch_bool(p.wr_addr_ready.impl());
    ss.wr_beat_ready = ch_bool(p.wr_beat_ready.impl());
    ss.wr_resp_resp = ch_uint<canonical::kRespWidth>(p.wr_resp_resp.impl());
    ss.wr_resp_corrupt = ch_bool(p.wr_resp_corrupt.impl());
    ss.wr_resp_id = ch_uint<IDW>(p.wr_resp_id.impl());
    ss.wr_resp_valid = ch_bool(p.wr_resp_valid.impl());
}

/// slave signals 的输出面 → 驱动「master 侧端口」的输入（请求 + ready）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_master_ports_from_slave_outputs(
    const canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &p) {
    p.rd_req_addr <<= ch_uint<AW>(ss.rd_req_addr.impl());
    p.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.rd_req_opcode.impl());
    p.rd_req_size <<= ch_uint<canonical::kSizeWidth>(ss.rd_req_size.impl());
    p.rd_req_len <<= ch_uint<canonical::kLenWidth>(ss.rd_req_len.impl());
    p.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(ss.rd_req_burst.impl());
    p.rd_req_id <<= ch_uint<IDW>(ss.rd_req_id.impl());
    p.rd_req_valid <<= ch_bool(ss.rd_req_valid.impl());
    p.rd_beat_ready <<= ch_bool(ss.rd_beat_ready.impl());
    p.wr_addr_addr <<= ch_uint<AW>(ss.wr_addr_addr.impl());
    p.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.wr_addr_opcode.impl());
    p.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(ss.wr_addr_size.impl());
    p.wr_addr_len <<= ch_uint<canonical::kLenWidth>(ss.wr_addr_len.impl());
    p.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(ss.wr_addr_burst.impl());
    p.wr_addr_id <<= ch_uint<IDW>(ss.wr_addr_id.impl());
    p.wr_addr_valid <<= ch_bool(ss.wr_addr_valid.impl());
    p.wr_beat_data <<= ch_uint<DW>(ss.wr_beat_data.impl());
    p.wr_beat_wstrb <<= ch_uint<SW>(ss.wr_beat_wstrb.impl());
    p.wr_beat_last <<= ch_bool(ss.wr_beat_last.impl());
    p.wr_beat_valid <<= ch_bool(ss.wr_beat_valid.impl());
    p.wr_resp_ready <<= ch_bool(ss.wr_resp_ready.impl());
}

} // namespace detail
} // namespace ch::ch_riscv_soc

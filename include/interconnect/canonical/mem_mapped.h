#pragma once
// ────────────────────────────────────────────────────────────────
// canonical/mem_mapped.h —— MemMapped 三族 profile（ADR-092 D2a）
//
// 五条规范流：rd_req / rd_beat / wr_addr / wr_beat / wr_resp。
// 命令与数据分离、读写独立；多拍规范流 MUST 带显式 last。
// 端口结构体叶子全 ch_in/ch_out（ADR-042 D5 / ADR-093 D1），rst_n 不在此处。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/operators.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/window_desc.h"
#include <array>
#include <cstdint>
#include <string>

namespace ch::interconnect::canonical {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

// ── 规范 payload Bundle（满足 ADR-091 D3.1；固定宽度，叶子限 ch_bool/ch_uint/Nested Bundle）──

template <unsigned ADDR_W, unsigned ID_W>
struct MemMappedRdReq : public bundle_base<MemMappedRdReq<ADDR_W, ID_W>> {
    using Self = MemMappedRdReq<ADDR_W, ID_W>;
    ch_uint<ADDR_W> addr;
    ch_uint<kOpcodeWidth> opcode;
    ch_uint<kSizeWidth> size;
    ch_uint<kLenWidth> len;
    ch_uint<kBurstWidth> burst;
    ch_uint<ID_W> id;
    CH_BUNDLE_FIELDS_T(addr, opcode, size, len, burst, id)
};

template <unsigned DATA_W, unsigned ID_W>
struct MemMappedRdBeat : public bundle_base<MemMappedRdBeat<DATA_W, ID_W>> {
    using Self = MemMappedRdBeat<DATA_W, ID_W>;
    ch_uint<DATA_W> data;
    ch_uint<kRespWidth> resp;
    ch_bool corrupt;
    ch_uint<ID_W> id;
    ch_bool last;
    CH_BUNDLE_FIELDS_T(data, resp, corrupt, id, last)
};

template <unsigned ADDR_W, unsigned ID_W>
struct MemMappedWrAddr : public bundle_base<MemMappedWrAddr<ADDR_W, ID_W>> {
    using Self = MemMappedWrAddr<ADDR_W, ID_W>;
    ch_uint<ADDR_W> addr;
    ch_uint<kOpcodeWidth> opcode;
    ch_uint<kSizeWidth> size;
    ch_uint<kLenWidth> len;
    ch_uint<kBurstWidth> burst;
    ch_uint<ID_W> id;
    CH_BUNDLE_FIELDS_T(addr, opcode, size, len, burst, id)
};

template <unsigned DATA_W, unsigned STRB_W>
struct MemMappedWrBeat : public bundle_base<MemMappedWrBeat<DATA_W, STRB_W>> {
    using Self = MemMappedWrBeat<DATA_W, STRB_W>;
    ch_uint<DATA_W> data;
    ch_uint<STRB_W> wstrb;
    ch_bool last;
    CH_BUNDLE_FIELDS_T(data, wstrb, last)
};

template <unsigned ID_W>
struct MemMappedWrResp : public bundle_base<MemMappedWrResp<ID_W>> {
    using Self = MemMappedWrResp<ID_W>;
    ch_uint<kRespWidth> resp;
    ch_bool corrupt;
    ch_uint<ID_W> id;
    CH_BUNDLE_FIELDS_T(resp, corrupt, id)
};

// ── Core 内部信号视图（普通 ch_uint/ch_bool；master 侧 = core 读取请求 + 驱动响应）──

template <unsigned ADDR_W, unsigned ID_W, unsigned DATA_W, unsigned STRB_W>
struct MemMappedMasterSignals {
    // rd_req（master → core）
    ch_uint<ADDR_W> rd_req_addr;
    ch_uint<kOpcodeWidth> rd_req_opcode;
    ch_uint<kSizeWidth> rd_req_size;
    ch_uint<kLenWidth> rd_req_len;
    ch_uint<kBurstWidth> rd_req_burst;
    ch_uint<ID_W> rd_req_id;
    ch_bool rd_req_valid;
    ch_bool rd_req_ready;
    // rd_beat（core → master）
    ch_uint<DATA_W> rd_beat_data;
    ch_uint<kRespWidth> rd_beat_resp;
    ch_bool rd_beat_corrupt;
    ch_uint<ID_W> rd_beat_id;
    ch_bool rd_beat_last;
    ch_bool rd_beat_valid;
    ch_bool rd_beat_ready;
    // wr_addr（master → core）
    ch_uint<ADDR_W> wr_addr_addr;
    ch_uint<kOpcodeWidth> wr_addr_opcode;
    ch_uint<kSizeWidth> wr_addr_size;
    ch_uint<kLenWidth> wr_addr_len;
    ch_uint<kBurstWidth> wr_addr_burst;
    ch_uint<ID_W> wr_addr_id;
    ch_bool wr_addr_valid;
    ch_bool wr_addr_ready;
    // wr_beat（master → core）
    ch_uint<DATA_W> wr_beat_data;
    ch_uint<STRB_W> wr_beat_wstrb;
    ch_bool wr_beat_last;
    ch_bool wr_beat_valid;
    ch_bool wr_beat_ready;
    // wr_resp（core → master）
    ch_uint<kRespWidth> wr_resp_resp;
    ch_bool wr_resp_corrupt;
    ch_uint<ID_W> wr_resp_id;
    ch_bool wr_resp_valid;
    ch_bool wr_resp_ready;
};

template <unsigned ADDR_W, unsigned ID_W, unsigned DATA_W, unsigned STRB_W>
struct MemMappedSlaveSignals {
    // rd_req（core → slave）
    ch_uint<ADDR_W> rd_req_addr;
    ch_uint<kOpcodeWidth> rd_req_opcode;
    ch_uint<kSizeWidth> rd_req_size;
    ch_uint<kLenWidth> rd_req_len;
    ch_uint<kBurstWidth> rd_req_burst;
    ch_uint<ID_W> rd_req_id;
    ch_bool rd_req_valid;
    ch_bool rd_req_ready;
    // rd_beat（slave → core）
    ch_uint<DATA_W> rd_beat_data;
    ch_uint<kRespWidth> rd_beat_resp;
    ch_bool rd_beat_corrupt;
    ch_uint<ID_W> rd_beat_id;
    ch_bool rd_beat_last;
    ch_bool rd_beat_valid;
    ch_bool rd_beat_ready;
    // wr_addr（core → slave）
    ch_uint<ADDR_W> wr_addr_addr;
    ch_uint<kOpcodeWidth> wr_addr_opcode;
    ch_uint<kSizeWidth> wr_addr_size;
    ch_uint<kLenWidth> wr_addr_len;
    ch_uint<kBurstWidth> wr_addr_burst;
    ch_uint<ID_W> wr_addr_id;
    ch_bool wr_addr_valid;
    ch_bool wr_addr_ready;
    // wr_beat（core → slave）
    ch_uint<DATA_W> wr_beat_data;
    ch_uint<STRB_W> wr_beat_wstrb;
    ch_bool wr_beat_last;
    ch_bool wr_beat_valid;
    ch_bool wr_beat_ready;
    // wr_resp（slave → core）
    ch_uint<kRespWidth> wr_resp_resp;
    ch_bool wr_resp_corrupt;
    ch_uint<ID_W> wr_resp_id;
    ch_bool wr_resp_valid;
    ch_bool wr_resp_ready;
};

// ── 端口结构体（宿主 __io 内；叶子平铺 ch_in/ch_out；rst_n 在 wrapper 根级）──

template <unsigned ADDR_W, unsigned ID_W, unsigned DATA_W, unsigned STRB_W>
struct MemMappedMasterPorts {
    ch_in<ch_uint<ADDR_W>> rd_req_addr;
    ch_in<ch_uint<kOpcodeWidth>> rd_req_opcode;
    ch_in<ch_uint<kSizeWidth>> rd_req_size;
    ch_in<ch_uint<kLenWidth>> rd_req_len;
    ch_in<ch_uint<kBurstWidth>> rd_req_burst;
    ch_in<ch_uint<ID_W>> rd_req_id;
    ch_in<ch_bool> rd_req_valid;
    ch_out<ch_bool> rd_req_ready;
    ch_out<ch_uint<DATA_W>> rd_beat_data;
    ch_out<ch_uint<kRespWidth>> rd_beat_resp;
    ch_out<ch_bool> rd_beat_corrupt;
    ch_out<ch_uint<ID_W>> rd_beat_id;
    ch_out<ch_bool> rd_beat_last;
    ch_out<ch_bool> rd_beat_valid;
    ch_in<ch_bool> rd_beat_ready;
    ch_in<ch_uint<ADDR_W>> wr_addr_addr;
    ch_in<ch_uint<kOpcodeWidth>> wr_addr_opcode;
    ch_in<ch_uint<kSizeWidth>> wr_addr_size;
    ch_in<ch_uint<kLenWidth>> wr_addr_len;
    ch_in<ch_uint<kBurstWidth>> wr_addr_burst;
    ch_in<ch_uint<ID_W>> wr_addr_id;
    ch_in<ch_bool> wr_addr_valid;
    ch_out<ch_bool> wr_addr_ready;
    ch_in<ch_uint<DATA_W>> wr_beat_data;
    ch_in<ch_uint<STRB_W>> wr_beat_wstrb;
    ch_in<ch_bool> wr_beat_last;
    ch_in<ch_bool> wr_beat_valid;
    ch_out<ch_bool> wr_beat_ready;
    ch_out<ch_uint<kRespWidth>> wr_resp_resp;
    ch_out<ch_bool> wr_resp_corrupt;
    ch_out<ch_uint<ID_W>> wr_resp_id;
    ch_out<ch_bool> wr_resp_valid;
    ch_in<ch_bool> wr_resp_ready;

    explicit MemMappedMasterPorts(const std::string &p)
        : rd_req_addr{p + "rd_req_addr"}, rd_req_opcode{p + "rd_req_opcode"},
          rd_req_size{p + "rd_req_size"}, rd_req_len{p + "rd_req_len"},
          rd_req_burst{p + "rd_req_burst"}, rd_req_id{p + "rd_req_id"},
          rd_req_valid{p + "rd_req_valid"}, rd_req_ready{p + "rd_req_ready"},
          rd_beat_data{p + "rd_beat_data"}, rd_beat_resp{p + "rd_beat_resp"},
          rd_beat_corrupt{p + "rd_beat_corrupt"}, rd_beat_id{p + "rd_beat_id"},
          rd_beat_last{p + "rd_beat_last"}, rd_beat_valid{p + "rd_beat_valid"},
          rd_beat_ready{p + "rd_beat_ready"}, wr_addr_addr{p + "wr_addr_addr"},
          wr_addr_opcode{p + "wr_addr_opcode"}, wr_addr_size{p + "wr_addr_size"},
          wr_addr_len{p + "wr_addr_len"}, wr_addr_burst{p + "wr_addr_burst"},
          wr_addr_id{p + "wr_addr_id"}, wr_addr_valid{p + "wr_addr_valid"},
          wr_addr_ready{p + "wr_addr_ready"}, wr_beat_data{p + "wr_beat_data"},
          wr_beat_wstrb{p + "wr_beat_wstrb"}, wr_beat_last{p + "wr_beat_last"},
          wr_beat_valid{p + "wr_beat_valid"}, wr_beat_ready{p + "wr_beat_ready"},
          wr_resp_resp{p + "wr_resp_resp"}, wr_resp_corrupt{p + "wr_resp_corrupt"},
          wr_resp_id{p + "wr_resp_id"}, wr_resp_valid{p + "wr_resp_valid"},
          wr_resp_ready{p + "wr_resp_ready"} {}
};

template <unsigned ADDR_W, unsigned ID_W, unsigned DATA_W, unsigned STRB_W>
struct MemMappedSlavePorts {
    ch_out<ch_uint<ADDR_W>> rd_req_addr;
    ch_out<ch_uint<kOpcodeWidth>> rd_req_opcode;
    ch_out<ch_uint<kSizeWidth>> rd_req_size;
    ch_out<ch_uint<kLenWidth>> rd_req_len;
    ch_out<ch_uint<kBurstWidth>> rd_req_burst;
    ch_out<ch_uint<ID_W>> rd_req_id;
    ch_out<ch_bool> rd_req_valid;
    ch_in<ch_bool> rd_req_ready;
    ch_in<ch_uint<DATA_W>> rd_beat_data;
    ch_in<ch_uint<kRespWidth>> rd_beat_resp;
    ch_in<ch_bool> rd_beat_corrupt;
    ch_in<ch_uint<ID_W>> rd_beat_id;
    ch_in<ch_bool> rd_beat_last;
    ch_in<ch_bool> rd_beat_valid;
    ch_out<ch_bool> rd_beat_ready;
    ch_out<ch_uint<ADDR_W>> wr_addr_addr;
    ch_out<ch_uint<kOpcodeWidth>> wr_addr_opcode;
    ch_out<ch_uint<kSizeWidth>> wr_addr_size;
    ch_out<ch_uint<kLenWidth>> wr_addr_len;
    ch_out<ch_uint<kBurstWidth>> wr_addr_burst;
    ch_out<ch_uint<ID_W>> wr_addr_id;
    ch_out<ch_bool> wr_addr_valid;
    ch_in<ch_bool> wr_addr_ready;
    ch_out<ch_uint<DATA_W>> wr_beat_data;
    ch_out<ch_uint<STRB_W>> wr_beat_wstrb;
    ch_out<ch_bool> wr_beat_last;
    ch_out<ch_bool> wr_beat_valid;
    ch_in<ch_bool> wr_beat_ready;
    ch_in<ch_uint<kRespWidth>> wr_resp_resp;
    ch_in<ch_bool> wr_resp_corrupt;
    ch_in<ch_uint<ID_W>> wr_resp_id;
    ch_in<ch_bool> wr_resp_valid;
    ch_out<ch_bool> wr_resp_ready;

    explicit MemMappedSlavePorts(const std::string &p)
        : rd_req_addr{p + "rd_req_addr"}, rd_req_opcode{p + "rd_req_opcode"},
          rd_req_size{p + "rd_req_size"}, rd_req_len{p + "rd_req_len"},
          rd_req_burst{p + "rd_req_burst"}, rd_req_id{p + "rd_req_id"},
          rd_req_valid{p + "rd_req_valid"}, rd_req_ready{p + "rd_req_ready"},
          rd_beat_data{p + "rd_beat_data"}, rd_beat_resp{p + "rd_beat_resp"},
          rd_beat_corrupt{p + "rd_beat_corrupt"}, rd_beat_id{p + "rd_beat_id"},
          rd_beat_last{p + "rd_beat_last"}, rd_beat_valid{p + "rd_beat_valid"},
          rd_beat_ready{p + "rd_beat_ready"}, wr_addr_addr{p + "wr_addr_addr"},
          wr_addr_opcode{p + "wr_addr_opcode"}, wr_addr_size{p + "wr_addr_size"},
          wr_addr_len{p + "wr_addr_len"}, wr_addr_burst{p + "wr_addr_burst"},
          wr_addr_id{p + "wr_addr_id"}, wr_addr_valid{p + "wr_addr_valid"},
          wr_addr_ready{p + "wr_addr_ready"}, wr_beat_data{p + "wr_beat_data"},
          wr_beat_wstrb{p + "wr_beat_wstrb"}, wr_beat_last{p + "wr_beat_last"},
          wr_beat_valid{p + "wr_beat_valid"}, wr_beat_ready{p + "wr_beat_ready"},
          wr_resp_resp{p + "wr_resp_resp"}, wr_resp_corrupt{p + "wr_resp_corrupt"},
          wr_resp_id{p + "wr_resp_id"}, wr_resp_valid{p + "wr_resp_valid"},
          wr_resp_ready{p + "wr_resp_ready"} {}
};

// ── Ports ↔ Signals 转换（input 侧在 core.build 前；output 侧在 build 后）──

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void mem_mapped_master_in(MemMappedMasterPorts<AW, IDW, DW, SW> &p,
                                 MemMappedMasterSignals<AW, IDW, DW, SW> &s) {
    s.rd_req_addr = ch_uint<AW>(p.rd_req_addr.impl());
    s.rd_req_opcode = ch_uint<kOpcodeWidth>(p.rd_req_opcode.impl());
    s.rd_req_size = ch_uint<kSizeWidth>(p.rd_req_size.impl());
    s.rd_req_len = ch_uint<kLenWidth>(p.rd_req_len.impl());
    s.rd_req_burst = ch_uint<kBurstWidth>(p.rd_req_burst.impl());
    s.rd_req_id = ch_uint<IDW>(p.rd_req_id.impl());
    s.rd_req_valid = ch_bool(p.rd_req_valid.impl());
    s.rd_beat_ready = ch_bool(p.rd_beat_ready.impl());
    s.wr_addr_addr = ch_uint<AW>(p.wr_addr_addr.impl());
    s.wr_addr_opcode = ch_uint<kOpcodeWidth>(p.wr_addr_opcode.impl());
    s.wr_addr_size = ch_uint<kSizeWidth>(p.wr_addr_size.impl());
    s.wr_addr_len = ch_uint<kLenWidth>(p.wr_addr_len.impl());
    s.wr_addr_burst = ch_uint<kBurstWidth>(p.wr_addr_burst.impl());
    s.wr_addr_id = ch_uint<IDW>(p.wr_addr_id.impl());
    s.wr_addr_valid = ch_bool(p.wr_addr_valid.impl());
    s.wr_beat_data = ch_uint<DW>(p.wr_beat_data.impl());
    s.wr_beat_wstrb = ch_uint<SW>(p.wr_beat_wstrb.impl());
    s.wr_beat_last = ch_bool(p.wr_beat_last.impl());
    s.wr_beat_valid = ch_bool(p.wr_beat_valid.impl());
    s.wr_resp_ready = ch_bool(p.wr_resp_ready.impl());
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void mem_mapped_master_out(MemMappedMasterPorts<AW, IDW, DW, SW> &p,
                                  MemMappedMasterSignals<AW, IDW, DW, SW> &s) {
    p.rd_req_ready <<= ch_bool(s.rd_req_ready.impl());
    p.rd_beat_data <<= ch_uint<DW>(s.rd_beat_data.impl());
    p.rd_beat_resp <<= ch_uint<kRespWidth>(s.rd_beat_resp.impl());
    p.rd_beat_corrupt <<= ch_bool(s.rd_beat_corrupt.impl());
    p.rd_beat_id <<= ch_uint<IDW>(s.rd_beat_id.impl());
    p.rd_beat_last <<= ch_bool(s.rd_beat_last.impl());
    p.rd_beat_valid <<= ch_bool(s.rd_beat_valid.impl());
    p.wr_addr_ready <<= ch_bool(s.wr_addr_ready.impl());
    p.wr_beat_ready <<= ch_bool(s.wr_beat_ready.impl());
    p.wr_resp_resp <<= ch_uint<kRespWidth>(s.wr_resp_resp.impl());
    p.wr_resp_corrupt <<= ch_bool(s.wr_resp_corrupt.impl());
    p.wr_resp_id <<= ch_uint<IDW>(s.wr_resp_id.impl());
    p.wr_resp_valid <<= ch_bool(s.wr_resp_valid.impl());
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void mem_mapped_slave_in(MemMappedSlavePorts<AW, IDW, DW, SW> &p,
                                MemMappedSlaveSignals<AW, IDW, DW, SW> &s) {
    s.rd_req_ready = ch_bool(p.rd_req_ready.impl());
    s.rd_beat_data = ch_uint<DW>(p.rd_beat_data.impl());
    s.rd_beat_resp = ch_uint<kRespWidth>(p.rd_beat_resp.impl());
    s.rd_beat_corrupt = ch_bool(p.rd_beat_corrupt.impl());
    s.rd_beat_id = ch_uint<IDW>(p.rd_beat_id.impl());
    s.rd_beat_last = ch_bool(p.rd_beat_last.impl());
    s.rd_beat_valid = ch_bool(p.rd_beat_valid.impl());
    s.wr_addr_ready = ch_bool(p.wr_addr_ready.impl());
    s.wr_beat_ready = ch_bool(p.wr_beat_ready.impl());
    s.wr_resp_resp = ch_uint<kRespWidth>(p.wr_resp_resp.impl());
    s.wr_resp_corrupt = ch_bool(p.wr_resp_corrupt.impl());
    s.wr_resp_id = ch_uint<IDW>(p.wr_resp_id.impl());
    s.wr_resp_valid = ch_bool(p.wr_resp_valid.impl());
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void mem_mapped_slave_out(MemMappedSlavePorts<AW, IDW, DW, SW> &p,
                                 MemMappedSlaveSignals<AW, IDW, DW, SW> &s) {
    p.rd_req_addr <<= ch_uint<AW>(s.rd_req_addr.impl());
    p.rd_req_opcode <<= ch_uint<kOpcodeWidth>(s.rd_req_opcode.impl());
    p.rd_req_size <<= ch_uint<kSizeWidth>(s.rd_req_size.impl());
    p.rd_req_len <<= ch_uint<kLenWidth>(s.rd_req_len.impl());
    p.rd_req_burst <<= ch_uint<kBurstWidth>(s.rd_req_burst.impl());
    p.rd_req_id <<= ch_uint<IDW>(s.rd_req_id.impl());
    p.rd_req_valid <<= ch_bool(s.rd_req_valid.impl());
    p.rd_beat_ready <<= ch_bool(s.rd_beat_ready.impl());
    p.wr_addr_addr <<= ch_uint<AW>(s.wr_addr_addr.impl());
    p.wr_addr_opcode <<= ch_uint<kOpcodeWidth>(s.wr_addr_opcode.impl());
    p.wr_addr_size <<= ch_uint<kSizeWidth>(s.wr_addr_size.impl());
    p.wr_addr_len <<= ch_uint<kLenWidth>(s.wr_addr_len.impl());
    p.wr_addr_burst <<= ch_uint<kBurstWidth>(s.wr_addr_burst.impl());
    p.wr_addr_id <<= ch_uint<IDW>(s.wr_addr_id.impl());
    p.wr_addr_valid <<= ch_bool(s.wr_addr_valid.impl());
    p.wr_beat_data <<= ch_uint<DW>(s.wr_beat_data.impl());
    p.wr_beat_wstrb <<= ch_uint<SW>(s.wr_beat_wstrb.impl());
    p.wr_beat_last <<= ch_bool(s.wr_beat_last.impl());
    p.wr_beat_valid <<= ch_bool(s.wr_beat_valid.impl());
    p.wr_resp_ready <<= ch_bool(s.wr_resp_ready.impl());
}

} // namespace ch::interconnect::canonical

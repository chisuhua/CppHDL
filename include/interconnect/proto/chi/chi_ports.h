#pragma once
// ────────────────────────────────────────────────────────────────
// proto/chi/chi_ports.h —— CHI 协议层四通道视图端口面（Issue E）
//
// ADR-094 D2/D2b/§6.1：REQ/RSP/SNP/DAT 通道视图（**仅协议层包接口**；
// link-layer credit/retry/CRC 与一致性引擎不做）；`dst = TgtID`（`DST_W=7`）；
// `last` 由 L2 生成/剥离（协议通道无 last 字段）；notalling-namespace opcode
// 闭集拒收（`opcode_err` 观测口）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/bundle/bundle_meta.h"
#include "core/uint.h"
#include "interconnect/canonical/packet_channel.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::bundle_base;
using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

inline constexpr unsigned kChiDstWidth = 7;  // NodeID 宽（≥7，可参数化）
inline constexpr unsigned kChiReqOpcodeWidth = 7;
inline constexpr unsigned kChiRspOpcodeWidth = 5;
inline constexpr unsigned kChiSnpOpcodeWidth = 5;
inline constexpr unsigned kChiDatOpcodeWidth = 4;

template <unsigned IDW, unsigned AW, unsigned DW>
struct ChiReqFields : public bundle_base<ChiReqFields<IDW, AW, DW>> {
    using Self = ChiReqFields<IDW, AW, DW>;
    ch_uint<IDW> txnid;
    ch_uint<7> srcid;
    ch_uint<3> size;
    ch_uint<AW> address;
    ch_uint<DW> data;
    CH_BUNDLE_FIELDS_T(txnid, srcid, size, address, data)
};

template <unsigned IDW, unsigned DW>
struct ChiRspFields : public bundle_base<ChiRspFields<IDW, DW>> {
    using Self = ChiRspFields<IDW, DW>;
    ch_uint<IDW> txnid;
    ch_uint<7> srcid;
    ch_uint<DW> data;
    CH_BUNDLE_FIELDS_T(txnid, srcid, data)
};

template <unsigned IDW, unsigned AW, unsigned DW>
struct ChiSnpFields : public bundle_base<ChiSnpFields<IDW, AW, DW>> {
    using Self = ChiSnpFields<IDW, AW, DW>;
    ch_uint<IDW> txnid;
    ch_uint<7> srcid;
    ch_uint<3> size;
    ch_uint<AW> address;
    ch_uint<DW> data;
    CH_BUNDLE_FIELDS_T(txnid, srcid, size, address, data)
};

template <unsigned IDW, unsigned DW>
struct ChiDatFields : public bundle_base<ChiDatFields<IDW, DW>> {
    using Self = ChiDatFields<IDW, DW>;
    ch_uint<IDW> txnid;
    ch_uint<7> srcid;
    ch_uint<3> size;
    ch_uint<DW> data;
    CH_BUNDLE_FIELDS_T(txnid, srcid, size, data)
};

template <unsigned IDW, unsigned AW, unsigned DW>
using ChiReqPayload =
    canonical::PacketChannelPayload<ChiReqFields<IDW, AW, DW>, void, kChiDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW>
using ChiRspPayload =
    canonical::PacketChannelPayload<ChiRspFields<IDW, DW>, void, kChiDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW>
using ChiSnpPayload =
    canonical::PacketChannelPayload<ChiSnpFields<IDW, AW, DW>, void, kChiDstWidth>;
template <unsigned IDW, unsigned AW, unsigned DW>
using ChiDatPayload =
    canonical::PacketChannelPayload<ChiDatFields<IDW, DW>, void, kChiDstWidth>;

// 上游（requester）视角：REQ / SNP 由外部驱动（input）；RSP / DAT 回外部（output）。
template <unsigned AW, unsigned IDW, unsigned DW>
struct ChiMasterPorts {
    // REQ
    ch_in<ch_uint<kChiReqOpcodeWidth>> req_opcode;
    ch_in<ch_uint<IDW>> req_txnid;
    ch_in<ch_uint<7>> req_srcid;
    ch_in<ch_uint<7>> req_tgtid;
    ch_in<ch_uint<3>> req_size;
    ch_in<ch_uint<AW>> req_address;
    ch_in<ch_uint<DW>> req_data;
    ch_in<ch_bool> req_valid;
    ch_out<ch_bool> req_ready;
    // SNP
    ch_in<ch_uint<kChiSnpOpcodeWidth>> snp_opcode;
    ch_in<ch_uint<IDW>> snp_txnid;
    ch_in<ch_uint<7>> snp_srcid;
    ch_in<ch_uint<7>> snp_tgtid;
    ch_in<ch_uint<3>> snp_size;
    ch_in<ch_uint<AW>> snp_address;
    ch_in<ch_uint<DW>> snp_data;
    ch_in<ch_bool> snp_valid;
    ch_out<ch_bool> snp_ready;
    // RSP
    ch_out<ch_uint<kChiRspOpcodeWidth>> rsp_opcode;
    ch_out<ch_uint<IDW>> rsp_txnid;
    ch_out<ch_uint<7>> rsp_srcid;
    ch_out<ch_uint<7>> rsp_tgtid;
    ch_out<ch_uint<DW>> rsp_data;
    ch_out<ch_bool> rsp_valid;
    ch_in<ch_bool> rsp_ready;
    // DAT
    ch_out<ch_uint<kChiDatOpcodeWidth>> dat_opcode;
    ch_out<ch_uint<IDW>> dat_txnid;
    ch_out<ch_uint<7>> dat_srcid;
    ch_out<ch_uint<7>> dat_tgtid;
    ch_out<ch_uint<3>> dat_size;
    ch_out<ch_uint<DW>> dat_data;
    ch_out<ch_bool> dat_valid;
    ch_in<ch_bool> dat_ready;
    ch_out<ch_bool> opcode_err;

    explicit ChiMasterPorts(const std::string &p)
        : req_opcode{p + "req_opcode"}, req_txnid{p + "req_txnid"},
          req_srcid{p + "req_srcid"}, req_tgtid{p + "req_tgtid"},
          req_size{p + "req_size"}, req_address{p + "req_address"},
          req_data{p + "req_data"}, req_valid{p + "req_valid"},
          req_ready{p + "req_ready"},
          snp_opcode{p + "snp_opcode"}, snp_txnid{p + "snp_txnid"},
          snp_srcid{p + "snp_srcid"}, snp_tgtid{p + "snp_tgtid"},
          snp_size{p + "snp_size"}, snp_address{p + "snp_address"},
          snp_data{p + "snp_data"}, snp_valid{p + "snp_valid"},
          snp_ready{p + "snp_ready"},
          rsp_opcode{p + "rsp_opcode"}, rsp_txnid{p + "rsp_txnid"},
          rsp_srcid{p + "rsp_srcid"}, rsp_tgtid{p + "rsp_tgtid"},
          rsp_data{p + "rsp_data"}, rsp_valid{p + "rsp_valid"},
          rsp_ready{p + "rsp_ready"},
          dat_opcode{p + "dat_opcode"}, dat_txnid{p + "dat_txnid"},
          dat_srcid{p + "dat_srcid"}, dat_tgtid{p + "dat_tgtid"},
          dat_size{p + "dat_size"}, dat_data{p + "dat_data"},
          dat_valid{p + "dat_valid"}, dat_ready{p + "dat_ready"},
          opcode_err{p + "opcode_err"} {}
};

// 下游（completer）视角：方向镜像。
template <unsigned AW, unsigned IDW, unsigned DW>
struct ChiSlavePorts {
    // REQ
    ch_out<ch_uint<kChiReqOpcodeWidth>> req_opcode;
    ch_out<ch_uint<IDW>> req_txnid;
    ch_out<ch_uint<7>> req_srcid;
    ch_out<ch_uint<7>> req_tgtid;
    ch_out<ch_uint<3>> req_size;
    ch_out<ch_uint<AW>> req_address;
    ch_out<ch_uint<DW>> req_data;
    ch_out<ch_bool> req_valid;
    ch_in<ch_bool> req_ready;
    // SNP
    ch_out<ch_uint<kChiSnpOpcodeWidth>> snp_opcode;
    ch_out<ch_uint<IDW>> snp_txnid;
    ch_out<ch_uint<7>> snp_srcid;
    ch_out<ch_uint<7>> snp_tgtid;
    ch_out<ch_uint<3>> snp_size;
    ch_out<ch_uint<AW>> snp_address;
    ch_out<ch_uint<DW>> snp_data;
    ch_out<ch_bool> snp_valid;
    ch_in<ch_bool> snp_ready;
    // RSP
    ch_in<ch_uint<kChiRspOpcodeWidth>> rsp_opcode;
    ch_in<ch_uint<IDW>> rsp_txnid;
    ch_in<ch_uint<7>> rsp_srcid;
    ch_in<ch_uint<7>> rsp_tgtid;
    ch_in<ch_uint<DW>> rsp_data;
    ch_in<ch_bool> rsp_valid;
    ch_out<ch_bool> rsp_ready;
    // DAT
    ch_in<ch_uint<kChiDatOpcodeWidth>> dat_opcode;
    ch_in<ch_uint<IDW>> dat_txnid;
    ch_in<ch_uint<7>> dat_srcid;
    ch_in<ch_uint<7>> dat_tgtid;
    ch_in<ch_uint<3>> dat_size;
    ch_in<ch_uint<DW>> dat_data;
    ch_in<ch_bool> dat_valid;
    ch_out<ch_bool> dat_ready;
    ch_out<ch_bool> opcode_err;

    explicit ChiSlavePorts(const std::string &p)
        : req_opcode{p + "req_opcode"}, req_txnid{p + "req_txnid"},
          req_srcid{p + "req_srcid"}, req_tgtid{p + "req_tgtid"},
          req_size{p + "req_size"}, req_address{p + "req_address"},
          req_data{p + "req_data"}, req_valid{p + "req_valid"},
          req_ready{p + "req_ready"},
          snp_opcode{p + "snp_opcode"}, snp_txnid{p + "snp_txnid"},
          snp_srcid{p + "snp_srcid"}, snp_tgtid{p + "snp_tgtid"},
          snp_size{p + "snp_size"}, snp_address{p + "snp_address"},
          snp_data{p + "snp_data"}, snp_valid{p + "snp_valid"},
          snp_ready{p + "snp_ready"},
          rsp_opcode{p + "rsp_opcode"}, rsp_txnid{p + "rsp_txnid"},
          rsp_srcid{p + "rsp_srcid"}, rsp_tgtid{p + "rsp_tgtid"},
          rsp_data{p + "rsp_data"}, rsp_valid{p + "rsp_valid"},
          rsp_ready{p + "rsp_ready"},
          dat_opcode{p + "dat_opcode"}, dat_txnid{p + "dat_txnid"},
          dat_srcid{p + "dat_srcid"}, dat_tgtid{p + "dat_tgtid"},
          dat_size{p + "dat_size"}, dat_data{p + "dat_data"},
          dat_valid{p + "dat_valid"}, dat_ready{p + "dat_ready"},
          opcode_err{p + "opcode_err"} {}
};

} // namespace ch::interconnect::proto

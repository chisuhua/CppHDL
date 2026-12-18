#pragma once
// ────────────────────────────────────────────────────────────────
// proto/chi/chi_adapter.h —— CHI 协议层四通道视图 ↔ PacketChannel（L2）
//
// ADR-094 D2/D2b/§6.1：REQ/RSP/SNP/DAT 通道视图（**仅协议层包接口**）；
// opcode 命名空间按 §6.1 CHI 数值表逐项显式映射（表外闭集拒收 → valid 不转发 +
// `opcode_err` 观测口）；`dst = TgtID`（`DST_W=7`）；`last` 生成/剥离
// （协议通道无 last 字段 ⇒ 入口生成 last=1、出口剥离）；credit/retry/CRC/snoop 排除。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/proto/chi/chi_ports.h"
#include <cstddef>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned IDW, unsigned DW>
struct ChiAdapter {
    using MP = ChiMasterPorts<AW, IDW, DW>;
    using SP = ChiSlavePorts<AW, IDW, DW>;
    using PReq = ChiReqPayload<IDW, AW, DW>;
    using PRsp = ChiRspPayload<IDW, AW, DW>;
    using PSnp = ChiSnpPayload<IDW, AW, DW>;
    using PDat = ChiDatPayload<IDW, AW, DW>;

    struct OpPair { uint64_t canon; uint64_t proto; };

    // ADR-094 §6.1 CHI Issue E 数值表（canonical 4-bit ↔ 协议 opcode）
    static constexpr OpPair kReqMap[] = {
        {0, 0x04}, {1, 0x03}, {2, 0x01}, {3, 0x07}, {4, 0x08}, {5, 0x09}, {6, 0x0A}, {7, 0x0B},
        {8, 0x0C}, {9, 0x0D}, {10, 0x1D}, {11, 0x1C}, {12, 0x19}, {13, 0x18}, {14, 0x1B}, {15, 0x1A}};
    static constexpr OpPair kRspMap[] = {
        {0, 0x04}, {1, 0x02}, {2, 0x05}, {3, 0x06}, {4, 0x03},
        {5, 0x07}, {6, 0x08}, {7, 0x01}, {8, 0x0B}, {9, 0x0E}};
    static constexpr OpPair kSnpMap[] = {
        {0, 0x01}, {1, 0x02}, {2, 0x03}, {3, 0x04}, {4, 0x07}, {5, 0x08}, {6, 0x09}, {7, 0x0A},
        {8, 0x10}, {9, 0x11}, {10, 0x12}, {11, 0x13}, {12, 0x14}, {13, 0x17}};
    static constexpr OpPair kDatMap[] = {
        {0, 0x04}, {1, 0x01}, {2, 0x02}, {3, 0x03}, {4, 0x05}, {5, 0x06}, {6, 0x0B}, {7, 0x0C},
        {8, 0x07}};

    template <std::size_t N>
    static ch_bool canon_ok(ch_uint<4> c, const OpPair (&tbl)[N]) {
        ch_bool ok = ch_bool(false);
        for (std::size_t i = 0; i < N; ++i)
            ok = ok | (ch_uint<4>(c.impl()) == ch_uint<4>(tbl[i].canon));
        return ok;
    }
    template <unsigned W, std::size_t N>
    static ch_uint<W> canon_to_proto(ch_uint<4> c, const OpPair (&tbl)[N]) {
        ch_uint<W> out = ch_uint<W>(0_d);
        for (std::size_t i = 0; i < N; ++i)
            out = select(ch_uint<4>(c.impl()) == ch_uint<4>(tbl[i].canon),
                         ch_uint<W>(tbl[i].proto), out);
        return out;
    }
    template <unsigned W, std::size_t N>
    static ch_bool proto_ok(ch_uint<W> p, const OpPair (&tbl)[N]) {
        ch_bool ok = ch_bool(false);
        for (std::size_t i = 0; i < N; ++i)
            ok = ok | (ch_uint<W>(p.impl()) == ch_uint<W>(tbl[i].proto));
        return ok;
    }

    template <unsigned W, std::size_t N>
    static ch_uint<4> proto_to_canon(ch_uint<W> p, const OpPair (&tbl)[N]) {
        ch_uint<4> out = ch_uint<4>(0_d);
        for (std::size_t i = 0; i < N; ++i)
            out = select(ch_uint<W>(p.impl()) == ch_uint<W>(tbl[i].proto),
                         ch_uint<4>(tbl[i].canon), out);
        return out;
    }

    // ── upstream master side ──
    static ch_bool master_forward_in(MP &p, ch_stream<PReq> &req, ch_stream<PSnp> &snp) {
        ch_uint<4> r_canon = proto_to_canon<kChiReqOpcodeWidth>(
            ch_uint<kChiReqOpcodeWidth>(p.req_opcode.impl()), kReqMap);
        ch_bool r_ok = proto_ok<kChiReqOpcodeWidth>(
            ch_uint<kChiReqOpcodeWidth>(p.req_opcode.impl()), kReqMap);
        PReq pr;
        pr.fields.txnid = ch_uint<IDW>(p.req_txnid.impl());
        pr.fields.srcid = ch_uint<7>(p.req_srcid.impl());
        pr.fields.size = ch_uint<3>(p.req_size.impl());
        pr.fields.address = ch_uint<AW>(p.req_address.impl());
        pr.fields.data = ch_uint<DW>(p.req_data.impl());
        pr.dst = ch_uint<kChiDstWidth>(p.req_tgtid.impl());  // dst = TgtID
        pr.opcode = r_canon;
        pr.last = ch_bool(true);
        req.payload = pr;
        req.valid = ch_bool(p.req_valid.impl()) & r_ok;
        ch_bool err_q = ch_bool(p.req_valid.impl()) & !r_ok;

        ch_uint<4> s_canon = proto_to_canon<kChiSnpOpcodeWidth>(
            ch_uint<kChiSnpOpcodeWidth>(p.snp_opcode.impl()), kSnpMap);
        ch_bool s_ok = proto_ok<kChiSnpOpcodeWidth>(
            ch_uint<kChiSnpOpcodeWidth>(p.snp_opcode.impl()), kSnpMap);
        PSnp ps;
        ps.fields.txnid = ch_uint<IDW>(p.snp_txnid.impl());
        ps.fields.srcid = ch_uint<7>(p.snp_srcid.impl());
        ps.fields.size = ch_uint<3>(p.snp_size.impl());
        ps.fields.address = ch_uint<AW>(p.snp_address.impl());
        ps.fields.data = ch_uint<DW>(p.snp_data.impl());
        ps.dst = ch_uint<kChiDstWidth>(p.snp_tgtid.impl());
        ps.opcode = s_canon;
        ps.last = ch_bool(true);
        snp.payload = ps;
        snp.valid = ch_bool(p.snp_valid.impl()) & s_ok;
        ch_bool err_s = ch_bool(p.snp_valid.impl()) & !s_ok;
        return err_q | err_s;
    }

    static void master_forward_ready(MP &p, const ch_stream<PReq> &req,
                                     const ch_stream<PSnp> &snp) {
        ch_bool r_ok = proto_ok<kChiReqOpcodeWidth>(
            ch_uint<kChiReqOpcodeWidth>(p.req_opcode.impl()), kReqMap);
        ch_bool s_ok = proto_ok<kChiSnpOpcodeWidth>(
            ch_uint<kChiSnpOpcodeWidth>(p.snp_opcode.impl()), kSnpMap);
        p.req_ready <<= select(r_ok, ch_bool(req.ready.impl()), ch_bool(p.req_valid.impl()));
        p.snp_ready <<= select(s_ok, ch_bool(snp.ready.impl()), ch_bool(p.snp_valid.impl()));
    }

    static ch_bool master_reverse_out(MP &p, ch_stream<PRsp> &rsp, ch_stream<PDat> &dat) {
        ch_uint<4> r_canon = ch_uint<4>(rsp.payload.opcode.impl());
        ch_bool r_ok = canon_ok(r_canon, kRspMap);
        p.rsp_opcode <<= canon_to_proto<kChiRspOpcodeWidth>(r_canon, kRspMap);
        p.rsp_txnid <<= ch_uint<IDW>(rsp.payload.fields.txnid.impl());
        p.rsp_srcid <<= ch_uint<7>(rsp.payload.fields.srcid.impl());
        p.rsp_tgtid <<= ch_uint<7>(rsp.payload.dst.impl());  // dst = TgtID
        p.rsp_data <<= ch_uint<DW>(rsp.payload.fields.data.impl());
        p.rsp_valid <<= ch_bool(rsp.valid.impl()) & r_ok;
        ch_bool err_r = ch_bool(rsp.valid.impl()) & !r_ok;

        ch_uint<4> d_canon = ch_uint<4>(dat.payload.opcode.impl());
        ch_bool d_ok = canon_ok(d_canon, kDatMap);
        p.dat_opcode <<= canon_to_proto<kChiDatOpcodeWidth>(d_canon, kDatMap);
        p.dat_txnid <<= ch_uint<IDW>(dat.payload.fields.txnid.impl());
        p.dat_srcid <<= ch_uint<7>(dat.payload.fields.srcid.impl());
        p.dat_tgtid <<= ch_uint<7>(dat.payload.dst.impl());
        p.dat_size <<= ch_uint<3>(dat.payload.fields.size.impl());
        p.dat_data <<= ch_uint<DW>(dat.payload.fields.data.impl());
        p.dat_valid <<= ch_bool(dat.valid.impl()) & d_ok;
        ch_bool err_d = ch_bool(dat.valid.impl()) & !d_ok;
        return err_r | err_d;
    }

    // ── downstream slave side ──
    static void slave_reverse_ready(SP &s, const ch_stream<PRsp> &rsp,
                                    const ch_stream<PDat> &dat) {
        ch_bool r_ok = proto_ok<kChiRspOpcodeWidth>(
            ch_uint<kChiRspOpcodeWidth>(s.rsp_opcode.impl()), kRspMap);
        ch_bool d_ok = proto_ok<kChiDatOpcodeWidth>(
            ch_uint<kChiDatOpcodeWidth>(s.dat_opcode.impl()), kDatMap);
        s.rsp_ready <<= select(r_ok, ch_bool(rsp.ready.impl()), ch_bool(s.rsp_valid.impl()));
        s.dat_ready <<= select(d_ok, ch_bool(dat.ready.impl()), ch_bool(s.dat_valid.impl()));
    }

    static ch_bool slave_forward_out(SP &s, ch_stream<PReq> &req, ch_stream<PSnp> &snp) {
        ch_uint<4> r_canon = ch_uint<4>(req.payload.opcode.impl());
        ch_bool r_ok = canon_ok(r_canon, kReqMap);
        s.req_opcode <<= canon_to_proto<kChiReqOpcodeWidth>(r_canon, kReqMap);
        s.req_txnid <<= ch_uint<IDW>(req.payload.fields.txnid.impl());
        s.req_srcid <<= ch_uint<7>(req.payload.fields.srcid.impl());
        s.req_tgtid <<= ch_uint<7>(req.payload.dst.impl());
        s.req_size <<= ch_uint<3>(req.payload.fields.size.impl());
        s.req_address <<= ch_uint<AW>(req.payload.fields.address.impl());
        s.req_data <<= ch_uint<DW>(req.payload.fields.data.impl());
        s.req_valid <<= ch_bool(req.valid.impl()) & r_ok;
        ch_bool err_q = ch_bool(req.valid.impl()) & !r_ok;

        ch_uint<4> s_canon = ch_uint<4>(snp.payload.opcode.impl());
        ch_bool s_ok = canon_ok(s_canon, kSnpMap);
        s.snp_opcode <<= canon_to_proto<kChiSnpOpcodeWidth>(s_canon, kSnpMap);
        s.snp_txnid <<= ch_uint<IDW>(snp.payload.fields.txnid.impl());
        s.snp_srcid <<= ch_uint<7>(snp.payload.fields.srcid.impl());
        s.snp_tgtid <<= ch_uint<7>(snp.payload.dst.impl());
        s.snp_size <<= ch_uint<3>(snp.payload.fields.size.impl());
        s.snp_address <<= ch_uint<AW>(snp.payload.fields.address.impl());
        s.snp_data <<= ch_uint<DW>(snp.payload.fields.data.impl());
        s.snp_valid <<= ch_bool(snp.valid.impl()) & s_ok;
        ch_bool err_s = ch_bool(snp.valid.impl()) & !s_ok;
        return err_q | err_s;
    }

    static ch_bool slave_reverse_in(SP &s, ch_stream<PRsp> &rsp, ch_stream<PDat> &dat) {
        ch_uint<4> r_canon = proto_to_canon<kChiRspOpcodeWidth>(
            ch_uint<kChiRspOpcodeWidth>(s.rsp_opcode.impl()), kRspMap);
        ch_bool r_ok = proto_ok<kChiRspOpcodeWidth>(
            ch_uint<kChiRspOpcodeWidth>(s.rsp_opcode.impl()), kRspMap);
        PRsp pr;
        pr.fields.txnid = ch_uint<IDW>(s.rsp_txnid.impl());
        pr.fields.srcid = ch_uint<7>(s.rsp_srcid.impl());
        pr.fields.data = ch_uint<DW>(s.rsp_data.impl());
        pr.dst = ch_uint<kChiDstWidth>(s.rsp_tgtid.impl());
        pr.opcode = r_canon;
        pr.last = ch_bool(true);
        rsp.payload = pr;
        rsp.valid = ch_bool(s.rsp_valid.impl()) & r_ok;
        ch_bool err_r = ch_bool(s.rsp_valid.impl()) & !r_ok;

        ch_uint<4> d_canon = proto_to_canon<kChiDatOpcodeWidth>(
            ch_uint<kChiDatOpcodeWidth>(s.dat_opcode.impl()), kDatMap);
        ch_bool d_ok = proto_ok<kChiDatOpcodeWidth>(
            ch_uint<kChiDatOpcodeWidth>(s.dat_opcode.impl()), kDatMap);
        PDat pd;
        pd.fields.txnid = ch_uint<IDW>(s.dat_txnid.impl());
        pd.fields.srcid = ch_uint<7>(s.dat_srcid.impl());
        pd.fields.size = ch_uint<3>(s.dat_size.impl());
        pd.fields.data = ch_uint<DW>(s.dat_data.impl());
        pd.dst = ch_uint<kChiDstWidth>(s.dat_tgtid.impl());
        pd.opcode = d_canon;
        pd.last = ch_bool(true);
        dat.payload = pd;
        dat.valid = ch_bool(s.dat_valid.impl()) & d_ok;
        ch_bool err_d = ch_bool(s.dat_valid.impl()) & !d_ok;
        return err_r | err_d;
    }
};

} // namespace ch::interconnect::proto

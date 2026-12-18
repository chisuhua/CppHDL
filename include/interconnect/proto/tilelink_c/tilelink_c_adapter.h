#pragma once
// ────────────────────────────────────────────────────────────────
// proto/tilelink_c/tilelink_c_adapter.h —— TL-C 通道视图 ↔ PacketChannel（L2）
//
// ADR-094 D2/D2b/§6.1：A/B/C/D/E 通道视图（**仅协议层接口**，不含一致性引擎/snoop）；
// canonical opcode 命名空间按 §6.1 表（逐项显式映射，禁止按值直连）；表外 opcode
// 闭集拒收（valid 不转发 + `opcode_err` 观测口；禁止别名到已定义 4-bit 码）。
// `dst` = 对端常量（`DST_W=4`，TL-C 无原生 dst）；`last` 生成/剥离（单拍包 last=1）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/proto/tilelink_c/tilelink_c_ports.h"

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct TileLinkCAdapter {
    using MP = TileLinkCMasterPorts<AW, IDW, DW, SW>;
    using SP = TileLinkCSlavePorts<AW, IDW, DW, SW>;
    using PA = TlCChAPayload<IDW, AW, DW, SW>;
    using PB = TlCChBPayload<IDW, AW, DW, SW>;
    using PC = TlCChCPayload<IDW, AW, DW, SW>;
    using PD = TlCChDPayload<IDW, AW, DW, SW>;
    using PE = TlCChEPayload<IDW, AW, DW, SW>;

    static constexpr uint64_t kADst = 0;
    static constexpr uint64_t kBDst = 0;
    static constexpr uint64_t kCDst = 0;
    static constexpr uint64_t kDDst = 0;
    static constexpr uint64_t kEDst = 0;

    // ── opcode 命名空间（§6.1 · 显式映射 + 闭集）──
    static ch_bool a_canon_ok(ch_uint<4> op) { return ch_uint<4>(op.impl()) <= ch_uint<4>(7_d); }
    static ch_bool b_canon_ok(ch_uint<4> op) {
        return (ch_uint<4>(op.impl()) == ch_uint<4>(6_d)) |
               (ch_uint<4>(op.impl()) == ch_uint<4>(7_d));
    }
    static ch_bool c_canon_ok(ch_uint<4> op) {
        return (ch_uint<4>(op.impl()) >= ch_uint<4>(4_d)) &
               (ch_uint<4>(op.impl()) <= ch_uint<4>(7_d));
    }
    static ch_bool d_canon_ok(ch_uint<4> op) {
        ch_uint<4> v = ch_uint<4>(op.impl());
        return (v == ch_uint<4>(0_d)) | (v == ch_uint<4>(1_d)) | (v == ch_uint<4>(2_d)) |
               (v == ch_uint<4>(4_d)) | (v == ch_uint<4>(5_d)) | (v == ch_uint<4>(6_d));
    }
    static ch_bool e_canon_ok(ch_uint<4> op) { return ch_uint<4>(op.impl()) == ch_uint<4>(0_d); }

    // 协议 opcode(3-bit) → canonical(4-bit)：逐值显式映射（0..7 数值对应；表外由调用方拒收）
    static ch_uint<4> from_proto_3(ch_uint<3> p) {
        ch_uint<4> out = ch_uint<4>(0_d);
        for (unsigned i = 0; i < 8; ++i)
            out = select(ch_uint<3>(p.impl()) == ch_uint<3>(static_cast<uint64_t>(i)),
                         ch_uint<4>(static_cast<uint64_t>(i)), out);
        return out;
    }
    static ch_uint<3> to_proto_3(ch_uint<4> c) {
        ch_uint<3> out = ch_uint<3>(0_d);
        for (unsigned i = 0; i < 8; ++i)
            out = select(ch_uint<4>(c.impl()) == ch_uint<4>(static_cast<uint64_t>(i)),
                         ch_uint<3>(static_cast<uint64_t>(i)), out);
        return out;
    }

    // ── upstream master side：A/C/E in → streams；B/D streams → out ──
    static ch_bool master_forward_in(MP &p, ch_stream<PA> &a, ch_stream<PC> &c,
                                     ch_stream<PE> &e) {
        // A
        ch_uint<4> a_canon = from_proto_3(ch_uint<3>(p.a_opcode.impl()));
        ch_bool a_ok = a_canon_ok(a_canon);
        PA pa;
        pa.fields.param = ch_uint<3>(p.a_param.impl());
        pa.fields.size = ch_uint<3>(p.a_size.impl());
        pa.fields.source = ch_uint<IDW>(p.a_source.impl());
        pa.fields.address = ch_uint<AW>(p.a_address.impl());
        pa.fields.mask = ch_uint<SW>(p.a_mask.impl());
        pa.fields.data = ch_uint<DW>(p.a_data.impl());
        pa.fields.corrupt = ch_bool(p.a_corrupt.impl());
        pa.dst = ch_uint<kTlCDstWidth>(kADst);
        pa.opcode = a_canon;
        pa.last = ch_bool(true);
        a.payload = pa;
        a.valid = ch_bool(p.a_valid.impl()) & a_ok;
        ch_bool err_a = ch_bool(p.a_valid.impl()) & !a_ok;

        // C
        ch_uint<4> c_canon = from_proto_3(ch_uint<3>(p.c_opcode.impl()));
        ch_bool c_ok = c_canon_ok(c_canon);
        PC pc;
        pc.fields.param = ch_uint<3>(p.c_param.impl());
        pc.fields.source = ch_uint<IDW>(p.c_source.impl());
        pc.fields.address = ch_uint<AW>(p.c_address.impl());
        pc.fields.data = ch_uint<DW>(p.c_data.impl());
        pc.fields.corrupt = ch_bool(p.c_corrupt.impl());
        pc.dst = ch_uint<kTlCDstWidth>(kCDst);
        pc.opcode = c_canon;
        pc.last = ch_bool(true);
        c.payload = pc;
        c.valid = ch_bool(p.c_valid.impl()) & c_ok;
        ch_bool err_c = ch_bool(p.c_valid.impl()) & !c_ok;

        // E（协议无 opcode ⇒ canonical opcode tie 0）
        PE pe;
        pe.fields.sink = ch_bool(p.e_sink.impl());
        pe.dst = ch_uint<kTlCDstWidth>(kEDst);
        pe.opcode = ch_uint<4>(0_d);
        pe.last = ch_bool(true);
        e.payload = pe;
        e.valid = ch_bool(p.e_valid.impl());

        return err_a | err_c;
    }

    // 输入侧 port ready（须在 FIFO 建立后调用：stream = FIFO.push_stream）
    static void master_forward_ready(MP &p, const ch_stream<PA> &a, const ch_stream<PC> &c,
                                     const ch_stream<PE> &e) {
        ch_bool a_ok = a_canon_ok(from_proto_3(ch_uint<3>(p.a_opcode.impl())));
        ch_bool c_ok = c_canon_ok(from_proto_3(ch_uint<3>(p.c_opcode.impl())));
        p.a_ready <<= select(a_ok, ch_bool(a.ready.impl()), ch_bool(p.a_valid.impl()));
        p.c_ready <<= select(c_ok, ch_bool(c.ready.impl()), ch_bool(p.c_valid.impl()));
        p.e_ready <<= ch_bool(e.ready.impl());
    }

    static ch_bool master_reverse_out(MP &p, ch_stream<PB> &b, ch_stream<PD> &d) {
        // B
        ch_uint<4> b_canon = ch_uint<4>(b.payload.opcode.impl());
        ch_bool b_ok = b_canon_ok(b_canon);
        p.b_opcode <<= to_proto_3(b_canon);
        p.b_param <<= ch_uint<2>(b.payload.fields.param.impl());
        p.b_size <<= ch_uint<3>(b.payload.fields.size.impl());
        p.b_source <<= ch_uint<IDW>(b.payload.fields.source.impl());
        p.b_address <<= ch_uint<AW>(b.payload.fields.address.impl());
        p.b_mask <<= ch_uint<SW>(b.payload.fields.mask.impl());
        p.b_data <<= ch_uint<DW>(b.payload.fields.data.impl());
        p.b_corrupt <<= ch_bool(b.payload.fields.corrupt.impl());
        p.b_valid <<= ch_bool(b.valid.impl()) & b_ok;
        ch_bool err_b = ch_bool(b.valid.impl()) & !b_ok;

        // D
        ch_uint<4> d_canon = ch_uint<4>(d.payload.opcode.impl());
        ch_bool d_ok = d_canon_ok(d_canon);
        p.d_opcode <<= to_proto_3(d_canon);
        p.d_param <<= ch_uint<2>(d.payload.fields.param.impl());
        p.d_size <<= ch_uint<3>(d.payload.fields.size.impl());
        p.d_source <<= ch_uint<IDW>(d.payload.fields.source.impl());
        p.d_sink <<= ch_uint<1>(ch_bool(d.payload.fields.sink.impl()));
        p.d_data <<= ch_uint<DW>(d.payload.fields.data.impl());
        p.d_denied <<= ch_bool(d.payload.fields.denied.impl());
        p.d_corrupt <<= ch_bool(d.payload.fields.corrupt.impl());
        p.d_valid <<= ch_bool(d.valid.impl()) & d_ok;
        ch_bool err_d = ch_bool(d.valid.impl()) & !d_ok;
        return err_b | err_d;
    }

    // ── downstream slave side：A/C/E streams → out；B/D in → streams ──
    static void slave_reverse_ready(SP &s, const ch_stream<PB> &b, const ch_stream<PD> &d) {
        ch_bool b_ok = b_canon_ok(from_proto_3(ch_uint<3>(s.b_opcode.impl())));
        ch_bool d_ok = d_canon_ok(from_proto_3(ch_uint<3>(s.d_opcode.impl())));
        s.b_ready <<= select(b_ok, ch_bool(b.ready.impl()), ch_bool(s.b_valid.impl()));
        s.d_ready <<= select(d_ok, ch_bool(d.ready.impl()), ch_bool(s.d_valid.impl()));
    }

    static ch_bool slave_forward_out(SP &s, ch_stream<PA> &a, ch_stream<PC> &c,
                                     ch_stream<PE> &e) {
        ch_uint<4> a_canon = ch_uint<4>(a.payload.opcode.impl());
        ch_bool a_ok = a_canon_ok(a_canon);
        s.a_opcode <<= to_proto_3(a_canon);
        s.a_param <<= ch_uint<3>(a.payload.fields.param.impl());
        s.a_size <<= ch_uint<3>(a.payload.fields.size.impl());
        s.a_source <<= ch_uint<IDW>(a.payload.fields.source.impl());
        s.a_address <<= ch_uint<AW>(a.payload.fields.address.impl());
        s.a_mask <<= ch_uint<SW>(a.payload.fields.mask.impl());
        s.a_data <<= ch_uint<DW>(a.payload.fields.data.impl());
        s.a_corrupt <<= ch_bool(a.payload.fields.corrupt.impl());
        s.a_valid <<= ch_bool(a.valid.impl()) & a_ok;
        ch_bool err_a = ch_bool(a.valid.impl()) & !a_ok;

        ch_uint<4> c_canon = ch_uint<4>(c.payload.opcode.impl());
        ch_bool c_ok = c_canon_ok(c_canon);
        s.c_opcode <<= to_proto_3(c_canon);
        s.c_param <<= ch_uint<3>(c.payload.fields.param.impl());
        s.c_source <<= ch_uint<IDW>(c.payload.fields.source.impl());
        s.c_address <<= ch_uint<AW>(c.payload.fields.address.impl());
        s.c_data <<= ch_uint<DW>(c.payload.fields.data.impl());
        s.c_corrupt <<= ch_bool(c.payload.fields.corrupt.impl());
        s.c_valid <<= ch_bool(c.valid.impl()) & c_ok;
        ch_bool err_c = ch_bool(c.valid.impl()) & !c_ok;

        // E：canonical opcode tie 0 ⇒ 忽略 stream opcode（剥离）
        s.e_sink <<= ch_uint<1>(ch_bool(e.payload.fields.sink.impl()));
        s.e_valid <<= ch_bool(e.valid.impl());
        return err_a | err_c;
    }

    static ch_bool slave_reverse_in(SP &s, ch_stream<PB> &b, ch_stream<PD> &d) {
        // B
        ch_uint<4> b_canon = from_proto_3(ch_uint<3>(s.b_opcode.impl()));
        ch_bool b_ok = b_canon_ok(b_canon);
        PB pb;
        pb.fields.param = ch_uint<2>(s.b_param.impl());
        pb.fields.size = ch_uint<3>(s.b_size.impl());
        pb.fields.source = ch_uint<IDW>(s.b_source.impl());
        pb.fields.address = ch_uint<AW>(s.b_address.impl());
        pb.fields.mask = ch_uint<SW>(s.b_mask.impl());
        pb.fields.data = ch_uint<DW>(s.b_data.impl());
        pb.fields.corrupt = ch_bool(s.b_corrupt.impl());
        pb.dst = ch_uint<kTlCDstWidth>(kBDst);
        pb.opcode = b_canon;
        pb.last = ch_bool(true);
        b.payload = pb;
        b.valid = ch_bool(s.b_valid.impl()) & b_ok;
        ch_bool err_b = ch_bool(s.b_valid.impl()) & !b_ok;

        // D
        ch_uint<4> d_canon = from_proto_3(ch_uint<3>(s.d_opcode.impl()));
        ch_bool d_ok = d_canon_ok(d_canon);
        PD pd;
        pd.fields.param = ch_uint<2>(s.d_param.impl());
        pd.fields.size = ch_uint<3>(s.d_size.impl());
        pd.fields.source = ch_uint<IDW>(s.d_source.impl());
        pd.fields.sink = ch_bool(s.d_sink.impl());
        pd.fields.data = ch_uint<DW>(s.d_data.impl());
        pd.fields.denied = ch_bool(s.d_denied.impl());
        pd.fields.corrupt = ch_bool(s.d_corrupt.impl());
        pd.dst = ch_uint<kTlCDstWidth>(kDDst);
        pd.opcode = d_canon;
        pd.last = ch_bool(true);
        d.payload = pd;
        d.valid = ch_bool(s.d_valid.impl()) & d_ok;
        ch_bool err_d = ch_bool(s.d_valid.impl()) & !d_ok;
        return err_b | err_d;
    }
};

} // namespace ch::interconnect::proto

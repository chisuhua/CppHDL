#pragma once
// include/ch-cpu/core/fetch_unit.h —— generic stream fetch unit (I leg A/R)
// ISA-independent: payload/instr are supplied via Isa hooks; width constraints via traits.
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/core/stream_ports.h"
#include "ch-cpu/core/payload_codec.h"
#include "ch-cpu/core/isa_contract.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::ch_reg;
using ch::core::ch_uint;

template <typename Isa, unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChFetchUnitT : public ch::Component {
    static_assert(SW == Isa::kDataBytes,
                  "ch_cpu_core_sw4_violation: core front-end requires SW == kDataBytes");
    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_uint<Isa::kPcW>> pc_in{"pc_in"};
        ch_in<ch_bool> redirect{"redirect"};
        StreamOutPorts<PA> a_out{"a_"};
        StreamInPorts<PR> r_in{"r_"};
        StreamOutPorts<IfIdPayloadT<Isa>> out{"out_"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    ChFetchUnitT(ch::Component *parent = nullptr, const std::string &name = "ch_fetch_unit")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        constexpr uint64_t kIDLE = 0, kSendA = 1, kWaitR = 2, kOutHold = 3;
        constexpr uint64_t kAllMask = (uint64_t{1} << SW) - 1;
        ch_reg<ch_uint<3>> st(ch_uint<3>(kIDLE), "st");
        ch_reg<ch_uint<Isa::kPcW>> req_pc(ch_uint<Isa::kPcW>(0_d), "req_pc");
        ch_reg<ch_uint<Isa::kPcW>> last_pc(ch_uint<Isa::kPcW>(0_d), "last_pc");
        ch_reg<ch_bool> served_valid(false, "served_valid");
        ch_reg<ch_uint<DW>> out_instr(ch_uint<DW>(0_d), "out_instr");
        ch_reg<ch_uint<IDW>> next_tag(ch_uint<IDW>(1_d), "next_tag");
        ch_reg<ch_uint<IDW>> inflight_tag(ch_uint<IDW>(0_d), "inflight_tag");
        ch_reg<ch_bool> err_reg(false, "err_reg");

        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        const ch_bool redirect = ch_bool(io().redirect.impl());
        const ch_bool st_idle = st == ch_uint<3>(kIDLE);
        const ch_bool st_send_a = st == ch_uint<3>(kSendA);
        const ch_bool st_wait = st == ch_uint<3>(kWaitR);
        const ch_bool st_hold = st == ch_uint<3>(kOutHold);

        const ch_bool want = rst_n & st_idle & !redirect &
                             (!served_valid |
                              (ch_uint<Isa::kPcW>(io().pc_in.impl()) != last_pc));

        // ── A 通道输出 payload ───────────────────────────────
        PA pa;
        pa.fields.addr = ch_uint<AW>(req_pc.impl());
        pa.fields.size =
            ch_uint<ch::interconnect::canonical::kSizeWidth>(ch_cpu_size_log2(SW));
        pa.fields.len = ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        pa.fields.mask = ch_uint<SW>(kAllMask);
        pa.fields.tag = inflight_tag;
        pa.dst = ch_uint<kChCpuDstWidth>(0_d);
        pa.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(
            static_cast<uint64_t>(ChCpuChannelProfile::kOpGet));
        pa.last = ch_bool(true);

        const ch_bool a_fire = st_send_a & !redirect & ch_bool(io().a_out.ready.impl());
        io().a_out.payload <<= ch_cpu_pack(pa);
        io().a_out.valid <<= st_send_a & !redirect;

        // R 口：始终 ready（排空陈旧/错 tag 响应）
        io().r_in.ready <<= ch_bool(true);
        const auto r_bundle = ch_cpu_unpack<PR>(
            ch_uint<get_bundle_width<PR>()>(io().r_in.payload.impl()));
        const ch_bool r_valid = ch_bool(io().r_in.valid.impl());
        const ch_bool tag_match = r_bundle.fields.tag == inflight_tag;
        const ch_bool r_is_bad = r_bundle.fields.bad |
            (r_bundle.fields.status !=
             ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));
        const ch_bool r_event = st_wait & r_valid & tag_match & !redirect;

        // ── 输出流载荷（OUT_HOLD 拍交付）────────────────────
        IfIdPayloadT<Isa> op = Isa::make_if_id(
            ch_uint<Isa::kPcW>(req_pc.impl()), ch_uint<DW>(out_instr.impl()));
        io().out.payload <<= ch_cpu_pack(op);
        io().out.valid <<= st_hold & !redirect;
        const ch_bool out_fire = st_hold & !redirect & ch_bool(io().out.ready.impl());

        // ── 状态迁移 ────────────────────────────────────────
        ch_uint<3> st_next = st;
        st_next = select(redirect, ch_uint<3>(kIDLE), st_next);
        st_next = select(!redirect & want, ch_uint<3>(kSendA), st_next);
        st_next = select(a_fire, ch_uint<3>(kWaitR), st_next);
        st_next = select(r_event & r_is_bad, ch_uint<3>(kIDLE), st_next);
        st_next = select(r_event & !r_is_bad, ch_uint<3>(kOutHold), st_next);
        st_next = select(out_fire, ch_uint<3>(kIDLE), st_next);
        st->next = select(!rst_n, ch_uint<3>(kIDLE), st_next);

        // req_pc 锁存：发起请求时取 pc_in（redirect 时回到 0）
        req_pc->next = select(
            !rst_n, ch_uint<Isa::kPcW>(0_d),
            select(redirect, ch_uint<Isa::kPcW>(0_d),
                   select(want, ch_uint<Isa::kPcW>(io().pc_in.impl()), req_pc)));
        // 事务 tag：上电初值 1，不随 rst_n 清零（D4/R3）。
        next_tag->next = select(a_fire, next_tag + ch_uint<IDW>(1_d), next_tag);
        inflight_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                                    select(want, next_tag, inflight_tag));
        out_instr->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(r_event & !r_is_bad,
                                        ch_uint<DW>(r_bundle.fields.data.impl()), out_instr));
        // 交付/出错后需要重新取同一 pc ⇒ served_valid=0（下一拍可重发）
        const ch_bool served_set = out_fire;
        const ch_bool served_clr = redirect | (r_event & r_is_bad);
        const ch_bool sv = select(!rst_n, ch_bool(false),
                                  select(served_clr, ch_bool(false),
                                         select(served_set, ch_bool(true), served_valid)));
        served_valid->next = sv;
        last_pc->next = select(out_fire, req_pc, last_pc);

        // ── fetch_err 单拍脉冲（寄存 + & rst_n）──────────────
        err_reg->next = select(!rst_n, ch_bool(false), r_event & r_is_bad);
        io().fetch_err <<= err_reg & rst_n;
        io().opcode_err <<= ch_bool(false);
    }
};

} // namespace ch::ch_cpu

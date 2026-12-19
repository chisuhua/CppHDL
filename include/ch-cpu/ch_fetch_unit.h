#pragma once
// include/ch-cpu/ch_fetch_unit.h —— stream 版取指单元（I 腿 A/R）
// ADR-096 D4 / D7 R1/R3/R5：
//   · 外部 I 腿 = canonical ch_stream<PacketChannelPayload>（扁平端口）；内部输出流 → IF
//   · 无预取 · 单 outstanding · 单拍（len=0）
//   · 任意地址（含 0）可发起取指；重定向后旧响应按 tag 匹配作废
//   · fetch_err = 寄存单拍脉冲 & rst_n；错误响应丢弃并清 served ⇒ 下一拍可重发
//   · next_tag 上电初值 1、每腿独立、不随 rst_n 清零（复位保持、下次事务递增）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/ch_cpu_ports.h"
#include "ch-cpu/ch_cpu_payloads.h"
#include "ch-cpu/ch_cpu_mem_map.h"
#include "ch-cpu/ch_cpu_pack.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::ch_reg;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChFetchUnit : public ch::Component {
    static_assert(SW == 4, "ch_cpu_core_sw4_violation: RV32I core / ChFetchUnit require SW == 4");
    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_uint<32>> pc_in{"pc_in"};
        ch_in<ch_bool> redirect{"redirect"};
        StreamOutPorts<PA> a_out{"a_"};
        StreamInPorts<PR> r_in{"r_"};
        StreamOutPorts<IfIdPayload> out{"out_"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    ChFetchUnit(ch::Component *parent = nullptr, const std::string &name = "ch_fetch_unit")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        constexpr uint64_t kIDLE = 0, kSendA = 1, kWaitR = 2, kOutHold = 3;
        ch_reg<ch_uint<3>> st(ch_uint<3>(kIDLE), "st");
        ch_reg<ch_uint<32>> req_pc(ch_uint<32>(0_d), "req_pc");
        ch_reg<ch_uint<32>> last_pc(ch_uint<32>(0_d), "last_pc");
        ch_reg<ch_bool> served_valid(false, "served_valid");
        ch_reg<ch_uint<32>> out_instr(ch_uint<32>(0_d), "out_instr");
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
                             (!served_valid | (ch_uint<32>(io().pc_in.impl()) != last_pc));

        // ── A 通道输出 payload ───────────────────────────────
        PA pa;
        pa.fields.addr = req_pc;
        pa.fields.size = ch_uint<ch::interconnect::canonical::kSizeWidth>(2_d);
        pa.fields.len = ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        pa.fields.mask = ch_uint<SW>(0xF_h);
        pa.fields.tag = inflight_tag;
        pa.dst = ch_uint<kChCpuDstWidth>(0_d);
        pa.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(
            static_cast<uint64_t>(kChCpuOpGet));
        pa.last = ch_bool(true);

        const ch_bool a_fire = st_send_a & !redirect & ch_bool(io().a_out.ready.impl());
        io().a_out.payload <<= ch_cpu_pack(pa);
        io().a_out.valid <<= st_send_a & !redirect;

        // R 口：始终 ready（排空陈旧/错 tag 响应）
        io().r_in.ready <<= ch_bool(true);
        const auto r_bundle = ch_cpu_unpack<PR>(ch_uint<get_bundle_width<PR>()>(io().r_in.payload.impl()));
        const ch_bool r_valid = ch_bool(io().r_in.valid.impl());
        const ch_bool tag_match = r_bundle.fields.tag == inflight_tag;
        const ch_bool r_is_bad = r_bundle.fields.bad |
            (r_bundle.fields.status != ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));
        const ch_bool r_event = st_wait & r_valid & tag_match & !redirect;

        // ── 输出流载荷（OUT_HOLD 拍交付）────────────────────
        IfIdPayload op;
        op.pc = req_pc;
        op.instr = out_instr;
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
        req_pc->next = select(!rst_n, ch_uint<32>(0_d),
                              select(redirect, ch_uint<32>(0_d),
                                     select(want, ch_uint<32>(io().pc_in.impl()), req_pc)));
        // 事务 tag：上电初值 1，不随 rst_n 清零（D4/R3）。
        // 仅在 A 通道真正握手（a_fire）时递增：被 redirect 撤销的 SendA 未上总线，
        // 不消耗 tag（保持 1..2^IDW 的连续序列）。
        next_tag->next = select(a_fire, next_tag + ch_uint<IDW>(1_d), next_tag);
        inflight_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                                    select(want, next_tag, inflight_tag));
        out_instr->next = select(!rst_n, ch_uint<32>(0_d),
                                 select(r_event & !r_is_bad,
                                        ch_uint<32>(r_bundle.fields.data.impl()), out_instr));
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

#pragma once
// include/ch-cpu/core/channel_adapter.h —— CPU 平铺标量端口面 ↔ canonical PacketChannel 流
//
// ADR-096 D2 / D7 R1/R5 + ADR-097 D1（ISA-independent channel layer）：
//   · 无状态字段映射 + opcode 合法性判定（返回 ch_bool）；不持有拒收状态机
//   · opcode 合法集合 = CPU profile 自有 ChCpuChannelProfile::kOp* 0/1/2
//   · 表外 opcode 闭集拒收（不合成错误应答包；§6.4 错误应答表不适用）
//   · master 侧拒收由【使用组件】本地消费（不等 R；寄存单拍脉冲 opcode_err & rst_n）
//   · bad = (status != Okay)（PacketChannel payload 无 corrupt 字段）
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "ch-cpu/core/channel_profile.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"

namespace ch::ch_cpu {

using ch::core::ch_bool;
using ch::core::ch_uint;

// CPU profile opcode 合法性判定（0=Get / 1=PutFull / 2=PutPartial）
inline ch_bool chcpu_opcode_supported(ch_uint<ch::interconnect::canonical::kOpcodeWidth> opcode) {
    const ch_bool ok_get =
        opcode == ch_uint<4>(static_cast<uint64_t>(ChCpuChannelProfile::kOpGet));
    const ch_bool ok_full =
        opcode == ch_uint<4>(static_cast<uint64_t>(ChCpuChannelProfile::kOpPutFull));
    const ch_bool ok_part =
        opcode == ch_uint<4>(static_cast<uint64_t>(ChCpuChannelProfile::kOpPutPartial));
    return ok_get | ok_full | ok_part;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct ChCpuAdapter {
    static_assert((SW & (SW - 1)) == 0, "ch_cpu_sw_pow2_violation: SW MUST be a power of two");
    static_assert(SW > 0, "ch_cpu_sw_pow2_violation: SW MUST be non-zero");
    static_assert(DW == 8 * SW, "ch_cpu_dw_width_violation: DW MUST equal 8*SW");
    static_assert(IDW >= 1, "ch_cpu_idw_violation: IDW MUST be >= 1");

    using MP = ChCpuMasterPorts<AW, IDW, DW, SW>;
    using SP = ChCpuSlavePorts<AW, IDW, DW, SW>;
    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PDW = ChCpuDataPayload<DW, SW, IDW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

    // ── master 正向（build 前）：标量 → A / DW 流 ──────────────────
    // 返回值 = 「表外 opcode」判定信号（使用组件按 D7 R5 本地消费 + 寄存单拍脉冲）
    static ch_bool master_forward_in(MP &p, ch_stream<PA> &a, ch_stream<PDW> &dw) {
        PA pa;
        pa.fields.addr = ch_uint<AW>(p.a_addr.impl());
        // CPU profile：size = log2(SW) 常量 · len = 0（单拍）· last = 1（D2 字段契约）
        pa.fields.size =
            ch_uint<ch::interconnect::canonical::kSizeWidth>(ch_cpu_size_log2(SW));
        pa.fields.len = ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        pa.fields.mask = ch_uint<SW>(p.a_mask.impl());
        pa.fields.tag = ch_uint<IDW>(p.a_tag.impl());
        pa.dst = ch_uint<kChCpuDstWidth>(p.a_dst.impl());
        pa.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(p.a_opcode.impl());
        pa.last = ch_bool(true);
        a.payload = pa;

        PDW pdw;
        pdw.fields.data = ch_uint<DW>(p.dw_data.impl());
        pdw.fields.mask = ch_uint<SW>(p.dw_mask.impl());
        pdw.fields.tag = ch_uint<IDW>(p.dw_tag.impl());
        pdw.dst = ch_uint<kChCpuDstWidth>(p.a_dst.impl());
        pdw.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(p.a_opcode.impl());
        pdw.last = ch_bool(true);
        dw.payload = pdw;

        const ch_bool opcode_ok = chcpu_opcode_supported(pa.opcode);
        const ch_bool req = ch_bool(p.a_valid.impl());
        a.valid = req & opcode_ok;
        dw.valid = ch_bool(p.dw_valid.impl()) & opcode_ok;
        return req & !opcode_ok;
    }

    // master 正向 ready 接线：下游 ready（仅当 opcode 合法才回传；非法 ⇒ 本地消费）
    static void master_forward_ready(MP &p, ch_stream<PA> &a_push, ch_stream<PDW> &dw_push) {
        const ch_bool ok = chcpu_opcode_supported(ch_uint<4>(p.a_opcode.impl()));
        p.a_ready <<= ch_bool(a_push.ready.impl()) & ok;
        p.dw_ready <<= ch_bool(dw_push.ready.impl()) & ok;
    }

    // ── master 反向（build 后）：R 流 → 标量 ─────────────────────
    static void master_reverse_out(MP &m, ch_stream<PR> &r) {
        m.r_data <<= ch_uint<DW>(r.payload.fields.data.impl());
        m.r_mask <<= ch_uint<SW>(r.payload.fields.mask.impl());
        m.r_status <<= ch_uint<ch::interconnect::canonical::kRespWidth>(r.payload.fields.status.impl());
        m.r_tag <<= ch_uint<IDW>(r.payload.fields.tag.impl());
        // D2 真值表：bad = (status != Okay) —— 由 status 派生（不信任标量侧的 r_bad）
        m.r_bad <<= ch_bool(r.payload.fields.status !=
                            ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));
        m.r_valid <<= ch_bool(r.valid.impl());
    }

    // ── 封装层方向（D7 R1）：Core 的 A/DW 流 → 顶层平铺标量输出 ───
    // 顶层端口面 = ChCpuMasterPorts（CPU 驱动外部 slave 模型）；本函数把 Core
    // 产生的流 payload 落到标量端口，并把标量 ready 回接到流。
    static void master_stream_out(MP &m, ch_stream<PA> &a, ch_stream<PDW> &dw) {
        m.a_addr <<= ch_uint<AW>(a.payload.fields.addr.impl());
        m.a_size <<= ch_uint<ch::interconnect::canonical::kSizeWidth>(a.payload.fields.size.impl());
        m.a_len <<= ch_uint<ch::interconnect::canonical::kLenWidth>(a.payload.fields.len.impl());
        m.a_mask <<= ch_uint<SW>(a.payload.fields.mask.impl());
        m.a_tag <<= ch_uint<IDW>(a.payload.fields.tag.impl());
        m.a_opcode <<= ch_uint<ch::interconnect::canonical::kOpcodeWidth>(a.payload.opcode.impl());
        m.a_dst <<= ch_uint<kChCpuDstWidth>(a.payload.dst.impl());
        m.a_valid <<= ch_bool(a.valid.impl());

        m.dw_data <<= ch_uint<DW>(dw.payload.fields.data.impl());
        m.dw_mask <<= ch_uint<SW>(dw.payload.fields.mask.impl());
        m.dw_tag <<= ch_uint<IDW>(dw.payload.fields.tag.impl());
        m.dw_valid <<= ch_bool(dw.valid.impl());

        a.ready <<= ch_bool(m.a_ready.impl());
        dw.ready <<= ch_bool(m.dw_ready.impl());
    }

    // 封装层方向：顶层平铺标量 R 输入 → Core 的 R 流
    static void master_stream_in(MP &m, ch_stream<PR> &r) {
        PR pr;
        pr.fields.data = ch_uint<DW>(m.r_data.impl());
        pr.fields.mask = ch_uint<SW>(m.r_mask.impl());
        pr.fields.status = ch_uint<ch::interconnect::canonical::kRespWidth>(m.r_status.impl());
        pr.fields.tag = ch_uint<IDW>(m.r_tag.impl());
        // D2 真值表：bad = (status != Okay)
        pr.fields.bad = ch_bool(pr.fields.status !=
                                ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));
        pr.dst = ch_uint<kChCpuDstWidth>(0_d);
        pr.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(0_d);
        pr.last = ch_bool(true);
        r.payload = pr;
        r.valid = ch_bool(m.r_valid.impl());
        m.r_ready <<= ch_bool(r.ready.impl());
    }

    // ── slave 正向 ready 接线（build 后）───────────────────────────
    static void slave_forward_ready(SP &s, ch_stream<PA> &a_push, ch_stream<PDW> &dw_push) {
        s.a_ready <<= ch_bool(a_push.ready.impl());
        s.dw_ready <<= ch_bool(dw_push.ready.impl());
    }

    // ── slave 反向 ready 接线（build 后）───────────────────────────
    static void slave_reverse_ready(SP &s, ch_stream<PR> &r_push) {
        s.r_ready <<= ch_bool(r_push.ready.impl());
    }

    // ── slave 正向（build 后）：A / DW 流 → 标量 ──────────────────
    // 返回值 = 「非法帧」判定信号（D5 L1 闭集拒收）：`len!=0` 或 `last!=1`（A / DW）
    // ⇒ 不发起/不接受事务（`s.a_valid` / `s.dw_valid` 门控为 0；不落盘、不合成错误应答包）
    static ch_bool slave_forward_out(SP &s, ch_stream<PA> &a, ch_stream<PDW> &dw) {
        const ch_bool len_ok =
            ch_uint<ch::interconnect::canonical::kLenWidth>(a.payload.fields.len.impl()) ==
            ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        const ch_bool frame_ok =
            len_ok & ch_bool(a.payload.last.impl()) & ch_bool(dw.payload.last.impl());

        s.a_addr <<= ch_uint<AW>(a.payload.fields.addr.impl());
        s.a_size <<= ch_uint<ch::interconnect::canonical::kSizeWidth>(a.payload.fields.size.impl());
        s.a_len <<= ch_uint<ch::interconnect::canonical::kLenWidth>(a.payload.fields.len.impl());
        s.a_mask <<= ch_uint<SW>(a.payload.fields.mask.impl());
        s.a_tag <<= ch_uint<IDW>(a.payload.fields.tag.impl());
        s.a_opcode <<= ch_uint<ch::interconnect::canonical::kOpcodeWidth>(a.payload.opcode.impl());
        s.a_dst <<= ch_uint<kChCpuDstWidth>(a.payload.dst.impl());
        s.a_valid <<= ch_bool(a.valid.impl()) & frame_ok;

        s.dw_data <<= ch_uint<DW>(dw.payload.fields.data.impl());
        s.dw_mask <<= ch_uint<SW>(dw.payload.fields.mask.impl());
        s.dw_tag <<= ch_uint<IDW>(dw.payload.fields.tag.impl());
        s.dw_valid <<= ch_bool(dw.valid.impl()) & frame_ok;
        return !frame_ok;
    }

    // ── slave 反向（build 前）：标量 → R 流 ───────────────────────
    // 返回值 = 「表外 opcode」判定信号（从端闭集拒收：丢弃 + 观测口，不合成错误应答包）
    static ch_bool slave_reverse_in(SP &s, ch_stream<PR> &r) {
        PR pr;
        pr.fields.data = ch_uint<DW>(s.r_data.impl());
        pr.fields.mask = ch_uint<SW>(s.r_mask.impl());
        pr.fields.status =
            ch_uint<ch::interconnect::canonical::kRespWidth>(s.r_status.impl());
        pr.fields.tag = ch_uint<IDW>(s.r_tag.impl());
        // D2 真值表：bad = (status != Okay)
        pr.fields.bad = ch_bool(pr.fields.status !=
                                ch_uint<ch::interconnect::canonical::kRespWidth>(0_d));
        pr.dst = ch_uint<kChCpuDstWidth>(s.a_dst.impl());
        pr.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(s.a_opcode.impl());
        pr.last = ch_bool(true);
        r.payload = pr;
        r.valid = ch_bool(s.r_valid.impl());

        const ch_bool opcode_ok = chcpu_opcode_supported(pr.opcode);
        return !opcode_ok;
    }
};

} // namespace ch::ch_cpu

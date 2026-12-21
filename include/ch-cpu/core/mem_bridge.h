#pragma once
// include/ch-cpu/core/mem_bridge.h —— CPU-profile ↔ canonical MemMapped 单拍桥
//
// ADR-098 D2（bridge 归 `include/ch-cpu`；ch-cache 不认识 CPU profile；本桥是
// ADR-093 V8 / ADR-094 D3「跨族桥接待真实消费者另立 ADR」的**唯一放开点**）：
//   · CPU 侧 = flat stream 端口（与 `ChCpuCoreT` 的 `d_a` / `d_dw` / `d_r` 同形）
//   · fabric 侧 = `canonical::MemMappedSlavePorts`（宿主 `__io` 内 · ADR-092 D1）
//   · 桥是 CPU profile 的**从端**：违例帧**本地消费**（不发起事务 · 不等 R ·
//     不合成错误应答包 · ADR-096 D7 R5）⇒ `opcode_err` 是唯一可观测出口
//   · 读 / 写响应合流为单一 R（固定优先级 `rd_beat` 优先 + `wr_resp` 1 深保持）
//   · `R.tag` 由桥**锁存的 CPU 请求 tag 回填**（不取下游 id ⇒ 无 ID 协议恒 0 也安全）
//   · I 腿（`kWriteCapable=false`）**不暴露 DW 输入** + 写通道恒 0
//
// 依赖方向（ADR-096 D1 / ADR-098 D1）：只依赖 `include/interconnect/canonical/**`
// 与 `include/core/**` / `include/chlib/**` ⇒ MUST NOT include `cpu/**`、
// `ch-cache/**`、`interconnect/proto/**`。
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/core/payload_codec.h"
#include "ch-cpu/core/stream_ports.h"

#include <cstdint>
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::get_bundle_width;
using ch::core::select;

// ── 条件端口组：DW 输入**仅 D 腿存在**（ADR-098 D2「I 腿只暴露 A 输入 + R 输出」）──
// ⚠️ 偏特化的空体 ⇒ I 腿的 `__io` 里该成员**不含任何端口** ⇒ 端口面无 DW。
template <bool kWriteCapable, typename PDW>
struct ChCpuBridgeDwPort {
    // kWriteCapable == false ⇒ I 腿**无 DW 端口**（成员为空）
};

template <typename PDW>
struct ChCpuBridgeDwPort<true, PDW> {
    StreamInPorts<PDW> dw_in{"dw_in_"};
};

/// CPU-profile ↔ canonical MemMapped 单拍桥（ADR-098 D2）。
///
/// 模板参数：`AW` 地址位宽 · `IDW` id 位宽 · `DW` 数据位宽 · `SW` 字节道数 ·
/// `kWriteCapable`（false = I 腿只读特化：CPU 侧无 DW 口 + 写通道恒 0）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, bool kWriteCapable>
class ChCpuMemBridge : public ch::Component {
    static_assert((SW & (SW - 1)) == 0,
                  "ch_cpu_sw_pow2_violation: SW MUST be a power of two");
    static_assert(SW > 0, "ch_cpu_sw_pow2_violation: SW MUST be non-zero");
    static_assert(DW == 8 * SW, "ch_cpu_dw_width_violation: DW MUST equal 8*SW");
    static_assert(IDW >= 1, "ch_cpu_idw_violation: IDW MUST be >= 1");

    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PDW = ChCpuDataPayload<DW, SW, IDW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // CPU 侧（flat stream 端口 · 与 ChCpuCoreT 的 d_a / d_dw / d_r 同形）
        StreamInPorts<PA> a_in{"a_in_"};
        ChCpuBridgeDwPort<kWriteCapable, PDW> dw;
        StreamOutPorts<PR> r_out{"r_out_"};
        // fabric 侧（canonical MemMapped 从端口面 · ADR-092 D1）
        ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW> fabric{"fabric_"};
        // 违例观测（寄存单拍 · `& rst_n`）
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    ChCpuMemBridge(ch::Component *parent = nullptr,
                   const std::string &name = "ch_cpu_mem_bridge")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ══ 状态机 ═══════════════════════════════════════════════════════
        // kIdle=0 · kWaitDw=1 · kSendRd=2 · kSendWrAddr=3 · kSendWrBeat=4 · kWaitR=5
        ch_reg<ch_uint<3>> st(ch_uint<3>(0_d), "st");
        // 请求锁存（A 接受拍锁存）
        ch_reg<ch_uint<AW>> req_addr(ch_uint<AW>(0_d), "req_addr");
        ch_reg<ch_uint<3>> req_size(ch_uint<3>(0_d), "req_size");
        ch_reg<ch_uint<SW>> req_mask(ch_uint<SW>(0_d), "req_mask");
        ch_reg<ch_uint<IDW>> req_tag(ch_uint<IDW>(0_d), "req_tag");
        ch_reg<ch_uint<4>> req_op(ch_uint<4>(0_d), "req_op");
        // 写数据锁存（发起写事务拍锁存）
        ch_reg<ch_uint<DW>> wr_data(ch_uint<DW>(0_d), "wr_data");
        ch_reg<ch_uint<SW>> wr_mask(ch_uint<SW>(0_d), "wr_mask");
        // early-DW 1 深暂存槽
        ch_reg<ch_bool> dw_slot_valid(false, "dw_slot_valid");
        ch_reg<ch_uint<DW>> dw_slot_data(ch_uint<DW>(0_d), "dw_slot_data");
        ch_reg<ch_uint<SW>> dw_slot_mask(ch_uint<SW>(0_d), "dw_slot_mask");
        ch_reg<ch_uint<IDW>> dw_slot_tag(ch_uint<IDW>(0_d), "dw_slot_tag");
        // 读响应寄存器（fabric → CPU）
        ch_reg<ch_bool> rd_rsp_valid(false, "rd_rsp_valid");
        ch_reg<ch_uint<DW>> rd_rsp_data(ch_uint<DW>(0_d), "rd_rsp_data");
        ch_reg<ch_uint<3>> rd_rsp_status(ch_uint<3>(0_d), "rd_rsp_status");
        ch_reg<ch_uint<IDW>> rd_rsp_tag(ch_uint<IDW>(0_d), "rd_rsp_tag");
        // 写响应寄存器（fabric → CPU · 1 深保持）
        ch_reg<ch_bool> wr_rsp_valid(false, "wr_rsp_valid");
        ch_reg<ch_uint<3>> wr_rsp_status(ch_uint<3>(0_d), "wr_rsp_status");
        ch_reg<ch_uint<IDW>> wr_rsp_tag(ch_uint<IDW>(0_d), "wr_rsp_tag");
        // 违例单拍脉冲
        ch_reg<ch_bool> err_reg(false, "err_reg");

        const ch_bool rst_n = ch_bool(io().rst_n.impl());
        // 全 1 掩码（逐位构造 ⇒ SW=64 时无移位 UB）
        uint64_t ones_bits = 0;
        for (unsigned i = 0; i < SW; ++i) {
            ones_bits |= (uint64_t{1} << i);
        }
        const ch_uint<SW> all_ones = ch_uint<SW>(ones_bits);

        // ══ A 通道解码 ═══════════════════════════════════════════════════
        const auto pa = ch_cpu_unpack<PA>(
            ch_uint<get_bundle_width<PA>()>(io().a_in.payload.impl()));
        const ch_uint<4> a_op = pa.opcode;
        const ch_bool a_is_get = (a_op == ch_uint<4>(ChCpuChannelProfile::kOpGet));
        const ch_bool a_is_put_full =
            (a_op == ch_uint<4>(ChCpuChannelProfile::kOpPutFull));
        const ch_bool a_is_put_partial =
            (a_op == ch_uint<4>(ChCpuChannelProfile::kOpPutPartial));
        const ch_bool a_op_in_table =
            a_is_get | a_is_put_full | a_is_put_partial;
        // I 腿只读 ⇒ 写 opcode 视为表外（本地消费）
        const ch_bool a_op_legal =
            select(ch_bool(kWriteCapable), a_op_in_table, a_is_get);
        // 帧合法：len == 0（单拍）· last == 1
        const ch_bool a_frame_ok =
            (pa.fields.len == ch_uint<ch::interconnect::canonical::kLenWidth>(0_d)) &
            pa.last;
        // 读事务：A.mask 必须全 1
        const ch_bool a_read_mask_ok = (pa.fields.mask == all_ones);

        // ══ DW 通道（仅 D 腿存在；I 腿恒「无 DW」）═════════════════════
        struct DwIn {
            ch_bool valid;
            ch_bool fire;
            ch_bool ok;   // 帧合法（last == 1 ⇒ 单拍）
            ch_uint<DW> data;
            ch_uint<SW> mask;
            ch_uint<IDW> tag;
        };
        DwIn dwin{false, false, false, ch_uint<DW>(0_d), ch_uint<SW>(0_d),
                  ch_uint<IDW>(0_d)};
        if constexpr (kWriteCapable) {
            const auto pdw = ch_cpu_unpack<PDW>(
                ch_uint<get_bundle_width<PDW>()>(io().dw.dw_in.payload.impl()));
            dwin.valid = ch_bool(io().dw.dw_in.valid.impl());
            dwin.data = ch_uint<DW>(pdw.fields.data.impl());
            dwin.mask = ch_uint<SW>(pdw.fields.mask.impl());
            dwin.tag = ch_uint<IDW>(pdw.fields.tag.impl());
            // DW 恒被消费（孤儿 / 非法帧也消费 ⇒ 不制造假握手死锁；丢弃 + 脉冲）
            dwin.fire = dwin.valid;
            // 帧合法：last == 1（单拍 ⇒ 末拍恒 1；否则会被静默截断）
            dwin.ok = dwin.valid & ch_bool(pdw.last.impl());
            io().dw.dw_in.ready <<= ch_bool(true);
        }

        // ══ 状态解码 ═════════════════════════════════════════════════════
        const ch_bool st_idle = (st == ch_uint<3>(0_d));
        const ch_bool st_waitdw = (st == ch_uint<3>(1_d));
        const ch_bool st_sendrd = (st == ch_uint<3>(2_d));
        const ch_bool st_sendwra = (st == ch_uint<3>(3_d));
        const ch_bool st_sendwrb = (st == ch_uint<3>(4_d));
        const ch_bool st_waitr = (st == ch_uint<3>(5_d));

        // ══ A 接受 ═══════════════════════════════════════════════════════
        // 单 outstanding：仅在空闲且无待交付响应时接受新的 A
        const ch_bool a_ready = st_idle & !rd_rsp_valid & !wr_rsp_valid;
        io().a_in.ready <<= a_ready;
        const ch_bool a_fire = a_ready & ch_bool(io().a_in.valid.impl());

        // 读请求合法性（opcode 表内 · 帧合法 · mask 全 1）
        const ch_bool read_legal = a_op_legal & a_is_get & a_frame_ok & a_read_mask_ok;
        // 写请求 opcode 合法性（mask 一致性待 DW 到达后判定）
        const ch_bool write_op_legal =
            a_op_legal & (a_is_put_full | a_is_put_partial) & a_frame_ok;

        // ══ 写事务的 DW 来源 ═════════════════════════════════════════════
        //  ① 同拍 DW（tag 与 A.tag 一致）② 槽内 DW（tag 与 A.tag 一致）
        const ch_bool dw_now_match = dwin.ok & (dwin.tag == pa.fields.tag);
        const ch_bool slot_match = dw_slot_valid & (dw_slot_tag == pa.fields.tag);
        // 写 mask 一致性：A.mask == DW.mask；PutFull ⇒ DW.mask 全 1；PutPartial ⇒ 任意
        const ch_bool wr_mask_ok_now =
            (pa.fields.mask == dwin.mask) &
            (a_is_put_partial | (dwin.mask == all_ones));
        const ch_bool wr_mask_ok_slot =
            (pa.fields.mask == dw_slot_mask) &
            (a_is_put_partial | (dw_slot_mask == all_ones));
        const ch_bool wr_mask_ok_wait =
            (req_mask == dwin.mask) &
            ((req_op == ch_uint<4>(ChCpuChannelProfile::kOpPutPartial)) |
             (dwin.mask == all_ones));

        const ch_bool wr_from_now = a_fire & write_op_legal & dw_now_match;
        const ch_bool wr_from_slot =
            a_fire & write_op_legal & !dw_now_match & slot_match;
        // 写请求被接受但 DW 未到齐 ⇒ 等 DW
        const ch_bool wr_wait =
            a_fire & write_op_legal & !dw_now_match & !slot_match;
        // kWaitDw 收到同 tag DW
        const ch_bool dw_complete =
            st_waitdw & dwin.ok & (dwin.tag == req_tag);
        // 写事务发起（三个来源）
        const ch_bool wr_issue_now = wr_from_now & wr_mask_ok_now;
        const ch_bool wr_issue_slot = wr_from_slot & wr_mask_ok_slot;
        const ch_bool wr_issue_wait = dw_complete & wr_mask_ok_wait;
        const ch_bool wr_issue_any = wr_issue_now | wr_issue_slot | wr_issue_wait;
        const ch_uint<DW> wr_data_sel =
            select(wr_issue_now, dwin.data,
                   select(wr_issue_slot, dw_slot_data, dwin.data));
        const ch_uint<SW> wr_mask_sel =
            select(wr_issue_now, dwin.mask,
                   select(wr_issue_slot, dw_slot_mask, dwin.mask));

        // ══ DW 去向（入槽 / 孤儿）════════════════════════════════════════
        const ch_bool dw_in_used =
            (st_waitdw & dwin.ok & (dwin.tag == req_tag)) |
            (a_fire & write_op_legal & dwin.ok & (dwin.tag == pa.fields.tag));
        const ch_bool dw_to_slot = st_idle & dwin.ok & !a_fire & !dw_slot_valid;
        const ch_bool dw_orphan = dwin.fire & !dw_in_used & !dw_to_slot;
        // 槽内 DW 的归宿：被写事务取用 / 孤儿（丢弃 + 脉冲）
        const ch_bool slot_used =
            a_fire & write_op_legal & slot_match & !dw_in_used;
        const ch_bool slot_orphan = dw_slot_valid & a_fire & !slot_used;

        // ══ 违例（本地消费 · 不发起事务 · 不等 R）════════════════════════
        // ① A 表外 opcode / 非法帧（len≠0 · last!=1）/ 读事务 mask 非全 1
        const ch_bool a_violate =
            a_fire & (!a_op_legal | !a_frame_ok | (a_is_get & !a_read_mask_ok));
        const ch_bool wr_mask_violate =
            (wr_from_now & !wr_mask_ok_now) | (wr_from_slot & !wr_mask_ok_slot) |
            (dw_complete & !wr_mask_ok_wait);

        // ══ fabric 侧：读请求 ════════════════════════════════════════════
        io().fabric.rd_req_addr <<= req_addr;
        io().fabric.rd_req_opcode <<=
            ch_uint<4>(ch::interconnect::canonical::kOpGet);
        io().fabric.rd_req_size <<= req_size;
        io().fabric.rd_req_len <<=
            ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
        io().fabric.rd_req_burst <<=
            ch_uint<2>(ch::interconnect::canonical::kBurstIncr);
        io().fabric.rd_req_id <<= req_tag;
        io().fabric.rd_req_valid <<= st_sendrd;

        // ══ fabric 侧：写请求（wr_addr → wr_beat 顺序 · canonical 硬约束）══
        // ⚠️ `MemMappedCore` 的 `wr_beat_ready` 在写地址被接受前恒 0 ⇒ 必须先发地址
        if constexpr (kWriteCapable) {
            const ch_uint<4> wr_op_canonical =
                select((req_op == ch_uint<4>(ChCpuChannelProfile::kOpPutFull)),
                       ch_uint<4>(ch::interconnect::canonical::kOpPutFull),
                       ch_uint<4>(ch::interconnect::canonical::kOpPutPartial));
            io().fabric.wr_addr_addr <<= req_addr;
            io().fabric.wr_addr_opcode <<= wr_op_canonical;
            io().fabric.wr_addr_size <<= req_size;
            io().fabric.wr_addr_len <<=
                ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
            io().fabric.wr_addr_burst <<=
                ch_uint<2>(ch::interconnect::canonical::kBurstIncr);
            io().fabric.wr_addr_id <<= req_tag;
            io().fabric.wr_addr_valid <<= st_sendwra;
            io().fabric.wr_beat_data <<= wr_data;
            io().fabric.wr_beat_wstrb <<= wr_mask;
            io().fabric.wr_beat_last <<= ch_bool(true);
            io().fabric.wr_beat_valid <<= st_sendwrb;
        } else {
            // I 腿只读特化：**写通道完全 tie 0**（含 payload ⇒ 字段契约表的 tie 值成立）
            io().fabric.wr_addr_addr <<= ch_uint<AW>(0_d);
            io().fabric.wr_addr_opcode <<= ch_uint<4>(0_d);
            io().fabric.wr_addr_size <<= ch_uint<3>(0_d);
            io().fabric.wr_addr_len <<=
                ch_uint<ch::interconnect::canonical::kLenWidth>(0_d);
            io().fabric.wr_addr_burst <<= ch_uint<2>(0_d);
            io().fabric.wr_addr_id <<= ch_uint<IDW>(0_d);
            io().fabric.wr_addr_valid <<= ch_bool(false);
            io().fabric.wr_beat_data <<= ch_uint<DW>(0_d);
            io().fabric.wr_beat_wstrb <<= ch_uint<SW>(0_d);
            io().fabric.wr_beat_last <<= ch_bool(false);
            io().fabric.wr_beat_valid <<= ch_bool(false);
        }

        // ══ fabric 侧：读响应捕获 ════════════════════════════════════════
        // `norm(resp, corrupt)`：Okay && corrupt ⇒ SlaveErr；其余原样
        const ch_uint<3> rd_resp =
            ch_uint<3>(io().fabric.rd_beat_resp.impl());
        const ch_bool rd_corrupt = ch_bool(io().fabric.rd_beat_corrupt.impl());
        const ch_bool rd_corrupt_norm =
            (rd_resp == ch_uint<3>(ch::interconnect::canonical::kRespOkay)) &
            rd_corrupt;
        const ch_uint<3> rd_status_norm =
            select(rd_corrupt_norm,
                   ch_uint<3>(ch::interconnect::canonical::kRespSlaveErr), rd_resp);
        // `last != 1` ⇒ 显式失败应答（SlaveErr · data=0）+ opcode_err
        const ch_bool rd_last_bad = !ch_bool(io().fabric.rd_beat_last.impl());
        const ch_uint<3> rd_status =
            select(rd_last_bad, ch_uint<3>(ch::interconnect::canonical::kRespSlaveErr),
                   rd_status_norm);
        const ch_uint<DW> rd_data =
            select(rd_last_bad, ch_uint<DW>(0_d),
                   ch_uint<DW>(io().fabric.rd_beat_data.impl()));
        // ready：**只在「能捕获」或「空闲排空」时拉高**
        // ⚠️ canonical 模型允许**组合应答**（例：wishbone_classic 的 typ=0 ack 从端）⇒
        //    写响应可能与**末拍 `wr_beat` 握手同拍**到达（此时桥仍在 kSendWrBeat）⇒
        //    若此刻拉高 ready ⇒ 响应被 fabric 视为已握手 ⇒ **销毁**（桥随后在
        //    kWaitR 无超时死等）⇒ ⇒ 故此处在「不能捕获」时**不拉高** ⇒
        //    fabric 保持 valid（标准 valid/ready）⇒ 桥进入 kWaitR 后再捕获 ⇒ **不丢响应**。
        const ch_bool rd_beat_ready = !rd_rsp_valid & (st_idle | st_waitr);
        io().fabric.rd_beat_ready <<= rd_beat_ready;
        // ⚠️ 捕获门控 = 「有在途事务且在等响应」（`st_waitr`）⇒
        //    ① 空闲期的 stray 响应被 ready 排空但**不捕获**（不误上送）
        //    ② 同拍 rd_beat + wr_resp **都**被捕获 ⇒ 读优先 + 写 1 深保持
        const ch_bool rd_capture =
            st_waitr & ch_bool(io().fabric.rd_beat_valid.impl()) & rd_beat_ready;

        // ══ fabric 侧：写响应捕获 ════════════════════════════════════════
        const ch_uint<3> wr_resp =
            ch_uint<3>(io().fabric.wr_resp_resp.impl());
        const ch_bool wr_corrupt = ch_bool(io().fabric.wr_resp_corrupt.impl());
        const ch_bool wr_corrupt_norm =
            (wr_resp == ch_uint<3>(ch::interconnect::canonical::kRespOkay)) &
            wr_corrupt;
        const ch_uint<3> wr_status =
            select(wr_corrupt_norm,
                   ch_uint<3>(ch::interconnect::canonical::kRespSlaveErr), wr_resp);
        const ch_bool wr_resp_ready = !wr_rsp_valid & (st_idle | st_waitr);
        io().fabric.wr_resp_ready <<= wr_resp_ready;
        const ch_bool wr_capture =
            st_waitr & ch_bool(io().fabric.wr_resp_valid.impl()) & wr_resp_ready;

        // ══ R 输出（读优先 · 写 1 深保持）════════════════════════════════
        const ch_bool r_valid = rd_rsp_valid | wr_rsp_valid;
        io().r_out.valid <<= r_valid;
        const ch_uint<DW> r_data =
            select(rd_rsp_valid, rd_rsp_data, ch_uint<DW>(0_d));
        const ch_uint<SW> r_mask = select(rd_rsp_valid, all_ones, ch_uint<SW>(0_d));
        const ch_uint<3> r_status = select(rd_rsp_valid, rd_rsp_status, wr_rsp_status);
        const ch_uint<IDW> r_tag = select(rd_rsp_valid, rd_rsp_tag, wr_rsp_tag);
        // `bad == (status != Okay)`（由 status 派生 · 不信任下游 bad 位）
        const ch_bool r_bad = (r_status != ch_uint<3>(ch::interconnect::canonical::kRespOkay));

        PR pr;
        pr.fields.data = r_data;
        pr.fields.mask = r_mask;
        pr.fields.status = r_status;
        pr.fields.tag = r_tag;
        pr.fields.bad = r_bad;
        pr.dst = ch_uint<kChCpuDstWidth>(0_d);
        pr.opcode = ch_uint<ch::interconnect::canonical::kOpcodeWidth>(0_d);
        pr.last = ch_bool(true);
        io().r_out.payload <<= ch_cpu_pack(pr);

        const ch_bool r_fire = r_valid & ch_bool(io().r_out.ready.impl());
        const ch_bool r_rd_fire = r_fire & rd_rsp_valid;
        const ch_bool r_wr_fire = r_fire & !rd_rsp_valid;

        // ══ 状态推进 ═════════════════════════════════════════════════════
        const ch_bool rd_fire = st_sendrd & ch_bool(io().fabric.rd_req_ready.impl());
        const ch_bool wra_fire =
            st_sendwra & ch_bool(io().fabric.wr_addr_ready.impl());
        const ch_bool wrb_fire =
            st_sendwrb & ch_bool(io().fabric.wr_beat_ready.impl());
        const ch_bool rsp_capture = rd_capture | wr_capture;

        ch_uint<3> st_next = st;
        st_next = select(a_fire & read_legal, ch_uint<3>(2_d), st_next);
        st_next = select(wr_issue_any, ch_uint<3>(3_d), st_next);
        st_next = select(wr_wait, ch_uint<3>(1_d), st_next);
        st_next = select(wr_mask_violate, ch_uint<3>(0_d), st_next);
        st_next = select(rd_fire, ch_uint<3>(5_d), st_next);
        st_next = select(wra_fire, ch_uint<3>(4_d), st_next);
        st_next = select(wrb_fire, ch_uint<3>(5_d), st_next);
        st_next = select(rsp_capture, ch_uint<3>(0_d), st_next);
        st->next = select(!rst_n, ch_uint<3>(0_d), st_next);

        // ══ 寄存器 ═══════════════════════════════════════════════════════
        const ch_bool req_latch = a_fire & (read_legal | write_op_legal);
        req_addr->next = select(!rst_n, ch_uint<AW>(0_d),
                                select(req_latch, ch_uint<AW>(pa.fields.addr.impl()),
                                       req_addr));
        req_size->next = select(!rst_n, ch_uint<3>(0_d),
                                select(req_latch, ch_uint<3>(pa.fields.size.impl()),
                                       req_size));
        req_mask->next = select(!rst_n, ch_uint<SW>(0_d),
                                select(req_latch, ch_uint<SW>(pa.fields.mask.impl()),
                                       req_mask));
        req_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                               select(req_latch, ch_uint<IDW>(pa.fields.tag.impl()),
                                      req_tag));
        req_op->next = select(!rst_n, ch_uint<4>(0_d),
                              select(req_latch, ch_uint<4>(a_op), req_op));
        wr_data->next = select(!rst_n, ch_uint<DW>(0_d),
                               select(wr_issue_any, wr_data_sel, wr_data));
        wr_mask->next = select(!rst_n, ch_uint<SW>(0_d),
                               select(wr_issue_any, wr_mask_sel, wr_mask));

        // early-DW 槽
        dw_slot_valid->next =
            select(!rst_n, ch_bool(false),
                   select(dw_to_slot, ch_bool(true),
                          select(slot_used | slot_orphan, ch_bool(false), dw_slot_valid)));
        dw_slot_data->next = select(dw_to_slot, dwin.data, dw_slot_data);
        dw_slot_mask->next = select(dw_to_slot, dwin.mask, dw_slot_mask);
        dw_slot_tag->next = select(dw_to_slot, dwin.tag, dw_slot_tag);

        // 读响应寄存器
        rd_rsp_valid->next =
            select(!rst_n, ch_bool(false),
                   select(rd_capture, ch_bool(true),
                          select(r_rd_fire, ch_bool(false), rd_rsp_valid)));
        rd_rsp_data->next = select(!rst_n, ch_uint<DW>(0_d),
                                   select(rd_capture, rd_data, rd_rsp_data));
        rd_rsp_status->next = select(!rst_n, ch_uint<3>(0_d),
                                     select(rd_capture, rd_status, rd_rsp_status));
        rd_rsp_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                                  select(rd_capture, req_tag, rd_rsp_tag));
        // 写响应寄存器（1 深保持）
        wr_rsp_valid->next =
            select(!rst_n, ch_bool(false),
                   select(wr_capture, ch_bool(true),
                          select(r_wr_fire, ch_bool(false), wr_rsp_valid)));
        wr_rsp_status->next = select(!rst_n, ch_uint<3>(0_d),
                                     select(wr_capture, wr_status, wr_rsp_status));
        wr_rsp_tag->next = select(!rst_n, ch_uint<IDW>(0_d),
                                  select(wr_capture, req_tag, wr_rsp_tag));

        // 违例单拍脉冲（`& rst_n` 门控在输出侧）
        const ch_bool violate = a_violate | wr_mask_violate | dw_orphan |
                                slot_orphan | (rd_capture & rd_last_bad);
        err_reg->next = select(!rst_n, ch_bool(false),
                               select(violate, ch_bool(true), ch_bool(false)));
        io().opcode_err <<= err_reg & rst_n;
    }
};

} // namespace ch::ch_cpu

#pragma once
// include/ch-cpu/core/stages.h —— 5 个独立 stream stage 模板（IF/ID/EX/MEM/WB）
// ADR-097 D2/D3：ISA-independent generic microarchitecture templates.
//   · 每级独立 Component；端口 = 扁平流（bits/valid/ready）语义 = ch_stream<StagePayload>
//   · 控制面 = 带外显式单拍端口（flush / stall）；被 kill token 写使能清 0
//   · 共享状态（regfile / system state）为显式读写口；级间无隐式共享信号
//   · 寄存用 serialize/deserialize 为 ch_uint<W>（禁止 ch_reg<Bundle>）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/core/stream_ports.h"
#include "ch-cpu/core/payload_codec.h"
#include "ch-cpu/core/isa_contract.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::bits;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::sext;
using ch::core::zext;
using ch::core::shl;
using ch::core::ch_reg;
using ch::core::ch_uint;

// ── IF stage：取回指令的弹性缓冲（可被 flush 杀）─────────────────
template <typename Isa> class ChIfStageT : public ch::Component {
public:
    using Payload = IfIdPayloadT<Isa>;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<Payload> in{"in_"};
        StreamOutPorts<Payload> out{"out_"};
    )
    ChIfStageT(ch::Component *parent = nullptr, const std::string &name = "ch_if_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        constexpr unsigned W = get_bundle_width<Payload>();
        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = (!v) | transfer;
        io().in.ready <<= slot_free & (!flush);
        const ch_bool capture = slot_free & (!flush) & ch_bool(io().in.valid.impl());
        v->next = select((!io().rst_n) | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_uint<W>(io().in.payload.impl()), bits_r));
    }
};

// ── ID stage：解码 + 读 regfile/system state（stall = hazard 反压）──
template <typename Isa> class ChIdStageT : public ch::Component {
public:
    using InPayload = IfIdPayloadT<Isa>;
    using OutPayload = typename Isa::IdExPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> stall{"stall"};
        StreamInPorts<InPayload> in{"in_"};
        StreamOutPorts<OutPayload> out{"out_"};
        // regfile 读口（共享状态显式端口）
        ch_out<ch_uint<Isa::kRegIdxW>> rf_rs1{"rf_rs1"};
        ch_out<ch_uint<Isa::kRegIdxW>> rf_rs2{"rf_rs2"};
        ch_in<ch_uint<Isa::kXlen>> rf_rs1_data{"rf_rs1_data"};
        ch_in<ch_uint<Isa::kXlen>> rf_rs2_data{"rf_rs2_data"};
        // system state 读口
        ch_out<ch_uint<Isa::kSysAddrW>> sys_raddr{"sys_raddr"};
        ch_in<ch_uint<Isa::kSysDataW>> sys_rdata{"sys_rdata"};
        // 当前输入 token 的源索引与依赖键（供 hazard 检测）
        ch_out<ch_uint<Isa::kRegIdxW>> cur_rs1{"cur_rs1"};
        ch_out<ch_uint<Isa::kRegIdxW>> cur_rs2{"cur_rs2"};
        ch_out<ch_bool> cur_key_valid{"cur_key_valid"};
        ch_out<ch_uint<Isa::kHazardKeyW>> cur_key{"cur_key"};
        // 本级**已寄存**token 的写回/依赖键字段（hazard 需要；窄口）
        ch_out<ch_bool> tok_dest_we{"tok_dest_we"};
        ch_out<ch_uint<Isa::kRegIdxW>> tok_dest_idx{"tok_dest_idx"};
        ch_out<ch_bool> tok_key_valid{"tok_key_valid"};
        ch_out<ch_uint<Isa::kHazardKeyW>> tok_key{"tok_key"};
    )
    ChIdStageT(ch::Component *parent = nullptr, const std::string &name = "ch_id_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        constexpr unsigned W = get_bundle_width<OutPayload>();
        const auto in_b = ch_cpu_unpack<InPayload>(
            ch_uint<get_bundle_width<InPayload>()>(io().in.payload.impl()));
        const auto d = Isa::decode(ch_uint<Isa::kInstrW>(in_b.instr.impl()));

        const auto src = Isa::dec_src(d);
        io().rf_rs1 <<= ch_uint<Isa::kRegIdxW>(src.rs1.impl());
        io().rf_rs2 <<= ch_uint<Isa::kRegIdxW>(src.rs2.impl());
        const auto sr = Isa::dec_sys_read(d);
        io().sys_raddr <<= ch_uint<Isa::kSysAddrW>(sr.addr.impl());
        const auto dk = Isa::dec_key(d);
        io().cur_rs1 <<= ch_uint<Isa::kRegIdxW>(src.rs1.impl());
        io().cur_rs2 <<= ch_uint<Isa::kRegIdxW>(src.rs2.impl());
        io().cur_key_valid <<= ch_bool(dk.valid.impl());
        io().cur_key <<= ch_uint<Isa::kHazardKeyW>(dk.key.impl());

        OutPayload p = Isa::make_idex(
            d, ch_uint<Isa::kPcW>(in_b.pc.impl()),
            ch_uint<Isa::kXlen>(io().rf_rs1_data.impl()),
            ch_uint<Isa::kXlen>(io().rf_rs2_data.impl()),
            ch_uint<Isa::kSysDataW>(io().sys_rdata.impl()));

        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool stall = ch_bool(io().stall.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = (!v) | transfer;
        io().in.ready <<= slot_free & !flush & !stall;
        const ch_bool capture = slot_free & !flush & !stall & ch_bool(io().in.valid.impl());
        v->next = select((!io().rst_n) | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_cpu_pack(p), bits_r));

        const auto dest = Isa::dest_idex(p);
        const auto pk = Isa::key_idex(p);
        ch_reg<ch_bool> tok_dest_we_r(false, "tok_dest_we_r");
        ch_reg<ch_uint<Isa::kRegIdxW>> tok_dest_idx_r(
            ch_uint<Isa::kRegIdxW>(0_d), "tok_dest_idx_r");
        ch_reg<ch_bool> tok_key_valid_r(false, "tok_key_valid_r");
        ch_reg<ch_uint<Isa::kHazardKeyW>> tok_key_r(
            ch_uint<Isa::kHazardKeyW>(0_d), "tok_key_r");
        tok_dest_we_r->next = select(!io().rst_n, ch_bool(false),
                                     select(capture, ch_bool(dest.we.impl()), tok_dest_we_r));
        tok_dest_idx_r->next = select(!io().rst_n, ch_uint<Isa::kRegIdxW>(0_d),
                                      select(capture, ch_uint<Isa::kRegIdxW>(dest.rd.impl()),
                                             tok_dest_idx_r));
        tok_key_valid_r->next = select(!io().rst_n, ch_bool(false),
                                       select(capture, ch_bool(pk.valid.impl()), tok_key_valid_r));
        tok_key_r->next = select(!io().rst_n, ch_uint<Isa::kHazardKeyW>(0_d),
                                 select(capture, ch_uint<Isa::kHazardKeyW>(pk.key.impl()),
                                        tok_key_r));
        io().tok_dest_we <<= tok_dest_we_r;
        io().tok_dest_idx <<= tok_dest_idx_r;
        io().tok_key_valid <<= tok_key_valid_r;
        io().tok_key <<= tok_key_r;
    }
};

// ── EX stage：执行 + 分支目标解析 + 分支决策（↗ branch_redirect）────
template <typename Isa> class ChExStageT : public ch::Component {
public:
    using InPayload = typename Isa::IdExPayload;
    using OutPayload = typename Isa::ExMemPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<InPayload> in{"in_"};
        StreamOutPorts<OutPayload> out{"out_"};
        ch_out<ch_bool> taken{"taken"};
        ch_out<ch_uint<Isa::kPcW>> target{"target"};
        // 本级**已寄存**token 的写回/依赖键字段（hazard 需要；窄口）
        ch_out<ch_bool> tok_dest_we{"tok_dest_we"};
        ch_out<ch_uint<Isa::kRegIdxW>> tok_dest_idx{"tok_dest_idx"};
        ch_out<ch_bool> tok_key_valid{"tok_key_valid"};
        ch_out<ch_uint<Isa::kHazardKeyW>> tok_key{"tok_key"};
    )
    ChExStageT(ch::Component *parent = nullptr, const std::string &name = "ch_ex_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        constexpr unsigned W = get_bundle_width<OutPayload>();
        const auto b = ch_cpu_unpack<InPayload>(
            ch_uint<get_bundle_width<InPayload>()>(io().in.payload.impl()));
        const auto res = Isa::execute(b);
        const auto em = res.em;
        const auto dest = Isa::dest_exmem(em);
        const auto pk = Isa::key_exmem(em);

        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        ch_reg<ch_bool> taken_r(false, "taken_r");
        ch_reg<ch_uint<Isa::kPcW>> target_r(ch_uint<Isa::kPcW>(0_d), "target_r");

        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = (!v) | transfer;
        io().in.ready <<= slot_free & (!flush);
        const ch_bool capture = slot_free & (!flush) & ch_bool(io().in.valid.impl());
        v->next = select((!io().rst_n) | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_cpu_pack(em), bits_r));
        taken_r->next = select((!io().rst_n) | flush, ch_bool(false),
                               select(capture, ch_bool(res.taken.impl()),
                                      select(transfer, ch_bool(false), taken_r)));
        target_r->next = select(!io().rst_n, ch_uint<Isa::kPcW>(0_d),
                                select(capture, ch_uint<Isa::kPcW>(res.target.impl()),
                                       target_r));
        io().taken <<= taken_r & v & !flush;
        io().target <<= target_r;

        ch_reg<ch_bool> tok_dest_we_r(false, "tok_dest_we_r");
        ch_reg<ch_uint<Isa::kRegIdxW>> tok_dest_idx_r(
            ch_uint<Isa::kRegIdxW>(0_d), "tok_dest_idx_r");
        ch_reg<ch_bool> tok_key_valid_r(false, "tok_key_valid_r");
        ch_reg<ch_uint<Isa::kHazardKeyW>> tok_key_r(
            ch_uint<Isa::kHazardKeyW>(0_d), "tok_key_r");
        tok_dest_we_r->next = select(!io().rst_n, ch_bool(false),
                                     select(capture, ch_bool(dest.we.impl()), tok_dest_we_r));
        tok_dest_idx_r->next = select(!io().rst_n, ch_uint<Isa::kRegIdxW>(0_d),
                                      select(capture, ch_uint<Isa::kRegIdxW>(dest.rd.impl()),
                                             tok_dest_idx_r));
        tok_key_valid_r->next = select(!io().rst_n, ch_bool(false),
                                       select(capture, ch_bool(pk.valid.impl()), tok_key_valid_r));
        tok_key_r->next = select(!io().rst_n, ch_uint<Isa::kHazardKeyW>(0_d),
                                 select(capture, ch_uint<Isa::kHazardKeyW>(pk.key.impl()),
                                        tok_key_r));
        io().tok_dest_we <<= tok_dest_we_r;
        io().tok_dest_idx <<= tok_dest_idx_r;
        io().tok_key_valid <<= tok_key_valid_r;
        io().tok_key <<= tok_key_r;
    }
};

// ── MEM stage：访存请求/响应 + load/store 语义（ISA hook）───────
template <typename Isa, unsigned AW, unsigned DW, unsigned SW>
class ChMemStageT : public ch::Component {
public:
    using InPayload = typename Isa::ExMemPayload;
    using OutPayload = typename Isa::MemWbPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<InPayload> in{"in_"};
        StreamOutPorts<OutPayload> out{"out_"};
        // DataUnit 请求/响应
        ch_out<ch_bool> mem_req_valid{"mem_req_valid"};
        ch_in<ch_bool> mem_req_ready{"mem_req_ready"};
        ch_out<ch_bool> mem_req_write{"mem_req_write"};
        ch_out<ch_uint<AW>> mem_req_addr{"mem_req_addr"};
        ch_out<ch_uint<DW>> mem_req_wdata{"mem_req_wdata"};
        ch_out<ch_uint<SW>> mem_req_mask{"mem_req_mask"};
        ch_in<ch_bool> mem_rsp_valid{"mem_rsp_valid"};
        ch_in<ch_uint<DW>> mem_rsp_rdata{"mem_rsp_rdata"};
        ch_in<ch_bool> mem_rsp_err{"mem_rsp_err"};
        // hazard 暴露（本 stage 持有的 token）
        ch_out<ch_bool> haz_token_valid{"haz_token_valid"};
        ch_out<ch_bool> haz_token_pending{"haz_token_pending"};
        ch_out<ch_bool> haz_token_we{"haz_token_we"};
        ch_out<ch_uint<Isa::kRegIdxW>> haz_token_rd{"haz_token_rd"};
        ch_out<ch_bool> haz_token_key_valid{"haz_token_key_valid"};
        ch_out<ch_uint<Isa::kHazardKeyW>> haz_token_key{"haz_token_key"};
    )
    ChMemStageT(ch::Component *parent = nullptr, const std::string &name = "ch_mem_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        constexpr unsigned W = get_bundle_width<OutPayload>();
        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        // 0=none · 1=req pending · 2=wait rsp
        ch_reg<ch_uint<2>> phase(ch_uint<2>(0_d), "phase");
        ch_reg<ch_uint<AW>> m_addr(ch_uint<AW>(0_d), "m_addr");
        ch_reg<ch_uint<DW>> m_wdata(ch_uint<DW>(0_d), "m_wdata");
        ch_reg<ch_uint<SW>> m_mask(ch_uint<SW>(0_d), "m_mask");
        ch_reg<ch_bool> m_write(false, "m_write");
        ch_reg<ch_bool> m_is_load(false, "m_is_load");

        const auto b = ch_cpu_unpack<InPayload>(
            ch_uint<get_bundle_width<InPayload>()>(io().in.payload.impl()));
        const auto req = Isa::template mem_req<AW, DW, SW>(b);
        const ch_bool is_mem = ch_bool(req.is_mem.impl());
        const auto wb = Isa::mem_capture(b);

        // 响应到达时更新在途 token
        const auto cur = ch_cpu_unpack<OutPayload>(bits_r);
        const ch_bool rsp_now =
            (phase == ch_uint<2>(2_d)) & ch_bool(io().mem_rsp_valid.impl());
        OutPayload upd = Isa::mem_rsp_update(
            cur, ch_uint<DW>(io().mem_rsp_rdata.impl()),
            ch_bool(io().mem_rsp_err.impl()), m_is_load);

        const ch_bool flush = ch_bool(io().flush.impl());
        // 注意：out_valid_eff MUST NOT & !flush —— WB 的 trap_flush 由本 token 的
        // consume 组合产生 ⇒ 若此处依赖 flush 会形成 IR 组合环。
        const ch_bool out_valid_eff = v & (phase == ch_uint<2>(0_d));
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        // 被 flush 杀后 v=0 但 D 事务仍可能在途（phase==2）：须等响应排空，
        // 期间 slot_free 必须为 0（否则新 token 与旧响应串线）。
        const ch_bool slot_free = ((!v) & (phase == ch_uint<2>(0_d))) | transfer;
        io().in.ready <<= slot_free & (!flush);
        const ch_bool capture = slot_free & (!flush) & ch_bool(io().in.valid.impl());

        const auto cur_dest = Isa::dest_memwb(cur);
        const auto cur_key = Isa::key_memwb(cur);
        io().haz_token_valid <<= v;
        io().haz_token_pending <<= v & (phase != ch_uint<2>(0_d));
        io().haz_token_we <<= ch_bool(cur_dest.we.impl());
        io().haz_token_rd <<= ch_uint<Isa::kRegIdxW>(cur_dest.rd.impl());
        io().haz_token_key_valid <<= ch_bool(cur_key.valid.impl());
        io().haz_token_key <<= ch_uint<Isa::kHazardKeyW>(cur_key.key.impl());

        // 请求/响应接口
        io().mem_req_valid <<= (phase == ch_uint<2>(1_d)) & !flush;
        io().mem_req_write <<= m_write;
        io().mem_req_addr <<= m_addr;
        io().mem_req_wdata <<= m_wdata;
        io().mem_req_mask <<= m_mask;
        const ch_bool req_fire =
            (phase == ch_uint<2>(1_d)) & !flush & ch_bool(io().mem_req_ready.impl());

        ch_uint<2> phase_next = phase;
        phase_next = select(rsp_now, ch_uint<2>(0_d), phase_next);
        phase_next = select(req_fire, ch_uint<2>(2_d), phase_next);
        phase_next = select(capture & is_mem, ch_uint<2>(1_d), phase_next);
        // flush 杀 token；phase==2 的事务仍在途须等 rsp 排空（保持 2）
        phase_next = select(flush & (phase != ch_uint<2>(2_d)), ch_uint<2>(0_d), phase_next);
        phase->next = select(!io().rst_n, ch_uint<2>(0_d), phase_next);

        v->next = select((!io().rst_n) | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        ch_uint<W> bits_next = bits_r;
        bits_next = select(rsp_now, ch_cpu_pack(upd), bits_next);
        bits_next = select(capture, ch_cpu_pack(wb), bits_next);
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(), bits_next);

        const ch_bool wb_capture = capture & is_mem;
        m_addr->next = select(wb_capture, ch_uint<AW>(req.addr.impl()), m_addr);
        m_write->next = select(wb_capture, ch_bool(req.write.impl()), m_write);
        m_is_load->next = select(wb_capture, ch_bool(req.is_load.impl()), m_is_load);
        m_wdata->next = select(wb_capture, ch_uint<DW>(req.wdata.impl()), m_wdata);
        m_mask->next = select(wb_capture, ch_uint<SW>(req.mask.impl()), m_mask);
    }
};

// ── WB stage：写回 regfile/system state + 精确 trap entry + commit ─
template <typename Isa> class ChWbStageT : public ch::Component {
public:
    using InPayload = typename Isa::MemWbPayload;
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        StreamInPorts<InPayload> in{"in_"};
        // regfile 写口
        ch_out<ch_bool> rf_we{"rf_we"};
        ch_out<ch_uint<Isa::kRegIdxW>> rf_rd{"rf_rd"};
        ch_out<ch_uint<Isa::kXlen>> rf_wdata{"rf_wdata"};
        // system state 写口
        ch_out<ch_bool> sys_we{"sys_we"};
        ch_out<ch_uint<Isa::kSysAddrW>> sys_waddr{"sys_waddr"};
        ch_out<ch_uint<Isa::kSysDataW>> sys_wdata{"sys_wdata"};
        // trap entry 写口（来自 ExceptionUnit）
        ch_out<ch_bool> sys_tr_we{"sys_tr_we"};
        ch_out<ch_uint<Isa::kSysAddrW>> sys_tr_waddr{"sys_tr_waddr"};
        ch_out<ch_uint<Isa::kSysDataW>> sys_tr_wdata{"sys_tr_wdata"};
        ch_in<ch_uint<Isa::kPcW>> sys_trap_target{"sys_trap_target"};
        // 控制/观测
        ch_out<ch_bool> commit{"commit"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<Isa::kPcW>> trap_target{"trap_target"};
    )
    ChWbStageT(ch::Component *parent = nullptr, const std::string &name = "ch_wb_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        const auto b = ch_cpu_unpack<InPayload>(
            ch_uint<get_bundle_width<InPayload>()>(io().in.payload.impl()));
        const auto act = Isa::wb_decode(b);

        using ExcT = typename Isa::ExceptionUnit;
        ch::ch_module<ExcT> exc{"exc"};
        exc.io().rst_n <<= ch_bool(io().rst_n.impl());

        const ch_bool busy = ch_bool(exc.io().busy.impl());
        const ch_bool is_freeze = ch_bool(act.is_freeze.impl());
        const ch_bool is_trap = ch_bool(act.is_trap.impl());
        const ch_bool in_v = ch_bool(io().in.valid.impl());
        const ch_bool can_accept = (!busy) & (!is_freeze);
        io().in.ready <<= can_accept;
        const ch_bool consume = can_accept & in_v;
        const ch_bool trap_start = consume & is_trap;
        const ch_bool normal = consume & !is_trap;

        io().rf_we <<= normal & ch_bool(act.reg_we.impl());
        io().rf_rd <<= ch_uint<Isa::kRegIdxW>(act.reg_rd.impl());
        io().rf_wdata <<= ch_uint<Isa::kXlen>(act.reg_wdata.impl());
        io().sys_we <<= normal & ch_bool(act.sys_we.impl());
        io().sys_waddr <<= ch_uint<Isa::kSysAddrW>(act.sys_waddr.impl());
        io().sys_wdata <<= ch_uint<Isa::kSysDataW>(act.sys_wdata.impl());
        io().commit <<= normal & ch_bool(act.commit.impl());

        exc.io().trap_start <<= trap_start;
        exc.io().trap_pc <<= ch_uint<Isa::kPcW>(act.trap_pc.impl());
        exc.io().trap_cause <<= ch_uint<Isa::kCauseW>(act.trap_cause.impl());
        exc.io().trap_vec <<= ch_uint<Isa::kPcW>(io().sys_trap_target.impl());

        io().sys_tr_we <<= ch_bool(exc.io().tr_we.impl());
        io().sys_tr_waddr <<= ch_uint<Isa::kSysAddrW>(exc.io().tr_waddr.impl());
        io().sys_tr_wdata <<= ch_uint<Isa::kSysDataW>(exc.io().tr_wdata.impl());
        io().trap_redirect <<= ch_bool(exc.io().trap_redirect.impl());
        io().trap_target <<= ch_uint<Isa::kPcW>(exc.io().trap_target.impl());
    }
};

} // namespace ch::ch_cpu

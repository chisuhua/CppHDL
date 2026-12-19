#pragma once
// include/ch-cpu/ch_cpu_stages.h —— 5 个独立 stream stage Component（IF/ID/EX/MEM/WB）
// ADR-096 D3/D4：
//   · 每级独立 Component；端口 = 扁平流（bits_r/valid/ready）语义 = ch_stream<StagePayload>
//   · 控制面 = 带外显式单拍端口（flush / stall）；被 kill token 写使能清 0
//   · 共享状态（regfile / CSR）为显式读写口；级间无隐式共享信号
//   · 寄存用 serialize/deserialize 为 ch_uint<W>（禁止 ch_reg<Bundle>）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/ch_cpu_payloads.h"
#include "ch-cpu/ch_cpu_decoder.h"
#include "ch-cpu/ch_cpu_alu.h"
#include "ch-cpu/ch_cpu_pack.h"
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
class ChIfStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<IfIdPayload> in{"in_"};
        StreamOutPorts<IfIdPayload> out{"out_"};
    )
    ChIfStage(ch::Component *parent = nullptr, const std::string &name = "ch_if_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        constexpr unsigned W = get_bundle_width<IfIdPayload>();
        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = !v | transfer;
        io().in.ready <<= slot_free & !flush;
        const ch_bool capture = slot_free & !flush & ch_bool(io().in.valid.impl());
        v->next = select(!io().rst_n | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_uint<W>(io().in.payload.impl()), bits_r));
    }
};

// ── ID stage：解码 + 读 regfile/CSR（stall = hazard 反压）──────────
class ChIdStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        ch_in<ch_bool> stall{"stall"};
        StreamInPorts<IfIdPayload> in{"in_"};
        StreamOutPorts<IdExPayload> out{"out_"};
        // regfile 读口（共享状态显式端口）
        ch_out<ch_uint<5>> rf_rs1{"rf_rs1"};
        ch_out<ch_uint<5>> rf_rs2{"rf_rs2"};
        ch_in<ch_uint<32>> rf_rs1_data{"rf_rs1_data"};
        ch_in<ch_uint<32>> rf_rs2_data{"rf_rs2_data"};
        // CSR 读口
        ch_out<ch_uint<12>> csr_raddr{"csr_raddr"};
        ch_in<ch_uint<32>> csr_rdata{"csr_rdata"};
        // 当前输入 token 的 rs 索引（供 hazard 检测）
        ch_out<ch_uint<5>> cur_rs1{"cur_rs1"};
        ch_out<ch_uint<5>> cur_rs2{"cur_rs2"};
        ch_out<ch_bool> cur_is_csr{"cur_is_csr"};
        // 本级**已寄存**token（即上一拍解码的指令）的写回/CSR 字段
        // （hazard 需要；用窄口暴露，避免在 Core 侧再解包宽 payload）
        ch_out<ch_bool> tok_rd_we{"tok_rd_we"};
        ch_out<ch_uint<5>> tok_rd{"tok_rd"};
        ch_out<ch_bool> tok_is_csr{"tok_is_csr"};
        ch_out<ch_uint<12>> tok_csr_addr{"tok_csr_addr"};
    )
    ChIdStage(ch::Component *parent = nullptr, const std::string &name = "ch_id_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        constexpr unsigned W = get_bundle_width<IdExPayload>();
        ChCpuDecoderInst dec{"dec"};
        const auto in_b = ch_cpu_unpack<IfIdPayload>(
            ch_uint<get_bundle_width<IfIdPayload>()>(io().in.payload.impl()));
        dec.io().instr <<= ch_uint<32>(in_b.instr.impl());

        io().rf_rs1 <<= ch_uint<5>(dec.io().rs1.impl());
        io().rf_rs2 <<= ch_uint<5>(dec.io().rs2.impl());
        io().csr_raddr <<= ch_uint<12>(dec.io().csr_addr.impl());
        io().cur_rs1 <<= ch_uint<5>(dec.io().rs1.impl());
        io().cur_rs2 <<= ch_uint<5>(dec.io().rs2.impl());
        io().cur_is_csr <<= ch_bool(dec.io().is_csr.impl());

        IdExPayload p;
        p.pc = in_b.pc;
        p.rs1_val = ch_uint<32>(io().rf_rs1_data.impl());
        p.rs2_val = ch_uint<32>(io().rf_rs2_data.impl());
        p.rd = ch_uint<5>(dec.io().rd.impl());
        p.imm = ch_uint<32>(dec.io().imm.impl());
        p.alu_op = ch_uint<4>(dec.io().alu_op.impl());
        p.a_sel = ch_uint<2>(dec.io().a_sel.impl());
        p.b_sel = ch_uint<2>(dec.io().b_sel.impl());
        p.funct3 = ch_uint<3>(dec.io().funct3.impl());
        p.rd_we = ch_bool(dec.io().rd_we.impl());
        p.is_load = ch_bool(dec.io().is_load.impl());
        p.is_store = ch_bool(dec.io().is_store.impl());
        p.is_branch = ch_bool(dec.io().is_branch.impl());
        p.branch_f3 = ch_uint<3>(dec.io().branch_f3.impl());
        p.is_jal = ch_bool(dec.io().is_jal.impl());
        p.is_jalr = ch_bool(dec.io().is_jalr.impl());
        p.is_csr = ch_bool(dec.io().is_csr.impl());
        p.csr_op = ch_uint<2>(dec.io().csr_op.impl());
        p.csr_addr = ch_uint<12>(dec.io().csr_addr.impl());
        p.csr_imm = ch_bool(dec.io().csr_imm.impl());
        p.csr_zimm = ch_uint<5>(dec.io().csr_zimm.impl());
        p.csr_old = ch_uint<32>(io().csr_rdata.impl());
        p.illegal_reason = ch_uint<2>(dec.io().illegal_reason.impl());
        p.sys_trap_kind = ch_uint<2>(dec.io().sys_trap_kind.impl());
        p.rs1_idx = ch_uint<5>(dec.io().rs1.impl());
        p.rs2_idx = ch_uint<5>(dec.io().rs2.impl());

        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool stall = ch_bool(io().stall.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = !v | transfer;
        io().in.ready <<= slot_free & !flush & !stall;
        const ch_bool capture = slot_free & !flush & !stall & ch_bool(io().in.valid.impl());
        v->next = select(!io().rst_n | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_cpu_pack(p), bits_r));

        // 已寄存 token 的窄字段（与 bits_r 同拍更新）
        ch_reg<ch_bool> tok_rd_we_r(false, "tok_rd_we_r");
        ch_reg<ch_uint<5>> tok_rd_r(ch_uint<5>(0_d), "tok_rd_r");
        ch_reg<ch_bool> tok_is_csr_r(false, "tok_is_csr_r");
        ch_reg<ch_uint<12>> tok_csr_addr_r(ch_uint<12>(0_d), "tok_csr_addr_r");
        tok_rd_we_r->next = select(!io().rst_n, ch_bool(false),
                                 select(capture, p.rd_we, tok_rd_we_r));
        tok_rd_r->next = select(!io().rst_n, ch_uint<5>(0_d),
                               select(capture, p.rd, tok_rd_r));
        tok_is_csr_r->next = select(!io().rst_n, ch_bool(false),
                                   select(capture, p.is_csr, tok_is_csr_r));
        tok_csr_addr_r->next = select(!io().rst_n, ch_uint<12>(0_d),
                                     select(capture, p.csr_addr, tok_csr_addr_r));
        io().tok_rd_we <<= tok_rd_we_r;
        io().tok_rd <<= tok_rd_r;
        io().tok_is_csr <<= tok_is_csr_r;
        io().tok_csr_addr <<= tok_csr_addr_r;
    }
};

// ── EX stage：ALU + 分支目标解析 + 分支决策（↗ branch_redirect）────
class ChExStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<IdExPayload> in{"in_"};
        StreamOutPorts<ExMemPayload> out{"out_"};
        ch_out<ch_bool> taken{"taken"};
        ch_out<ch_uint<32>> target{"target"};
        // 本级**已寄存**token（EX 输出 = 即将进入 MEM 的指令）的写回/CSR 字段
        ch_out<ch_bool> tok_rd_we{"tok_rd_we"};
        ch_out<ch_uint<5>> tok_rd{"tok_rd"};
        ch_out<ch_bool> tok_is_csr{"tok_is_csr"};
        ch_out<ch_uint<12>> tok_csr_addr{"tok_csr_addr"};
    )
    ChExStage(ch::Component *parent = nullptr, const std::string &name = "ch_ex_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        constexpr unsigned W = get_bundle_width<ExMemPayload>();
        ChCpuAluInst alu{"alu"};
        const auto b = ch_cpu_unpack<IdExPayload>(
            ch_uint<get_bundle_width<IdExPayload>()>(io().in.payload.impl()));

        const ch_uint<32> a_val = select(b.a_sel == ch_uint<2>(0_d), b.rs1_val,
                                  select(b.a_sel == ch_uint<2>(1_d), b.pc, ch_uint<32>(0_d)));
        const ch_uint<32> b_val = select(b.b_sel == ch_uint<2>(0_d), b.rs2_val,
                                  select(b.b_sel == ch_uint<2>(1_d), b.imm, ch_uint<32>(0_d)));
        alu.io().alu_op <<= ch_uint<4>(b.alu_op.impl());
        alu.io().a <<= a_val;
        alu.io().b <<= b_val;
        const ch_uint<32> y = ch_uint<32>(alu.io().y.impl());
        const ch_bool eq = ch_bool(alu.io().eq.impl());
        const ch_bool lt = ch_bool(alu.io().lt.impl());
        const ch_bool lt_u = ch_bool(alu.io().lt_u.impl());

        const ch_bool bf0 = b.branch_f3 == ch_uint<3>(0_d);
        const ch_bool bf1 = b.branch_f3 == ch_uint<3>(1_d);
        const ch_bool bf4 = b.branch_f3 == ch_uint<3>(4_d);
        const ch_bool bf5 = b.branch_f3 == ch_uint<3>(5_d);
        const ch_bool bf6 = b.branch_f3 == ch_uint<3>(6_d);
        const ch_bool bf7 = b.branch_f3 == ch_uint<3>(7_d);
        ch_bool br_cond(false);
        br_cond = select(bf0, eq, br_cond);
        br_cond = select(bf1, !eq, br_cond);
        br_cond = select(bf4, lt, br_cond);
        br_cond = select(bf5, !lt, br_cond);
        br_cond = select(bf6, lt_u, br_cond);
        br_cond = select(bf7, !lt_u, br_cond);

        const ch_uint<32> pc4 = b.pc + ch_uint<32>(4_d);
        const ch_uint<32> branch_target = b.pc + b.imm;
        const ch_uint<32> jalr_sum = b.rs1_val + b.imm;
        const ch_uint<32> jalr_target = jalr_sum & ch_uint<32>(0xFFFFFFFE_h);
        const ch_uint<32> tgt = select(b.is_jalr, jalr_target, branch_target);
        const ch_bool is_taken = (b.is_branch & br_cond) | b.is_jal | b.is_jalr;

        const ch_uint<32> csr_src = select(b.csr_imm, zext<32>(b.csr_zimm), b.rs1_val);
        const ch_uint<32> result = select(b.is_jal | b.is_jalr, pc4,
                                   select(b.is_csr, b.csr_old, y));

        ExMemPayload em;
        em.pc = b.pc;
        em.result = result;
        em.store_data = b.rs2_val;
        em.rd = b.rd;
        em.rd_we = b.rd_we;
        em.is_load = b.is_load;
        em.is_store = b.is_store;
        em.funct3 = b.funct3;
        em.is_csr = b.is_csr;
        em.csr_op = b.csr_op;
        em.csr_addr = b.csr_addr;
        em.csr_src = csr_src;
        em.csr_old = b.csr_old;
        em.illegal_reason = b.illegal_reason;
        em.sys_trap_kind = b.sys_trap_kind;

        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        ch_reg<ch_bool> taken_r(false, "taken_r");
        ch_reg<ch_uint<32>> target_r(ch_uint<32>(0_d), "target_r");

        const ch_bool flush = ch_bool(io().flush.impl());
        const ch_bool out_valid_eff = v & !flush;
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        const ch_bool slot_free = !v | transfer;
        io().in.ready <<= slot_free & !flush;
        const ch_bool capture = slot_free & !flush & ch_bool(io().in.valid.impl());
        v->next = select(!io().rst_n | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(),
                            select(capture, ch_cpu_pack(em), bits_r));
        taken_r->next = select(!io().rst_n | flush, ch_bool(false),
                               select(capture, is_taken, select(transfer, ch_bool(false), taken_r)));
        target_r->next = select(!io().rst_n, ch_uint<32>(0_d),
                                select(capture, tgt, target_r));
        io().taken <<= taken_r & v & !flush;
        io().target <<= target_r;

        // 已寄存 token 的窄字段（与 bits_r 同拍更新）
        ch_reg<ch_bool> tok_rd_we_r(false, "tok_rd_we_r");
        ch_reg<ch_uint<5>> tok_rd_r(ch_uint<5>(0_d), "tok_rd_r");
        ch_reg<ch_bool> tok_is_csr_r(false, "tok_is_csr_r");
        ch_reg<ch_uint<12>> tok_csr_addr_r(ch_uint<12>(0_d), "tok_csr_addr_r");
        tok_rd_we_r->next = select(!io().rst_n, ch_bool(false),
                                 select(capture, em.rd_we, tok_rd_we_r));
        tok_rd_r->next = select(!io().rst_n, ch_uint<5>(0_d),
                               select(capture, em.rd, tok_rd_r));
        tok_is_csr_r->next = select(!io().rst_n, ch_bool(false),
                                   select(capture, em.is_csr, tok_is_csr_r));
        tok_csr_addr_r->next = select(!io().rst_n, ch_uint<12>(0_d),
                                     select(capture, em.csr_addr, tok_csr_addr_r));
        io().tok_rd_we <<= tok_rd_we_r;
        io().tok_rd <<= tok_rd_r;
        io().tok_is_csr <<= tok_is_csr_r;
        io().tok_csr_addr <<= tok_csr_addr_r;
    }
};

// ── MEM stage：访存请求/响应 + load 车道/符号扩展 + store 对齐 ─────
class ChMemStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> flush{"flush"};
        StreamInPorts<ExMemPayload> in{"in_"};
        StreamOutPorts<MemWbPayload> out{"out_"};
        // DataUnit 请求/响应
        ch_out<ch_bool> mem_req_valid{"mem_req_valid"};
        ch_in<ch_bool> mem_req_ready{"mem_req_ready"};
        ch_out<ch_bool> mem_req_write{"mem_req_write"};
        ch_out<ch_uint<32>> mem_req_addr{"mem_req_addr"};
        ch_out<ch_uint<32>> mem_req_wdata{"mem_req_wdata"};
        ch_out<ch_uint<4>> mem_req_mask{"mem_req_mask"};
        ch_in<ch_bool> mem_rsp_valid{"mem_rsp_valid"};
        ch_in<ch_uint<32>> mem_rsp_rdata{"mem_rsp_rdata"};
        ch_in<ch_bool> mem_rsp_err{"mem_rsp_err"};
        // hazard 暴露（本 stage 持有的 token）
        ch_out<ch_bool> haz_token_valid{"haz_token_valid"};
        ch_out<ch_bool> haz_token_pending{"haz_token_pending"};
        ch_out<ch_bool> haz_token_we{"haz_token_we"};
        ch_out<ch_uint<5>> haz_token_rd{"haz_token_rd"};
        ch_out<ch_bool> haz_token_is_csr{"haz_token_is_csr"};
        ch_out<ch_uint<12>> haz_token_csr_addr{"haz_token_csr_addr"};
    )
    ChMemStage(ch::Component *parent = nullptr, const std::string &name = "ch_mem_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        constexpr unsigned W = get_bundle_width<MemWbPayload>();
        ch_reg<ch_bool> v(false, "v");
        ch_reg<ch_uint<W>> bits_r(ch_cpu_zero<W>(), "bits_r");
        // 0=none · 1=req pending · 2=wait rsp
        ch_reg<ch_uint<2>> phase(ch_uint<2>(0_d), "phase");
        ch_reg<ch_uint<32>> m_addr(ch_uint<32>(0_d), "m_addr");
        ch_reg<ch_uint<32>> m_wdata(ch_uint<32>(0_d), "m_wdata");
        ch_reg<ch_uint<4>> m_mask(ch_uint<4>(0_d), "m_mask");
        ch_reg<ch_bool> m_write(false, "m_write");
        ch_reg<ch_bool> m_is_load(false, "m_is_load");
        ch_reg<ch_uint<3>> m_funct3(ch_uint<3>(0_d), "m_funct3");

        const auto b = ch_cpu_unpack<ExMemPayload>(
            ch_uint<get_bundle_width<ExMemPayload>()>(io().in.payload.impl()));
        const ch_bool is_mem = b.is_load | b.is_store;
        const ch_uint<2> off = bits<1, 0>(b.result);
        const ch_bool is_sb = b.funct3 == ch_uint<3>(0_d);
        const ch_bool is_sh = b.funct3 == ch_uint<3>(1_d);
        ch_uint<4> smask(0_d);
        smask = select(is_sb, ch_uint<4>(1_d) << off, smask);
        smask = select(is_sh, select(bits<1, 1>(b.result) == ch_uint<1>(1_d),
                                     ch_uint<4>(12_d), ch_uint<4>(3_d)), smask);
        smask = select(b.funct3 == ch_uint<3>(2_d), ch_uint<4>(15_d), smask);
        const ch_uint<5> shamt = zext<5>(off) << ch_uint<5>(3_d);
        const ch_uint<32> sdata = select(is_sb | is_sh, shl<32>(b.store_data, shamt), b.store_data);

        // 捕获 → MemWb 初始负载
        MemWbPayload wb;
        wb.pc = b.pc;
        wb.result = select(is_mem, ch_uint<32>(0_d), b.result);
        wb.rd = b.rd;
        wb.rd_we = b.rd_we;
        wb.is_csr = b.is_csr;
        wb.csr_op = b.csr_op;
        wb.csr_addr = b.csr_addr;
        wb.csr_src = b.csr_src;
        wb.csr_old = b.csr_old;
        wb.illegal_reason = b.illegal_reason;
        wb.sys_trap_kind = b.sys_trap_kind;

        // load 车道/扩展（在响应数据上组合）
        const ch_uint<2> a_lo = bits<1, 0>(m_addr);
        const ch_uint<32> raw = ch_uint<32>(io().mem_rsp_rdata.impl());
        const ch_uint<8> byte_sel = select(a_lo == ch_uint<2>(0_d), bits<7, 0>(raw),
                                    select(a_lo == ch_uint<2>(1_d), bits<15, 8>(raw),
                                    select(a_lo == ch_uint<2>(2_d), bits<23, 16>(raw),
                                           bits<31, 24>(raw))));
        const ch_uint<16> half_sel = select(a_lo == ch_uint<2>(2_d) | a_lo == ch_uint<2>(3_d),
                                            bits<31, 16>(raw), bits<15, 0>(raw));
        ch_uint<32> load_val = raw;
        load_val = select(m_funct3 == ch_uint<3>(0_d), sext<32>(byte_sel), load_val);
        load_val = select(m_funct3 == ch_uint<3>(4_d), zext<32>(byte_sel), load_val);
        load_val = select(m_funct3 == ch_uint<3>(1_d), sext<32>(half_sel), load_val);
        load_val = select(m_funct3 == ch_uint<3>(5_d), zext<32>(half_sel), load_val);

        // 响应到达时更新在途 token（load error ⇒ 清 rd_we、不写回）
        const ch_bool rsp_now = (phase == ch_uint<2>(2_d)) & ch_bool(io().mem_rsp_valid.impl());
        const auto cur = ch_cpu_unpack<MemWbPayload>(bits_r);
        MemWbPayload upd = cur;
        upd.result = select(m_is_load & !ch_bool(io().mem_rsp_err.impl()), load_val, cur.result);
        upd.rd_we = select(m_is_load & ch_bool(io().mem_rsp_err.impl()), ch_bool(false), cur.rd_we);

        const ch_bool flush = ch_bool(io().flush.impl());
        // 注意：out_valid_eff MUST NOT & !flush —— WB 的 trap_flush 由本 token 的
        // consume 组合产生 ⇒ 若此处依赖 flush 会形成 IR 组合环。
        const ch_bool out_valid_eff = v & (phase == ch_uint<2>(0_d));
        io().out.payload <<= bits_r;
        io().out.valid <<= out_valid_eff;
        const ch_bool transfer = out_valid_eff & ch_bool(io().out.ready.impl());
        // 被 flush 杀后 v=0 但 D 事务仍可能在途（phase==2）：须等响应排空，
        // 期间 slot_free 必须为 0（否则新 token 与旧响应串线）。
        const ch_bool slot_free = (!v & (phase == ch_uint<2>(0_d))) | transfer;
        io().in.ready <<= slot_free & !flush;
        const ch_bool capture = slot_free & !flush & ch_bool(io().in.valid.impl());

        io().haz_token_valid <<= v;
        io().haz_token_pending <<= v & (phase != ch_uint<2>(0_d));
        io().haz_token_we <<= cur.rd_we;
        io().haz_token_rd <<= cur.rd;
        io().haz_token_is_csr <<= cur.is_csr;
        io().haz_token_csr_addr <<= cur.csr_addr;

        // 请求/响应接口
        io().mem_req_valid <<= (phase == ch_uint<2>(1_d)) & !flush;
        io().mem_req_write <<= m_write;
        io().mem_req_addr <<= m_addr;
        io().mem_req_wdata <<= m_wdata;
        io().mem_req_mask <<= m_mask;
        const ch_bool req_fire = (phase == ch_uint<2>(1_d)) & !flush & ch_bool(io().mem_req_ready.impl());

        ch_uint<2> phase_next = phase;
        phase_next = select(rsp_now, ch_uint<2>(0_d), phase_next);
        phase_next = select(req_fire, ch_uint<2>(2_d), phase_next);
        phase_next = select(capture & is_mem, ch_uint<2>(1_d), phase_next);
        // flush 杀 token；phase==2 的事务仍在途须等 rsp 排空（保持 2）
        phase_next = select(flush & (phase != ch_uint<2>(2_d)), ch_uint<2>(0_d), phase_next);
        phase->next = select(!io().rst_n, ch_uint<2>(0_d), phase_next);

        v->next = select(!io().rst_n | flush, ch_bool(false),
                         select(capture, ch_bool(true), select(transfer, ch_bool(false), v)));
        ch_uint<W> bits_next = bits_r;
        bits_next = select(rsp_now, ch_cpu_pack(upd), bits_next);
        bits_next = select(capture, ch_cpu_pack(wb), bits_next);
        bits_r->next = select(!io().rst_n, ch_cpu_zero<W>(), bits_next);

        const ch_bool wb_capture = capture & is_mem;
        m_addr->next = select(wb_capture, ch_uint<32>(b.result.impl()), m_addr);
        m_write->next = select(wb_capture, ch_bool(b.is_store.impl()), m_write);
        m_is_load->next = select(wb_capture, ch_bool(b.is_load.impl()), m_is_load);
        m_wdata->next = select(wb_capture, sdata, m_wdata);
        m_mask->next = select(wb_capture, smask, m_mask);
        m_funct3->next = select(wb_capture, ch_uint<3>(b.funct3.impl()), m_funct3);
    }
};

// ── WB stage：写回 regfile/CSR + 精确 trap entry（2 拍 mepc → mcause）+ commit
class ChWbStage : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        StreamInPorts<MemWbPayload> in{"in_"};
        // regfile 写口
        ch_out<ch_bool> rf_we{"rf_we"};
        ch_out<ch_uint<5>> rf_rd{"rf_rd"};
        ch_out<ch_uint<32>> rf_wdata{"rf_wdata"};
        // CSR 写口
        ch_out<ch_bool> csr_we{"csr_we"};
        ch_out<ch_uint<12>> csr_waddr{"csr_waddr"};
        ch_out<ch_uint<32>> csr_wdata{"csr_wdata"};
        // trap 写口
        ch_out<ch_bool> tr_mepc_we{"tr_mepc_we"};
        ch_out<ch_uint<32>> tr_mepc_val{"tr_mepc_val"};
        ch_out<ch_bool> tr_mcause_we{"tr_mcause_we"};
        ch_out<ch_uint<32>> tr_mcause_val{"tr_mcause_val"};
        ch_in<ch_uint<32>> csr_mtvec{"csr_mtvec"};
        // 控制/观测
        ch_out<ch_bool> commit{"commit"};
        ch_out<ch_bool> trap_redirect{"trap_redirect"};
        ch_out<ch_uint<32>> trap_target{"trap_target"};
    )
    ChWbStage(ch::Component *parent = nullptr, const std::string &name = "ch_wb_stage")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        const auto b = ch_cpu_unpack<MemWbPayload>(
            ch_uint<get_bundle_width<MemWbPayload>()>(io().in.payload.impl()));
        ch_reg<ch_bool> in_trap_wr_mcause(false, "in_trap_wr_mcause");
        ch_reg<ch_uint<32>> trap_cause_r(ch_uint<32>(0_d), "trap_cause_r");

        const ch_bool in_v = ch_bool(io().in.valid.impl());
        const ch_bool is_freeze = b.illegal_reason == ch_uint<2>(1_d);
        const ch_bool is_trap = (b.illegal_reason == ch_uint<2>(2_d)) |
                                (b.illegal_reason == ch_uint<2>(3_d)) |
                                (b.sys_trap_kind != ch_uint<2>(0_d));
        const ch_bool ecall = b.sys_trap_kind == ch_uint<2>(1_d);
        const ch_bool ebreak = b.sys_trap_kind == ch_uint<2>(2_d);
        const ch_uint<32> cause = select(ecall, ch_uint<32>(11_d),
                                  select(ebreak, ch_uint<32>(3_d), ch_uint<32>(2_d)));

        const ch_bool idle = !in_trap_wr_mcause;
        const ch_bool can_accept = idle & !is_freeze;
        io().in.ready <<= can_accept;
        const ch_bool consume = can_accept & in_v;
        const ch_bool trap_start = consume & is_trap;
        const ch_bool normal = consume & !is_trap;

        // 普通指令：写回 + commit；CSR 指令按 op 计算新值
        const ch_bool src_nz = b.csr_src != ch_uint<32>(0_d);
        const ch_uint<32> csr_new = select(b.csr_op == ch_uint<2>(1_d), b.csr_src,
                                     select(b.csr_op == ch_uint<2>(2_d), b.csr_old | b.csr_src,
                                            b.csr_old & ~b.csr_src));
        const ch_bool csr_write_ok = (b.csr_op == ch_uint<2>(1_d)) |
                                     ((b.csr_op == ch_uint<2>(2_d) | b.csr_op == ch_uint<2>(3_d)) & src_nz);
        io().rf_we <<= normal & b.rd_we;
        io().rf_rd <<= b.rd;
        io().rf_wdata <<= b.result;
        io().csr_we <<= normal & b.is_csr & csr_write_ok;
        io().csr_waddr <<= b.csr_addr;
        io().csr_wdata <<= csr_new;

        io().commit <<= normal;
        io().tr_mepc_we <<= trap_start;
        io().tr_mepc_val <<= b.pc;
        io().tr_mcause_we <<= in_trap_wr_mcause;
        io().tr_mcause_val <<= trap_cause_r;
        io().trap_redirect <<= trap_start;
        io().trap_target <<= ch_uint<32>(io().csr_mtvec.impl());

        in_trap_wr_mcause->next = select(!io().rst_n, ch_bool(false),
                                         select(trap_start, ch_bool(true),
                                                select(in_trap_wr_mcause, ch_bool(false), in_trap_wr_mcause)));
        trap_cause_r->next = select(!io().rst_n, ch_uint<32>(0_d),
                                    select(trap_start, cause, trap_cause_r));
    }
};

} // namespace ch::ch_cpu

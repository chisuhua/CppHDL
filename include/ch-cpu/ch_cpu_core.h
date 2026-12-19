#pragma once
// include/ch-cpu/ch_cpu_core.h —— stream-native RV32I Core 顶层装配
// ADR-096 D3/D4/D7：
//   · 5 个独立 stream stage（IF/ID/EX/MEM/WB）+ stream 版取指/访存单元
//   · 控制面：branch_flush（EX 解析）· trap_flush（WB 最老未提交）· stall（ID 纯 hazard）
//     同拍优先级 trap > branch_flush > stall；kill 域严格更年轻；被 kill token 写使能清 0
//   · 共享状态：regfile / CSR 显式组件；无 forwarding（纯 stall + WB→ID 写透）
//   · 边界：I/D 两腿 = canonical ch_stream<PacketChannelPayload>（扁平端口给封装层）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "bundle/stream_bundle.h"
#include "ch-cpu/ch_cpu_payloads.h"
#include "ch-cpu/ch_cpu_ports.h"
#include "ch-cpu/ch_cpu_stages.h"
#include "ch-cpu/ch_fetch_unit.h"
#include "ch-cpu/ch_data_unit.h"
#include "ch-cpu/ch_cpu_regfile.h"
#include "ch-cpu/ch_cpu_csr.h"
#include "ch-cpu/ch_cpu_pc.h"
#include "ch-cpu/ch_cpu_pack.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_bool;
using ch::core::select;
using ch::core::get_bundle_width;
using ch::core::ch_reg;
using ch::core::ch_uint;

// ── 纯 stall hazard（无 forwarding；WB 靠写透覆盖）─────────────────
class ChCpuHazard : public ch::Component {
public:
    __io(
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_in<ch_uint<5>> rs1{"rs1"};
        ch_in<ch_uint<5>> rs2{"rs2"};
        // ID 寄存器 token（解码后的上一拍指令）
        ch_in<ch_bool> id_valid{"id_valid"};
        ch_in<ch_bool> id_we{"id_we"};
        ch_in<ch_uint<5>> id_rd{"id_rd"};
        // EX 寄存器 token
        ch_in<ch_bool> ex_valid{"ex_valid"};
        ch_in<ch_bool> ex_we{"ex_we"};
        ch_in<ch_uint<5>> ex_rd{"ex_rd"};
        // MEM 持有 token（pending = 尚未到达 WB 可视：load 等响应等）
        ch_in<ch_bool> mem_pending{"mem_pending"};
        ch_in<ch_bool> mem_we{"mem_we"};
        ch_in<ch_uint<5>> mem_rd{"mem_rd"};
        // CSR RAW（读在 ID / 写在 WB，无写透）
        ch_in<ch_bool> in_is_csr{"in_is_csr"};
        ch_in<ch_uint<12>> in_csr_addr{"in_csr_addr"};
        ch_in<ch_bool> id_csr{"id_csr"};
        ch_in<ch_uint<12>> id_csr_addr{"id_csr_addr"};
        ch_in<ch_bool> ex_csr{"ex_csr"};
        ch_in<ch_uint<12>> ex_csr_addr{"ex_csr_addr"};
        ch_in<ch_bool> mem_csr{"mem_csr"};
        ch_in<ch_uint<12>> mem_csr_addr{"mem_csr_addr"};
        ch_out<ch_bool> stall{"stall"};
    )
    ChCpuHazard(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_hazard")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        const ch_uint<5> z(0_d);
        const ch_uint<5> r1(io().rs1.impl());
        const ch_uint<5> r2(io().rs2.impl());
        auto reg_hit = [&](ch_bool vld, ch_bool we, ch_uint<5> rd) {
            return vld & we & (rd != z) & ((rd == r1) | (rd == r2));
        };
        const ch_bool hit_id = reg_hit(ch_bool(io().id_valid.impl()), ch_bool(io().id_we.impl()),
                                       ch_uint<5>(io().id_rd.impl()));
        const ch_bool hit_ex = reg_hit(ch_bool(io().ex_valid.impl()), ch_bool(io().ex_we.impl()),
                                       ch_uint<5>(io().ex_rd.impl()));
        const ch_bool hit_mem = reg_hit(ch_bool(io().mem_pending.impl()), ch_bool(io().mem_we.impl()),
                                        ch_uint<5>(io().mem_rd.impl()));
        const ch_uint<12> ca(io().in_csr_addr.impl());
        const ch_bool csr_hit = ch_bool(io().in_is_csr.impl()) &
            ((ch_bool(io().id_valid.impl()) & ch_bool(io().id_csr.impl()) &
              (ch_uint<12>(io().id_csr_addr.impl()) == ca)) |
             (ch_bool(io().ex_valid.impl()) & ch_bool(io().ex_csr.impl()) &
              (ch_uint<12>(io().ex_csr_addr.impl()) == ca)) |
             (ch_bool(io().mem_csr.impl()) & (ch_uint<12>(io().mem_csr_addr.impl()) == ca)));
        io().stall <<= ch_bool(io().in_valid.impl()) & (hit_id | hit_ex | hit_mem | csr_hit);
    }
};

// ── 流端口接线助手：语义 = ch_stream<StagePayload>（payload/valid/ready 直连）──
// 两侧 payload 都是打包后的 ch_uint<W>；直连避免每拍 bundle 解包→重打包往返
// （宽 payload 的 bits_update 链在解释器后端代价极高）。字段解码由各 stage 按需做。
template <typename P>
inline void wire_stream(StreamOutPorts<P> &up, StreamInPorts<P> &down) {
    down.payload <<= up.payload;
    down.valid <<= up.valid;
    up.ready <<= down.ready;
}

class ChCpuCore : public ch::Component {
public:
    static constexpr unsigned kAw = 32;
    static constexpr unsigned kDw = 32;
    static constexpr unsigned kSw = 4;
    static constexpr unsigned kIdw = 4;
    using PA = ChCpuAddrPayload<kAw, kIdw, kSw>;
    using PDW = ChCpuDataPayload<kDw, kSw, kIdw>;
    using PR = ChCpuRspPayload<kDw, kSw, kIdw>;

    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // 外部 I 腿（canonical ch_stream 语义，扁平端口）
        StreamOutPorts<PA> i_a{"i_a_"};
        StreamInPorts<PR> i_r{"i_r_"};
        // 外部 D 腿
        StreamOutPorts<PA> d_a{"d_a_"};
        StreamOutPorts<PDW> d_dw{"d_dw_"};
        StreamInPorts<PR> d_r{"d_r_"};
        // 观测
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> data_err{"data_err"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
        ch_out<ch_uint<32>> obs_pc{"obs_pc"};
        ch_out<ch_uint<32>> obs_instret{"obs_instret"};
    )

    ChCpuCore(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_core")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ChCpuPc> pc{"pc"};
        ch::ch_module<ChFetchUnit<kAw, kIdw, kDw, kSw>> fetch{"fetch"};
        ch::ch_module<ChIfStage> if_stage{"if_stage"};
        ch::ch_module<ChIdStage> id_stage{"id_stage"};
        ch::ch_module<ChExStage> ex_stage{"ex_stage"};
        ch::ch_module<ChMemStage> mem_stage{"mem_stage"};
        ch::ch_module<ChWbStage> wb_stage{"wb_stage"};
        ch::ch_module<ChCpuRegfile> rf{"rf"};
        ch::ch_module<ChCpuCsr> csr{"csr"};
        ch::ch_module<ChDataUnit<kAw, kIdw, kDw, kSw>> du{"du"};
        ch::ch_module<ChCpuHazard> hazard{"hazard"};

        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // ── 外部 I 腿：core 端口 ↔ fetch 单元 ────────────────
        fetch.io().rst_n <<= rst_n;
        if_stage.io().rst_n <<= rst_n;
        id_stage.io().rst_n <<= rst_n;
        ex_stage.io().rst_n <<= rst_n;
        mem_stage.io().rst_n <<= rst_n;
        wb_stage.io().rst_n <<= rst_n;
        io().i_a.payload <<= fetch.io().a_out.payload;
        io().i_a.valid <<= fetch.io().a_out.valid;
        fetch.io().a_out.ready <<= io().i_a.ready;
        fetch.io().r_in.payload <<= ch_uint<StreamInPorts<PR>::W>(io().i_r.payload.impl());
        fetch.io().r_in.valid <<= ch_bool(io().i_r.valid.impl());
        io().i_r.ready <<= fetch.io().r_in.ready;

        // ── 外部 D 腿：core 端口 ↔ data unit ────────────────
        du.io().rst_n <<= rst_n;
        io().d_a.payload <<= du.io().a_out.payload;
        io().d_a.valid <<= du.io().a_out.valid;
        du.io().a_out.ready <<= io().d_a.ready;
        io().d_dw.payload <<= du.io().dw_out.payload;
        io().d_dw.valid <<= du.io().dw_out.valid;
        du.io().dw_out.ready <<= io().d_dw.ready;
        du.io().r_in.payload <<= ch_uint<StreamInPorts<PR>::W>(io().d_r.payload.impl());
        du.io().r_in.valid <<= ch_bool(io().d_r.valid.impl());
        io().d_r.ready <<= du.io().r_in.ready;

        // ── 级间流（ch_stream<StagePayload> 语义：valid/ready/payload 直连）──
        wire_stream(fetch.io().out, if_stage.io().in);
        wire_stream(if_stage.io().out, id_stage.io().in);
        wire_stream(id_stage.io().out, ex_stage.io().in);
        wire_stream(ex_stage.io().out, mem_stage.io().in);
        wire_stream(mem_stage.io().out, wb_stage.io().in);

        // ── regfile（显式共享状态口）─────────────────────────
        rf.io().rs1 <<= ch_uint<5>(id_stage.io().rf_rs1.impl());
        rf.io().rs2 <<= ch_uint<5>(id_stage.io().rf_rs2.impl());
        id_stage.io().rf_rs1_data <<= rf.io().rs1_data;
        id_stage.io().rf_rs2_data <<= rf.io().rs2_data;
        rf.io().wb_we <<= ch_bool(wb_stage.io().rf_we.impl());
        rf.io().wb_rd <<= ch_uint<5>(wb_stage.io().rf_rd.impl());
        rf.io().wb_data <<= ch_uint<32>(wb_stage.io().rf_wdata.impl());

        // ── CSR（显式共享状态口 + 2 拍 trap 写序列）─────────
        csr.io().rst_n <<= rst_n;
        csr.io().raddr <<= ch_uint<12>(id_stage.io().csr_raddr.impl());
        id_stage.io().csr_rdata <<= csr.io().rdata;
        csr.io().we <<= ch_bool(wb_stage.io().csr_we.impl());
        csr.io().waddr <<= ch_uint<12>(wb_stage.io().csr_waddr.impl());
        csr.io().wdata <<= ch_uint<32>(wb_stage.io().csr_wdata.impl());
        csr.io().tr_mepc_we <<= ch_bool(wb_stage.io().tr_mepc_we.impl());
        csr.io().tr_mepc_val <<= ch_uint<32>(wb_stage.io().tr_mepc_val.impl());
        csr.io().tr_mcause_we <<= ch_bool(wb_stage.io().tr_mcause_we.impl());
        csr.io().tr_mcause_val <<= ch_uint<32>(wb_stage.io().tr_mcause_val.impl());
        csr.io().commit <<= ch_bool(wb_stage.io().commit.impl());
        wb_stage.io().csr_mtvec <<= ch_uint<32>(csr.io().mtvec_value.impl());

        // ── MEM ↔ DataUnit 请求/响应 ─────────────────────────
        du.io().req_valid <<= ch_bool(mem_stage.io().mem_req_valid.impl());
        du.io().req_write <<= ch_bool(mem_stage.io().mem_req_write.impl());
        du.io().req_addr <<= ch_uint<32>(mem_stage.io().mem_req_addr.impl());
        du.io().req_wdata <<= ch_uint<32>(mem_stage.io().mem_req_wdata.impl());
        du.io().req_mask <<= ch_uint<4>(mem_stage.io().mem_req_mask.impl());
        mem_stage.io().mem_req_ready <<= du.io().req_ready;
        mem_stage.io().mem_rsp_valid <<= du.io().rsp_valid;
        mem_stage.io().mem_rsp_rdata <<= du.io().rsp_rdata;
        mem_stage.io().mem_rsp_err <<= du.io().rsp_err;

        // ── 控制面：trap > branch_flush > stall ──────────────
        const ch_bool trap_flush = ch_bool(wb_stage.io().trap_redirect.impl());
        const ch_uint<32> trap_target = ch_uint<32>(wb_stage.io().trap_target.impl());
        const ch_bool branch_flush = ch_bool(ex_stage.io().taken.impl()) & !trap_flush;
        const ch_uint<32> branch_target = ch_uint<32>(ex_stage.io().target.impl());
        const ch_bool flush_young = branch_flush | trap_flush;

        fetch.io().redirect <<= flush_young;
        if_stage.io().flush <<= flush_young;
        id_stage.io().flush <<= flush_young;
        ex_stage.io().flush <<= trap_flush;
        mem_stage.io().flush <<= trap_flush;

        pc.io().rst_n <<= rst_n;
        pc.io().trap_redirect <<= trap_flush;
        pc.io().trap_target <<= trap_target;
        pc.io().branch_redirect <<= branch_flush;
        pc.io().branch_target <<= branch_target;
        fetch.io().pc_in <<= ch_uint<32>(pc.io().pc.impl());

        // IF→ID 真正握手成功时 PC 前进（推进一指令）
        const ch_bool if_id_fire = if_stage.io().out.valid & id_stage.io().in.ready;
        pc.io().seq_advance <<= if_id_fire & !flush_young;

        // ── hazard（纯 stall；针对 ID 输入 token）────────────
        // 喂给 hazard 的 rd_we/rd/csr 字段：来自 ID / EX 级的窄口
        // （避免在 Core 侧再解包宽 payload ⇒ 宽节点数与求值成本下降）
        hazard.io().in_valid <<= if_stage.io().out.valid;
        hazard.io().rs1 <<= ch_uint<5>(id_stage.io().cur_rs1.impl());
        hazard.io().rs2 <<= ch_uint<5>(id_stage.io().cur_rs2.impl());
        hazard.io().id_valid <<= id_stage.io().out.valid;
        hazard.io().id_we <<= id_stage.io().tok_rd_we;
        hazard.io().id_rd <<= id_stage.io().tok_rd;
        hazard.io().ex_valid <<= ex_stage.io().out.valid;
        hazard.io().ex_we <<= ex_stage.io().tok_rd_we;
        hazard.io().ex_rd <<= ex_stage.io().tok_rd;
        hazard.io().mem_pending <<= mem_stage.io().haz_token_pending;
        hazard.io().mem_we <<= mem_stage.io().haz_token_we;
        hazard.io().mem_rd <<= mem_stage.io().haz_token_rd;
        hazard.io().in_is_csr <<= id_stage.io().cur_is_csr;
        hazard.io().in_csr_addr <<= id_stage.io().csr_raddr;
        hazard.io().id_csr <<= id_stage.io().tok_is_csr;
        hazard.io().id_csr_addr <<= id_stage.io().tok_csr_addr;
        hazard.io().ex_csr <<= ex_stage.io().tok_is_csr;
        hazard.io().ex_csr_addr <<= ex_stage.io().tok_csr_addr;
        hazard.io().mem_csr <<= mem_stage.io().haz_token_valid & mem_stage.io().haz_token_is_csr;
        hazard.io().mem_csr_addr <<= mem_stage.io().haz_token_csr_addr;
        id_stage.io().stall <<= hazard.io().stall;

        // ── 观测口 / instret ────────────────────────────────
        ch_reg<ch_uint<32>> instret(ch_uint<32>(0_d), "instret");
        instret->next = select(!rst_n, ch_uint<32>(0_d),
                               select(ch_bool(wb_stage.io().commit.impl()),
                                      instret + ch_uint<32>(1_d), instret));
        io().obs_pc <<= ch_uint<32>(pc.io().pc.impl());
        io().obs_instret <<= instret;
        io().fetch_err <<= fetch.io().fetch_err;
        io().data_err <<= du.io().data_err;
        io().opcode_err <<= fetch.io().opcode_err | du.io().opcode_err;
    }
};

} // namespace ch::ch_cpu

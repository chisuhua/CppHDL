#pragma once
// ────────────────────────────────────────────────────────────────
// l2_err_gate.h —— MemMapped L2 运行期错误拦截门（ADR-094 §6.4 G4）
//
// 落点（G4）：MemMappedCore 只兜底「未映射地址 / 不支持的 OPCODE_MASK」（DecErr）；
// `SlaveErr` 类由 L2 承担：
//   · 本文件 = 两侧通用拦截门（master 侧拦外部非法 burst/size；slave 侧拦
//     canonical 侧单拍 `len != 0` / size 不匹配）；
//   · 三条防死锁不变量：
//       ① 拒收后绝不向下游发总线事务、不向 Core 置正常请求 valid；
//       ② 写拒收必须持续消费/排空至 `wlast`（master 侧 pop W skid；slave 侧拉高
//          `wr_beat_ready`）；
//       ③ canonical `rd_beat.id` / `wr_resp.id` 一律回显请求 id。
//   · 应答形态：读 = `len+1` 拍逐拍 `SlaveErr`、末拍 `last`；写 = 收完 W 末拍后
//     保持型 `wr_resp` `SlaveErr`。
//   · 含状态 ⇒ 以实参接收 `rst_n` 并同步清空（`rst_n` 低有效）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include <memory>

namespace ch::interconnect {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

// ── master 侧拦截门（L2 处于 canonical master 侧；协议 master 请求 → Core）──
//
// 用法：
//   MSig raw, core, out;
//   Adapter::master_in(io().m, raw);
//   WSkid wskid(io().m, rst);
//   wskid.drive_core_in(raw);
//   Gate gate(rst);
//   ch_bool bad_rd = Adapter::bad_rd(raw);   // 由协议字段派生的非法条件
//   ch_bool bad_wr = Adapter::bad_wr(raw);
//   gate.gate_in(raw, core, bad_rd, bad_wr);
//   Core::build(&core, ...);                 // core 即 master 信号
//   gate.gate_out(raw, core, out, bad_rd, bad_wr);
//   Adapter::master_out(io().m, out);
//   MSig skid_view; skid_view.wr_beat_ready = gate.skid_ready(core);
//   wskid.connect_core_ready(io().m, skid_view);
//
// `bad_rd` / `bad_wr` 仅在 raw 的请求有效时被判（本门内部与 valid 相与）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t ERR_RESP = canonical::kRespSlaveErr>
struct MemMappedMasterErrGate {
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using LenT = ch_uint<canonical::kLenWidth>;

    std::unique_ptr<ch_reg<ch_bool>> r_active;
    std::unique_ptr<ch_reg<LenT>> r_rem;
    std::unique_ptr<ch_reg<ch_uint<IDW>>> r_id;
    std::unique_ptr<ch_reg<ch_bool>> w_drain;
    std::unique_ptr<ch_reg<ch_bool>> w_resp;
    std::unique_ptr<ch_reg<ch_uint<IDW>>> w_id;

    ch_bool rst_n_;
    ch_bool rd_bad_;
    ch_bool wr_bad_;
    ch_bool drain_now_;

    explicit MemMappedMasterErrGate(ch_bool rst_n) : rst_n_(rst_n) {
        r_active = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        r_rem = std::make_unique<ch_reg<LenT>>(LenT(0_d));
        r_id = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        w_drain = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        w_resp = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        w_id = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
    }

    // build 前：raw → core（拦截时屏蔽向 Core 的正常请求），并记录下一拍状态。
    void gate_in(const MSig &raw, MSig &core, ch_bool bad_rd, ch_bool bad_wr) {
        ch_bool rs = !rst_n_;
        ch_bool r_act = ch_bool(r_active->impl());
        (void)r_act;
        ch_bool r_act_v = (*r_active);
        ch_bool w_busy = (*w_drain) | (*w_resp);
        rd_bad_ = bad_rd;
        wr_bad_ = bad_wr;

        ch_bool raw_rd_v = ch_bool(raw.rd_req_valid.impl());
        ch_bool raw_wr_v = ch_bool(raw.wr_addr_valid.impl());
        ch_bool rd_cap = raw_rd_v & bad_rd & !r_act_v;
        ch_bool wr_cap = raw_wr_v & bad_wr & !w_busy;

        core = raw;
        core.rd_req_valid = raw_rd_v & !bad_rd & !r_act_v;
        core.wr_addr_valid = raw_wr_v & !bad_wr & !w_busy;

        // read 本地错误应答（len+1 拍 SlaveErr）
        ch_bool r_ready = ch_bool(raw.rd_beat_ready.impl());
        ch_bool r_fire = r_act_v & r_ready;
        ch_bool r_last = ((*r_rem) == LenT(0_d));
        ch_bool r_done = r_fire & r_last;

        (*r_active)->next = select(rs, ch_bool(false),
                                   select(rd_cap, ch_bool(true),
                                          select(r_done, ch_bool(false), r_act_v)));
        (*r_rem)->next = select(rs, LenT(0_d),
                                select(rd_cap, LenT(raw.rd_req_len.impl()),
                                       select(r_fire & !r_last, (*r_rem) - LenT(1_d), (*r_rem))));
        (*r_id)->next = select(rs, ch_uint<IDW>(0_d),
                               select(rd_cap, ch_uint<IDW>(raw.rd_req_id.impl()), (*r_id)));

        // write 本地错误应答：先排空 W 至 wlast，再保持型 wr_resp SlaveErr
        ch_bool wb_valid = ch_bool(raw.wr_beat_valid.impl());
        ch_bool wb_last = ch_bool(raw.wr_beat_last.impl());
        drain_now_ = (*w_drain) | wr_cap;
        ch_bool w_last_fire = drain_now_ & wb_valid & wb_last;
        ch_bool resp_fire = (*w_resp) & ch_bool(raw.wr_resp_ready.impl());

        (*w_drain)->next = select(rs, ch_bool(false),
                                  select(wr_cap, ch_bool(true),
                                         select(w_last_fire, ch_bool(false), (*w_drain))));
        (*w_resp)->next = select(rs, ch_bool(false),
                                 select(w_last_fire, ch_bool(true),
                                        select(resp_fire, ch_bool(false), (*w_resp))));
        (*w_id)->next = select(rs, ch_uint<IDW>(0_d),
                               select(wr_cap, ch_uint<IDW>(raw.wr_addr_id.impl()), (*w_id)));
    }

    // build 后：把 Core 输出与本地错误应答合并成交给 master_out 的视图。
    void gate_out(const MSig &raw, const MSig &core, MSig &out) const {
        (void)raw;
        ch_bool r_act = (*r_active);
        ch_bool w_busy = (*w_drain) | (*w_resp);
        ch_bool r_last = ((*r_rem) == LenT(0_d));

        out = core;
        // 协议侧 ready：拦截时由本门控制（读/写请求的握手即捕获事件）
        out.rd_req_ready = select(rd_bad_, !r_act, ch_bool(core.rd_req_ready.impl()));
        out.wr_addr_ready = select(wr_bad_, !w_busy, ch_bool(core.wr_addr_ready.impl()));

        out.rd_beat_valid = select(r_act, ch_bool(true), ch_bool(core.rd_beat_valid.impl()));
        out.rd_beat_data = select(r_act, ch_uint<DW>(0_d), ch_uint<DW>(core.rd_beat_data.impl()));
        out.rd_beat_resp = select(
            r_act, ch_uint<canonical::kRespWidth>(ERR_RESP),
            ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()));
        out.rd_beat_corrupt = select(r_act, ch_bool(false), ch_bool(core.rd_beat_corrupt.impl()));
        out.rd_beat_id = select(r_act, (*r_id), ch_uint<IDW>(core.rd_beat_id.impl()));
        out.rd_beat_last = select(r_act, r_last, ch_bool(core.rd_beat_last.impl()));

        out.wr_resp_valid = select((*w_resp), ch_bool(true), ch_bool(core.wr_resp_valid.impl()));
        out.wr_resp_resp = select(
            (*w_resp), ch_uint<canonical::kRespWidth>(ERR_RESP),
            ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()));
        out.wr_resp_corrupt = select((*w_resp), ch_bool(false),
                                     ch_bool(core.wr_resp_corrupt.impl()));
        out.wr_resp_id = select((*w_resp), (*w_id), ch_uint<IDW>(core.wr_resp_id.impl()));
    }

    // 给 WSkid 的消费 ready：拒收排空期间恒为 1（弹出 W skid 至 wlast）。
    ch_bool skid_ready(const MSig &core) const {
        return select(drain_now_, ch_bool(true), ch_bool(core.wr_beat_ready.impl()));
    }
};

// ── slave 侧拦截门（L2 处于 canonical slave 侧；Core 请求 → 协议 slave）──
//
// ⚠️ slave 侧的拦截判据依赖 Core 的请求输出字段（`rd_req_*`/`wr_addr_*`），而
//   Core 的输入（`rd_req_ready` / `rd_beat_*` / `wr_beat_ready` / `wr_resp_*`）
//   必须在 `build` 之前就摆好表达式 ⇒ 采用「一拍采样」：请求字段先登记到
//   `*_bad_q` 寄存器，下一拍再判 ready / 应答；Core 的请求面是 live-until-locked
//   （握手前稳定）⇒ 采样语义正确。
//
// 用法：
//   SSig proto_in, core, out;
//   Adapter::slave_in(io().s, proto_in);
//   Gate gate(rst);
//   gate.prepare(core, proto_in);           // 写 core 的输入侧
//   Core::build(..., &core);
//   gate.wire(core, bad_rd(core), bad_wr(core));
//   gate.post(core, out, bad_rd(core), bad_wr(core));
//   Adapter::slave_out(io().s, out);
//
// `bad_rd(c)` / `bad_wr(c)` 由适配器按协议规则给出（如 `c.rd_req_len != 0`
// 或 `c.rd_req_size != log2(DW/8)`），仅在请求有效时被判。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t ERR_RESP = canonical::kRespSlaveErr>
struct MemMappedSlaveErrGate {
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;
    using LenT = ch_uint<canonical::kLenWidth>;

    std::unique_ptr<ch_reg<ch_bool>> rd_bad_q;
    std::unique_ptr<ch_reg<ch_bool>> r_active;
    std::unique_ptr<ch_reg<LenT>> r_rem;
    std::unique_ptr<ch_reg<ch_uint<IDW>>> r_id;
    std::unique_ptr<ch_reg<ch_bool>> wr_bad_q;
    std::unique_ptr<ch_reg<ch_bool>> w_drain;
    std::unique_ptr<ch_reg<ch_bool>> w_resp;
    std::unique_ptr<ch_reg<ch_uint<IDW>>> w_id;

    ch_bool rst_n_;
    ch_bool rd_ready_eff_;
    ch_bool wr_ready_eff_;
    ch_bool wr_beat_ready_eff_;

    explicit MemMappedSlaveErrGate(ch_bool rst_n) : rst_n_(rst_n) {
        rd_bad_q = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        r_active = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        r_rem = std::make_unique<ch_reg<LenT>>(LenT(0_d));
        r_id = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
        wr_bad_q = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        w_drain = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        w_resp = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        w_id = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));

        // 默认的 L2→Core 输入表达式（prepare 会覆写）
        rd_ready_eff_ = ch_bool(false);
        wr_ready_eff_ = ch_bool(false);
        wr_beat_ready_eff_ = ch_bool(false);
    }

    // build 前：写 Core 输入侧（`core` = 交给 Core 的 SSig）。
    void prepare(SSig &core, const SSig &proto_in) {
        core = proto_in;

        ch_bool r_act = (*r_active);
        ch_bool w_busy = (*w_drain) | (*w_resp);

        // ready 选择：坏请求由本门自己接受（不驱动协议）；好请求走协议 ready
        rd_ready_eff_ = select((*rd_bad_q), ch_bool(true),
                               ch_bool(proto_in.rd_req_ready.impl())) & !r_act;
        wr_ready_eff_ = select((*wr_bad_q), ch_bool(true),
                               ch_bool(proto_in.wr_addr_ready.impl())) & !w_busy;
        wr_beat_ready_eff_ = select((*w_drain), ch_bool(true),
                                    ch_bool(proto_in.wr_beat_ready.impl()));

        core.rd_req_ready = rd_ready_eff_;
        core.rd_beat_valid = select(r_act, ch_bool(true), ch_bool(proto_in.rd_beat_valid.impl()));
        core.rd_beat_data = select(r_act, ch_uint<DW>(0_d), ch_uint<DW>(proto_in.rd_beat_data.impl()));
        core.rd_beat_resp = select(
            r_act, ch_uint<canonical::kRespWidth>(ERR_RESP),
            ch_uint<canonical::kRespWidth>(proto_in.rd_beat_resp.impl()));
        core.rd_beat_corrupt = select(r_act, ch_bool(false),
                                      ch_bool(proto_in.rd_beat_corrupt.impl()));
        core.rd_beat_id = select(r_act, (*r_id), ch_uint<IDW>(proto_in.rd_beat_id.impl()));
        core.rd_beat_last = select(r_act, ((*r_rem) == LenT(0_d)),
                                   ch_bool(proto_in.rd_beat_last.impl()));

        core.wr_addr_ready = wr_ready_eff_;
        core.wr_beat_ready = wr_beat_ready_eff_;
        core.wr_resp_valid = select((*w_resp), ch_bool(true), ch_bool(proto_in.wr_resp_valid.impl()));
        core.wr_resp_resp = select(
            (*w_resp), ch_uint<canonical::kRespWidth>(ERR_RESP),
            ch_uint<canonical::kRespWidth>(proto_in.wr_resp_resp.impl()));
        core.wr_resp_corrupt = select((*w_resp), ch_bool(false),
                                      ch_bool(proto_in.wr_resp_corrupt.impl()));
        core.wr_resp_id = select((*w_resp), (*w_id), ch_uint<IDW>(proto_in.wr_resp_id.impl()));
    }

    // build 后：用 Core 的请求输出（`core.*`）更新状态机。
    void wire(const SSig &core, ch_bool bad_rd, ch_bool bad_wr) {
        ch_bool rs = !rst_n_;
        ch_bool rd_v = ch_bool(core.rd_req_valid.impl());
        ch_bool rd_bad_now = rd_v & bad_rd;
        ch_bool acc_bad_rd = rd_bad_now & rd_ready_eff_;

        (*rd_bad_q)->next = select(rs, ch_bool(false), rd_bad_now & !acc_bad_rd);

        ch_bool r_act = (*r_active);
        ch_bool r_last = ((*r_rem) == LenT(0_d));
        ch_bool r_ready = ch_bool(core.rd_beat_ready.impl());
        ch_bool r_fire = r_act & r_ready;
        ch_bool r_done = r_fire & r_last;

        (*r_active)->next = select(rs, ch_bool(false),
                                   select(acc_bad_rd, ch_bool(true),
                                          select(r_done, ch_bool(false), r_act)));
        (*r_rem)->next = select(rs, LenT(0_d),
                                select(acc_bad_rd, LenT(core.rd_req_len.impl()),
                                       select(r_fire & !r_last, (*r_rem) - LenT(1_d), (*r_rem))));
        (*r_id)->next = select(rs, ch_uint<IDW>(0_d),
                               select(acc_bad_rd, ch_uint<IDW>(core.rd_req_id.impl()), (*r_id)));

        ch_bool wr_v = ch_bool(core.wr_addr_valid.impl());
        ch_bool wr_bad_now = wr_v & bad_wr;
        ch_bool acc_bad_wr = wr_bad_now & wr_ready_eff_;

        (*wr_bad_q)->next = select(rs, ch_bool(false), wr_bad_now & !acc_bad_wr);

        ch_bool wb_valid = ch_bool(core.wr_beat_valid.impl());
        ch_bool wb_last = ch_bool(core.wr_beat_last.impl());
        ch_bool w_fire = (*w_drain) & wb_valid;
        ch_bool w_last_fire = w_fire & wb_last;
        ch_bool resp_fire = (*w_resp) & ch_bool(core.wr_resp_ready.impl());

        (*w_drain)->next = select(rs, ch_bool(false),
                                  select(acc_bad_wr, ch_bool(true),
                                         select(w_last_fire, ch_bool(false), (*w_drain))));
        (*w_resp)->next = select(rs, ch_bool(false),
                                 select(w_last_fire, ch_bool(true),
                                        select(resp_fire, ch_bool(false), (*w_resp))));
        (*w_id)->next = select(rs, ch_uint<IDW>(0_d),
                               select(acc_bad_wr, ch_uint<IDW>(core.wr_addr_id.impl()), (*w_id)));
    }

    // build 后：Core 请求输出 → 协议侧视图（拦截的请求不得出现在协议总线上）。
    void post(const SSig &core, SSig &out, ch_bool bad_rd, ch_bool bad_wr) const {
        ch_bool rd_bad_now = ch_bool(core.rd_req_valid.impl()) & bad_rd;
        ch_bool wr_bad_now = ch_bool(core.wr_addr_valid.impl()) & bad_wr;
        ch_bool w_busy = (*w_drain) | (*w_resp);

        out = core;
        out.rd_req_valid = ch_bool(core.rd_req_valid.impl()) & !rd_bad_now & !(*r_active);
        out.wr_addr_valid = ch_bool(core.wr_addr_valid.impl()) & !wr_bad_now & !w_busy;
        out.wr_beat_valid = ch_bool(core.wr_beat_valid.impl()) & !(*w_drain) & !wr_bad_now & !w_busy;
        out.wr_beat_last = ch_bool(core.wr_beat_last.impl());
    }
};

} // namespace ch::interconnect

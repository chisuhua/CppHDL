#pragma once
// ────────────────────────────────────────────────────────────────
// proto/apb/apb_adapter.h —— APB ↔ MemMapped 适配器（L2）
//
// ADR-094 D2（§6.3 G3 / §6.4 G4）：
//   · 单拍；**共享总线**：slave 侧把 L1 独立的读/写输出汇合串行化 +
//     `SETUP(PSEL=1,PENABLE=0) → ACCESS(PENABLE=1)` 两相 FSM；`PRDATA/PSLVERR`
//     寄存保持至 canonical 握手；`pstrb ↔ wstrb`；`size` tie `log2(DW/8)`；
//     无 burst/ID（tie 0）；`PSLVERR → SlaveErr`；
//   · master 侧：外部 APB master → canonical（re/f写分离）+ 响应映射；
//   · slave 侧：canonical 单拍；`len != 0` 由 `MemMappedSlaveErrGate` 拦截为
//     `SlaveErr`（复用 `l2_err_gate.h`）。
// 字段契约表：.rddf/checks/interconnect-adapter-field-contracts.md
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/apb/apb_ports.h"
#include <memory>
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned DW, unsigned SW>
struct ApbAdapter {
    static constexpr unsigned IDW = 1;
    using MP = ApbMasterPorts<AW, DW, SW>;
    using SP = ApbSlavePorts<AW, DW, SW>;
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    static constexpr unsigned log2_sw() {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }
    static constexpr unsigned kLog2SW = log2_sw();

    static constexpr unsigned ST_IDLE = 0;
    static constexpr unsigned ST_REQ = 1;
    static constexpr unsigned ST_WAIT_RD = 2;
    static constexpr unsigned ST_WAIT_WR = 3;
    static constexpr unsigned ST_RESP = 4;
    static constexpr unsigned ST_WAIT_W = 5;
    static constexpr unsigned ST_SETUP = 6;
    static constexpr unsigned ST_ACCESS = 7;
    static constexpr unsigned ST_RET_RD = 8;
    static constexpr unsigned ST_RET_WR = 9;

    // ── master 侧状态机（外部 APB master → canonical → Core）──
    struct MasterSide {
        using MSig = ApbAdapter::MSig;
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_bool>> is_write;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> wstrb_reg;
        std::unique_ptr<ch_reg<ch_bool>> wa_done;
        std::unique_ptr<ch_reg<ch_bool>> wb_sent;
        std::unique_ptr<ch_reg<ch_uint<DW>>> rdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit MasterSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(ST_IDLE));
            is_write = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            wstrb_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            wa_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wb_sent = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            rdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        // build 前：驱动 canonical master 请求/响应输入（指向 Core）
        void drive_core_in(MSig &s) const {
            ch_bool is_req = ((*st) == ch_uint<4>(ST_REQ));
            ch_bool is_wr = (*is_write);
            s.rd_req_valid = is_req & !is_wr;
            s.rd_req_addr = ch_uint<AW>((*addr_reg));
            s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
            s.rd_req_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.rd_req_len = ch_uint<canonical::kLenWidth>(0_d);
            s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.rd_req_id = ch_uint<IDW>(0_d);
            s.rd_beat_ready = ((*st) == ch_uint<4>(ST_WAIT_RD));
            s.wr_addr_valid = is_req & is_wr;
            s.wr_addr_addr = ch_uint<AW>((*addr_reg));
            s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);
            s.wr_addr_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.wr_addr_len = ch_uint<canonical::kLenWidth>(0_d);
            s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.wr_addr_id = ch_uint<IDW>(0_d);
            s.wr_beat_valid = is_req & is_wr & !(*wb_sent);
            s.wr_beat_data = ch_uint<DW>((*wdata_reg));
            s.wr_beat_wstrb = ch_uint<SW>((*wstrb_reg));
            s.wr_beat_last = ch_bool(true);
            s.wr_resp_ready = ((*st) == ch_uint<4>(ST_WAIT_WR));
        }

        // build 后：驱动协议输出并从协议输入 + Core 输出推进状态
        void drive_out(MP &p, const MSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool psel = ch_bool(p.psel.impl());
            ch_bool penable = ch_bool(p.penable.impl());
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool is_req = ((*st) == ch_uint<4>(ST_REQ));
            ch_bool is_wr = (*is_write);
            ch_bool is_wait_rd = ((*st) == ch_uint<4>(ST_WAIT_RD));
            ch_bool is_wait_wr = ((*st) == ch_uint<4>(ST_WAIT_WR));
            ch_bool is_resp = ((*st) == ch_uint<4>(ST_RESP));

            ch_bool setup_fire = is_idle & psel & !penable;
            ch_bool rd_fire = is_req & !is_wr & ch_bool(core.rd_req_ready.impl());
            ch_bool wa_fire = is_req & is_wr & ch_bool(core.wr_addr_ready.impl());
            ch_bool wb_valid = is_req & is_wr & !(*wb_sent);
            ch_bool wb_fire = wb_valid & ch_bool(core.wr_beat_ready.impl());
            ch_bool wa_ok = (*wa_done) | wa_fire;
            ch_bool wb_ok = (*wb_sent) | wb_fire;
            ch_bool wr_done = is_req & is_wr & wa_ok & wb_ok;
            ch_bool rd_rsp_valid = is_wait_rd & ch_bool(core.rd_beat_valid.impl());
            ch_bool wr_rsp_valid = is_wait_wr & ch_bool(core.wr_resp_valid.impl());

            // 锁存 APB 请求字段
            (*addr_reg)->next = select(
                rs, ch_uint<AW>(0_d),
                select(setup_fire, ch_uint<AW>(p.paddr.impl()), (*addr_reg)));
            (*is_write)->next = select(
                rs, ch_bool(false),
                select(setup_fire, ch_bool(p.pwrite.impl()), (*is_write)));
            (*wdata_reg)->next = select(
                rs, ch_uint<DW>(0_d),
                select(setup_fire, ch_uint<DW>(p.pwdata.impl()), (*wdata_reg)));
            (*wstrb_reg)->next = select(
                rs, ch_uint<SW>(0_d),
                select(setup_fire, ch_uint<SW>(p.pstrb.impl()), (*wstrb_reg)));
            (*wa_done)->next = select(
                rs, ch_bool(false),
                select(setup_fire | wr_done, ch_bool(false), (*wa_done) | wa_fire));
            (*wb_sent)->next = select(
                rs, ch_bool(false),
                select(setup_fire | wr_done, ch_bool(false), (*wb_sent) | wb_fire));

            // 锁存 canonical 响应
            (*rdata_reg)->next = select(
                rs, ch_uint<DW>(0_d),
                select(rd_rsp_valid, ch_uint<DW>(core.rd_beat_data.impl()), (*rdata_reg)));
            (*resp_reg)->next = select(
                rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(rd_rsp_valid,
                       ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()),
                       select(wr_rsp_valid,
                              ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()),
                              (*resp_reg))));

            // 状态推进
            ch_uint<4> nxt = (*st);
            nxt = select(setup_fire, ch_uint<4>(ST_REQ), nxt);
            nxt = select(rd_fire, ch_uint<4>(ST_WAIT_RD), nxt);
            nxt = select(wr_done, ch_uint<4>(ST_WAIT_WR), nxt);
            nxt = select(rd_rsp_valid, ch_uint<4>(ST_RESP), nxt);
            nxt = select(wr_rsp_valid, ch_uint<4>(ST_RESP), nxt);
            nxt = select(is_resp & psel & penable, ch_uint<4>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(ST_IDLE), nxt);

            // 协议输出
            p.pready <<= is_resp;
            p.prdata <<= select(is_resp, ch_uint<DW>((*rdata_reg)), ch_uint<DW>(0_d));
            ch_bool err = ch_uint<canonical::kRespWidth>((*resp_reg)) !=
                          ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
            p.pslverr <<= select(is_resp, err, ch_bool(false));
        }
    };

    // ── slave 侧状态机（canonical slave ← Core；L2 → 外部 APB slave）──
    struct SlaveSide {
        using SSig = ApbAdapter::SSig;
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_bool>> rd_seen;
        std::unique_ptr<ch_reg<ch_bool>> wr_seen;
        std::unique_ptr<ch_reg<ch_bool>> is_write;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> id_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> wstrb_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> prdata_reg;
        std::unique_ptr<ch_reg<ch_bool>> perr_reg;
        ch_bool rst_n_;

        explicit SlaveSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(ST_IDLE));
            rd_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wr_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            is_write = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            id_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            wstrb_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            prdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            perr_reg = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
        }

        // build 前：驱动 canonical slave 的 L2→Core 输入侧
        void drive_core_in(SSig &s) const {
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);
            ch_bool perr = (*perr_reg);
            s.rd_req_ready = rd_acc;
            s.wr_addr_ready = wr_acc;
            s.wr_beat_ready = ((*st) == ch_uint<4>(ST_WAIT_W));
            s.rd_beat_valid = ((*st) == ch_uint<4>(ST_RET_RD));
            s.rd_beat_data = ch_uint<DW>((*prdata_reg));
            s.rd_beat_resp = select(perr,
                ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
            s.rd_beat_corrupt = ch_bool(false);  // tie：APB 无 corrupt 概念
            s.rd_beat_id = ch_uint<IDW>((*id_reg));
            s.rd_beat_last = ch_bool(true);      // 单拍 ⇒ last=1
            s.wr_resp_valid = ((*st) == ch_uint<4>(ST_RET_WR));
            s.wr_resp_resp = select(perr,
                ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
            s.wr_resp_corrupt = ch_bool(false);
            s.wr_resp_id = ch_uint<IDW>((*id_reg));
        }

        // build 后：驱动协议输出 + 从 Core 输出/协议输入推进状态
        void drive_out(SP &p, const SSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool is_wait_w = ((*st) == ch_uint<4>(ST_WAIT_W));
            ch_bool is_access = ((*st) == ch_uint<4>(ST_ACCESS));
            ch_bool is_setup = ((*st) == ch_uint<4>(ST_SETUP));
            ch_bool is_ret_rd = ((*st) == ch_uint<4>(ST_RET_RD));
            ch_bool is_ret_wr = ((*st) == ch_uint<4>(ST_RET_WR));
            ch_bool is_wr = (*is_write);

            ch_bool rd_v = ch_bool(core.rd_req_valid.impl());
            ch_bool wr_v = ch_bool(core.wr_addr_valid.impl());
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);

            (*rd_seen)->next = select(rs, ch_bool(false), rd_v & !rd_acc);
            (*wr_seen)->next = select(rs, ch_bool(false), wr_v & !wr_acc);

            (*addr_reg)->next = select(
                rs, ch_uint<AW>(0_d),
                select(rd_acc, ch_uint<AW>(core.rd_req_addr.impl()),
                       select(wr_acc, ch_uint<AW>(core.wr_addr_addr.impl()), (*addr_reg))));
            (*id_reg)->next = select(
                rs, ch_uint<IDW>(0_d),
                select(rd_acc, ch_uint<IDW>(core.rd_req_id.impl()),
                       select(wr_acc, ch_uint<IDW>(core.wr_addr_id.impl()), (*id_reg))));
            (*is_write)->next = select(
                rs, ch_bool(false),
                select(wr_acc, ch_bool(true), select(rd_acc, ch_bool(false), (*is_write))));

            ch_bool wbeat_fire = is_wait_w & ch_bool(core.wr_beat_valid.impl());
            (*wdata_reg)->next = select(
                rs, ch_uint<DW>(0_d),
                select(wbeat_fire, ch_uint<DW>(core.wr_beat_data.impl()), (*wdata_reg)));
            (*wstrb_reg)->next = select(
                rs, ch_uint<SW>(0_d),
                select(wbeat_fire, ch_uint<SW>(core.wr_beat_wstrb.impl()), (*wstrb_reg)));

            ch_bool apb_done = is_access & ch_bool(p.pready.impl());
            (*prdata_reg)->next = select(
                rs, ch_uint<DW>(0_d),
                select(apb_done, ch_uint<DW>(p.prdata.impl()), (*prdata_reg)));
            (*perr_reg)->next = select(
                rs, ch_bool(false),
                select(apb_done, ch_bool(p.pslverr.impl()), (*perr_reg)));

            ch_bool rd_ret_fire = is_ret_rd & ch_bool(core.rd_beat_ready.impl());
            ch_bool wr_ret_fire = is_ret_wr & ch_bool(core.wr_resp_ready.impl());

            ch_uint<4> nxt = (*st);
            nxt = select(rd_acc, ch_uint<4>(ST_SETUP), nxt);
            nxt = select(wr_acc, ch_uint<4>(ST_WAIT_W), nxt);
            nxt = select(wbeat_fire, ch_uint<4>(ST_SETUP), nxt);
            nxt = select(is_setup, ch_uint<4>(ST_ACCESS), nxt);
            nxt = select(apb_done & is_wr, ch_uint<4>(ST_RET_WR), nxt);
            nxt = select(apb_done & !is_wr, ch_uint<4>(ST_RET_RD), nxt);
            nxt = select(rd_ret_fire, ch_uint<4>(ST_IDLE), nxt);
            nxt = select(wr_ret_fire, ch_uint<4>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(ST_IDLE), nxt);

            // 协议输出：只对一次 APB 事务的 SETUP/ACCESS 两相驱动 PSEL/PENABLE
            p.psel <<= is_setup | is_access;
            p.penable <<= is_access;
            p.pwrite <<= is_wr;
            p.paddr <<= ch_uint<AW>((*addr_reg));
            p.pwdata <<= ch_uint<DW>((*wdata_reg));
            p.pstrb <<= ch_uint<SW>((*wstrb_reg));
        }
    };

    // slave 侧非法条件（单拍协议：len != 0）
    static ch_bool slave_bad_rd(const SSig &s) {
        return ch_uint<canonical::kLenWidth>(s.rd_req_len.impl()) !=
               ch_uint<canonical::kLenWidth>(0_d);
    }
    static ch_bool slave_bad_wr(const SSig &s) {
        return ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl()) !=
               ch_uint<canonical::kLenWidth>(0_d);
    }
};

} // namespace ch::interconnect::proto

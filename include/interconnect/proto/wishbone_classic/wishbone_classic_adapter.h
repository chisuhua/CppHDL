#pragma once
// ────────────────────────────────────────────────────────────────
// proto/wishbone_classic/wishbone_classic_adapter.h —— WB classic ↔ MemMapped（L2）
//
// ADR-094 D2：单拍；ID tie 0；size tie log2(DW/8)；burst tie INCR；
// `ack/err/rty → Okay/SlaveErr/Retry`；`sel ↔ wstrb`；无 burst 重建（cti/bte 排除）。
// slave 侧单拍：`len != 0` 由 `MemMappedSlaveErrGate` 拦截为 SlaveErr。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/wishbone_classic/wishbone_classic_ports.h"
#include <memory>
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned DW, unsigned SW>
struct WishboneClassicAdapter {
    static constexpr unsigned IDW = 1;
    using MP = WishboneClassicMasterPorts<AW, DW, SW>;
    using SP = WishboneClassicSlavePorts<AW, DW, SW>;
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    static constexpr unsigned log2_sw() {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }
    static constexpr unsigned kLog2SW = log2_sw();
    static constexpr uint64_t all_ones() {
        return (SW >= 64) ? ~uint64_t(0) : ((uint64_t(1) << SW) - 1);
    }

    static constexpr unsigned ST_IDLE = 0;
    static constexpr unsigned ST_REQ = 1;
    static constexpr unsigned ST_WAIT_RD = 2;
    static constexpr unsigned ST_WAIT_WR = 3;
    static constexpr unsigned ST_RESP = 4;
    static constexpr unsigned ST_WAIT_W = 5;
    static constexpr unsigned ST_RET_RD = 6;
    static constexpr unsigned ST_RET_WR = 7;

    struct MasterSide {
        std::unique_ptr<ch_reg<ch_uint<3>>> st;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> adr_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> sel_reg;
        std::unique_ptr<ch_reg<ch_bool>> wa_done;
        std::unique_ptr<ch_reg<ch_bool>> wb_sent;
        std::unique_ptr<ch_reg<ch_uint<DW>>> rdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit MasterSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(ST_IDLE));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            adr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            sel_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            wa_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wb_sent = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            rdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        void drive_core_in(MSig &s) const {
            ch_bool is_req = ((*st) == ch_uint<3>(ST_REQ));
            ch_bool is_wr_v = (*is_wr);
            s.rd_req_valid = is_req & !is_wr_v;
            s.rd_req_addr = ch_uint<AW>((*adr_reg));
            s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
            s.rd_req_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.rd_req_len = ch_uint<canonical::kLenWidth>(0_d);
            s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.rd_req_id = ch_uint<IDW>(0_d);
            s.rd_beat_ready = ((*st) == ch_uint<3>(ST_WAIT_RD));
            s.wr_addr_valid = is_req & is_wr_v;
            s.wr_addr_addr = ch_uint<AW>((*adr_reg));
            s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);
            s.wr_addr_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.wr_addr_len = ch_uint<canonical::kLenWidth>(0_d);
            s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.wr_addr_id = ch_uint<IDW>(0_d);
            s.wr_beat_valid = is_req & is_wr_v & !(*wb_sent);
            s.wr_beat_data = ch_uint<DW>((*wdata_reg));
            s.wr_beat_wstrb = ch_uint<SW>((*sel_reg));
            s.wr_beat_last = ch_bool(true);
            s.wr_resp_ready = ((*st) == ch_uint<3>(ST_WAIT_WR));
        }

        void drive_out(MP &p, const MSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<3>(ST_IDLE));
            ch_bool is_req = ((*st) == ch_uint<3>(ST_REQ));
            ch_bool is_wr_v = (*is_wr);
            ch_bool is_wait_rd = ((*st) == ch_uint<3>(ST_WAIT_RD));
            ch_bool is_wait_wr = ((*st) == ch_uint<3>(ST_WAIT_WR));
            ch_bool is_resp = ((*st) == ch_uint<3>(ST_RESP));
            ch_bool busy_req = ch_bool(p.cyc.impl()) & ch_bool(p.stb.impl());

            ch_bool start = is_idle & busy_req;
            ch_bool rd_fire = is_req & !is_wr_v & ch_bool(core.rd_req_ready.impl());
            ch_bool wa_fire = is_req & is_wr_v & ch_bool(core.wr_addr_ready.impl());
            ch_bool wb_valid = is_req & is_wr_v & !(*wb_sent);
            ch_bool wb_fire = wb_valid & ch_bool(core.wr_beat_ready.impl());
            ch_bool wa_ok = (*wa_done) | wa_fire;
            ch_bool wb_ok = (*wb_sent) | wb_fire;
            ch_bool wr_done = is_req & is_wr_v & wa_ok & wb_ok;
            ch_bool rd_rsp = is_wait_rd & ch_bool(core.rd_beat_valid.impl());
            ch_bool wr_rsp = is_wait_wr & ch_bool(core.wr_resp_valid.impl());

            (*adr_reg)->next = select(rs, ch_uint<AW>(0_d),
                                      select(start, ch_uint<AW>(p.adr.impl()), (*adr_reg)));
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(start, ch_bool(p.we.impl()), (*is_wr)));
            (*wdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(start, ch_uint<DW>(p.wdata.impl()), (*wdata_reg)));
            (*sel_reg)->next = select(rs, ch_uint<SW>(0_d),
                                      select(start, ch_uint<SW>(p.sel.impl()), (*sel_reg)));
            (*wa_done)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wa_done) | wa_fire));
            (*wb_sent)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wb_sent) | wb_fire));
            (*rdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(rd_rsp, ch_uint<DW>(core.rd_beat_data.impl()), (*rdata_reg)));
            (*resp_reg)->next = select(
                rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(rd_rsp, ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()),
                       select(wr_rsp, ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()),
                              (*resp_reg))));

            ch_uint<3> nxt = (*st);
            nxt = select(start, ch_uint<3>(ST_REQ), nxt);
            nxt = select(rd_fire, ch_uint<3>(ST_WAIT_RD), nxt);
            nxt = select(wr_done, ch_uint<3>(ST_WAIT_WR), nxt);
            nxt = select(rd_rsp, ch_uint<3>(ST_RESP), nxt);
            nxt = select(wr_rsp, ch_uint<3>(ST_RESP), nxt);
            nxt = select(is_resp, ch_uint<3>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<3>(ST_IDLE), nxt);

            ch_uint<canonical::kRespWidth> r = ch_uint<canonical::kRespWidth>((*resp_reg));
            ch_bool r_okay = r == ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
            ch_bool r_retry = r == ch_uint<canonical::kRespWidth>(canonical::kRespRetry);
            p.rdata <<= ch_uint<DW>((*rdata_reg));
            p.ack <<= is_resp & r_okay;
            p.err <<= is_resp & !r_okay & !r_retry;
            p.rty <<= is_resp & r_retry;
        }
    };

    struct SlaveSide {
        std::unique_ptr<ch_reg<ch_uint<3>>> st;
        std::unique_ptr<ch_reg<ch_bool>> rd_seen;
        std::unique_ptr<ch_reg<ch_bool>> wr_seen;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> adr_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> id_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> sel_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> rdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit SlaveSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(ST_IDLE));
            rd_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wr_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            adr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            id_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            sel_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            rdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        void drive_core_in(SSig &s) const {
            ch_bool is_idle = ((*st) == ch_uint<3>(ST_IDLE));
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);
            s.rd_req_ready = rd_acc;
            s.wr_addr_ready = wr_acc;
            s.wr_beat_ready = ((*st) == ch_uint<3>(ST_WAIT_W));
            s.rd_beat_valid = ((*st) == ch_uint<3>(ST_RET_RD));
            s.rd_beat_data = ch_uint<DW>((*rdata_reg));
            s.rd_beat_resp = ch_uint<canonical::kRespWidth>((*resp_reg));
            s.rd_beat_corrupt = ch_bool(false);
            s.rd_beat_id = ch_uint<IDW>((*id_reg));
            s.rd_beat_last = ch_bool(true);
            s.wr_resp_valid = ((*st) == ch_uint<3>(ST_RET_WR));
            s.wr_resp_resp = ch_uint<canonical::kRespWidth>((*resp_reg));
            s.wr_resp_corrupt = ch_bool(false);
            s.wr_resp_id = ch_uint<IDW>((*id_reg));
        }

        void drive_out(SP &p, const SSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<3>(ST_IDLE));
            ch_bool is_wait_w = ((*st) == ch_uint<3>(ST_WAIT_W));
            ch_bool is_req = ((*st) == ch_uint<3>(ST_REQ));
            ch_bool is_ret_rd = ((*st) == ch_uint<3>(ST_RET_RD));
            ch_bool is_ret_wr = ((*st) == ch_uint<3>(ST_RET_WR));
            ch_bool is_wr_v = (*is_wr);

            ch_bool rd_v = ch_bool(core.rd_req_valid.impl());
            ch_bool wr_v = ch_bool(core.wr_addr_valid.impl());
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);

            (*rd_seen)->next = select(rs, ch_bool(false), rd_v & !rd_acc);
            (*wr_seen)->next = select(rs, ch_bool(false), wr_v & !wr_acc);
            (*adr_reg)->next = select(
                rs, ch_uint<AW>(0_d),
                select(rd_acc, ch_uint<AW>(core.rd_req_addr.impl()),
                       select(wr_acc, ch_uint<AW>(core.wr_addr_addr.impl()), (*adr_reg))));
            (*id_reg)->next = select(
                rs, ch_uint<IDW>(0_d),
                select(rd_acc, ch_uint<IDW>(core.rd_req_id.impl()),
                       select(wr_acc, ch_uint<IDW>(core.wr_addr_id.impl()), (*id_reg))));
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(wr_acc, ch_bool(true),
                                           select(rd_acc, ch_bool(false), (*is_wr))));

            ch_bool wbeat_fire = is_wait_w & ch_bool(core.wr_beat_valid.impl());
            (*wdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(wbeat_fire, ch_uint<DW>(core.wr_beat_data.impl()),
                                               (*wdata_reg)));
            (*sel_reg)->next = select(rs, ch_uint<SW>(0_d),
                                      select(wbeat_fire, ch_uint<SW>(core.wr_beat_wstrb.impl()),
                                             (*sel_reg)));

            ch_bool ack_in = ch_bool(p.ack.impl());
            ch_bool err_in = ch_bool(p.err.impl());
            ch_bool rty_in = ch_bool(p.rty.impl());
            ch_bool wb_done = is_req & (ack_in | err_in | rty_in);
            (*rdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(ack_in & is_req,
                                               ch_uint<DW>(p.rdata.impl()), (*rdata_reg)));
            (*resp_reg)->next = select(
                rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(is_req & rty_in, ch_uint<canonical::kRespWidth>(canonical::kRespRetry),
                       select(is_req & err_in, ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                              select(is_req & ack_in, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                                     (*resp_reg)))));

            ch_bool rd_ret = is_ret_rd & ch_bool(core.rd_beat_ready.impl());
            ch_bool wr_ret = is_ret_wr & ch_bool(core.wr_resp_ready.impl());

            ch_uint<3> nxt = (*st);
            nxt = select(rd_acc, ch_uint<3>(ST_REQ), nxt);
            nxt = select(wr_acc, ch_uint<3>(ST_WAIT_W), nxt);
            nxt = select(wbeat_fire, ch_uint<3>(ST_REQ), nxt);
            nxt = select(wb_done & is_wr_v, ch_uint<3>(ST_RET_WR), nxt);
            nxt = select(wb_done & !is_wr_v, ch_uint<3>(ST_RET_RD), nxt);
            nxt = select(rd_ret, ch_uint<3>(ST_IDLE), nxt);
            nxt = select(wr_ret, ch_uint<3>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<3>(ST_IDLE), nxt);

            ch_bool drive_req = is_req | is_wait_w;
            p.cyc <<= is_req;
            p.stb <<= is_req;
            p.we <<= is_wr_v;
            p.adr <<= ch_uint<AW>((*adr_reg));
            p.wdata <<= ch_uint<DW>((*wdata_reg));
            p.sel <<= select(is_wr_v, ch_uint<SW>((*sel_reg)),
                             ch_uint<SW>(all_ones()));
            (void)drive_req;
        }
    };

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

#pragma once
// ────────────────────────────────────────────────────────────────
// proto/avalon_mm/avalon_mm_adapter.h —— Avalon-MM ↔ MemMapped（L2）
//
// ADR-094 D2：基础单拍；`waitrequest` 反压；无 ID（tie 0）；size tie log2(DW/8)；
// `byteenable ↔ wstrb`；`response` 映射（0=Okay / 3=DecErr / 其余=SlaveErr，
// 反向 canonical：Okay→0 / DecErr→3 / 其余→2）。
// slave 侧单拍：`len != 0` 由 `MemMappedSlaveErrGate` 拦截为 SlaveErr。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/avalon_mm/avalon_mm_ports.h"
#include <memory>
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned DW, unsigned SW>
struct AvalonMmAdapter {
    static constexpr unsigned IDW = 1;
    using MP = AvalonMmMasterPorts<AW, DW, SW>;
    using SP = AvalonMmSlavePorts<AW, DW, SW>;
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
    static constexpr unsigned ST_RESP_RD = 4;
    static constexpr unsigned ST_RESP_WR = 5;
    static constexpr unsigned ST_WAIT_W = 6;
    static constexpr unsigned ST_WAIT_RDV = 7;
    static constexpr unsigned ST_RET_RD = 8;
    static constexpr unsigned ST_RET_WR = 9;

    // canonical 3-bit resp → Avalon 2-bit
    static ch_uint<2> to_avalon_resp(ch_uint<canonical::kRespWidth> r) {
        ch_bool dec = ch_uint<canonical::kRespWidth>(r.impl()) ==
                      ch_uint<canonical::kRespWidth>(canonical::kRespDecErr);
        ch_bool okay = ch_uint<canonical::kRespWidth>(r.impl()) ==
                       ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
        return select(okay, ch_uint<2>(0_d),
                      select(dec, ch_uint<2>(3_d), ch_uint<2>(2_d)));
    }
    // Avalon 2-bit response → canonical 3-bit
    static ch_uint<canonical::kRespWidth> from_avalon_resp(ch_uint<2> r) {
        ch_bool okay = ch_uint<2>(r.impl()) == ch_uint<2>(0_d);
        ch_bool dec = ch_uint<2>(r.impl()) == ch_uint<2>(3_d);
        return select(okay, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                      select(dec, ch_uint<canonical::kRespWidth>(canonical::kRespDecErr),
                             ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr)));
    }

    struct MasterSide {
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> be_reg;
        std::unique_ptr<ch_reg<ch_bool>> wa_done;
        std::unique_ptr<ch_reg<ch_bool>> wb_sent;
        std::unique_ptr<ch_reg<ch_uint<DW>>> rdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit MasterSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(ST_IDLE));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            be_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            wa_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wb_sent = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            rdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        void drive_core_in(MSig &s) const {
            ch_bool is_req = ((*st) == ch_uint<4>(ST_REQ));
            ch_bool is_wr_v = (*is_wr);
            s.rd_req_valid = is_req & !is_wr_v;
            s.rd_req_addr = ch_uint<AW>((*addr_reg));
            s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
            s.rd_req_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.rd_req_len = ch_uint<canonical::kLenWidth>(0_d);
            s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.rd_req_id = ch_uint<IDW>(0_d);
            s.rd_beat_ready = ((*st) == ch_uint<4>(ST_WAIT_RD));
            s.wr_addr_valid = is_req & is_wr_v;
            s.wr_addr_addr = ch_uint<AW>((*addr_reg));
            s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);
            s.wr_addr_size = ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
            s.wr_addr_len = ch_uint<canonical::kLenWidth>(0_d);
            s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.wr_addr_id = ch_uint<IDW>(0_d);
            s.wr_beat_valid = is_req & is_wr_v & !(*wb_sent);
            s.wr_beat_data = ch_uint<DW>((*wdata_reg));
            s.wr_beat_wstrb = ch_uint<SW>((*be_reg));
            s.wr_beat_last = ch_bool(true);
            s.wr_resp_ready = ((*st) == ch_uint<4>(ST_WAIT_WR));
        }

        void drive_out(MP &p, const MSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool is_req = ((*st) == ch_uint<4>(ST_REQ));
            ch_bool is_wr_v = (*is_wr);
            ch_bool is_wait_rd = ((*st) == ch_uint<4>(ST_WAIT_RD));
            ch_bool is_wait_wr = ((*st) == ch_uint<4>(ST_WAIT_WR));
            ch_bool is_resp_rd = ((*st) == ch_uint<4>(ST_RESP_RD));
            ch_bool is_resp_wr = ((*st) == ch_uint<4>(ST_RESP_WR));

            ch_bool req_read = ch_bool(p.read.impl());
            ch_bool req_write = ch_bool(p.write.impl());
            ch_bool start_read = is_idle & req_read;
            ch_bool start_write = is_idle & req_write & !req_read;
            ch_bool start = start_read | start_write;

            ch_bool rd_fire = is_req & !is_wr_v & ch_bool(core.rd_req_ready.impl());
            ch_bool wa_fire = is_req & is_wr_v & ch_bool(core.wr_addr_ready.impl());
            ch_bool wb_valid = is_req & is_wr_v & !(*wb_sent);
            ch_bool wb_fire = wb_valid & ch_bool(core.wr_beat_ready.impl());
            ch_bool wa_ok = (*wa_done) | wa_fire;
            ch_bool wb_ok = (*wb_sent) | wb_fire;
            ch_bool wr_done = is_req & is_wr_v & wa_ok & wb_ok;
            ch_bool rd_rsp = is_wait_rd & ch_bool(core.rd_beat_valid.impl());
            ch_bool wr_rsp = is_wait_wr & ch_bool(core.wr_resp_valid.impl());

            (*addr_reg)->next = select(rs, ch_uint<AW>(0_d),
                                       select(start, ch_uint<AW>(p.address.impl()), (*addr_reg)));
            (*wdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(start, ch_uint<DW>(p.writedata.impl()), (*wdata_reg)));
            (*be_reg)->next = select(rs, ch_uint<SW>(0_d),
                                     select(start, ch_uint<SW>(p.byteenable.impl()), (*be_reg)));
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(start_read, ch_bool(false),
                                           select(start_write, ch_bool(true), (*is_wr))));
            (*wa_done)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wa_done) | wa_fire));
            (*wb_sent)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wb_sent) | wb_fire));
            (*rdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(rd_rsp, ch_uint<DW>(core.rd_beat_data.impl()),
                                               (*rdata_reg)));
            (*resp_reg)->next = select(
                rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(rd_rsp, ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()),
                       select(wr_rsp, ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()),
                              (*resp_reg))));

            ch_uint<4> nxt = (*st);
            nxt = select(start_read | start_write, ch_uint<4>(ST_REQ), nxt);
            nxt = select(rd_fire, ch_uint<4>(ST_WAIT_RD), nxt);
            nxt = select(wr_done, ch_uint<4>(ST_WAIT_WR), nxt);
            nxt = select(rd_rsp, ch_uint<4>(ST_RESP_RD), nxt);
            nxt = select(wr_rsp, ch_uint<4>(ST_RESP_WR), nxt);
            nxt = select(is_resp_rd | is_resp_wr, ch_uint<4>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(ST_IDLE), nxt);

            ch_uint<2> out_resp = to_avalon_resp(ch_uint<canonical::kRespWidth>((*resp_reg)));
            p.waitrequest <<= !start_read & !is_resp_wr;
            p.readdatavalid <<= is_resp_rd;
            p.readdata <<= select(is_resp_rd, ch_uint<DW>((*rdata_reg)), ch_uint<DW>(0_d));
            p.response <<= select(is_resp_rd | is_resp_wr, out_resp, ch_uint<2>(0_d));
        }
    };

    struct SlaveSide {
        std::unique_ptr<ch_reg<ch_uint<4>>> st;
        std::unique_ptr<ch_reg<ch_bool>> rd_seen;
        std::unique_ptr<ch_reg<ch_bool>> wr_seen;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> addr_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> id_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<SW>>> be_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> rdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit SlaveSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<4>>>(ch_uint<4>(ST_IDLE));
            rd_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wr_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            addr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            id_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            be_reg = std::make_unique<ch_reg<ch_uint<SW>>>(ch_uint<SW>(0_d));
            rdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        void drive_core_in(SSig &s) const {
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);
            s.rd_req_ready = rd_acc;
            s.wr_addr_ready = wr_acc;
            s.wr_beat_ready = ((*st) == ch_uint<4>(ST_WAIT_W));
            s.rd_beat_valid = ((*st) == ch_uint<4>(ST_RET_RD));
            s.rd_beat_data = ch_uint<DW>((*rdata_reg));
            s.rd_beat_resp = ch_uint<canonical::kRespWidth>((*resp_reg));
            s.rd_beat_corrupt = ch_bool(false);
            s.rd_beat_id = ch_uint<IDW>((*id_reg));
            s.rd_beat_last = ch_bool(true);
            s.wr_resp_valid = ((*st) == ch_uint<4>(ST_RET_WR));
            s.wr_resp_resp = ch_uint<canonical::kRespWidth>((*resp_reg));
            s.wr_resp_corrupt = ch_bool(false);
            s.wr_resp_id = ch_uint<IDW>((*id_reg));
        }

        void drive_out(SP &p, const SSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<4>(ST_IDLE));
            ch_bool is_wait_w = ((*st) == ch_uint<4>(ST_WAIT_W));
            ch_bool is_req = ((*st) == ch_uint<4>(ST_REQ));
            ch_bool is_wait_rdv = ((*st) == ch_uint<4>(ST_WAIT_RDV));
            ch_bool is_ret_rd = ((*st) == ch_uint<4>(ST_RET_RD));
            ch_bool is_ret_wr = ((*st) == ch_uint<4>(ST_RET_WR));
            ch_bool is_wr_v = (*is_wr);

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
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(wr_acc, ch_bool(true),
                                           select(rd_acc, ch_bool(false), (*is_wr))));

            ch_bool wbeat_fire = is_wait_w & ch_bool(core.wr_beat_valid.impl());
            (*wdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(wbeat_fire, ch_uint<DW>(core.wr_beat_data.impl()),
                                               (*wdata_reg)));
            (*be_reg)->next = select(rs, ch_uint<SW>(0_d),
                                     select(wbeat_fire, ch_uint<SW>(core.wr_beat_wstrb.impl()),
                                            (*be_reg)));

            ch_bool waitreq = ch_bool(p.waitrequest.impl());
            ch_bool rdv_in = ch_bool(p.readdatavalid.impl());
            ch_bool accept = is_req & !waitreq;
            ch_bool rd_done = is_wait_rdv & rdv_in;

            ch_uint<2> rsp_in = ch_uint<2>(p.response.impl());
            ch_uint<canonical::kRespWidth> rsp_canon = from_avalon_resp(rsp_in);
            (*rdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                        select(rd_done, ch_uint<DW>(p.readdata.impl()),
                                               (*rdata_reg)));
            (*resp_reg)->next = select(rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                                       select(rd_done, rsp_canon,
                                              select(accept & is_wr_v, rsp_canon, (*resp_reg))));

            ch_bool rd_ret = is_ret_rd & ch_bool(core.rd_beat_ready.impl());
            ch_bool wr_ret = is_ret_wr & ch_bool(core.wr_resp_ready.impl());

            ch_uint<4> nxt = (*st);
            nxt = select(rd_acc, ch_uint<4>(ST_REQ), nxt);
            nxt = select(wr_acc, ch_uint<4>(ST_WAIT_W), nxt);
            nxt = select(wbeat_fire, ch_uint<4>(ST_REQ), nxt);
            nxt = select(accept & is_wr_v, ch_uint<4>(ST_RET_WR), nxt);
            nxt = select(accept & !is_wr_v, ch_uint<4>(ST_WAIT_RDV), nxt);
            nxt = select(rd_done, ch_uint<4>(ST_RET_RD), nxt);
            nxt = select(rd_ret, ch_uint<4>(ST_IDLE), nxt);
            nxt = select(wr_ret, ch_uint<4>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<4>(ST_IDLE), nxt);

            p.address <<= ch_uint<AW>((*addr_reg));
            p.read <<= is_req & !is_wr_v;
            p.write <<= is_req & is_wr_v;
            p.writedata <<= ch_uint<DW>((*wdata_reg));
            p.byteenable <<= ch_uint<SW>((*be_reg));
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

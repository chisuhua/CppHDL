#pragma once
// ────────────────────────────────────────────────────────────────
// proto/ahb_lite/ahb_lite_adapter.h —— AHB-Lite ↔ MemMapped（L2）
//
// ADR-094 D2（§6.3 G3 / §6.4 G4）：
//   · 两相时序：地址相锁存地址/控制，数据相采样/驱动读数据与响应；`HREADY` 反压；
//   · 读写共享总线 ⇒ slave 侧汇合串行化 + 响应保持；
//   · Ports 含 `HSIZE/HTRANS/HBURST/HPROT`：首期仅 `HTRANS=NONSEQ` / `HBURST=SINGLE`
//     单拍、`HSIZE=log2(DW/8)`，其余显式 ERROR（SlaveErr）；`HSIZE ↔ size` 转接；
//     `HPROT` 丢弃；无 ID（tie 0）；`OKAY/ERROR`；
//   · slave 侧单拍 `len != 0` 或 `size != log2(DW/8)` 由 `MemMappedSlaveErrGate` 拦截。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/ahb_lite/ahb_lite_ports.h"
#include <memory>
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned DW, unsigned SW>
struct AhbLiteAdapter {
    static constexpr unsigned IDW = 1;
    using MP = AhbLiteMasterPorts<AW, DW, SW>;
    using SP = AhbLiteSlavePorts<AW, DW, SW>;
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    static constexpr unsigned log2_sw() {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }
    static constexpr unsigned kLog2SW = log2_sw();

    static constexpr unsigned ST_IDLE = 0;
    static constexpr unsigned ST_RD_REQ = 1;
    static constexpr unsigned ST_RD_WAIT = 2;
    static constexpr unsigned ST_WR_REQ = 3;
    static constexpr unsigned ST_WR_WAIT = 4;
    static constexpr unsigned ST_RESP = 5;
    static constexpr unsigned ST_ERR = 6;

    static constexpr unsigned ST_WAIT_W = 1;
    static constexpr unsigned ST_ADDR = 2;
    static constexpr unsigned ST_DATA = 3;
    static constexpr unsigned ST_RET_RD = 4;
    static constexpr unsigned ST_RET_WR = 5;

    // ── master 侧（外部 AHB master → canonical → Core）──
    struct MasterSide {
        std::unique_ptr<ch_reg<ch_uint<3>>> st;
        std::unique_ptr<ch_reg<ch_uint<AW>>> haddr_reg;
        std::unique_ptr<ch_reg<ch_uint<3>>> hsize_reg;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_bool>> wa_done;
        std::unique_ptr<ch_reg<ch_bool>> wb_sent;
        std::unique_ptr<ch_reg<ch_uint<DW>>> hrdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit MasterSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(ST_IDLE));
            haddr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            hsize_reg = std::make_unique<ch_reg<ch_uint<3>>>(
                ch_uint<3>(static_cast<uint64_t>(kLog2SW)));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wa_done = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wb_sent = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            hrdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            resp_reg = std::make_unique<ch_reg<ch_uint<canonical::kRespWidth>>>(
                ch_uint<canonical::kRespWidth>(canonical::kRespOkay));
        }

        void drive_core_in(MSig &s) const {
            ch_bool is_rd_req = ((*st) == ch_uint<3>(ST_RD_REQ));
            ch_bool is_wr_req = ((*st) == ch_uint<3>(ST_WR_REQ));
            s.rd_req_valid = is_rd_req;
            s.rd_req_addr = ch_uint<AW>((*haddr_reg));
            s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
            s.rd_req_size = ch_uint<canonical::kSizeWidth>((*hsize_reg));
            s.rd_req_len = ch_uint<canonical::kLenWidth>(0_d);
            s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.rd_req_id = ch_uint<IDW>(0_d);
            s.rd_beat_ready = ((*st) == ch_uint<3>(ST_RD_WAIT));
            s.wr_addr_valid = is_wr_req;
            s.wr_addr_addr = ch_uint<AW>((*haddr_reg));
            s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);
            s.wr_addr_size = ch_uint<canonical::kSizeWidth>((*hsize_reg));
            s.wr_addr_len = ch_uint<canonical::kLenWidth>(0_d);
            s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
            s.wr_addr_id = ch_uint<IDW>(0_d);
            s.wr_beat_valid = is_wr_req & !(*wb_sent);
            s.wr_beat_data = ch_uint<DW>(0_d);  // filled by caller (hwdata)
            s.wr_beat_wstrb = ch_uint<SW>(static_cast<uint64_t>((uint64_t(1) << SW) - 1));
            s.wr_beat_last = ch_bool(true);
            s.wr_resp_ready = ((*st) == ch_uint<3>(ST_WR_WAIT));
        }

        // build 前调用：把数据相 HWDATA 接入 wr_beat_data（外部 master 在 wait 期间保持）
        void drive_core_in_with_data(MSig &s, const MP &p) const {
            drive_core_in(s);
            s.wr_beat_data = ch_uint<DW>(p.hwdata.impl());
        }

        void drive_out(MP &p, const MSig &core) {
            ch_bool rs = !rst_n_;
            ch_bool is_idle = ((*st) == ch_uint<3>(ST_IDLE));
            ch_bool is_rd_req = ((*st) == ch_uint<3>(ST_RD_REQ));
            ch_bool is_rd_wait = ((*st) == ch_uint<3>(ST_RD_WAIT));
            ch_bool is_wr_req = ((*st) == ch_uint<3>(ST_WR_REQ));
            ch_bool is_wr_wait = ((*st) == ch_uint<3>(ST_WR_WAIT));
            ch_bool is_resp = ((*st) == ch_uint<3>(ST_RESP));
            ch_bool is_err = ((*st) == ch_uint<3>(ST_ERR));

            ch_uint<2> htrans = ch_uint<2>(p.htrans.impl());
            ch_bool addr_valid = (htrans == ch_uint<2>(2_d)) | (htrans == ch_uint<2>(3_d));
            ch_bool legal = (htrans == ch_uint<2>(2_d)) &
                            (ch_uint<3>(p.hburst.impl()) == ch_uint<3>(0_d)) &
                            (ch_uint<3>(p.hsize.impl()) ==
                             ch_uint<3>(static_cast<uint64_t>(kLog2SW)));
            ch_bool start = is_idle & addr_valid;
            ch_bool start_ok = start & legal;
            ch_bool start_bad = start & !legal;

            (*haddr_reg)->next = select(rs, ch_uint<AW>(0_d),
                                        select(start, ch_uint<AW>(p.haddr.impl()), (*haddr_reg)));
            (*hsize_reg)->next = select(rs, ch_uint<3>(static_cast<uint64_t>(kLog2SW)),
                                        select(start, ch_uint<3>(p.hsize.impl()), (*hsize_reg)));
            (*is_wr)->next = select(rs, ch_bool(false),
                                    select(start, ch_bool(p.hwrite.impl()), (*is_wr)));

            ch_bool rd_fire = is_rd_req & ch_bool(core.rd_req_ready.impl());
            ch_bool wa_fire = is_wr_req & ch_bool(core.wr_addr_ready.impl());
            ch_bool wb_valid = is_wr_req & !(*wb_sent);
            ch_bool wb_fire = wb_valid & ch_bool(core.wr_beat_ready.impl());
            ch_bool wa_ok = (*wa_done) | wa_fire;
            ch_bool wb_ok = (*wb_sent) | wb_fire;
            ch_bool wr_done = is_wr_req & wa_ok & wb_ok;
            ch_bool rd_rsp = is_rd_wait & ch_bool(core.rd_beat_valid.impl());
            ch_bool wr_rsp = is_wr_wait & ch_bool(core.wr_resp_valid.impl());

            (*wa_done)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wa_done) | wa_fire));
            (*wb_sent)->next = select(rs, ch_bool(false),
                                      select(start | wr_done, ch_bool(false), (*wb_sent) | wb_fire));
            (*hrdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                         select(rd_rsp, ch_uint<DW>(core.rd_beat_data.impl()),
                                                (*hrdata_reg)));
            (*resp_reg)->next = select(
                rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(start_bad, ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                       select(rd_rsp, ch_uint<canonical::kRespWidth>(core.rd_beat_resp.impl()),
                              select(wr_rsp, ch_uint<canonical::kRespWidth>(core.wr_resp_resp.impl()),
                                     (*resp_reg)))));

            ch_uint<3> nxt = (*st);
            nxt = select(start_ok & !ch_bool(p.hwrite.impl()), ch_uint<3>(ST_RD_REQ), nxt);
            nxt = select(start_ok & ch_bool(p.hwrite.impl()), ch_uint<3>(ST_WR_REQ), nxt);
            nxt = select(start_bad, ch_uint<3>(ST_ERR), nxt);
            nxt = select(rd_fire, ch_uint<3>(ST_RD_WAIT), nxt);
            nxt = select(wr_done, ch_uint<3>(ST_WR_WAIT), nxt);
            nxt = select(rd_rsp, ch_uint<3>(ST_RESP), nxt);
            nxt = select(wr_rsp, ch_uint<3>(ST_RESP), nxt);
            nxt = select(is_resp | is_err, ch_uint<3>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<3>(ST_IDLE), nxt);

            ch_uint<canonical::kRespWidth> r = ch_uint<canonical::kRespWidth>((*resp_reg));
            ch_bool r_okay = r == ch_uint<canonical::kRespWidth>(canonical::kRespOkay);
            ch_bool resp_drive = is_resp | is_err;
            p.hready <<= is_idle | resp_drive;
            p.hresp <<= resp_drive & !r_okay;
            p.hrdata <<= select(is_resp & !(*is_wr), ch_uint<DW>((*hrdata_reg)), ch_uint<DW>(0_d));
        }
    };

    // ── slave 侧（canonical slave ← Core；L2 → 外部 AHB slave）──
    struct SlaveSide {
        std::unique_ptr<ch_reg<ch_uint<3>>> st;
        std::unique_ptr<ch_reg<ch_bool>> rd_seen;
        std::unique_ptr<ch_reg<ch_bool>> wr_seen;
        std::unique_ptr<ch_reg<ch_bool>> is_wr;
        std::unique_ptr<ch_reg<ch_uint<AW>>> haddr_reg;
        std::unique_ptr<ch_reg<ch_uint<3>>> hsize_reg;
        std::unique_ptr<ch_reg<ch_uint<IDW>>> id_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> wdata_reg;
        std::unique_ptr<ch_reg<ch_uint<DW>>> hrdata_reg;
        std::unique_ptr<ch_reg<ch_uint<canonical::kRespWidth>>> resp_reg;
        ch_bool rst_n_;

        explicit SlaveSide(ch_bool rst_n) : rst_n_(rst_n) {
            st = std::make_unique<ch_reg<ch_uint<3>>>(ch_uint<3>(ST_IDLE));
            rd_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            wr_seen = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            is_wr = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            haddr_reg = std::make_unique<ch_reg<ch_uint<AW>>>(ch_uint<AW>(0_d));
            hsize_reg = std::make_unique<ch_reg<ch_uint<3>>>(
                ch_uint<3>(static_cast<uint64_t>(kLog2SW)));
            id_reg = std::make_unique<ch_reg<ch_uint<IDW>>>(ch_uint<IDW>(0_d));
            wdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
            hrdata_reg = std::make_unique<ch_reg<ch_uint<DW>>>(ch_uint<DW>(0_d));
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
            s.rd_beat_data = ch_uint<DW>((*hrdata_reg));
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
            ch_bool is_addr = ((*st) == ch_uint<3>(ST_ADDR));
            ch_bool is_data = ((*st) == ch_uint<3>(ST_DATA));
            ch_bool is_ret_rd = ((*st) == ch_uint<3>(ST_RET_RD));
            ch_bool is_ret_wr = ((*st) == ch_uint<3>(ST_RET_WR));
            ch_bool is_wr_v = (*is_wr);

            ch_bool rd_v = ch_bool(core.rd_req_valid.impl());
            ch_bool wr_v = ch_bool(core.wr_addr_valid.impl());
            ch_bool rd_acc = is_idle & (*rd_seen);
            ch_bool wr_acc = is_idle & (*wr_seen) & !(*rd_seen);

            (*rd_seen)->next = select(rs, ch_bool(false), rd_v & !rd_acc);
            (*wr_seen)->next = select(rs, ch_bool(false), wr_v & !wr_acc);
            (*haddr_reg)->next = select(
                rs, ch_uint<AW>(0_d),
                select(rd_acc, ch_uint<AW>(core.rd_req_addr.impl()),
                       select(wr_acc, ch_uint<AW>(core.wr_addr_addr.impl()), (*haddr_reg))));
            (*hsize_reg)->next = select(
                rs, ch_uint<3>(static_cast<uint64_t>(kLog2SW)),
                select(rd_acc, ch_uint<3>(core.rd_req_size.impl()),
                       select(wr_acc, ch_uint<3>(core.wr_addr_size.impl()), (*hsize_reg))));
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

            ch_bool hready_in = ch_bool(p.hready.impl());
            ch_bool hresp_in = ch_bool(p.hresp.impl());
            ch_bool addr_done = is_addr & hready_in;
            ch_bool data_done = is_data & hready_in;
            (*hrdata_reg)->next = select(rs, ch_uint<DW>(0_d),
                                         select(data_done, ch_uint<DW>(p.hrdata.impl()),
                                                (*hrdata_reg)));
            ch_bool data_ok = data_done & !hresp_in;
            ch_bool data_err = data_done & hresp_in;

            ch_bool rd_ret = is_ret_rd & ch_bool(core.rd_beat_ready.impl());
            ch_bool wr_ret = is_ret_wr & ch_bool(core.wr_resp_ready.impl());

            ch_uint<3> nxt = (*st);
            nxt = select(rd_acc, ch_uint<3>(ST_ADDR), nxt);
            nxt = select(wr_acc, ch_uint<3>(ST_WAIT_W), nxt);
            nxt = select(wbeat_fire, ch_uint<3>(ST_ADDR), nxt);
            nxt = select(addr_done, ch_uint<3>(ST_DATA), nxt);
            nxt = select(data_done & is_wr_v, ch_uint<3>(ST_RET_WR), nxt);
            nxt = select(data_done & !is_wr_v, ch_uint<3>(ST_RET_RD), nxt);
            nxt = select(rd_ret, ch_uint<3>(ST_IDLE), nxt);
            nxt = select(wr_ret, ch_uint<3>(ST_IDLE), nxt);
            (*st)->next = select(rs, ch_uint<3>(ST_IDLE), nxt);

            // 用 hresp_in 精确映射 resp（覆盖上面的默认值）
            (*resp_reg)->next = select(rs, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                select(data_err, ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                       select(data_ok,
                              ch_uint<canonical::kRespWidth>(canonical::kRespOkay), (*resp_reg))));

            p.haddr <<= ch_uint<AW>((*haddr_reg));
            p.htrans <<= select(is_addr, ch_uint<2>(2_d), ch_uint<2>(0_d));
            p.hwrite <<= is_wr_v;
            p.hsize <<= ch_uint<3>((*hsize_reg));
            p.hburst <<= ch_uint<3>(0_d);
            p.hprot <<= ch_uint<4>(0_d);
            p.hwdata <<= select(is_data & is_wr_v, ch_uint<DW>((*wdata_reg)), ch_uint<DW>(0_d));
        }
    };

    static ch_bool slave_bad_rd(const SSig &s) {
        return (ch_uint<canonical::kLenWidth>(s.rd_req_len.impl()) !=
                ch_uint<canonical::kLenWidth>(0_d)) |
               (ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl()) !=
                ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW)));
    }
    static ch_bool slave_bad_wr(const SSig &s) {
        return (ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl()) !=
                ch_uint<canonical::kLenWidth>(0_d)) |
               (ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl()) !=
                ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW)));
    }
};

} // namespace ch::interconnect::proto

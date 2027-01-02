#pragma once
// include/ch-dev/peripherals/ch_dma.h —— DMA 继任 IP `ChDma`（ADR-107）
//
// 单组件双面 IP：`up`（canonical 从端 · MMIO 寄存器窗口）+ `down`（canonical 主端
// 数据面 · 每字一笔单拍请求）+ 寄存器表 + 搬运控制/状态逻辑 + 根级 `rst_n` / `irq`。
// 寄存器与功能逻辑同属本组件（无通用寄存器块子实例 / 无裸线控制面）。
//
// 寄存器映射（<<WindowBase>> 起的字节偏移）：
//   0x00 CTRL      写触发事件位（读恒 0）：bit0=start（IDLE）/ bit1=stop（busy），按态互斥
//   0x04 STATUS    RO：{27'b0, irq, error, done, busy}（irq = done|error）
//   0x08 SRC_ADDR  RW 32
//   0x0C DST_ADDR  RW 32
//   0x10 LENGTH    RW 32（0 ⇒ start 忽略；字数 = {L[31:2]} + (|L[1:0])）
//
// 数据面（ADR-107 D4）：每个字一笔 canonical 单拍请求（Get/PutFull · size=2 · len=0 ·
// INCR · wstrb=0xF · last=1 · id=0）；`MAX_BURST_LEN` = 内部 store-and-forward 分组深度
// （组内先读齐再写、组间串行）。
//
// 设计权威：docs/adr/ADR-107-dma-successor-ip.md（Accepted 2027-01-01）
// 语义/delta 表：openspec/changes/ch-dev-dma-2027-01/design.md（事前冻结）

#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/mem.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include "ch-dev/ch_dev_common.h"
#include "ch-dev/ch_dev_slave_core.h"

#include <string>

namespace ch::ch_dev {

using ch::core::bit_select;
using ch::core::ch_in;
using ch::core::ch_mem;
using ch::core::ch_out;

namespace canonical = ch::interconnect::canonical;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          unsigned MAX_BURST_LEN, uint64_t WindowBase, uint64_t WindowSize>
class ChDma : public ch::Component {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    using BufT = ch_mem<ch_uint<DW>, MAX_BURST_LEN>;
    static constexpr unsigned kBufW = BufT::addr_width;
    static constexpr unsigned kSizeCode = detail::ilog2(DW / 8);
    static constexpr ch::interconnect::WindowDesc window{WindowBase, WindowSize};

    static_assert(AW == 32, "ch_dev_width_violation: AW MUST be 32");
    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(IDW >= 1, "ch_dev_width_violation: IDW MUST be >= 1");
    static_assert(MAX_BURST_LEN >= 1 && MAX_BURST_LEN <= 16,
                  "ch_dev_width_violation: MAX_BURST_LEN MUST be within 1..16");
    static_assert(ch::interconnect::window_is_valid(window) &&
                      ch::interconnect::window_fits(window, AW),
                  "ch_dev_window_violation: window MUST be valid and fit AW");
    static_assert(0x10 + 4 <= WindowSize,
                  "ch_dev_regspec_violation: register table MUST fit WindowSize");

    // `down` 数据面 7 态（design §6）
    static constexpr unsigned kIdle = 0;
    static constexpr unsigned kRdReq = 1;
    static constexpr unsigned kRdData = 2;
    static constexpr unsigned kRdDrain = 3;
    static constexpr unsigned kWrAddr = 4;
    static constexpr unsigned kWrData = 5;
    static constexpr unsigned kWrResp = 6;

public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
         canonical::MemMappedSlavePorts<AW, IDW, DW, SW> down{"down_"};
         ch_out<ch_bool> irq{"irq"};)

    ChDma(ch::Component *parent = nullptr, const std::string &name = "ch_dma")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // ── 寄存器 / 状态 ─────────────────────────────────────────────────
        ch_reg<ch_uint<DW>> src_r{ch_uint<DW>(0_d), "src_addr"};
        ch_reg<ch_uint<DW>> dst_r{ch_uint<DW>(0_d), "dst_addr"};
        ch_reg<ch_uint<DW>> len_r{ch_uint<DW>(0_d), "length"};

        ch_reg<ch_uint<3>> dstate_{ch_uint<3>(0_d), "dstate"};
        ch_reg<ch_bool> stop_pending_{ch_bool(false), "stop_pending"};
        ch_reg<ch_uint<DW>> raddr_r{ch_uint<DW>(0_d), "raddr"};
        ch_reg<ch_uint<DW>> waddr_r{ch_uint<DW>(0_d), "waddr"};
        ch_reg<ch_uint<DW>> words_rem_{ch_uint<DW>(0_d), "words_rem"};
        ch_reg<ch_uint<5>> ri_{ch_uint<5>(0_d), "ri"};
        ch_reg<ch_uint<5>> wi_{ch_uint<5>(0_d), "wi"};
        ch_reg<ch_bool> done_r{ch_bool(false), "done"};
        ch_reg<ch_bool> error_r{ch_bool(false), "error"};

        BufT buf{"dma_buf"};

        // ── 状态解码 / 粘滞位 ─────────────────────────────────────────────
        const ch_bool is_idle = (dstate_ == ch_uint<3>(0_d));
        const ch_bool is_rd_req = (dstate_ == ch_uint<3>(kRdReq));
        const ch_bool is_rd_data = (dstate_ == ch_uint<3>(kRdData));
        const ch_bool is_rd_drain = (dstate_ == ch_uint<3>(kRdDrain));
        const ch_bool is_wr_addr = (dstate_ == ch_uint<3>(kWrAddr));
        const ch_bool is_wr_data = (dstate_ == ch_uint<3>(kWrData));
        const ch_bool is_wr_resp = (dstate_ == ch_uint<3>(kWrResp));

        const ch_bool busy_b = !is_idle;
        const ch_bool done_b = ch_bool(done_r.impl());
        const ch_bool error_b = ch_bool(error_r.impl());
        const ch_bool stop_pending_b = ch_bool(stop_pending_.impl());
        const ch_bool irq_b = done_b | error_b;

        // ── up 面：寄存器译码 + 共享骨架 ──────────────────────────────────
        CoreT core{"core"};
        const ch_uint<AW> cur_rd_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<AW> rd_off = cur_rd_addr - ch_uint<AW>(WindowBase);
        const ch_uint<AW> wr_off = cur_wr_addr - ch_uint<AW>(WindowBase);
        auto rd_sel = [&](uint64_t off) { return rd_off == ch_uint<AW>(off); };
        auto wr_sel = [&](uint64_t off) { return wr_off == ch_uint<AW>(off); };

        const ch_uint<DW> status_val = ch_uint<DW>(
            select(busy_b, ch_uint<DW>(1_d), ch_uint<DW>(0_d)) |
            select(done_b, ch_uint<DW>(2_d), ch_uint<DW>(0_d)) |
            select(error_b, ch_uint<DW>(4_d), ch_uint<DW>(0_d)) |
            select(irq_b, ch_uint<DW>(8_d), ch_uint<DW>(0_d)));

        ch_uint<DW> rd_data = ch_uint<DW>(0_d);
        rd_data = select(rd_sel(0x00), ch_uint<DW>(0_d), rd_data);  // CTRL 读恒 0
        rd_data = select(rd_sel(0x04), status_val, rd_data);
        rd_data = select(rd_sel(0x08), ch_uint<DW>(src_r.impl()), rd_data);
        rd_data = select(rd_sel(0x0C), ch_uint<DW>(dst_r.impl()), rd_data);
        rd_data = select(rd_sel(0x10), ch_uint<DW>(len_r.impl()), rd_data);
        const ch_bool rd_hit =
            rd_sel(0x00) | rd_sel(0x04) | rd_sel(0x08) | rd_sel(0x0C) | rd_sel(0x10);
        const ch_bool wr_hit =
            wr_sel(0x00) | wr_sel(0x04) | wr_sel(0x08) | wr_sel(0x0C) | wr_sel(0x10);

        const typename CoreT::In in =
            make_core_in<AW, IDW, DW, SW, WindowBase, WindowSize>(
                io().up, rst_n, rd_hit, wr_hit, rd_data);
        const typename CoreT::Out out = core.step(in);
        drive_up_from_core<AW, IDW, DW, SW, WindowBase, WindowSize>(io().up, out);

        const ch_bool wc = out.wr_commit;
        const ch_uint<AW> wo = out.wr_offset_latched;

        // ── 配置寄存器写（RW 字节道合并）──────────────────────────────────
        {
            const ch_uint<DW> cur = ch_uint<DW>(src_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            src_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(wc & (wo == ch_uint<AW>(0x08)), nv, cur));
        }
        {
            const ch_uint<DW> cur = ch_uint<DW>(dst_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            dst_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(wc & (wo == ch_uint<AW>(0x0C)), nv, cur));
        }
        {
            const ch_uint<DW> cur = ch_uint<DW>(len_r.impl());
            const ch_uint<DW> nv =
                merge_bytes<DW>(cur, out.wr_data_raw, out.wr_byte_mask);
            len_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(wc & (wo == ch_uint<AW>(0x10)), nv, cur));
        }

        // ── CTRL 写触发（wstrb[0] · 按态互斥）─────────────────────────────
        const ch_bool strb0 = bit_select(out.wr_wstrb, 0) != ch_uint<1>(0_d);
        const ch_bool wr_ctrl = wc & (wo == ch_uint<AW>(0x00));
        const ch_bool wr_bit0 = bit_select(out.wr_data_raw, 0) != ch_uint<1>(0_d);
        const ch_bool wr_bit1 = bit_select(out.wr_data_raw, 1) != ch_uint<1>(0_d);
        const ch_bool start_fire =
            wr_ctrl & strb0 & is_idle & wr_bit0 &
            (ch_uint<DW>(len_r.impl()) != ch_uint<DW>(0_d));
        const ch_bool stop_fire = wr_ctrl & strb0 & !is_idle & wr_bit1;
        const ch_bool stop_any = stop_pending_b | stop_fire;

        // ── down 输入面 ───────────────────────────────────────────────────
        const ch_bool dn_rd_req_ready = ch_bool(io().down.rd_req_ready.impl());
        const ch_bool dn_rd_beat_valid = ch_bool(io().down.rd_beat_valid.impl());
        const ch_uint<DW> dn_rd_beat_data =
            ch_uint<DW>(io().down.rd_beat_data.impl());
        const ch_uint<canonical::kRespWidth> dn_rd_beat_resp =
            ch_uint<canonical::kRespWidth>(io().down.rd_beat_resp.impl());
        const ch_bool dn_rd_beat_corrupt =
            ch_bool(io().down.rd_beat_corrupt.impl());
        const ch_uint<IDW> dn_rd_beat_id =
            ch_uint<IDW>(io().down.rd_beat_id.impl());
        const ch_bool dn_rd_beat_last =
            ch_bool(io().down.rd_beat_last.impl());
        const ch_bool dn_wr_addr_ready =
            ch_bool(io().down.wr_addr_ready.impl());
        const ch_bool dn_wr_beat_ready =
            ch_bool(io().down.wr_beat_ready.impl());
        const ch_bool dn_wr_resp_valid =
            ch_bool(io().down.wr_resp_valid.impl());
        const ch_uint<canonical::kRespWidth> dn_wr_resp_resp =
            ch_uint<canonical::kRespWidth>(io().down.wr_resp_resp.impl());
        const ch_bool dn_wr_resp_corrupt =
            ch_bool(io().down.wr_resp_corrupt.impl());
        const ch_uint<IDW> dn_wr_resp_id =
            ch_uint<IDW>(io().down.wr_resp_id.impl());

        // ── 计数 / 分组（ADR-107 D4 公式）──────────────────────────────────
        const ch_uint<DW> words_rem = ch_uint<DW>(words_rem_.impl());
        const ch_uint<5> ri = ch_uint<5>(ri_.impl());
        const ch_uint<5> wi = ch_uint<5>(wi_.impl());
        const ch_uint<DW> raddr = ch_uint<DW>(raddr_r.impl());
        const ch_uint<DW> waddr = ch_uint<DW>(waddr_r.impl());

        const ch_uint<DW> len_hi = ch_uint<DW>(ch_uint<DW>(len_r.impl()) >> ch_uint<DW>(2_d));
        const ch_bool len_tail =
            (ch_uint<DW>(len_r.impl()) & ch_uint<DW>(3_d)) != ch_uint<DW>(0_d);
        const ch_uint<DW> w_total = ch_uint<DW>(
            len_hi + select(len_tail, ch_uint<DW>(1_d), ch_uint<DW>(0_d)));

        const ch_bool words_gt_mbl = words_rem > ch_uint<DW>(MAX_BURST_LEN);
        const ch_uint<5> g_now =
            select(words_gt_mbl, ch_uint<5>(MAX_BURST_LEN),
                   ch_uint<5>(words_rem));
        const ch_uint<DW> g_ext = ch_uint<DW>(g_now);

        const ch_uint<5> ri_next = ch_uint<5>(ri + ch_uint<5>(1_d));
        const ch_uint<5> wi_next = ch_uint<5>(wi + ch_uint<5>(1_d));
        const ch_bool ri_lt = ri_next < g_now;
        const ch_bool wi_lt = wi_next < g_now;
        const ch_bool group_is_last = (words_rem == g_ext);

        const ch_uint<DW> src_al =
            ch_uint<DW>(ch_uint<DW>(src_r.impl()) & ch_uint<DW>(~uint64_t(3)));
        const ch_uint<DW> dst_al =
            ch_uint<DW>(ch_uint<DW>(dst_r.impl()) & ch_uint<DW>(~uint64_t(3)));

        // ── down 握手事件 ─────────────────────────────────────────────────
        const ch_bool rd_resp_ok =
            (dn_rd_beat_resp == ch_uint<canonical::kRespWidth>(canonical::kRespOkay)) &
            !dn_rd_beat_corrupt & (dn_rd_beat_id == ch_uint<IDW>(0_d));
        const ch_bool wr_resp_ok =
            (dn_wr_resp_resp == ch_uint<canonical::kRespWidth>(canonical::kRespOkay)) &
            !dn_wr_resp_corrupt & (dn_wr_resp_id == ch_uint<IDW>(0_d));

        const ch_bool rd_req_fire = is_rd_req & dn_rd_req_ready;
        const ch_bool rd_data_fire = is_rd_data & dn_rd_beat_valid;
        const ch_bool rd_drain_fire = is_rd_drain & dn_rd_beat_valid;
        const ch_bool wr_addr_fire = is_wr_addr & dn_wr_addr_ready;
        const ch_bool wr_beat_fire = is_wr_data & dn_wr_beat_ready;
        const ch_bool wr_resp_fire = is_wr_resp & dn_wr_resp_valid;

        const ch_bool rd_good =
            rd_data_fire & rd_resp_ok & dn_rd_beat_last & !stop_any;
        const ch_bool rd_continue = rd_good & ri_lt;
        const ch_bool rd_group_done = rd_good & !ri_lt;
        const ch_bool rd_go_drain = rd_data_fire & !dn_rd_beat_last;
        const ch_bool rd_term_direct =
            rd_data_fire & dn_rd_beat_last & (!rd_resp_ok | stop_any);
        const ch_bool rd_drain_done = rd_drain_fire & dn_rd_beat_last;

        const ch_bool wr_word_ok = wr_resp_fire & wr_resp_ok & !stop_any;
        const ch_bool wr_continue = wr_word_ok & wi_lt;
        const ch_bool wr_group_done = wr_word_ok & !wi_lt;
        const ch_bool wr_more = wr_group_done & !group_is_last;
        const ch_bool finish_done = wr_group_done & group_is_last;
        const ch_bool wr_err_term = wr_resp_fire & !wr_resp_ok;
        const ch_bool wr_stop_term = wr_resp_fire & wr_resp_ok & stop_any;
        const ch_bool finish_err =
            rd_term_direct | rd_drain_done | wr_err_term | wr_stop_term;

        // ── down 输出面（valid 不组合依赖 ready）──────────────────────────
        const ch_uint<DW> buf_rdata = ch_uint<DW>(
            buf.aread(ch_uint<kBufW>(wi)).impl());
        io().down.rd_req_addr <<= raddr;
        io().down.rd_req_opcode <<=
            ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);
        io().down.rd_req_size <<= ch_uint<canonical::kSizeWidth>(kSizeCode);
        io().down.rd_req_len <<= ch_uint<canonical::kLenWidth>(0_d);
        io().down.rd_req_burst <<=
            ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
        io().down.rd_req_id <<= ch_uint<IDW>(0_d);
        io().down.rd_req_valid <<= rst_n & is_rd_req;
        io().down.rd_beat_ready <<= rst_n & (is_idle | is_rd_data | is_rd_drain);
        io().down.wr_addr_addr <<= waddr;
        io().down.wr_addr_opcode <<=
            ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);
        io().down.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(kSizeCode);
        io().down.wr_addr_len <<= ch_uint<canonical::kLenWidth>(0_d);
        io().down.wr_addr_burst <<=
            ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr);
        io().down.wr_addr_id <<= ch_uint<IDW>(0_d);
        io().down.wr_addr_valid <<= rst_n & is_wr_addr;
        io().down.wr_beat_data <<= buf_rdata;
        io().down.wr_beat_wstrb <<= ch_uint<SW>(0xFu);
        io().down.wr_beat_last <<= ch_bool(true);
        io().down.wr_beat_valid <<= rst_n & is_wr_data;
        io().down.wr_resp_ready <<= rst_n & (is_idle | is_wr_resp);

        // ── 状态推进 ──────────────────────────────────────────────────────
        ch_uint<3> ds_next = dstate_;
        ds_next = select(start_fire, ch_uint<3>(kRdReq), ds_next);
        ds_next = select(rd_req_fire, ch_uint<3>(kRdData), ds_next);
        ds_next = select(rd_continue, ch_uint<3>(kRdReq), ds_next);
        ds_next = select(rd_group_done, ch_uint<3>(kWrAddr), ds_next);
        ds_next = select(rd_go_drain, ch_uint<3>(kRdDrain), ds_next);
        ds_next = select(rd_term_direct, ch_uint<3>(kIdle), ds_next);
        ds_next = select(rd_drain_done, ch_uint<3>(kIdle), ds_next);
        ds_next = select(wr_addr_fire, ch_uint<3>(kWrData), ds_next);
        ds_next = select(wr_beat_fire, ch_uint<3>(kWrResp), ds_next);
        ds_next = select(wr_continue, ch_uint<3>(kWrAddr), ds_next);
        ds_next = select(wr_more, ch_uint<3>(kRdReq), ds_next);
        ds_next = select(finish_done, ch_uint<3>(kIdle), ds_next);
        ds_next = select(wr_err_term, ch_uint<3>(kIdle), ds_next);
        ds_next = select(wr_stop_term, ch_uint<3>(kIdle), ds_next);
        dstate_->next = select(!rst_n, ch_uint<3>(0_d), ds_next);

        // ── 数据面寄存器 ──────────────────────────────────────────────────
        raddr_r->next = select(!rst_n, ch_uint<DW>(0_d),
                               select(start_fire, src_al,
                                      select(rd_good, ch_uint<DW>(raddr + ch_uint<DW>(4_d)),
                                             raddr)));
        waddr_r->next = select(!rst_n, ch_uint<DW>(0_d),
                               select(start_fire, dst_al,
                                      select(wr_word_ok,
                                             ch_uint<DW>(waddr + ch_uint<DW>(4_d)),
                                             waddr)));
        words_rem_->next =
            select(!rst_n, ch_uint<DW>(0_d),
                   select(start_fire, w_total,
                          select(wr_more, ch_uint<DW>(words_rem - g_ext),
                                 words_rem)));
        ri_->next = select(!rst_n, ch_uint<5>(0_d),
                           select(start_fire, ch_uint<5>(0_d),
                                  select(rd_group_done, ch_uint<5>(0_d),
                                         select(rd_continue, ri_next, ri))));
        wi_->next = select(!rst_n, ch_uint<5>(0_d),
                           select(start_fire, ch_uint<5>(0_d),
                                  select(rd_group_done, ch_uint<5>(0_d),
                                         select(wr_more, ch_uint<5>(0_d),
                                                select(wr_continue, wi_next, wi)))));
        stop_pending_->next =
            select(!rst_n, ch_bool(false),
                   select(start_fire, ch_bool(false),
                          select(finish_done | finish_err, ch_bool(false),
                                 select(stop_fire, ch_bool(true), stop_pending_b))));
        done_r->next = select(!rst_n, ch_bool(false),
                              select(start_fire, ch_bool(false),
                                     select(finish_done, ch_bool(true), done_b)));
        error_r->next = select(!rst_n, ch_bool(false),
                               select(start_fire, ch_bool(false),
                                      select(finish_err, ch_bool(true), error_b)));

        // 组读齐 → 写相：读缓冲写入（在 `kRdData` 好拍握手沿）
        buf.write(ch_uint<kBufW>(ri), dn_rd_beat_data,
                  rst_n & rd_good);

        // ── irq ───────────────────────────────────────────────────────────
        io().irq <<= rst_n & irq_b;
    }
};

} // namespace ch::ch_dev

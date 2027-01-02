#pragma once
// include/ch-dev/ch_dev_slave_core.h —— 共享 canonical 从端协议骨架（ADR-106 D4）
//
// 非 Component · 无 `ch_in`/`ch_out` 端口面 · 不持有业务寄存器存储。
// 职责（ADR-106 D3）：
//   · 协议 FSM（kIdle/kRd/kRdErr/kWrBeat/kWrResp/kWrErrDrain/kWrErrResp）
//   · 地址 / ID / 读数据锁存（读数据在 `rd_accept` 沿采样 = 快照）
//   · `in_window` / 对齐 / 合法性检查（非法请求一律保持型 `SlaveErr`，禁别名）
//   · 非法写 `wr_beat` 排空至 `last`；保持型响应；`id` 回显；`wstrb` → `byte_mask` 展开
// 值通道（IP ↔ 骨架）：
//   IP→骨架：`rd_hit` / `wr_hit`（地址相静态译码）· `rd_data_in`（组合读值）
//   骨架→IP：`rd_accept`（附 `rd_accept_offset`）· `wr_commit`（附锁存偏移与写数据/掩码）
//
// 另含 `up ↔ SSig` cross-view helper（ADR-106 D2）—— 纯非 Component、零协议依赖。
//
// 依赖边界同 ch-dev：只依赖 interconnect/canonical/** · interconnect/window_desc.h ·
// core/** · chlib/** · bundle/** · utils/**。

#include "ch.hpp"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include "ch-dev/ch_dev_common.h"

#include <cstdint>
#include <string>

namespace ch::ch_dev {

using ch::core::bit_select;
using ch::core::bits;
using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

namespace canonical = ch::interconnect::canonical;

// ── 字节道助手（wstrb → byte_mask / 字节合并）──────────────────────────────

/// `wstrb` 逐字节展开为逐位掩码（bit i ↔ byte i，每道 8 bit）。
template <unsigned DW, unsigned SW>
inline ch_uint<DW> expand_wstrb(const ch_uint<SW> &wstrb) {
    ch_uint<DW> m(0_d);
    detail::for_each_index(std::make_index_sequence<SW>{}, [&](auto bc) {
        constexpr unsigned B = decltype(bc)::value;
        const ch_bool lane = bit_select(wstrb, B) != ch_uint<1>(0_d);
        m = select(lane,
                   ch_uint<DW>(m | ch_uint<DW>(uint64_t(0xFFu) << (B * 8))), m);
    });
    return m;
}

/// 字节道合并：`new = (old & ~mask) | (wdata & mask)`（`mask` = `expand_wstrb` 的结果）。
template <unsigned DW>
inline ch_uint<DW> merge_bytes(const ch_uint<DW> &oldv, const ch_uint<DW> &wdata,
                               const ch_uint<DW> &byte_mask) {
    return ch_uint<DW>((oldv & ~byte_mask) | (wdata & byte_mask));
}

// ── 共享 canonical 从端骨架 ────────────────────────────────────────────────

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize>
class ChDevSlaveCore {
public:
    static constexpr unsigned kSizeCode = detail::ilog2(DW / 8);
    static constexpr uint64_t kWinBase = WindowBase;
    static constexpr uint64_t kWinSize = WindowSize;

    static_assert(DW == 32 && SW == 4,
                  "ch_dev_width_violation: DW MUST be 32 and SW MUST be 4");
    static_assert(AW >= 8 && IDW >= 1,
                  "ch_dev_width_violation: AW MUST be >= 8 and IDW MUST be >= 1");
    static constexpr ch::interconnect::WindowDesc window{WindowBase, WindowSize};
    static_assert(ch::interconnect::window_is_valid(window) &&
                      ch::interconnect::window_fits(window, AW),
                  "ch_dev_window_violation: core window MUST be valid and fit AW");

    /// 当拍 `up` 输入 + IP 侧地址相译码（值通道 IP→骨架）
    struct In {
        ch_uint<AW> rd_addr;
        ch_uint<canonical::kOpcodeWidth> rd_opcode;
        ch_uint<canonical::kSizeWidth> rd_size;
        ch_uint<canonical::kLenWidth> rd_len;
        ch_uint<canonical::kBurstWidth> rd_burst;
        ch_uint<IDW> rd_id;
        ch_bool rd_valid;
        ch_uint<AW> wr_addr;
        ch_uint<canonical::kOpcodeWidth> wr_opcode;
        ch_uint<canonical::kSizeWidth> wr_size;
        ch_uint<canonical::kLenWidth> wr_len;
        ch_uint<canonical::kBurstWidth> wr_burst;
        ch_uint<IDW> wr_id;
        ch_bool wr_valid;
        ch_uint<DW> wr_beat_data;
        ch_uint<SW> wr_beat_wstrb;
        ch_bool wr_beat_last;
        ch_bool wr_beat_valid;
        ch_bool rd_beat_ready;
        ch_bool wr_resp_ready;
        ch_bool rst_n;
        // IP 地址相静态译码（对当拍请求偏移）
        ch_bool rd_hit;
        ch_bool wr_hit;
        ch_uint<DW> rd_data_in;
    };

    /// 组合输出 + 值通道（骨架→IP）
    struct Out {
        // 应答面（IP 侧 `<<=` 到 `io().up.*`）
        ch_bool rd_req_ready;
        ch_bool wr_addr_ready;
        ch_bool rd_beat_valid;
        ch_uint<DW> rd_beat_data;
        ch_uint<canonical::kRespWidth> rd_beat_resp;
        ch_bool rd_beat_corrupt;
        ch_uint<IDW> rd_beat_id;
        ch_bool rd_beat_last;
        ch_bool wr_beat_ready;
        ch_bool wr_resp_valid;
        ch_uint<canonical::kRespWidth> wr_resp_resp;
        ch_bool wr_resp_corrupt;
        ch_uint<IDW> wr_resp_id;
        // 值通道（一次性事件 + 载荷）
        ch_bool rd_accept;
        ch_uint<AW> rd_accept_offset;
        ch_bool wr_commit;
        ch_uint<AW> wr_offset_latched;
        ch_uint<DW> wr_data_raw;
        ch_uint<SW> wr_wstrb;
        ch_uint<DW> wr_byte_mask;
    };

    explicit ChDevSlaveCore(const std::string &prefix = "core")
        : st_(ch_uint<3>(0_d), prefix + "_st"),
          rd_id_r_(ch_uint<IDW>(0_d), prefix + "_rd_id_r"),
          rd_data_r_(ch_uint<DW>(0_d), prefix + "_rd_data_r"),
          rd_err_rem_(ch_uint<canonical::kLenWidth>(0_d), prefix + "_rd_err_rem"),
          wr_addr_r_(ch_uint<AW>(0_d), prefix + "_wr_addr_r"),
          wr_id_r_(ch_uint<IDW>(0_d), prefix + "_wr_id_r") {}

    Out step(const In &in) {
        static constexpr unsigned kIdle = 0;
        static constexpr unsigned kRd = 1;
        static constexpr unsigned kRdErr = 2;
        static constexpr unsigned kWrBeat = 3;
        static constexpr unsigned kWrResp = 4;
        static constexpr unsigned kWrErrDrain = 5;
        static constexpr unsigned kWrErrResp = 6;
        static constexpr uint64_t kWinMask = ~(WindowSize - 1);

        const ch_bool rst_n = in.rst_n;

        auto in_window = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(kWinMask)) == ch_uint<AW>(kWinBase);
        };
        auto aligned = [&](const ch_uint<AW> &a) {
            return (a & ch_uint<AW>(static_cast<uint64_t>(DW / 8 - 1))) ==
                   ch_uint<AW>(0_d);
        };
        const ch_bool rd_base_ok = in_window(in.rd_addr) & aligned(in.rd_addr);
        const ch_bool wr_base_ok = in_window(in.wr_addr) & aligned(in.wr_addr);
        const ch_uint<AW> rd_offset = in.rd_addr - ch_uint<AW>(kWinBase);

        // ── 合法性（canonical 支持集：Get/PutFull/PutPartial · size=log2(DW/8) ·
        //    len=0 · INCR · hit）────────────────────────────────────────────────
        const ch_bool rd_legal =
            rd_base_ok & in.rd_hit &
            (in.rd_opcode == ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet)) &
            (in.rd_size == ch_uint<canonical::kSizeWidth>(kSizeCode)) &
            (in.rd_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (in.rd_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));
        const ch_bool wr_op_ok =
            (in.wr_opcode ==
             ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull)) |
            (in.wr_opcode ==
             ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutPartial));
        const ch_bool wr_legal =
            wr_base_ok & in.wr_hit & wr_op_ok &
            (in.wr_size == ch_uint<canonical::kSizeWidth>(kSizeCode)) &
            (in.wr_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (in.wr_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));

        // ── 状态解码 ───────────────────────────────────────────────────────
        const ch_bool st_idle = (st_ == ch_uint<3>(kIdle));
        const ch_bool st_rd = (st_ == ch_uint<3>(kRd));
        const ch_bool st_rd_err = (st_ == ch_uint<3>(kRdErr));
        const ch_bool st_wr_beat = (st_ == ch_uint<3>(kWrBeat));
        const ch_bool st_wr_resp = (st_ == ch_uint<3>(kWrResp));
        const ch_bool st_wr_err_drain = (st_ == ch_uint<3>(kWrErrDrain));
        const ch_bool st_wr_err_resp = (st_ == ch_uint<3>(kWrErrResp));

        Out o;

        // ── 请求接受（合计单 outstanding · 读优先）─────────────────────────
        const ch_bool active_idle = rst_n & st_idle;
        o.rd_req_ready = active_idle;
        o.wr_addr_ready = active_idle & !in.rd_valid;
        const ch_bool rd_fire = active_idle & in.rd_valid;
        const ch_bool wr_addr_fire = active_idle & !in.rd_valid & in.wr_valid;

        // ── 读应答（1 拍 OKAY 用 `rd_data_r` 快照 · 错误是 len+1 拍）───────
        const ch_bool rd_err_last =
            (rd_err_rem_ == ch_uint<canonical::kLenWidth>(0_d));
        const ch_bool rd_beat_valid_out = rst_n & (st_rd | st_rd_err);
        o.rd_beat_valid = rd_beat_valid_out;
        o.rd_beat_data = select(st_rd, rd_data_r_, ch_uint<DW>(0_d));
        o.rd_beat_resp =
            select(st_rd, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        o.rd_beat_corrupt = ch_bool(false);
        o.rd_beat_id = rd_id_r_;
        o.rd_beat_last = select(st_rd, ch_bool(true), rd_err_last);
        const ch_bool rd_beat_fire = rd_beat_valid_out & in.rd_beat_ready;

        // ── 写数据拍 ───────────────────────────────────────────────────────
        o.wr_beat_ready = rst_n & (st_wr_beat | st_wr_err_drain);
        const ch_bool wr_beat_fire = o.wr_beat_ready & in.wr_beat_valid;
        const ch_bool wr_commit = wr_beat_fire & st_wr_beat & in.wr_beat_last;
        const ch_bool wr_bad_last =
            wr_beat_fire & st_wr_beat & !in.wr_beat_last;
        const ch_bool wr_err_drain_done =
            wr_beat_fire & st_wr_err_drain & in.wr_beat_last;

        // ── 写应答（保持型 · 含 id 回显）───────────────────────────────────
        const ch_bool wr_resp_valid_out = rst_n & (st_wr_resp | st_wr_err_resp);
        o.wr_resp_valid = wr_resp_valid_out;
        o.wr_resp_resp =
            select(st_wr_resp, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr));
        o.wr_resp_corrupt = ch_bool(false);
        o.wr_resp_id = wr_id_r_;
        const ch_bool wr_resp_fire = wr_resp_valid_out & in.wr_resp_ready;

        // ── 值通道 ─────────────────────────────────────────────────────────
        o.rd_accept = rd_fire & rd_legal;
        o.rd_accept_offset = rd_offset;
        o.wr_commit = wr_commit;
        o.wr_offset_latched = wr_addr_r_ - ch_uint<AW>(kWinBase);
        o.wr_data_raw = in.wr_beat_data;
        o.wr_wstrb = in.wr_beat_wstrb;
        o.wr_byte_mask = expand_wstrb<DW, SW>(in.wr_beat_wstrb);

        // ── 锁存更新 ───────────────────────────────────────────────────────
        rd_id_r_->next = select(!rst_n, ch_uint<IDW>(0_d),
                                select(rd_fire, in.rd_id, rd_id_r_));
        rd_data_r_->next = select(!rst_n, ch_uint<DW>(0_d),
                                  select(rd_fire & rd_legal, in.rd_data_in,
                                         rd_data_r_));
        rd_err_rem_->next =
            select(!rst_n, ch_uint<canonical::kLenWidth>(0_d),
                   select(rd_fire, in.rd_len,
                          select(st_rd_err & rd_beat_fire & !rd_err_last,
                                 ch_uint<canonical::kLenWidth>(
                                     rd_err_rem_ - ch_uint<1>(1_d)),
                                 rd_err_rem_)));
        wr_addr_r_->next =
            select(!rst_n, ch_uint<AW>(0_d),
                   select(wr_addr_fire, in.wr_addr, wr_addr_r_));
        wr_id_r_->next = select(!rst_n, ch_uint<IDW>(0_d),
                                select(wr_addr_fire, in.wr_id, wr_id_r_));

        // ── 状态推进 ───────────────────────────────────────────────────────
        ch_uint<3> st_next = st_;
        st_next = select(rd_fire & rd_legal, ch_uint<3>(kRd), st_next);
        st_next = select(rd_fire & !rd_legal, ch_uint<3>(kRdErr), st_next);
        st_next = select(st_rd & rd_beat_fire, ch_uint<3>(kIdle), st_next);
        st_next = select(st_rd_err & rd_beat_fire & rd_err_last,
                         ch_uint<3>(kIdle), st_next);
        st_next =
            select(wr_addr_fire & wr_legal, ch_uint<3>(kWrBeat), st_next);
        st_next =
            select(wr_addr_fire & !wr_legal, ch_uint<3>(kWrErrDrain), st_next);
        st_next = select(wr_commit, ch_uint<3>(kWrResp), st_next);
        st_next = select(wr_bad_last, ch_uint<3>(kWrErrDrain), st_next);
        st_next = select(wr_err_drain_done, ch_uint<3>(kWrErrResp), st_next);
        st_next = select(st_wr_resp & wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st_next =
            select(st_wr_err_resp & wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st_->next = select(!rst_n, ch_uint<3>(kIdle), st_next);

        return o;
    }

private:
    ch_reg<ch_uint<3>> st_;
    ch_reg<ch_uint<IDW>> rd_id_r_;
    ch_reg<ch_uint<DW>> rd_data_r_;
    ch_reg<ch_uint<canonical::kLenWidth>> rd_err_rem_;
    ch_reg<ch_uint<AW>> wr_addr_r_;
    ch_reg<ch_uint<IDW>> wr_id_r_;
};

// ── 组装助手（IP 侧少样板 · 非 Component）─────────────────────────────────

/// 用当拍 `up` 端口值 + IP 侧译码结果填 `ChDevSlaveCore::In`。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, typename UpT>
inline typename ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>::In
make_core_in(const UpT &up, const ch_bool &rst_n, const ch_bool &rd_hit,
             const ch_bool &wr_hit, const ch_uint<DW> &rd_data_in) {
    using CoreT = ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>;
    typename CoreT::In in;
    in.rd_addr = ch_uint<AW>(up.rd_req_addr.impl());
    in.rd_opcode = ch_uint<canonical::kOpcodeWidth>(up.rd_req_opcode.impl());
    in.rd_size = ch_uint<canonical::kSizeWidth>(up.rd_req_size.impl());
    in.rd_len = ch_uint<canonical::kLenWidth>(up.rd_req_len.impl());
    in.rd_burst = ch_uint<canonical::kBurstWidth>(up.rd_req_burst.impl());
    in.rd_id = ch_uint<IDW>(up.rd_req_id.impl());
    in.rd_valid = ch_bool(up.rd_req_valid.impl());
    in.wr_addr = ch_uint<AW>(up.wr_addr_addr.impl());
    in.wr_opcode = ch_uint<canonical::kOpcodeWidth>(up.wr_addr_opcode.impl());
    in.wr_size = ch_uint<canonical::kSizeWidth>(up.wr_addr_size.impl());
    in.wr_len = ch_uint<canonical::kLenWidth>(up.wr_addr_len.impl());
    in.wr_burst = ch_uint<canonical::kBurstWidth>(up.wr_addr_burst.impl());
    in.wr_id = ch_uint<IDW>(up.wr_addr_id.impl());
    in.wr_valid = ch_bool(up.wr_addr_valid.impl());
    in.wr_beat_data = ch_uint<DW>(up.wr_beat_data.impl());
    in.wr_beat_wstrb = ch_uint<SW>(up.wr_beat_wstrb.impl());
    in.wr_beat_last = ch_bool(up.wr_beat_last.impl());
    in.wr_beat_valid = ch_bool(up.wr_beat_valid.impl());
    in.rd_beat_ready = ch_bool(up.rd_beat_ready.impl());
    in.wr_resp_ready = ch_bool(up.wr_resp_ready.impl());
    in.rst_n = rst_n;
    in.rd_hit = rd_hit;
    in.wr_hit = wr_hit;
    in.rd_data_in = rd_data_in;
    return in;
}

/// 把 `ChDevSlaveCore::Out` 的应答面驱动到 IP 的 `up` 端口。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, typename UpT>
inline void drive_up_from_core(
    UpT &up,
    const typename ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>::Out
        &out) {
    up.rd_req_ready <<= out.rd_req_ready;
    up.wr_addr_ready <<= out.wr_addr_ready;
    up.rd_beat_valid <<= out.rd_beat_valid;
    up.rd_beat_data <<= out.rd_beat_data;
    up.rd_beat_resp <<= out.rd_beat_resp;
    up.rd_beat_corrupt <<= out.rd_beat_corrupt;
    up.rd_beat_id <<= out.rd_beat_id;
    up.rd_beat_last <<= out.rd_beat_last;
    up.wr_beat_ready <<= out.wr_beat_ready;
    up.wr_resp_valid <<= out.wr_resp_valid;
    up.wr_resp_resp <<= out.wr_resp_resp;
    up.wr_resp_corrupt <<= out.wr_resp_corrupt;
    up.wr_resp_id <<= out.wr_resp_id;
}

// ── `up ↔ SSig` cross-view helper（ADR-106 D2 · 纯非 Component）───────────
//
// 设备 `up` = `MemMappedMasterPorts`（从端侧 ports bundle）；
// `MemMappedCore` 下游 `SSig` = `MemMappedSlaveSignals`（signals 视图）。
// 形态不同 ⇒ 需要交叉接线（不得让消费者 include `examples/**`）。

/// 驱动设备 `up` 的输入面 ← `MemMappedCore` 下游 `SSig`。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_up_from_ssig(
    const canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &up) {
    up.rd_req_addr <<= ch_uint<AW>(ss.rd_req_addr.impl());
    up.rd_req_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.rd_req_opcode.impl());
    up.rd_req_size <<= ch_uint<canonical::kSizeWidth>(ss.rd_req_size.impl());
    up.rd_req_len <<= ch_uint<canonical::kLenWidth>(ss.rd_req_len.impl());
    up.rd_req_burst <<= ch_uint<canonical::kBurstWidth>(ss.rd_req_burst.impl());
    up.rd_req_id <<= ch_uint<IDW>(ss.rd_req_id.impl());
    up.rd_req_valid <<= ch_bool(ss.rd_req_valid.impl());
    up.rd_beat_ready <<= ch_bool(ss.rd_beat_ready.impl());
    up.wr_addr_addr <<= ch_uint<AW>(ss.wr_addr_addr.impl());
    up.wr_addr_opcode <<= ch_uint<canonical::kOpcodeWidth>(ss.wr_addr_opcode.impl());
    up.wr_addr_size <<= ch_uint<canonical::kSizeWidth>(ss.wr_addr_size.impl());
    up.wr_addr_len <<= ch_uint<canonical::kLenWidth>(ss.wr_addr_len.impl());
    up.wr_addr_burst <<= ch_uint<canonical::kBurstWidth>(ss.wr_addr_burst.impl());
    up.wr_addr_id <<= ch_uint<IDW>(ss.wr_addr_id.impl());
    up.wr_addr_valid <<= ch_bool(ss.wr_addr_valid.impl());
    up.wr_beat_data <<= ch_uint<DW>(ss.wr_beat_data.impl());
    up.wr_beat_wstrb <<= ch_uint<SW>(ss.wr_beat_wstrb.impl());
    up.wr_beat_last <<= ch_bool(ss.wr_beat_last.impl());
    up.wr_beat_valid <<= ch_bool(ss.wr_beat_valid.impl());
    up.wr_resp_ready <<= ch_bool(ss.wr_resp_ready.impl());
}

/// 把设备 `up` 的应答输出面读回 `SSig` 的输入面（slave signals 消费）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_ssig_from_up(
    canonical::MemMappedSlaveSignals<AW, IDW, DW, SW> &ss,
    const canonical::MemMappedMasterPorts<AW, IDW, DW, SW> &up) {
    ss.rd_req_ready = ch_bool(up.rd_req_ready.impl());
    ss.rd_beat_data = ch_uint<DW>(up.rd_beat_data.impl());
    ss.rd_beat_resp = ch_uint<canonical::kRespWidth>(up.rd_beat_resp.impl());
    ss.rd_beat_corrupt = ch_bool(up.rd_beat_corrupt.impl());
    ss.rd_beat_id = ch_uint<IDW>(up.rd_beat_id.impl());
    ss.rd_beat_last = ch_bool(up.rd_beat_last.impl());
    ss.rd_beat_valid = ch_bool(up.rd_beat_valid.impl());
    ss.wr_addr_ready = ch_bool(up.wr_addr_ready.impl());
    ss.wr_beat_ready = ch_bool(up.wr_beat_ready.impl());
    ss.wr_resp_resp = ch_uint<canonical::kRespWidth>(up.wr_resp_resp.impl());
    ss.wr_resp_corrupt = ch_bool(up.wr_resp_corrupt.impl());
    ss.wr_resp_id = ch_uint<IDW>(up.wr_resp_id.impl());
    ss.wr_resp_valid = ch_bool(up.wr_resp_valid.impl());
}

// ── `down ↔ MSig` cross-view helper（ADR-107 D2 · 纯非 Component）──────────
//
// 设备 `down` = `MemMappedSlavePorts`（主端侧 ports bundle）；
// `MemMappedCore` 上游 `MSig` = `MemMappedMasterSignals`（signals 视图）。
// 与 `up ↔ SSig` 对偶（`drive_up_from_ssig` / `read_ssig_from_up`）；
// 消费者不得 include `examples/**`；不落 `include/interconnect/**`。

/// 把设备 `down` 的请求面读入 `MSig` 的输入面（master → core）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_msig_from_down(
    canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m,
    const canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &down) {
    m.rd_req_addr = ch_uint<AW>(down.rd_req_addr.impl());
    m.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(down.rd_req_opcode.impl());
    m.rd_req_size = ch_uint<canonical::kSizeWidth>(down.rd_req_size.impl());
    m.rd_req_len = ch_uint<canonical::kLenWidth>(down.rd_req_len.impl());
    m.rd_req_burst = ch_uint<canonical::kBurstWidth>(down.rd_req_burst.impl());
    m.rd_req_id = ch_uint<IDW>(down.rd_req_id.impl());
    m.rd_req_valid = ch_bool(down.rd_req_valid.impl());
    m.rd_beat_ready = ch_bool(down.rd_beat_ready.impl());
    m.wr_addr_addr = ch_uint<AW>(down.wr_addr_addr.impl());
    m.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(down.wr_addr_opcode.impl());
    m.wr_addr_size = ch_uint<canonical::kSizeWidth>(down.wr_addr_size.impl());
    m.wr_addr_len = ch_uint<canonical::kLenWidth>(down.wr_addr_len.impl());
    m.wr_addr_burst = ch_uint<canonical::kBurstWidth>(down.wr_addr_burst.impl());
    m.wr_addr_id = ch_uint<IDW>(down.wr_addr_id.impl());
    m.wr_addr_valid = ch_bool(down.wr_addr_valid.impl());
    m.wr_beat_data = ch_uint<DW>(down.wr_beat_data.impl());
    m.wr_beat_wstrb = ch_uint<SW>(down.wr_beat_wstrb.impl());
    m.wr_beat_last = ch_bool(down.wr_beat_last.impl());
    m.wr_beat_valid = ch_bool(down.wr_beat_valid.impl());
    m.wr_resp_ready = ch_bool(down.wr_resp_ready.impl());
}

/// 把 `MSig` 的应答面驱动到设备 `down` 的输入面（core → master）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_down_from_msig(
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &down,
    const canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m) {
    down.rd_req_ready <<= ch_bool(m.rd_req_ready.impl());
    down.rd_beat_data <<= ch_uint<DW>(m.rd_beat_data.impl());
    down.rd_beat_resp <<= ch_uint<canonical::kRespWidth>(m.rd_beat_resp.impl());
    down.rd_beat_corrupt <<= ch_bool(m.rd_beat_corrupt.impl());
    down.rd_beat_id <<= ch_uint<IDW>(m.rd_beat_id.impl());
    down.rd_beat_last <<= ch_bool(m.rd_beat_last.impl());
    down.rd_beat_valid <<= ch_bool(m.rd_beat_valid.impl());
    down.wr_addr_ready <<= ch_bool(m.wr_addr_ready.impl());
    down.wr_beat_ready <<= ch_bool(m.wr_beat_ready.impl());
    down.wr_resp_resp <<= ch_uint<canonical::kRespWidth>(m.wr_resp_resp.impl());
    down.wr_resp_corrupt <<= ch_bool(m.wr_resp_corrupt.impl());
    down.wr_resp_id <<= ch_uint<IDW>(m.wr_resp_id.impl());
    down.wr_resp_valid <<= ch_bool(m.wr_resp_valid.impl());
}

} // namespace ch::ch_dev

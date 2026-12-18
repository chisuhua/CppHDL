#pragma once
// ────────────────────────────────────────────────────────────────
// proto/pilot_mem/pilot_mem_adapter.h —— `pilot_mem` L2 适配器
//
// 合成协议 ↔ MemMapped 规范信号映射；W 先于 AW 用 L2 skid 缓冲（默认深度 1，可配）。
// 未提供的协议字段（master 侧 burst）按字段契约表 tie INCR(0)（本文件逐处标注）。
// 字段契约表：.rddf/checks/interconnect-adapter-field-contracts.md
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/proto/pilot_mem/pilot_mem_ports.h"
#include <array>
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct PilotMemAdapter {
    using MP = PilotMemMasterPorts<AW, IDW, DW, SW>;
    using SP = PilotMemSlavePorts<AW, IDW, DW, SW>;
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    // master 输入侧（core build 前）：协议 master → core 输入；W 数据经 skid 另接。
    static void master_in(MP &p, MSig &s) {
        s.rd_req_addr = ch_uint<AW>(p.rd_cmd_addr.impl());
        s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(p.rd_cmd_op.impl());
        s.rd_req_size = ch_uint<canonical::kSizeWidth>(p.rd_cmd_size.impl());
        s.rd_req_len = ch_uint<canonical::kLenWidth>(p.rd_cmd_len.impl());
        s.rd_req_burst = ch_uint<canonical::kBurstWidth>(0_d);  // tie：协议无 burst ⇒ INCR
        s.rd_req_id = ch_uint<IDW>(p.rd_cmd_tag.impl());
        s.rd_req_valid = ch_bool(p.rd_cmd_valid.impl());
        s.rd_beat_ready = ch_bool(p.rd_rsp_ready.impl());
        s.wr_addr_addr = ch_uint<AW>(p.wr_cmd_addr.impl());
        s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(p.wr_cmd_op.impl());
        s.wr_addr_size = ch_uint<canonical::kSizeWidth>(p.wr_cmd_size.impl());
        s.wr_addr_len = ch_uint<canonical::kLenWidth>(p.wr_cmd_len.impl());
        s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(0_d);  // tie：协议无 burst ⇒ INCR
        s.wr_addr_id = ch_uint<IDW>(p.wr_cmd_tag.impl());
        s.wr_addr_valid = ch_bool(p.wr_cmd_valid.impl());
        s.wr_resp_ready = ch_bool(p.wr_rsp_ready.impl());
    }

    // master 输出侧（core build 后）
    static void master_out(MP &p, MSig &s) {
        p.rd_cmd_ready <<= ch_bool(s.rd_req_ready.impl());
        p.rd_rsp_data <<= ch_uint<DW>(s.rd_beat_data.impl());
        p.rd_rsp_status <<= ch_uint<canonical::kRespWidth>(s.rd_beat_resp.impl());
        p.rd_rsp_tag <<= ch_uint<IDW>(s.rd_beat_id.impl());
        p.rd_rsp_bad <<= ch_bool(s.rd_beat_corrupt.impl());
        p.rd_rsp_eob <<= ch_bool(s.rd_beat_last.impl());
        p.rd_rsp_valid <<= ch_bool(s.rd_beat_valid.impl());
        p.wr_cmd_ready <<= ch_bool(s.wr_addr_ready.impl());
        p.wr_rsp_status <<= ch_uint<canonical::kRespWidth>(s.wr_resp_resp.impl());
        p.wr_rsp_tag <<= ch_uint<IDW>(s.wr_resp_id.impl());
        p.wr_rsp_bad <<= ch_bool(s.wr_resp_corrupt.impl());
        p.wr_rsp_valid <<= ch_bool(s.wr_resp_valid.impl());
    }

    // slave 输入侧（core build 前）：协议 slave → core 输入
    static void slave_in(SP &p, SSig &s) {
        s.rd_req_ready = ch_bool(p.rd_cmd_ready.impl());
        s.rd_beat_data = ch_uint<DW>(p.rd_rsp_data.impl());
        s.rd_beat_resp = ch_uint<canonical::kRespWidth>(p.rd_rsp_status.impl());
        s.rd_beat_corrupt = ch_bool(p.rd_rsp_bad.impl());
        s.rd_beat_id = ch_uint<IDW>(p.rd_rsp_tag.impl());
        s.rd_beat_last = ch_bool(p.rd_rsp_eob.impl());
        s.rd_beat_valid = ch_bool(p.rd_rsp_valid.impl());
        s.wr_addr_ready = ch_bool(p.wr_cmd_ready.impl());
        s.wr_beat_ready = ch_bool(p.wr_dat_ready.impl());
        s.wr_resp_resp = ch_uint<canonical::kRespWidth>(p.wr_rsp_status.impl());
        s.wr_resp_corrupt = ch_bool(p.wr_rsp_bad.impl());
        s.wr_resp_id = ch_uint<IDW>(p.wr_rsp_tag.impl());
        s.wr_resp_valid = ch_bool(p.wr_rsp_valid.impl());
    }

    // slave 输出侧（core build 后）
    static void slave_out(SP &p, SSig &s) {
        p.rd_cmd_addr <<= ch_uint<AW>(s.rd_req_addr.impl());
        p.rd_cmd_op <<= ch_uint<canonical::kOpcodeWidth>(s.rd_req_opcode.impl());
        p.rd_cmd_size <<= ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl());
        p.rd_cmd_len <<= ch_uint<canonical::kLenWidth>(s.rd_req_len.impl());
        p.rd_cmd_kind <<= ch_uint<canonical::kBurstWidth>(s.rd_req_burst.impl());
        p.rd_cmd_tag <<= ch_uint<IDW>(s.rd_req_id.impl());
        p.rd_cmd_valid <<= ch_bool(s.rd_req_valid.impl());
        p.rd_rsp_ready <<= ch_bool(s.rd_beat_ready.impl());
        p.wr_cmd_addr <<= ch_uint<AW>(s.wr_addr_addr.impl());
        p.wr_cmd_op <<= ch_uint<canonical::kOpcodeWidth>(s.wr_addr_opcode.impl());
        p.wr_cmd_size <<= ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl());
        p.wr_cmd_len <<= ch_uint<canonical::kLenWidth>(s.wr_addr_len.impl());
        p.wr_cmd_kind <<= ch_uint<canonical::kBurstWidth>(s.wr_addr_burst.impl());
        p.wr_cmd_tag <<= ch_uint<IDW>(s.wr_addr_id.impl());
        p.wr_cmd_valid <<= ch_bool(s.wr_addr_valid.impl());
        p.wr_dat_data <<= ch_uint<DW>(s.wr_beat_data.impl());
        p.wr_dat_strobe <<= ch_uint<SW>(s.wr_beat_wstrb.impl());
        p.wr_dat_eob <<= ch_bool(s.wr_beat_last.impl());
        p.wr_dat_valid <<= ch_bool(s.wr_beat_valid.impl());
        p.wr_rsp_ready <<= ch_bool(s.wr_resp_ready.impl());
    }

    // W 先于 AW 的 L2 skid 缓冲：深度 W_SKID_DEPTH（默认 1，可配）。
    // 缓冲满 ⇒ 拉低协议 wr_dat_ready；只有 core 接受 wr_addr 后 core wr_beat_ready 才为 1，
    // 缓冲拍经 pop_stream.ready（= core wr_beat_ready）按序释放。
    // ⚠️ ADR-094 D3 / §6.2（G2）：`rst_n` 必填、无默认值（fail-closed）—— 复位
    //    同步 flush 清空缓冲，避免复位后首笔写读到旧 W 拍。
    template <unsigned W_SKID_DEPTH = 1>
    struct WSkid {
        using Beat = canonical::MemMappedWrBeat<DW, SW>;
        using Fifo = chlib::StreamFifoResult<Beat, W_SKID_DEPTH>;
        ch_stream<Beat> in;
        Fifo fifo;

        static ch_stream<Beat> make_in(MP &p) {
            Beat b;
            b.data = ch_uint<DW>(p.wr_dat_data.impl());
            b.wstrb = ch_uint<SW>(p.wr_dat_strobe.impl());
            b.last = ch_bool(p.wr_dat_eob.impl());
            ch_stream<Beat> s;
            s.payload = b;
            s.valid = ch_bool(p.wr_dat_valid.impl());
            return s;
        }

        explicit WSkid(MP &p, ch_bool rst_n)
            : in(make_in(p)),
              fifo(chlib::stream_fifo<Beat, W_SKID_DEPTH>(in, !rst_n)) {}

        // core build 前：把 pop 侧接给 core 输入信号
        void drive_core_in(MSig &s) {
            s.wr_beat_valid = ch_bool(fifo.pop_stream.valid.impl());
            s.wr_beat_data = ch_uint<DW>(fifo.pop_stream.payload.data.impl());
            s.wr_beat_wstrb = ch_uint<SW>(fifo.pop_stream.payload.wstrb.impl());
            s.wr_beat_last = ch_bool(fifo.pop_stream.payload.last.impl());
        }

        // core build 后：core 的 wr_beat_ready 覆盖 fifo 的 pop ready；驱动协议 ready
        void connect_core_ready(MP &p, MSig &s) {
            chlib::stream_fifo_connect_ready(fifo, ch_bool(s.wr_beat_ready.impl()));
            p.wr_dat_ready <<= ch_bool(fifo.push_stream.ready.impl());
        }
    };
};

} // namespace ch::interconnect::proto

#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_lite/axi4_lite_adapter.h —— AXI4-Lite ↔ MemMapped 适配器（L2）
//
// ADR-094 D2（§6.3 G3 / §6.4 G4）：
//   · 单拍 AW/W/B/AR/R；无 `len`/`burst`/`id` ⇒ tie `len=0` / `burst=INCR` /
//     `id=0` / `last=1`（canonical 侧）；
//   · `awsize/arsize` 转接（**不硬编码 size=3**）；`awprot/arprot` 丢弃（slave 侧
//     输出 tie 0）；
//   · `size != log2(DW/8)` ⇒ 两方向 `SlaveErr`（master 侧拦外部非法请求；
//     slave 侧拦 canonical 侧 `len != 0` 或 size 不匹配）；
//   · W 先于 AW 的 L2 skid（`rst_n` 必填 flush）。
// 字段契约表：.rddf/checks/interconnect-adapter-field-contracts.md
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned DW, unsigned SW>
struct Axi4LiteAdapter {
    using MP = Axi4LiteMasterPorts<AW, DW, SW>;
    using SP = Axi4LiteSlavePorts<AW, DW, SW>;
    using MSig = canonical::MemMappedMasterSignals<AW, 1, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, 1, DW, SW>;

    static constexpr unsigned log2_sw() {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }
    static constexpr unsigned kLog2SW = log2_sw();

    static ch_uint<2> to_axi_resp(ch_uint<canonical::kRespWidth> r) {
        // ⚠️ **3→2 MUST 显式截断**：`ch_uint<2>(r.impl())` 命中的是
        //   `explicit ch_uint(lnodeimpl *)`（**包节点**、**不截断**）⇒ mux 的两个分支
        //   宽度不一致（3 bit vs 2 bit）⇒ ⇒ 产物面 `WIDTHEXPAND` / `WIDTHTRUNC`
        //   （Verilator lint 红）⇒ ⇒ 用 `bits<1,0>` 走**真截断**路径。
        ch_uint<2> low = ch::core::bits<1, 0>(r);
        return select(ch_uint<canonical::kRespWidth>(r.impl()) <
                          ch_uint<canonical::kRespWidth>(4_d),
                      low, ch_uint<2>(2_d));
    }

    static void master_in(MP &p, MSig &s) {
        s.rd_req_addr = ch_uint<AW>(p.araddr.impl());
        s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);  // 生成：读=Get
        s.rd_req_size = ch_uint<canonical::kSizeWidth>(p.arsize.impl());        // 转接 arsize
        s.rd_req_len = ch_uint<canonical::kLenWidth>(0_d);                      // tie：无 len ⇒ 0
        s.rd_req_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr); // tie：无 burst ⇒ INCR
        s.rd_req_id = ch_uint<1>(0_d);                                          // tie：无 id ⇒ 0
        s.rd_req_valid = ch_bool(p.arvalid.impl());
        s.rd_beat_ready = ch_bool(p.rready.impl());
        s.wr_addr_addr = ch_uint<AW>(p.awaddr.impl());
        s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull); // 生成：写=PutFull
        s.wr_addr_size = ch_uint<canonical::kSizeWidth>(p.awsize.impl());       // 转接 awsize
        s.wr_addr_len = ch_uint<canonical::kLenWidth>(0_d);                     // tie：无 len ⇒ 0
        s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr); // tie：无 burst ⇒ INCR
        s.wr_addr_id = ch_uint<1>(0_d);                                         // tie：无 id ⇒ 0
        s.wr_addr_valid = ch_bool(p.awvalid.impl());
        s.wr_resp_ready = ch_bool(p.bready.impl());
        // awprot/arprot：丢弃
    }

    static void master_out(MP &p, MSig &s) {
        p.arready <<= ch_bool(s.rd_req_ready.impl());
        p.rdata <<= ch_uint<DW>(s.rd_beat_data.impl());
        p.rresp <<= to_axi_resp(ch_uint<canonical::kRespWidth>(s.rd_beat_resp.impl()));
        p.rvalid <<= ch_bool(s.rd_beat_valid.impl());
        p.awready <<= ch_bool(s.wr_addr_ready.impl());
        p.bresp <<= to_axi_resp(ch_uint<canonical::kRespWidth>(s.wr_resp_resp.impl()));
        p.bvalid <<= ch_bool(s.wr_resp_valid.impl());
    }

    static ch_bool bad_rd(const MSig &s) {
        return ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl()) !=
               ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
    }
    static ch_bool bad_wr(const MSig &s) {
        return ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl()) !=
               ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
    }

    static void slave_in(SP &p, SSig &s) {
        s.rd_req_ready = ch_bool(p.arready.impl());
        s.rd_beat_data = ch_uint<DW>(p.rdata.impl());
        s.rd_beat_resp = ch_uint<canonical::kRespWidth>(p.rresp.impl());
        s.rd_beat_corrupt = ch_bool(false);  // tie：AXI4-Lite 无 corrupt 位
        s.rd_beat_id = ch_uint<1>(0_d);      // tie：无 id ⇒ 回显 0
        s.rd_beat_last = ch_bool(true);      // tie：单拍 ⇒ last=1
        s.rd_beat_valid = ch_bool(p.rvalid.impl());
        s.wr_addr_ready = ch_bool(p.awready.impl());
        s.wr_beat_ready = ch_bool(p.wready.impl());
        s.wr_resp_resp = ch_uint<canonical::kRespWidth>(p.bresp.impl());
        s.wr_resp_corrupt = ch_bool(false);
        s.wr_resp_id = ch_uint<1>(0_d);
        s.wr_resp_valid = ch_bool(p.bvalid.impl());
    }

    static void slave_out(SP &p, SSig &s) {
        p.araddr <<= ch_uint<AW>(s.rd_req_addr.impl());
        p.arsize <<= ch_uint<3>(s.rd_req_size.impl());
        p.arprot <<= ch_uint<3>(0_d);  // tie：canonical 无 prot ⇒ 0
        p.arvalid <<= ch_bool(s.rd_req_valid.impl());
        p.rready <<= ch_bool(s.rd_beat_ready.impl());
        p.awaddr <<= ch_uint<AW>(s.wr_addr_addr.impl());
        p.awsize <<= ch_uint<3>(s.wr_addr_size.impl());
        p.awprot <<= ch_uint<3>(0_d);
        p.awvalid <<= ch_bool(s.wr_addr_valid.impl());
        p.wdata <<= ch_uint<DW>(s.wr_beat_data.impl());
        p.wstrb <<= ch_uint<SW>(s.wr_beat_wstrb.impl());
        p.wvalid <<= ch_bool(s.wr_beat_valid.impl());
        p.bready <<= ch_bool(s.wr_resp_ready.impl());
    }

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

    template <unsigned W_SKID_DEPTH = 1>
    struct WSkid {
        using Beat = canonical::MemMappedWrBeat<DW, SW>;
        using Fifo = chlib::StreamFifoResult<Beat, W_SKID_DEPTH>;
        ch_stream<Beat> in;
        Fifo fifo;

        static ch_stream<Beat> make_in(MP &p) {
            Beat b;
            b.data = ch_uint<DW>(p.wdata.impl());
            b.wstrb = ch_uint<SW>(p.wstrb.impl());
            b.last = ch_bool(true);  // 单拍 ⇒ last=1
            ch_stream<Beat> s;
            s.payload = b;
            s.valid = ch_bool(p.wvalid.impl());
            return s;
        }

        explicit WSkid(MP &p, ch_bool rst_n)
            : in(make_in(p)),
              fifo(chlib::stream_fifo<Beat, W_SKID_DEPTH>(in, !rst_n)) {}

        void drive_core_in(MSig &s) {
            s.wr_beat_valid = ch_bool(fifo.pop_stream.valid.impl());
            s.wr_beat_data = ch_uint<DW>(fifo.pop_stream.payload.data.impl());
            s.wr_beat_wstrb = ch_uint<SW>(fifo.pop_stream.payload.wstrb.impl());
            s.wr_beat_last = ch_bool(fifo.pop_stream.payload.last.impl());
        }

        void connect_core_ready(MP &p, MSig &s) {
            chlib::stream_fifo_connect_ready(fifo, ch_bool(s.wr_beat_ready.impl()));
            p.wready <<= ch_bool(fifo.push_stream.ready.impl());
        }
    };
};

} // namespace ch::interconnect::proto

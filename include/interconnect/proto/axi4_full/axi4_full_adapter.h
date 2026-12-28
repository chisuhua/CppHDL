#pragma once
// ────────────────────────────────────────────────────────────────
// proto/axi4_full/axi4_full_adapter.h —— AXI4 Full ↔ MemMapped 适配器（L2）
//
// ADR-094 D1/D2（§6.3 G3 / §6.4 G4）：
//   · AW/W/B/AR/R 五通道；INCR/FIXED 多拍；`len/size/burst/id/wstrb` 转接；
//   · W 先于 AW 的 L2 skid（默认深度 1、可配；`rst_n` 必填 flush）；
//   · 运行期非法 burst（WRAP/3）或窄传（size != log2(DW/8)）由 master 侧 L2
//     拦截 ⇒ 读 `len+1` 拍 SlaveErr（末拍 last、ID 回显）；写排空至 wlast 后
//     保持型 wr_resp SlaveErr（不发总线事务）；
//   · slave 侧：窄传 ⇒ 同型 SlaveErr；`awprot/arprot` 在 Ports 但丢弃；
//     slave 输出侧 `awprot/arprot` tie 0。
//   · 本适配器不引用旧 `include/axi4/**` 引擎/旧方言。
// 字段契约表：.rddf/checks/interconnect-adapter-field-contracts.md
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_full/axi4_full_ports.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::select;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct Axi4FullAdapter {
    using MP = Axi4FullMasterPorts<AW, IDW, DW, SW>;
    using SP = Axi4FullSlavePorts<AW, IDW, DW, SW>;
    static_assert(Axi4FullPortContract<MP>::ok);
    static_assert(Axi4FullPortContract<SP>::ok);
    using MSig = canonical::MemMappedMasterSignals<AW, IDW, DW, SW>;
    using SSig = canonical::MemMappedSlaveSignals<AW, IDW, DW, SW>;

    static constexpr unsigned log2_sw() {
        unsigned n = SW, v = 0;
        while (n > 1) { n >>= 1; ++v; }
        return v;
    }
    static constexpr unsigned kLog2SW = log2_sw();

    // canonical 3-bit resp → AXI 2-bit（0..3 数值直通；4=Retry/5=Denied ⇒ SlaveErr=2）
    static ch_uint<2> to_axi_resp(ch_uint<canonical::kRespWidth> r) {
        // ⚠️ **3→2 MUST 显式截断**（同 Lite 适配器）：`ch_uint<2>(r.impl())` 命中的是
        //   `explicit ch_uint(lnodeimpl *)`（**包节点**、**不截断**）⇒ mux 分支宽度不一致
        //   ⇒ ⇒ 产物面 `WIDTHEXPAND` / `WIDTHTRUNC`（Verilator lint 红）。
        ch_uint<2> low = ch::core::bits<1, 0>(r);
        return select(ch_uint<canonical::kRespWidth>(r.impl()) <
                          ch_uint<canonical::kRespWidth>(4_d),
                      low, ch_uint<2>(2_d));
    }

    // ── master 侧（协议 master → canonical master → Core）──
    static void master_in(MP &p, MSig &s) {
        s.rd_req_addr = ch_uint<AW>(p.araddr.impl());
        s.rd_req_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet);  // 生成：AXI 读=Get
        s.rd_req_size = ch_uint<canonical::kSizeWidth>(p.arsize.impl());
        s.rd_req_len = ch_uint<canonical::kLenWidth>(p.arlen.impl());
        s.rd_req_burst = ch_uint<canonical::kBurstWidth>(p.arburst.impl());
        s.rd_req_id = ch_uint<IDW>(p.arid.impl());
        s.rd_req_valid = ch_bool(p.arvalid.impl());
        s.rd_beat_ready = ch_bool(p.rready.impl());
        s.wr_addr_addr = ch_uint<AW>(p.awaddr.impl());
        s.wr_addr_opcode = ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull);  // 生成：AXI 写=PutFull
        s.wr_addr_size = ch_uint<canonical::kSizeWidth>(p.awsize.impl());
        s.wr_addr_len = ch_uint<canonical::kLenWidth>(p.awlen.impl());
        s.wr_addr_burst = ch_uint<canonical::kBurstWidth>(p.awburst.impl());
        s.wr_addr_id = ch_uint<IDW>(p.awid.impl());
        s.wr_addr_valid = ch_bool(p.awvalid.impl());
        s.wr_resp_ready = ch_bool(p.bready.impl());
        // awprot/arprot：丢弃（canonical 无 prot 字段；字段契约表登记）
    }

    static void master_out(MP &p, MSig &s) {
        p.arready <<= ch_bool(s.rd_req_ready.impl());
        p.rid <<= ch_uint<IDW>(s.rd_beat_id.impl());
        p.rdata <<= ch_uint<DW>(s.rd_beat_data.impl());
        p.rresp <<= to_axi_resp(ch_uint<canonical::kRespWidth>(s.rd_beat_resp.impl()));
        p.rlast <<= ch_bool(s.rd_beat_last.impl());
        p.rvalid <<= ch_bool(s.rd_beat_valid.impl());
        p.awready <<= ch_bool(s.wr_addr_ready.impl());
        p.bid <<= ch_uint<IDW>(s.wr_resp_id.impl());
        p.bresp <<= to_axi_resp(ch_uint<canonical::kRespWidth>(s.wr_resp_resp.impl()));
        p.bvalid <<= ch_bool(s.wr_resp_valid.impl());
    }

    // master 侧运行期非法条件（在 raw 的 valid 有效时由门内与 valid 相与）
    static ch_bool bad_rd(const MSig &s) {
        ch_uint<canonical::kBurstWidth> b(s.rd_req_burst.impl());
        ch_bool illegal_burst =
            (b != ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr)) &
            (b != ch_uint<canonical::kBurstWidth>(canonical::kBurstFixed));
        ch_bool bad_size =
            ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl()) !=
            ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
        return illegal_burst | bad_size;
    }

    static ch_bool bad_wr(const MSig &s) {
        ch_uint<canonical::kBurstWidth> b(s.wr_addr_burst.impl());
        ch_bool illegal_burst =
            (b != ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr)) &
            (b != ch_uint<canonical::kBurstWidth>(canonical::kBurstFixed));
        ch_bool bad_size =
            ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl()) !=
            ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
        return illegal_burst | bad_size;
    }

    // ── slave 侧（canonical slave ← Core；L2 充当 AXI4 slave master 端）──
    static void slave_in(SP &p, SSig &s) {
        s.rd_req_ready = ch_bool(p.arready.impl());
        s.rd_beat_data = ch_uint<DW>(p.rdata.impl());
        s.rd_beat_resp = ch_uint<canonical::kRespWidth>(p.rresp.impl());
        s.rd_beat_corrupt = ch_bool(false);  // tie：AXI4 无 corrupt 位
        s.rd_beat_id = ch_uint<IDW>(p.rid.impl());
        s.rd_beat_last = ch_bool(p.rlast.impl());
        s.rd_beat_valid = ch_bool(p.rvalid.impl());
        s.wr_addr_ready = ch_bool(p.awready.impl());
        s.wr_beat_ready = ch_bool(p.wready.impl());
        s.wr_resp_resp = ch_uint<canonical::kRespWidth>(p.bresp.impl());
        s.wr_resp_corrupt = ch_bool(false);  // tie：AXI4 无 corrupt 位
        s.wr_resp_id = ch_uint<IDW>(p.bid.impl());
        s.wr_resp_valid = ch_bool(p.bvalid.impl());
    }

    static void slave_out(SP &p, SSig &s) {
        p.arid <<= ch_uint<IDW>(s.rd_req_id.impl());
        p.araddr <<= ch_uint<AW>(s.rd_req_addr.impl());
        p.arlen <<= ch_uint<8>(s.rd_req_len.impl());
        p.arsize <<= ch_uint<3>(s.rd_req_size.impl());
        p.arburst <<= ch_uint<2>(s.rd_req_burst.impl());
        p.arprot <<= ch_uint<3>(0_d);  // tie：canonical 无 prot ⇒ 3'b000
        p.arvalid <<= ch_bool(s.rd_req_valid.impl());
        p.rready <<= ch_bool(s.rd_beat_ready.impl());
        p.awid <<= ch_uint<IDW>(s.wr_addr_id.impl());
        p.awaddr <<= ch_uint<AW>(s.wr_addr_addr.impl());
        p.awlen <<= ch_uint<8>(s.wr_addr_len.impl());
        p.awsize <<= ch_uint<3>(s.wr_addr_size.impl());
        p.awburst <<= ch_uint<2>(s.wr_addr_burst.impl());
        p.awprot <<= ch_uint<3>(0_d);  // tie：canonical 无 prot ⇒ 3'b000
        p.awvalid <<= ch_bool(s.wr_addr_valid.impl());
        p.wdata <<= ch_uint<DW>(s.wr_beat_data.impl());
        p.wstrb <<= ch_uint<SW>(s.wr_beat_wstrb.impl());
        p.wlast <<= ch_bool(s.wr_beat_last.impl());
        p.wvalid <<= ch_bool(s.wr_beat_valid.impl());
        p.bready <<= ch_bool(s.wr_resp_ready.impl());
    }

    // slave 侧非法条件（canonical slave 请求来自 Core）：逐拍窄传 size != log2(DW/8)
    static ch_bool slave_bad_rd(const SSig &s) {
        return ch_uint<canonical::kSizeWidth>(s.rd_req_size.impl()) !=
               ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
    }
    static ch_bool slave_bad_wr(const SSig &s) {
        return ch_uint<canonical::kSizeWidth>(s.wr_addr_size.impl()) !=
               ch_uint<canonical::kSizeWidth>(static_cast<uint64_t>(kLog2SW));
    }

    // W 先于 AW 的 L2 skid（`rst_n` 必填、无默认值；复位同步 flush）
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
            b.last = ch_bool(p.wlast.impl());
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

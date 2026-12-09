#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_full.h —— ADR-088 stream 产品线：Full 腿适配器
//
// `FullAdapter` 把「有对应成员 + `impl()` + 可赋值」的**任意 Full 腿端口集**（完整
// `FullMasterPorts`/`FullSlavePorts` 结构体，或核的**缩形** D/I 腿）归一到
// `FullMasterSignals`/`FullSlaveSignals`，供 `EngineMS::build` 消费。
//
// ⚠️ **时序铁律**（同 `LiteAdapter` · `stream_interconnect_lite.h:115-119`）：
//    signals 成员是普通 `ch_uint`/`ch_bool`，其 `=` 是**节点 rebind**（非端口驱动）；
//    引擎 `build` 内会 rebind signals ⇒ input 侧（`fs.x = lp.x.impl()`）MUST 在 build 前；
//    output 侧（`lp.x <<= fs.x.impl()`）MUST 在 build 后。
//
// ⚠️ **与 LiteAdapter 的差异**：Full 腿的 **len/size/burst/ID 是转接不是 tie**
//    （误 tie `ar_len=0` ⇒ 4-beat 行填充退化 ⇒ 挂死级）。仅当某字段在 LP 中**不存在**
//    （缩形腿缺字段）时才给契约 tie 常量：
//      · 缺 `awid/arid/wid`        ⇒ 0（无事务 ID 的 master）
//      · 缺 `bready`（master 侧）  ⇒ **1**（write-through · 引擎写侧 `act` 只在
//                                    `b_fire=act&bvalid&bready` 清 ⇒ tie 0 永久锁死）
//      · 缺 `bid/bresp/bvalid/rid` ⇒ 悬空（无 B/R-ID 通道的 IP 不消费）
//      · `awprot/arprot`（Ports 无此字段）⇒ 0（引擎对 prot 有 `if constexpr(requires)` 守卫
//                                    · `stream_interconnect_s6.h:152,345` · 无消费者 ⇒ 语义无损）
//    其余缺省 len/size/burst ⇒ 单拍默认（`awlen/arlen=0` · `size=DW/8 编码` · `burst=INCR`），
//    仅对**确无该通道**的缩形腿生效（真 D/I 腿均自带 len/size/burst，走转接分支）。
//
// **异构腿机制**（ADR-088 D4）：每字段 `if constexpr (requires { lp.x; })` 守卫 ⇒
// 完整结构体腿与缩形腿同一模板；删任一守卫 ⇒ 对缩形腿编译红（= 该守卫的判别力自证）。
//
// 关联：ADR-088 D4（逐字段契约）· ADR-087 D3（端口结构体）· 设计
// `docs/architecture/stream-bus-product-line-design.md` §3。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "axi4/stream_interconnect_lite.h"  // FullMasterSignals / FullSlaveSignals 同处

namespace axi4 {

using namespace ch::core;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct FullAdapter {
    static constexpr ch_uint<2> kIncr() { return ch_uint<2>(1_d); }
    static constexpr ch_uint<3> kSizeFull() {
        // ARSIZE/AWSIZE = log2(DW/8)（全宽传输）
        return ch_uint<3>(static_cast<uint64_t>([] { unsigned w = DW / 8, r = 0; while (w > 1) { w >>= 1; ++r; } return r; }()));
    }

    // ── master 输入侧（引擎读；build 前）──────────────────────────────
    template <typename LP>
    static void master_in(LP &lp, FullMasterSignals<AW, IDW, DW, NB> &fs) {
        fs.awaddr = ch_uint<AW>(lp.awaddr.impl());
        if constexpr (requires { lp.awid; }) fs.awid = ch_uint<IDW>(lp.awid.impl());
        else fs.awid = ch_uint<IDW>(0_d);
        if constexpr (requires { lp.awlen; }) fs.awlen = ch_uint<4>(lp.awlen.impl());
        else fs.awlen = ch_uint<4>(0_d);
        if constexpr (requires { lp.awsize; }) fs.awsize = ch_uint<3>(lp.awsize.impl());
        else fs.awsize = kSizeFull();
        if constexpr (requires { lp.awburst; }) fs.awburst = ch_uint<2>(lp.awburst.impl());
        else fs.awburst = kIncr();
        if constexpr (requires { lp.awprot; }) fs.awprot = ch_uint<3>(lp.awprot.impl());
        else fs.awprot = ch_uint<3>(0_d);
        fs.awvalid = ch_bool(lp.awvalid.impl());

        fs.wdata = ch_uint<DW>(lp.wdata.impl());
        if constexpr (requires { lp.wid; }) fs.wid = ch_uint<IDW>(lp.wid.impl());
        else fs.wid = ch_uint<IDW>(0_d);
        fs.wstrb = ch_uint<NB>(lp.wstrb.impl());
        fs.wlast = ch_bool(lp.wlast.impl());
        fs.wvalid = ch_bool(lp.wvalid.impl());

        if constexpr (requires { lp.bready; }) fs.bready = ch_bool(lp.bready.impl());
        else fs.bready = ch_bool(true);  // write-through D-L1：MUST tie 1（否则 act 锁死）

        fs.araddr = ch_uint<AW>(lp.araddr.impl());
        if constexpr (requires { lp.arid; }) fs.arid = ch_uint<IDW>(lp.arid.impl());
        else fs.arid = ch_uint<IDW>(0_d);
        if constexpr (requires { lp.arlen; }) fs.arlen = ch_uint<4>(lp.arlen.impl());
        else fs.arlen = ch_uint<4>(0_d);
        if constexpr (requires { lp.arsize; }) fs.arsize = ch_uint<3>(lp.arsize.impl());
        else fs.arsize = kSizeFull();
        if constexpr (requires { lp.arburst; }) fs.arburst = ch_uint<2>(lp.arburst.impl());
        else fs.arburst = kIncr();
        if constexpr (requires { lp.arprot; }) fs.arprot = ch_uint<3>(lp.arprot.impl());
        else fs.arprot = ch_uint<3>(0_d);
        fs.arvalid = ch_bool(lp.arvalid.impl());
        fs.rready = ch_bool(lp.rready.impl());
    }

    // ── master 输出侧（引擎写；build 后）──────────────────────────────
    template <typename LP>
    static void master_out(LP &lp, FullMasterSignals<AW, IDW, DW, NB> &fs) {
        lp.awready <<= ch_bool(fs.awready.impl());
        lp.wready <<= ch_bool(fs.wready.impl());
        if constexpr (requires { lp.bid; }) lp.bid <<= ch_uint<IDW>(fs.bid.impl());
        if constexpr (requires { lp.bresp; }) lp.bresp <<= ch_uint<2>(fs.bresp.impl());
        if constexpr (requires { lp.bvalid; }) lp.bvalid <<= ch_bool(fs.bvalid.impl());
        lp.arready <<= ch_bool(fs.arready.impl());
        lp.rdata <<= ch_uint<DW>(fs.rdata.impl());
        if constexpr (requires { lp.rid; }) lp.rid <<= ch_uint<IDW>(fs.rid.impl());
        lp.rresp <<= ch_uint<2>(fs.rresp.impl());
        lp.rlast <<= ch_bool(fs.rlast.impl());
        lp.rvalid <<= ch_bool(fs.rvalid.impl());
    }

    // ── slave 输入侧（引擎读；build 前）───────────────────────────────
    template <typename LP>
    static void slave_in(LP &lp, FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        fs.awready = ch_bool(lp.awready.impl());
        fs.wready = ch_bool(lp.wready.impl());
        if constexpr (requires { lp.bid; }) fs.bid = ch_uint<IDW>(lp.bid.impl());
        else fs.bid = ch_uint<IDW>(0_d);
        fs.bresp = ch_uint<2>(lp.bresp.impl());
        fs.bvalid = ch_bool(lp.bvalid.impl());
        fs.arready = ch_bool(lp.arready.impl());
        fs.rdata = ch_uint<DW>(lp.rdata.impl());
        if constexpr (requires { lp.rid; }) fs.rid = ch_uint<IDW>(lp.rid.impl());
        else fs.rid = ch_uint<IDW>(0_d);
        fs.rresp = ch_uint<2>(lp.rresp.impl());
        fs.rlast = ch_bool(lp.rlast.impl());
        fs.rvalid = ch_bool(lp.rvalid.impl());
    }

    // ── slave 输出侧（引擎写；build 后）───────────────────────────────
    template <typename LP>
    static void slave_out(LP &lp, FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        lp.awaddr <<= ch_uint<AW>(fs.awaddr.impl());
        if constexpr (requires { lp.awid; }) lp.awid <<= ch_uint<IDW>(fs.awid.impl());
        lp.awlen <<= ch_uint<4>(fs.awlen.impl());
        lp.awsize <<= ch_uint<3>(fs.awsize.impl());
        lp.awburst <<= ch_uint<2>(fs.awburst.impl());
        if constexpr (requires { lp.awprot; }) lp.awprot <<= ch_uint<3>(fs.awprot.impl());
        lp.awvalid <<= ch_bool(fs.awvalid.impl());
        lp.wdata <<= ch_uint<DW>(fs.wdata.impl());
        if constexpr (requires { lp.wid; }) lp.wid <<= ch_uint<IDW>(fs.wid.impl());
        lp.wstrb <<= ch_uint<NB>(fs.wstrb.impl());
        lp.wlast <<= ch_bool(fs.wlast.impl());
        lp.wvalid <<= ch_bool(fs.wvalid.impl());
        lp.bready <<= ch_bool(fs.bready.impl());
        lp.araddr <<= ch_uint<AW>(fs.araddr.impl());
        if constexpr (requires { lp.arid; }) lp.arid <<= ch_uint<IDW>(fs.arid.impl());
        lp.arlen <<= ch_uint<4>(fs.arlen.impl());
        lp.arsize <<= ch_uint<3>(fs.arsize.impl());
        lp.arburst <<= ch_uint<2>(fs.arburst.impl());
        if constexpr (requires { lp.arprot; }) lp.arprot <<= ch_uint<3>(fs.arprot.impl());
        lp.arvalid <<= ch_bool(fs.arvalid.impl());
        lp.rready <<= ch_bool(fs.rready.impl());
    }
};

}  // namespace axi4

#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect_lite.h —— Lite 回填（ADR-087 D1.1 / P4）
//
// Lite = AXI4-Lite（19 根/face，无 burst/id/last，单拍）。按 D1.1：
//   **事务抽象由 Full 定义** ⇒ 复用 EngineMS（Full 5 平面），Lite 通过 adapter 把 19 根端口
//   映射成 Full signals 的**普通信号**（`signals` · Ports 30 字段 + `awprot/arprot` = 32），缺字段给常量：id=0 · len=0 · size=按数据宽 ·
//   burst=INCR · **last 恒 1**（单拍 ⇒ 引擎「等 last」退化为单拍释放）。
//
// EngineMS 接受「有对应成员 + impl() + 可赋值」的对象：FullMasterPorts（端口）与
// FullMasterSignals（普通信号）都满足 ⇒ adapter 建 FullMasterSignals 再交 EngineMS。
//
// 引擎 = 类模板（非 Component · D3.1）；端口面 = Lite 端口结构体（D3）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "axi4/stream_interconnect_s6.h"
#include <array>

namespace axi4 {

using namespace ch::core;

// ── Lite 窗口描述符（AxiLiteMapWindow：带 `target` 字段 ⇒ 与 Full 的「下标==从口」不同 · design.md §4）──
// decode(addr) ⇒ 命中窗口的 target（slave 索引或 kErr）；未命中任何窗口 ⇒ N（= ERR 档）。
// ⚠️ target 可指向 ERR（kErr）⇒ 引擎侧应视作「不路由 / 自应答」；本描述符把「target >= S」统一归为 ERR 档。
//   ⚠ B3：类作用域接入窗口守卫（复用 interconnect_common 的溢出安全判据；AxiLiteMapWindow → AxiAddrWindow 转换）。
template <typename LiteMap>
constexpr bool lite_windows_valid() {
    constexpr unsigned N = sizeof(LiteMap::windows) / sizeof(LiteMap::windows[0]);
    for (unsigned i = 0; i < N; ++i) {
        AxiAddrWindow w{LiteMap::windows[i].base, LiteMap::windows[i].size};
        if (!axi_window_is_valid(w)) return false;
        if (!axi_window_fits(w, 32u)) return false;
    }
    return true;
}
template <typename LiteMap, unsigned S>
struct LiteWindowDesc {
    static constexpr unsigned Nw = sizeof(LiteMap::windows) / sizeof(LiteMap::windows[0]);
    static_assert(Nw >= 1, "至少一个窗口");
    static_assert(axi_windows_non_overlapping(LiteMap::windows), "axi-window-overlap-guard: 地址窗口表两两不重叠");
    static_assert(lite_windows_valid<LiteMap>(), "axi-window-single-guard: 每个窗口合法且落在 32 位地址域");
    ch_uint<32> decode(ch_uint<32> addr) const {
        ch_uint<32> hit = ch_uint<32>(S);  // 默认 ERR
        constexpr unsigned N = sizeof(LiteMap::windows) / sizeof(LiteMap::windows[0]);
        for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
            const auto &w = LiteMap::windows[i];
            const uint32_t mask = static_cast<uint32_t>(~(w.size - 1));
            const uint32_t base = static_cast<uint32_t>(w.base);
            ch_bool in = ((addr & ch_uint<32>(mask)) == ch_uint<32>(base));
            // target >= S（含 kErr）⇒ 用 S 表示 ERR 档（引擎按未映射处理）
            ch_uint<32> tgt = (w.target >= S) ? ch_uint<32>(S) : ch_uint<32>(static_cast<uint64_t>(w.target));
            hit = select(in, tgt, hit);
        }
        return hit;
    }
};

// ── Lite 端口结构体（19 根/face）──
template <unsigned AW, unsigned DW, unsigned NB>
struct LiteMasterPorts {
    ch_in<ch_uint<AW>> awaddr; ch_in<ch_uint<3>> awprot; ch_in<ch_bool> awvalid; ch_out<ch_bool> awready;
    ch_in<ch_uint<DW>> wdata;  ch_in<ch_uint<NB>> wstrb; ch_in<ch_bool> wvalid; ch_out<ch_bool> wready;
    ch_out<ch_uint<2>> bresp;  ch_out<ch_bool> bvalid;  ch_in<ch_bool> bready;
    ch_in<ch_uint<AW>> araddr; ch_in<ch_uint<3>> arprot; ch_in<ch_bool> arvalid; ch_out<ch_bool> arready;
    ch_out<ch_uint<DW>> rdata; ch_out<ch_uint<2>> rresp; ch_out<ch_bool> rvalid;  ch_in<ch_bool> rready;

    explicit LiteMasterPorts(const std::string &p)
        : awaddr{p + "awaddr"}, awprot{p + "awprot"}, awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wvalid{p + "wvalid"}, wready{p + "wready"},
          bresp{p + "bresp"}, bvalid{p + "bvalid"}, bready{p + "bready"},
          araddr{p + "araddr"}, arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

template <unsigned AW, unsigned DW, unsigned NB>
struct LiteSlavePorts {
    ch_out<ch_uint<AW>> awaddr; ch_out<ch_uint<3>> awprot; ch_out<ch_bool> awvalid; ch_in<ch_bool> awready;
    ch_out<ch_uint<DW>> wdata;  ch_out<ch_uint<NB>> wstrb; ch_out<ch_bool> wvalid; ch_in<ch_bool> wready;
    ch_in<ch_uint<2>> bresp;    ch_in<ch_bool> bvalid;     ch_out<ch_bool> bready;
    ch_out<ch_uint<AW>> araddr; ch_out<ch_uint<3>> arprot; ch_out<ch_bool> arvalid; ch_in<ch_bool> arready;
    ch_in<ch_uint<DW>> rdata;   ch_in<ch_uint<2>> rresp;   ch_in<ch_bool> rvalid;  ch_out<ch_bool> rready;

    explicit LiteSlavePorts(const std::string &p)
        : awaddr{p + "awaddr"}, awprot{p + "awprot"}, awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wvalid{p + "wvalid"}, wready{p + "wready"},
          bresp{p + "bresp"}, bvalid{p + "bvalid"}, bready{p + "bready"},
          araddr{p + "araddr"}, arprot{p + "arprot"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rresp{p + "rresp"}, rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

// ── Full 信号的普通成员（adapter 与 EngineMS 共用；成员名与 `FullMasterPorts` 的 **30 字段**对齐，
//    另含 `awprot/arprot` ⇒ **共 32 字段**；Ports 结构体无 prot · `FullAdapter` 对 prot tie 0）──
template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct FullMasterSignals {
    ch_uint<AW> awaddr; ch_uint<IDW> awid; ch_uint<4> awlen; ch_uint<3> awsize; ch_uint<2> awburst; ch_uint<3> awprot;
    ch_bool awvalid; ch_bool awready;
    ch_uint<DW> wdata; ch_uint<IDW> wid; ch_uint<NB> wstrb; ch_bool wlast; ch_bool wvalid; ch_bool wready;
    ch_uint<IDW> bid; ch_uint<2> bresp; ch_bool bvalid; ch_bool bready;
    ch_uint<AW> araddr; ch_uint<IDW> arid; ch_uint<4> arlen; ch_uint<3> arsize; ch_uint<2> arburst; ch_uint<3> arprot;
    ch_bool arvalid; ch_bool arready;
    ch_uint<DW> rdata; ch_uint<IDW> rid; ch_uint<2> rresp; ch_bool rlast; ch_bool rvalid; ch_bool rready;
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct FullSlaveSignals {
    ch_uint<AW> awaddr; ch_uint<IDW> awid; ch_uint<4> awlen; ch_uint<3> awsize; ch_uint<2> awburst; ch_uint<3> awprot;
    ch_bool awvalid; ch_bool awready;
    ch_uint<DW> wdata; ch_uint<IDW> wid; ch_uint<NB> wstrb; ch_bool wlast; ch_bool wvalid; ch_bool wready;
    ch_uint<IDW> bid; ch_uint<2> bresp; ch_bool bvalid; ch_bool bready;
    ch_uint<AW> araddr; ch_uint<IDW> arid; ch_uint<4> arlen; ch_uint<3> arsize; ch_uint<2> arburst; ch_uint<3> arprot;
    ch_bool arvalid; ch_bool arready;
    ch_uint<DW> rdata; ch_uint<IDW> rid; ch_uint<2> rresp; ch_bool rlast; ch_bool rvalid; ch_bool rready;
};

// ── adapter：Lite 端口 ↔ FullSignals ──
// ⚠️ 必须拆 **input（引擎 build 前）+ output（build 后）**：signals 成员是普通 `ch_uint/ch_bool`，
//    其 `=` 是**节点 rebind**（不是端口驱动）；引擎 build 内部写 `signals.xxx = ...` 会 rebind 到
//    新节点 ⇒ ⇒ 若 adapter 在 build 前读 `signals.xxx.impl()` 会取到旧节点 ⇒ 断开。
//    ⇒ input 侧（fs.xxx = lp.xxx）在 build 前；output 侧（lp.xxx <<= fs.xxx）在 build 后。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct LiteAdapter {
    static constexpr ch_uint<2> kIncr() { return ch_uint<2>(1_d); }

    // master 输入侧（引擎读；build 前）
    template <typename LP>
    static void master_in(LP &lp, FullMasterSignals<AW, IDW, DW, NB> &fs) {
        fs.awaddr = ch_uint<AW>(lp.awaddr.impl()); fs.awid = ch_uint<IDW>(0_d);
        fs.awlen = ch_uint<4>(0_d); fs.awsize = ch_uint<3>(3_d); fs.awburst = kIncr(); fs.awprot = ch_uint<3>(lp.awprot.impl());
        fs.awvalid = ch_bool(lp.awvalid.impl());
        fs.wdata = ch_uint<DW>(lp.wdata.impl()); fs.wid = ch_uint<IDW>(0_d);
        fs.wstrb = ch_uint<NB>(lp.wstrb.impl()); fs.wlast = ch_bool(true); fs.wvalid = ch_bool(lp.wvalid.impl());
        fs.bready = ch_bool(lp.bready.impl());
        fs.araddr = ch_uint<AW>(lp.araddr.impl()); fs.arid = ch_uint<IDW>(0_d);
        fs.arlen = ch_uint<4>(0_d); fs.arsize = ch_uint<3>(3_d); fs.arburst = kIncr(); fs.arprot = ch_uint<3>(lp.arprot.impl());
        fs.arvalid = ch_bool(lp.arvalid.impl());
        fs.rready = ch_bool(lp.rready.impl());
    }
    // master 输出侧（引擎写；build 后）
    template <typename LP>
    static void master_out(LP &lp, FullMasterSignals<AW, IDW, DW, NB> &fs) {
        lp.awready <<= ch_bool(fs.awready.impl());
        lp.wready <<= ch_bool(fs.wready.impl());
        lp.bresp <<= ch_uint<2>(fs.bresp.impl()); lp.bvalid <<= ch_bool(fs.bvalid.impl());
        lp.arready <<= ch_bool(fs.arready.impl());
        lp.rdata <<= ch_uint<DW>(fs.rdata.impl()); lp.rresp <<= ch_uint<2>(fs.rresp.impl());
        lp.rvalid <<= ch_bool(fs.rvalid.impl());
    }
    // slave 输入侧（引擎读；build 前）
    template <typename LP>
    static void slave_in(LP &lp, FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        fs.awready = ch_bool(lp.awready.impl());
        fs.wready = ch_bool(lp.wready.impl());
        fs.bid = ch_uint<IDW>(0_d);
        fs.bresp = ch_uint<2>(lp.bresp.impl()); fs.bvalid = ch_bool(lp.bvalid.impl());
        fs.arready = ch_bool(lp.arready.impl());
        fs.rdata = ch_uint<DW>(lp.rdata.impl()); fs.rid = ch_uint<IDW>(0_d);
        fs.rresp = ch_uint<2>(lp.rresp.impl()); fs.rlast = ch_bool(true);  // Lite 单拍
        fs.rvalid = ch_bool(lp.rvalid.impl());
    }
    // slave 输出侧（引擎写；build 后）
    template <typename LP>
    static void slave_out(LP &lp, FullSlaveSignals<AW, IDW, DW, NB> &fs) {
        lp.awaddr <<= ch_uint<AW>(fs.awaddr.impl()); lp.awprot <<= ch_uint<3>(fs.awprot.impl());
        lp.awvalid <<= ch_bool(fs.awvalid.impl());
        lp.wdata <<= ch_uint<DW>(fs.wdata.impl()); lp.wstrb <<= ch_uint<NB>(fs.wstrb.impl());
        lp.wvalid <<= ch_bool(fs.wvalid.impl());
        lp.bready <<= ch_bool(fs.bready.impl());
        lp.araddr <<= ch_uint<AW>(fs.araddr.impl()); lp.arprot <<= ch_uint<3>(fs.arprot.impl());
        lp.arvalid <<= ch_bool(fs.arvalid.impl());
        lp.rready <<= ch_bool(fs.rready.impl());
    }
};

}  // namespace axi4

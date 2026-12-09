#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect.h —— 通用 stream 组合式互连引擎（ADR-087 D1–D5）
//
// **一期 Full + Lite 都做**（D1.1「事务抽象由 Full 定义」：Lite 经 adapter 复用本引擎）。
//
// 分工（D3.1）：
//   · **引擎** `EngineMS<M,S,...>`（`stream_interconnect_s6.h`）= 类模板（**非 Component**）⇒ 数量参数化；
//   · **端口面** = 端口结构体（D3 形态）+ 薄 wrapper Component（**具体 (M,S)** 每产品一个）⇒ 每实例一行；
//   · 引擎在 wrapper 的 describe() 内被**内联组合**（不产生 module 边界）。
//
// 本文件提供：Full 端口结构体（D3）· 地址窗口描述符（FullWindowDesc）。
//   ⇒ 引擎本体在 `stream_interconnect_s6.h`（EngineMS）；Lite adapter 在 `stream_interconnect_lite.h`；
//     Full 腿 adapter 在 `stream_interconnect_full.h`（ADR-088）。
//   ✅ ERR 自应答（DECERR）已在引擎实现（compliance change · `err_aw`/`er_ar` 通道）：
//     未映射 ⇒ 写侧保持型 B / 读侧 `arlen+1` 拍逐拍 DECERR 末拍 rlast（判据 = fixtures err_*）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "component.h"
#include "axi4/interconnect_common.h"
#include <string>

namespace axi4 {

using namespace ch::core;

// ════════════════════════════════════════════════════════════════════════════
// 端口结构体（D3.2：每协议写一次；master / slave 各一，方向镜像）
// ════════════════════════════════════════════════════════════════════════════
template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct FullMasterPorts {
    ch_in<ch_uint<AW>> awaddr;
    ch_in<ch_uint<IDW>> awid;
    ch_in<ch_uint<4>> awlen;
    ch_in<ch_uint<3>> awsize;
    ch_in<ch_uint<2>> awburst;
    ch_in<ch_bool> awvalid;
    ch_out<ch_bool> awready;
    ch_in<ch_uint<DW>> wdata;
    ch_in<ch_uint<IDW>> wid;
    ch_in<ch_uint<NB>> wstrb;
    ch_in<ch_bool> wlast;
    ch_in<ch_bool> wvalid;
    ch_out<ch_bool> wready;
    ch_out<ch_uint<IDW>> bid;
    ch_out<ch_uint<2>> bresp;
    ch_out<ch_bool> bvalid;
    ch_in<ch_bool> bready;
    ch_in<ch_uint<AW>> araddr;
    ch_in<ch_uint<IDW>> arid;
    ch_in<ch_uint<4>> arlen;
    ch_in<ch_uint<3>> arsize;
    ch_in<ch_uint<2>> arburst;
    ch_in<ch_bool> arvalid;
    ch_out<ch_bool> arready;
    ch_out<ch_uint<DW>> rdata;
    ch_out<ch_uint<IDW>> rid;
    ch_out<ch_uint<2>> rresp;
    ch_out<ch_bool> rlast;
    ch_out<ch_bool> rvalid;
    ch_in<ch_bool> rready;

    explicit FullMasterPorts(const std::string &p)
        : awaddr{p + "awaddr"}, awid{p + "awid"}, awlen{p + "awlen"}, awsize{p + "awsize"},
          awburst{p + "awburst"}, awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wid{p + "wid"}, wstrb{p + "wstrb"},
          wlast{p + "wlast"}, wvalid{p + "wvalid"}, wready{p + "wready"},
          bid{p + "bid"}, bresp{p + "bresp"}, bvalid{p + "bvalid"}, bready{p + "bready"},
          araddr{p + "araddr"}, arid{p + "arid"}, arlen{p + "arlen"}, arsize{p + "arsize"},
          arburst{p + "arburst"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rid{p + "rid"}, rresp{p + "rresp"}, rlast{p + "rlast"},
          rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB>
struct FullSlavePorts {
    ch_out<ch_uint<AW>> awaddr;
    ch_out<ch_uint<IDW>> awid;
    ch_out<ch_uint<4>> awlen;
    ch_out<ch_uint<3>> awsize;
    ch_out<ch_uint<2>> awburst;
    ch_out<ch_bool> awvalid;
    ch_in<ch_bool> awready;
    ch_out<ch_uint<DW>> wdata;
    ch_out<ch_uint<IDW>> wid;
    ch_out<ch_uint<NB>> wstrb;
    ch_out<ch_bool> wlast;
    ch_out<ch_bool> wvalid;
    ch_in<ch_bool> wready;
    ch_in<ch_uint<IDW>> bid;
    ch_in<ch_uint<2>> bresp;
    ch_in<ch_bool> bvalid;
    ch_out<ch_bool> bready;
    ch_out<ch_uint<AW>> araddr;
    ch_out<ch_uint<IDW>> arid;
    ch_out<ch_uint<4>> arlen;
    ch_out<ch_uint<3>> arsize;
    ch_out<ch_uint<2>> arburst;
    ch_out<ch_bool> arvalid;
    ch_in<ch_bool> arready;
    ch_in<ch_uint<DW>> rdata;
    ch_in<ch_uint<IDW>> rid;
    ch_in<ch_uint<2>> rresp;
    ch_in<ch_bool> rlast;
    ch_in<ch_bool> rvalid;
    ch_out<ch_bool> rready;

    explicit FullSlavePorts(const std::string &p)
        : awaddr{p + "awaddr"}, awid{p + "awid"}, awlen{p + "awlen"}, awsize{p + "awsize"},
          awburst{p + "awburst"}, awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wid{p + "wid"}, wstrb{p + "wstrb"},
          wlast{p + "wlast"}, wvalid{p + "wvalid"}, wready{p + "wready"},
          bid{p + "bid"}, bresp{p + "bresp"}, bvalid{p + "bvalid"}, bready{p + "bready"},
          araddr{p + "araddr"}, arid{p + "arid"}, arlen{p + "arlen"}, arsize{p + "arsize"},
          arburst{p + "arburst"}, arvalid{p + "arvalid"}, arready{p + "arready"},
          rdata{p + "rdata"}, rid{p + "rid"}, rresp{p + "rresp"}, rlast{p + "rlast"},
          rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

// ════════════════════════════════════════════════════════════════════════════
// Full 地址窗口描述符（D4：地址→路由档，下标 == 从口下标）
//   ⚠ B3：编译期 Map 形态（镜像 LiteWindowDesc<LiteMap,S>）—— 窗口表 = FullMap::windows（static constexpr），
//     使类作用域 static_assert 能对「运行期不存在的编译期对象」求值。
// ════════════════════════════════════════════════════════════════════════════
template <typename FullMap>
constexpr bool full_windows_valid() {
    constexpr unsigned N = sizeof(FullMap::windows) / sizeof(FullMap::windows[0]);
    for (unsigned i = 0; i < N; ++i) {
        if (!axi_window_is_valid(FullMap::windows[i])) return false;
        if (!axi_window_fits(FullMap::windows[i], 32u)) return false;  // 32 位地址域
    }
    return true;
}

template <typename FullMap>
struct FullWindowDesc {
    static constexpr unsigned N = sizeof(FullMap::windows) / sizeof(FullMap::windows[0]);
    static_assert(N >= 1, "至少一个窗口");
    // 编译期守卫（复用 interconnect_common 的溢出安全判据；MUST NOT 手写 base+size）
    static_assert(axi_windows_non_overlapping(FullMap::windows),
                  "axi-window-overlap-guard: 地址窗口表两两不重叠");
    static_assert(full_windows_valid<FullMap>(),
                  "axi-window-single-guard: 每个窗口合法且落在 32 位地址域");
    // 命中判据（编译期窗口，运行期地址）：返回命中的从口下标，未命中 ⇒ N（= ERR 档）
    // ⚠️ addr 是 32 位 ⇒ 掩码/base MUST 也在 32 位域内比较（否则 32 vs 64 位宽不匹配）
    ch_uint<32> decode(ch_uint<32> addr) const {
        ch_uint<32> hit = ch_uint<32>(N);  // 默认 ERR
        // 从后往前覆盖（先命中者生效由类作用域 static_assert 保证窗口不重叠）
        for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
            const auto &w = FullMap::windows[i];
            const uint32_t mask = static_cast<uint32_t>(~(w.size - 1));
            const uint32_t base = static_cast<uint32_t>(w.base);
            ch_bool in = ((addr & ch_uint<32>(mask)) == ch_uint<32>(base));
            hit = select(in, ch_uint<32>(static_cast<uint64_t>(i)), hit);
        }
        return hit;
    }
};


}  // namespace axi4

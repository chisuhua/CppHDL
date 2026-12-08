#pragma once
// ────────────────────────────────────────────────────────────────
// stream_interconnect.h —— 通用 stream 组合式互连引擎（ADR-087 D1–D5）
//
// **一期只做 Full 侧**（D1.1「事务抽象由 Full 定义」）：Lite 回填在 P4。
//
// 分工（D3.1）：
//   · **引擎** StreamInterconnectEngine<M,S,Desc> = 类模板（**非 Component**）⇒ 数量参数化；
//   · **端口面** = 端口结构体（D3 形态）+ 薄 wrapper Component（**具体 (M,S)** 每产品一个）⇒ 每实例一行；
//   · 引擎在 wrapper 的 describe() 内被**内联组合**（不产生 module 边界）。
//
// ⚠️ 本文件 P3 **分阶段**实现：当前 = 端口结构体 + 描述符 + 引擎类模板骨架（可编译 + 可发 Verilog）。
//    5 平面的完整路由（命令 live-until-locked / 数据握手锁存 / per-slave 门控 / ERR / ID 回显）逐平面补齐。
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
// ════════════════════════════════════════════════════════════════════════════
template <unsigned N>
struct FullWindowDesc {
    AxiAddrWindow windows[N];
    // 命中判据（编译期窗口，运行期地址）：返回命中的从口下标，未命中 ⇒ N（= ERR 档）
    // ⚠️ addr 是 32 位 ⇒ 掩码/base MUST 也在 32 位域内比较（否则 32 vs 64 位宽不匹配）
    ch_uint<32> decode(ch_uint<32> addr) const {
        static_assert(N >= 1, "至少一个窗口");
        ch_uint<32> hit = ch_uint<32>(N);  // 默认 ERR
        // 从后往前覆盖（先命中者生效由调用方保证窗口不重叠，ADR-081 守卫）
        for (int i = static_cast<int>(N) - 1; i >= 0; --i) {
            const auto &w = windows[i];
            const uint32_t mask = static_cast<uint32_t>(~(w.size - 1));
            const uint32_t base = static_cast<uint32_t>(w.base);
            ch_bool in = ((addr & ch_uint<32>(mask)) == ch_uint<32>(base));
            hit = select(in, ch_uint<32>(static_cast<uint64_t>(i)), hit);
        }
        return hit;
    }
};

// ════════════════════════════════════════════════════════════════════════════
// 通用引擎（类模板，**非 Component** · D5）
//   ⚠️ P3 骨架阶段：当前 build() 只做**端口存在性 + tie-off**，验证 D3 端口面在 Full
//      协议下可编译 + 可发 Verilog。5 平面路由（命令 live-until-locked / 数据握手锁存 /
//      per-slave 门控 / ERR / ID 回显）在后续阶段逐平面填入 build()。
// ════════════════════════════════════════════════════════════════════════════
template <unsigned M, unsigned S, typename Desc>
class StreamInterconnectEngine {
    // ⚠️ 窗口 static_assert 落**类作用域**（D2 / T4.1：函数模板里会静默失效）
    static_assert(M >= 1, "M MUST >= 1");
    static_assert(S >= 1, "S MUST >= 1");

public:
    // build：在包装 wrapper 的 describe() 内联组合。接收 master/slave 端口结构体的
    // std::array（引用），把内部 stream 组合接到端口上。
    template <typename MasterArr, typename SlaveArr>
    static void build(MasterArr &m, SlaveArr &s, const Desc &desc) {
        (void)desc;
        // ── P3 骨架：tie-off（所有 master 响应置 0，slave 请求置 0）──
        //    完整 5 平面路由在后续阶段替换这一段。
        for (unsigned i = 0; i < M; ++i) {
            auto &p = *m[i];
            p.awready = ch_bool(false);
            p.wready = ch_bool(false);
            p.bid = ch_uint<2>(0_d);
            p.bresp = ch_uint<2>(0_d);
            p.bvalid = ch_bool(false);
            p.arready = ch_bool(false);
            p.rdata = ch_uint<64>(0_d);
            p.rid = ch_uint<2>(0_d);
            p.rresp = ch_uint<2>(0_d);
            p.rlast = ch_bool(false);
            p.rvalid = ch_bool(false);
        }
        for (unsigned j = 0; j < S; ++j) {
            auto &p = *s[j];
            p.awvalid = ch_bool(false);
            p.awaddr = ch_uint<32>(0_d);
            p.awid = ch_uint<2>(0_d);
            p.awlen = ch_uint<4>(0_d);
            p.awsize = ch_uint<3>(0_d);
            p.awburst = ch_uint<2>(0_d);
            p.wvalid = ch_bool(false);
            p.wdata = ch_uint<64>(0_d);
            p.wid = ch_uint<2>(0_d);
            p.wstrb = ch_uint<8>(0_d);
            p.wlast = ch_bool(false);
            p.bready = ch_bool(false);
            p.arvalid = ch_bool(false);
            p.araddr = ch_uint<32>(0_d);
            p.arid = ch_uint<2>(0_d);
            p.arlen = ch_uint<4>(0_d);
            p.arsize = ch_uint<3>(0_d);
            p.arburst = ch_uint<2>(0_d);
            p.rready = ch_bool(false);
        }
    }
};

}  // namespace axi4

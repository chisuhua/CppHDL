#pragma once
// ────────────────────────────────────────────────────────────────
// fixture：端口结构体形态（ADR-087 D3 · Spike B2 写法的落盘参照）
//
// 形态：struct 里装**真** ch_in / ch_out 成员，构造时接名字前缀 ⇒
//       端口名 = 实例前缀 + 成员名（例：prefix "m0_" + member "awaddr" ⇒ "m0_awaddr"）。
//
// ⚠️ 本文件是 **P1 的 self-test fixture + P3 的形态参照**，不是产品代码、不进构建。
//    护栏（verify_port_naming 等）在 self-test 时把它复制到临时 root 的 include/ 下测试识别。
// ────────────────────────────────────────────────────────────────
#include <string>
#include "ch.hpp"

using namespace ch::core;

template <unsigned AW, unsigned DW>
struct LiteMasterPorts {
    ch_in<ch_uint<AW>> awaddr;
    ch_in<ch_bool>     awvalid;
    ch_out<ch_bool>    awready;
    ch_in<ch_uint<DW>> wdata;
    ch_in<ch_bool>     wvalid;
    ch_out<ch_bool>    wready;
    ch_out<ch_uint<DW>> rdata;
    ch_out<ch_bool>    rvalid;
    ch_in<ch_bool>     rready;

    explicit LiteMasterPorts(const std::string &prefix)
        : awaddr{prefix + "awaddr"}, awvalid{prefix + "awvalid"}, awready{prefix + "awready"},
          wdata{prefix + "wdata"},   wvalid{prefix + "wvalid"},   wready{prefix + "wready"},
          rdata{prefix + "rdata"},   rvalid{prefix + "rvalid"},   rready{prefix + "rready"} {}
};

// 别名（D3.1 的常见写法：模板 + using）—— 分析器 MUST 能解这层别名
using LiteM = LiteMasterPorts<32, 32>;

#pragma once
// ────────────────────────────────────────────────────────────────
// proto/apb/apb_ports.h —— APB 端口面（新通用层）
//
// ADR-094 D2 表：APB 归 MemMapped 单拍（共享总线）。
// 端口结构体位于宿主 `__io`；叶子全 ch_in/ch_out；`rst_n` 留在 wrapper 根级。
// `ApbMasterPorts` = L2 的 master 侧（外部 APB master 驱动本适配器）；
// `ApbSlavePorts`  = L2 的 slave 侧（本适配器驱动外部 APB slave）。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

template <unsigned AW, unsigned DW, unsigned SW>
struct ApbMasterPorts {
    // 外部 APB master → 本适配器（本适配器充当 APB slave）
    ch_in<ch_bool> psel;
    ch_in<ch_bool> penable;
    ch_in<ch_bool> pwrite;
    ch_in<ch_uint<AW>> paddr;
    ch_in<ch_uint<DW>> pwdata;
    ch_in<ch_uint<SW>> pstrb;
    ch_out<ch_uint<DW>> prdata;
    ch_out<ch_bool> pready;
    ch_out<ch_bool> pslverr;

    explicit ApbMasterPorts(const std::string &p)
        : psel{p + "psel"}, penable{p + "penable"}, pwrite{p + "pwrite"},
          paddr{p + "paddr"}, pwdata{p + "pwdata"}, pstrb{p + "pstrb"},
          prdata{p + "prdata"}, pready{p + "pready"}, pslverr{p + "pslverr"} {}
};

template <unsigned AW, unsigned DW, unsigned SW>
struct ApbSlavePorts {
    // 本适配器 → 外部 APB slave（本适配器充当 APB master）
    ch_out<ch_bool> psel;
    ch_out<ch_bool> penable;
    ch_out<ch_bool> pwrite;
    ch_out<ch_uint<AW>> paddr;
    ch_out<ch_uint<DW>> pwdata;
    ch_out<ch_uint<SW>> pstrb;
    ch_in<ch_uint<DW>> prdata;
    ch_in<ch_bool> pready;
    ch_in<ch_bool> pslverr;

    explicit ApbSlavePorts(const std::string &p)
        : psel{p + "psel"}, penable{p + "penable"}, pwrite{p + "pwrite"},
          paddr{p + "paddr"}, pwdata{p + "pwdata"}, pstrb{p + "pstrb"},
          prdata{p + "prdata"}, pready{p + "pready"}, pslverr{p + "pslverr"} {}
};

} // namespace ch::interconnect::proto

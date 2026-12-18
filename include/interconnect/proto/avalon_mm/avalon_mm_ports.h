#pragma once
// ────────────────────────────────────────────────────────────────
// proto/avalon_mm/avalon_mm_ports.h —— Avalon-MM 端口面
// ADR-094 D2 表：基础单拍；`waitrequest` 反压；无 ID；`response` 映射；
// size tie log2(DW/8)。宿主 `__io` · 叶子全 ch_in/ch_out · rst_n 留根级。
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
struct AvalonMmMasterPorts {
    // 外部 Avalon master → L2（L2 充当 Avalon slave）
    ch_in<ch_uint<AW>> address;
    ch_in<ch_bool> read;
    ch_in<ch_bool> write;
    ch_in<ch_uint<DW>> writedata;
    ch_in<ch_uint<SW>> byteenable;
    ch_out<ch_uint<DW>> readdata;
    ch_out<ch_bool> readdatavalid;
    ch_out<ch_bool> waitrequest;
    ch_out<ch_uint<2>> response;

    explicit AvalonMmMasterPorts(const std::string &p)
        : address{p + "address"}, read{p + "read"}, write{p + "write"},
          writedata{p + "writedata"}, byteenable{p + "byteenable"},
          readdata{p + "readdata"}, readdatavalid{p + "readdatavalid"},
          waitrequest{p + "waitrequest"}, response{p + "response"} {}
};

template <unsigned AW, unsigned DW, unsigned SW>
struct AvalonMmSlavePorts {
    // L2（Avalon master）→ 外部 Avalon slave
    ch_out<ch_uint<AW>> address;
    ch_out<ch_bool> read;
    ch_out<ch_bool> write;
    ch_out<ch_uint<DW>> writedata;
    ch_out<ch_uint<SW>> byteenable;
    ch_in<ch_uint<DW>> readdata;
    ch_in<ch_bool> readdatavalid;
    ch_in<ch_bool> waitrequest;
    ch_in<ch_uint<2>> response;

    explicit AvalonMmSlavePorts(const std::string &p)
        : address{p + "address"}, read{p + "read"}, write{p + "write"},
          writedata{p + "writedata"}, byteenable{p + "byteenable"},
          readdata{p + "readdata"}, readdatavalid{p + "readdatavalid"},
          waitrequest{p + "waitrequest"}, response{p + "response"} {}
};

} // namespace ch::interconnect::proto

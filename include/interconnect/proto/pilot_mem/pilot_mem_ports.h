#pragma once
// ────────────────────────────────────────────────────────────────
// proto/pilot_mem/pilot_mem_ports.h —— 合成 MemMapped 协议 `pilot_mem` 端口面
//
// ⚠️ 本协议是仓内**合成规范协议**（**不是 AXI4**）——字段名/通道名与 AXI4 不同，
// 只用来说明 MemMapped profile + L1 Core + L2 适配器可工作。
// 端口结构体位于宿主 `__io`；叶子全 ch_in/ch_out；rst_n 留在 wrapper 根级。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include <string>

namespace ch::interconnect::proto {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using ch::interconnect::canonical::kBurstWidth;
using ch::interconnect::canonical::kLenWidth;
using ch::interconnect::canonical::kOpcodeWidth;
using ch::interconnect::canonical::kRespWidth;
using ch::interconnect::canonical::kSizeWidth;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct PilotMemMasterPorts {
    // 读命令（master → core）
    ch_in<ch_uint<AW>> rd_cmd_addr;
    ch_in<ch_uint<kOpcodeWidth>> rd_cmd_op;
    ch_in<ch_uint<kSizeWidth>> rd_cmd_size;
    ch_in<ch_uint<kLenWidth>> rd_cmd_len;
    ch_in<ch_uint<IDW>> rd_cmd_tag;
    ch_in<ch_bool> rd_cmd_valid;
    ch_out<ch_bool> rd_cmd_ready;
    // 读响应（core → master）
    ch_out<ch_uint<DW>> rd_rsp_data;
    ch_out<ch_uint<kRespWidth>> rd_rsp_status;
    ch_out<ch_uint<IDW>> rd_rsp_tag;
    ch_out<ch_bool> rd_rsp_bad;
    ch_out<ch_bool> rd_rsp_eob;
    ch_out<ch_bool> rd_rsp_valid;
    ch_in<ch_bool> rd_rsp_ready;
    // 写命令（master → core）
    ch_in<ch_uint<AW>> wr_cmd_addr;
    ch_in<ch_uint<kOpcodeWidth>> wr_cmd_op;
    ch_in<ch_uint<kSizeWidth>> wr_cmd_size;
    ch_in<ch_uint<kLenWidth>> wr_cmd_len;
    ch_in<ch_uint<IDW>> wr_cmd_tag;
    ch_in<ch_bool> wr_cmd_valid;
    ch_out<ch_bool> wr_cmd_ready;
    // 写数据（master → core；可先于写命令到达 ⇒ L2 skid 缓冲）
    ch_in<ch_uint<DW>> wr_dat_data;
    ch_in<ch_uint<SW>> wr_dat_strobe;
    ch_in<ch_bool> wr_dat_eob;
    ch_in<ch_bool> wr_dat_valid;
    ch_out<ch_bool> wr_dat_ready;
    // 写响应（core → master）
    ch_out<ch_uint<kRespWidth>> wr_rsp_status;
    ch_out<ch_uint<IDW>> wr_rsp_tag;
    ch_out<ch_bool> wr_rsp_bad;
    ch_out<ch_bool> wr_rsp_valid;
    ch_in<ch_bool> wr_rsp_ready;

    explicit PilotMemMasterPorts(const std::string &p)
        : rd_cmd_addr{p + "rd_cmd_addr"}, rd_cmd_op{p + "rd_cmd_op"},
          rd_cmd_size{p + "rd_cmd_size"}, rd_cmd_len{p + "rd_cmd_len"},
rd_cmd_tag{p + "rd_cmd_tag"},
          rd_cmd_valid{p + "rd_cmd_valid"}, rd_cmd_ready{p + "rd_cmd_ready"},
          rd_rsp_data{p + "rd_rsp_data"}, rd_rsp_status{p + "rd_rsp_status"},
          rd_rsp_tag{p + "rd_rsp_tag"}, rd_rsp_bad{p + "rd_rsp_bad"}, rd_rsp_eob{p + "rd_rsp_eob"},
          rd_rsp_valid{p + "rd_rsp_valid"}, rd_rsp_ready{p + "rd_rsp_ready"},
          wr_cmd_addr{p + "wr_cmd_addr"}, wr_cmd_op{p + "wr_cmd_op"},
          wr_cmd_size{p + "wr_cmd_size"}, wr_cmd_len{p + "wr_cmd_len"},
wr_cmd_tag{p + "wr_cmd_tag"},
          wr_cmd_valid{p + "wr_cmd_valid"}, wr_cmd_ready{p + "wr_cmd_ready"},
          wr_dat_data{p + "wr_dat_data"}, wr_dat_strobe{p + "wr_dat_strobe"},
          wr_dat_eob{p + "wr_dat_eob"}, wr_dat_valid{p + "wr_dat_valid"},
          wr_dat_ready{p + "wr_dat_ready"}, wr_rsp_status{p + "wr_rsp_status"},
          wr_rsp_tag{p + "wr_rsp_tag"}, wr_rsp_bad{p + "wr_rsp_bad"}, wr_rsp_valid{p + "wr_rsp_valid"},
          wr_rsp_ready{p + "wr_rsp_ready"} {}
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct PilotMemSlavePorts {
    // 读命令（core → slave）
    ch_out<ch_uint<AW>> rd_cmd_addr;
    ch_out<ch_uint<kOpcodeWidth>> rd_cmd_op;
    ch_out<ch_uint<kSizeWidth>> rd_cmd_size;
    ch_out<ch_uint<kLenWidth>> rd_cmd_len;
    ch_out<ch_uint<kBurstWidth>> rd_cmd_kind;
    ch_out<ch_uint<IDW>> rd_cmd_tag;
    ch_out<ch_bool> rd_cmd_valid;
    ch_in<ch_bool> rd_cmd_ready;
    // 读响应（slave → core）
    ch_in<ch_uint<DW>> rd_rsp_data;
    ch_in<ch_uint<kRespWidth>> rd_rsp_status;
    ch_in<ch_uint<IDW>> rd_rsp_tag;
    ch_in<ch_bool> rd_rsp_bad;
    ch_in<ch_bool> rd_rsp_eob;
    ch_in<ch_bool> rd_rsp_valid;
    ch_out<ch_bool> rd_rsp_ready;
    // 写命令（core → slave）
    ch_out<ch_uint<AW>> wr_cmd_addr;
    ch_out<ch_uint<kOpcodeWidth>> wr_cmd_op;
    ch_out<ch_uint<kSizeWidth>> wr_cmd_size;
    ch_out<ch_uint<kLenWidth>> wr_cmd_len;
    ch_out<ch_uint<kBurstWidth>> wr_cmd_kind;
    ch_out<ch_uint<IDW>> wr_cmd_tag;
    ch_out<ch_bool> wr_cmd_valid;
    ch_in<ch_bool> wr_cmd_ready;
    // 写数据（core → slave）
    ch_out<ch_uint<DW>> wr_dat_data;
    ch_out<ch_uint<SW>> wr_dat_strobe;
    ch_out<ch_bool> wr_dat_eob;
    ch_out<ch_bool> wr_dat_valid;
    ch_in<ch_bool> wr_dat_ready;
    // 写响应（slave → core）
    ch_in<ch_uint<kRespWidth>> wr_rsp_status;
    ch_in<ch_uint<IDW>> wr_rsp_tag;
    ch_in<ch_bool> wr_rsp_bad;
    ch_in<ch_bool> wr_rsp_valid;
    ch_out<ch_bool> wr_rsp_ready;

    explicit PilotMemSlavePorts(const std::string &p)
        : rd_cmd_addr{p + "rd_cmd_addr"}, rd_cmd_op{p + "rd_cmd_op"},
          rd_cmd_size{p + "rd_cmd_size"}, rd_cmd_len{p + "rd_cmd_len"},
rd_cmd_tag{p + "rd_cmd_tag"},
          rd_cmd_valid{p + "rd_cmd_valid"}, rd_cmd_ready{p + "rd_cmd_ready"},
          rd_rsp_data{p + "rd_rsp_data"}, rd_rsp_status{p + "rd_rsp_status"},
          rd_rsp_tag{p + "rd_rsp_tag"}, rd_rsp_bad{p + "rd_rsp_bad"}, rd_rsp_eob{p + "rd_rsp_eob"},
          rd_rsp_valid{p + "rd_rsp_valid"}, rd_rsp_ready{p + "rd_rsp_ready"},
          wr_cmd_addr{p + "wr_cmd_addr"}, wr_cmd_op{p + "wr_cmd_op"},
          wr_cmd_size{p + "wr_cmd_size"}, wr_cmd_len{p + "wr_cmd_len"},
wr_cmd_tag{p + "wr_cmd_tag"},
          wr_cmd_valid{p + "wr_cmd_valid"}, wr_cmd_ready{p + "wr_cmd_ready"},
          wr_dat_data{p + "wr_dat_data"}, wr_dat_strobe{p + "wr_dat_strobe"},
          wr_dat_eob{p + "wr_dat_eob"}, wr_dat_valid{p + "wr_dat_valid"},
          wr_dat_ready{p + "wr_dat_ready"}, wr_rsp_status{p + "wr_rsp_status"},
          wr_rsp_tag{p + "wr_rsp_tag"}, wr_rsp_bad{p + "wr_rsp_bad"}, wr_rsp_valid{p + "wr_rsp_valid"},
          wr_rsp_ready{p + "wr_rsp_ready"} {}
};

} // namespace ch::interconnect::proto

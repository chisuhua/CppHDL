#pragma once
// examples/interconnect/chi/chi_example_top.h
// CHI 协议层四通道视图示例（ADR-094 D2/D2b · ADR-095 D1）。
// ⚠️ 仅协议层接口（REQ/RSP/SNP/DAT 通道视图 + 点对点独立通道链路；
//    不含一致性/链路层 credit/retry/CRC）。
#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/chi/chi_adapter.h"
#include "interconnect/proto/chi/chi_ports.h"
#include <string>

namespace chi_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::proto;

inline constexpr const char *kChiRootName = "top";

using CMP = ChiMasterPorts<16, 4, 16>;
using CSP = ChiSlavePorts<16, 4, 16>;
using CAdapter = ChiAdapter<16, 4, 16>;

class ChiExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMP m{"m_"}; CSP s{"s_"};)
    ChiExampleTop(ch::Component *parent = nullptr,
                  const std::string &name = "chi_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<CAdapter::PReq> req_in;
        ch_stream<CAdapter::PSnp> snp_in;
        ch_bool err_m = CAdapter::master_forward_in(io().m, req_in, snp_in);
        auto fr = PacketChannelCore<CAdapter::PReq>::build_one(req_in, rst);
        auto fs = PacketChannelCore<CAdapter::PSnp>::build_one(snp_in, rst);
        CAdapter::master_forward_ready(io().m, fr.push_stream, fs.push_stream);

        ch_stream<CAdapter::PRsp> rsp_in;
        ch_stream<CAdapter::PDat> dat_in;
        ch_bool err_s = CAdapter::slave_reverse_in(io().s, rsp_in, dat_in);
        auto frs = PacketChannelCore<CAdapter::PRsp>::build_one(rsp_in, rst);
        auto fdt = PacketChannelCore<CAdapter::PDat>::build_one(dat_in, rst);
        CAdapter::slave_reverse_ready(io().s, frs.push_stream, fdt.push_stream);

        chlib::stream_fifo_connect_ready(fr, ch_bool(io().s.req_ready.impl()));
        chlib::stream_fifo_connect_ready(fs, ch_bool(io().s.snp_ready.impl()));
        chlib::stream_fifo_connect_ready(frs, ch_bool(io().m.rsp_ready.impl()));
        chlib::stream_fifo_connect_ready(fdt, ch_bool(io().m.dat_ready.impl()));

        ch_bool err_sf = CAdapter::slave_forward_out(io().s, fr.pop_stream, fs.pop_stream);
        ch_bool err_mr = CAdapter::master_reverse_out(io().m, frs.pop_stream, fdt.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

} // namespace chi_example

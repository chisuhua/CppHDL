#pragma once
// examples/interconnect/tilelink_c/tilelink_c_example_top.h
// TileLink TL-C 通道视图示例（ADR-094 D2/D2b · ADR-095 D1）。
// ⚠️ 仅协议层接口（A–E 通道视图 + 点对点独立通道链路；不含一致性/credit/retry）。
// 设计定义（**无 `main`**）；端口具名平铺；`rst_n` 留 wrapper 根级。
#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/tilelink_c/tilelink_c_adapter.h"
#include "interconnect/proto/tilelink_c/tilelink_c_ports.h"
#include <string>

namespace tilelink_c_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::proto;

inline constexpr const char *kTileLinkCRootName = "top";

using TMP = TileLinkCMasterPorts<16, 4, 16, 2>;
using TSP = TileLinkCSlavePorts<16, 4, 16, 2>;
using TAdapter = TileLinkCAdapter<16, 4, 16, 2>;

class TileLinkCExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; TMP m{"m_"}; TSP s{"s_"};)
    TileLinkCExampleTop(ch::Component *parent = nullptr,
                        const std::string &name = "tilelink_c_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        ch_stream<TAdapter::PA> a_in;
        ch_stream<TAdapter::PC> c_in;
        ch_stream<TAdapter::PE> e_in;
        ch_bool err_m = TAdapter::master_forward_in(io().m, a_in, c_in, e_in);
        auto fa = PacketChannelCore<TAdapter::PA>::build_one(a_in, rst);
        auto fc = PacketChannelCore<TAdapter::PC>::build_one(c_in, rst);
        auto fe = PacketChannelCore<TAdapter::PE>::build_one(e_in, rst);
        TAdapter::master_forward_ready(io().m, fa.push_stream, fc.push_stream, fe.push_stream);

        ch_stream<TAdapter::PB> b_in;
        ch_stream<TAdapter::PD> d_in;
        ch_bool err_s = TAdapter::slave_reverse_in(io().s, b_in, d_in);
        auto fb = PacketChannelCore<TAdapter::PB>::build_one(b_in, rst);
        auto fd = PacketChannelCore<TAdapter::PD>::build_one(d_in, rst);
        TAdapter::slave_reverse_ready(io().s, fb.push_stream, fd.push_stream);

        chlib::stream_fifo_connect_ready(fa, ch_bool(io().s.a_ready.impl()));
        chlib::stream_fifo_connect_ready(fc, ch_bool(io().s.c_ready.impl()));
        chlib::stream_fifo_connect_ready(fe, ch_bool(io().s.e_ready.impl()));
        chlib::stream_fifo_connect_ready(fb, ch_bool(io().m.b_ready.impl()));
        chlib::stream_fifo_connect_ready(fd, ch_bool(io().m.d_ready.impl()));

        ch_bool err_sf = TAdapter::slave_forward_out(io().s, fa.pop_stream, fc.pop_stream, fe.pop_stream);
        ch_bool err_mr = TAdapter::master_reverse_out(io().m, fb.pop_stream, fd.pop_stream);
        io().m.opcode_err <<= err_m | err_mr;
        io().s.opcode_err <<= err_s | err_sf;
    }
};

} // namespace tilelink_c_example

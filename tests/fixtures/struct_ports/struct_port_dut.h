#pragma once
// fixture：端口结构体形态的 __io 使用者（ADR-087 D3）
// 端口名 = 实例前缀 + 成员名（m0_awaddr / m1_awaddr …）。不进构建。
#include "lite_ports.h"

class StructPortDut : public ch::Component {
public:
    __io(LiteM m0{"m0_"}; LiteM m1{"m1_"};)

    StructPortDut(ch::Component *parent = nullptr,
                  const std::string &name = "struct_port_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 最小 tie：握手回环 + 数据透传（只为让每个端口都被驱动 / 有语义，便于产物面观测）
        io().m0.awready = io().m0.awvalid;
        io().m1.awready = io().m1.awvalid;
        io().m0.wready  = io().m0.wvalid;
        io().m1.wready  = io().m1.wvalid;
        io().m0.rdata   = ch_uint<32>(io().m0.wdata);
        io().m1.rdata   = ch_uint<32>(io().m1.wdata);
        io().m0.rvalid  = io().m0.rready;
        io().m1.rvalid  = io().m1.rready;
    }
};

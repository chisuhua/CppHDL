#pragma once
// T3.2 组件定义：73 位内部 payload + 端口结构体形态（ADR-087 D2/D3）
// —— 同时供 hier_struct_73.cpp（产物生成）与 tests/test_struct_73_dual.cpp（双后端）复用。
//
// 73 位 payload = {9 位 ctrl, 64 位 data} 打包；只在**内部线**上（端口拆 64+9，≤64 满足 ADR-035 R3）。
#include "ch.hpp"
#include "component.h"
#include <string>

namespace struct73 {

using namespace ch::core;

// 端口结构体（D3）：下侧 64 位数据 + 9 位控制
template <unsigned DW>
struct WidePorts {
    ch_in<ch_uint<DW>> data;
    ch_in<ch_uint<9>> ctrl;
    ch_out<ch_uint<DW>> o_data;
    ch_out<ch_uint<9>> o_ctrl;
    explicit WidePorts(const std::string &p)
        : data{p + "data"}, ctrl{p + "ctrl"}, o_data{p + "o_data"}, o_ctrl{p + "o_ctrl"} {}
};
using WideM = WidePorts<64>;

// 叶子：内部 73 位打包 → 73 位 ch_reg（时序，让 leaf 成层）→ 拆回
class WideLeaf : public ch::Component {
public:
    __io(WidePorts<64> s{"s_"};)
    WideLeaf(ch::Component *p = nullptr, const std::string &n = "wide_leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_uint<73> packed = concat(ch_uint<9>(io().s.ctrl.impl()),
                                    ch_uint<64>(io().s.data.impl()));
        ch_reg<ch_uint<73>> packed_r(0_d);
        packed_r->next = packed;
        io().s.o_data = ch_uint<64>(packed_r);                    // 低 64 位
        io().s.o_ctrl = ch_uint<9>(packed_r >> ch_uint<7>(64_d)); // 高 9 位
    }
};

// 顶层：包一层
class WideTop : public ch::Component {
public:
    __io(WidePorts<64> m{"m_"};)
    WideTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        auto leaf = ch::ch_module<WideLeaf>{"leaf"};
        leaf.io().s.data <<= io().m.data;
        leaf.io().s.ctrl <<= io().m.ctrl;
        io().m.o_data <<= leaf.io().s.o_data;
        io().m.o_ctrl <<= leaf.io().s.o_ctrl;
    }
};

}  // namespace struct73

// T3.2 产物面前置门 —— 73 位内部 payload + 端口结构体形态（ADR-087 D2/D3）
//
// 验证：`{last, data}` 打包成 ch_uint<73>（DATA_WIDTH=64 的 Full W 通道）
//       跑扁平 + 层次化发射，产物能被 verilator --lint-only 过。
//
// ⚠️ 端口面 MUST NOT 是 73 位（Verilator 后端的 64 位端口上限，ADR-035 R3）⇒
//    本设计把 73 位保持在**内部线**上，端口拆成 64+9 两个字段对外。
//
// 用法：hier_struct_73 <out_dir>
//   ⇒ 产出 <out_dir>/struct73_flat.v 与 <out_dir>/struct73_hier.v（层次化）
// 退出码：0 = 两形态都发射成功；非 0 = 失败。

#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "codegen_verilog.h"
#include "hierarchy_verilog.h"
#include <cstdio>
#include <string>

namespace {
using namespace ch::core;

// 端口结构体（D3 形态）：下侧 64 位数据 + 9 位控制（last+strb 示意）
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

// 叶子：内部把 73 位打包再拆开（证明 73 位在内部线上可发射）
class WideLeaf : public ch::Component {
public:
    __io(WideM s{"s_"};)
    WideLeaf(ch::Component *p = nullptr, const std::string &n = "wide_leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // 73 位打包在**内部**线上（不上端口）
        ch_uint<73> packed = concat(ch_uint<9>(io().s.ctrl.impl()),
                                    ch_uint<64>(io().s.data.impl()));
        // **73 位寄存器旁路**（时序 ⇒ 让 leaf 成层，覆盖层次化发射路径；
        // 同时证明 73 位能进 ch_reg 而不只是组合线）
        ch_reg<ch_uint<73>> packed_r(0_d);
        packed_r->next = packed;
        // 拆回（证明位宽正确、可往返）
        io().s.o_data = ch_uint<64>(packed_r);                    // 低 64 位
        io().s.o_ctrl = ch_uint<9>(packed_r >> ch_uint<7>(64_d)); // 高 9 位
    }
};

// 顶层：包一层（层次化发射有 ≥2 module）
class WideTop : public ch::Component {
public:
    __io(WideM m{"m_"};)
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
}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::printf("用法：hier_struct_73 <out_dir>\n");
        return 2;
    }
    std::string dir = argv[1];

    ch::ch_device<WideTop> dev;
    auto *ctx = dev.context();

    // 扁平
    std::string flat = dir + "/struct73_flat.v";
    ch::toVerilog(flat, ctx);
    std::printf("emitted: %s\n", flat.c_str());

    // 层次化（API：toVerilogHierarchical(out_path, root, options)）
    std::string hier = dir + "/struct73_hier.v";
    auto res = ch::toVerilogHierarchical(hier, dev.instance());
    if (!res.ok) {
        std::printf("ERROR hierarchical emit failed: %s\n", res.error.c_str());
        return 1;
    }
    std::printf("emitted: %s (%zu module 端口条目)\n", hier.c_str(),
                res.port_provenance.size());
    return 0;
}

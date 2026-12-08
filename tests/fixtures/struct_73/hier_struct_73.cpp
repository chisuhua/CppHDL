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
#include "hier_struct_73_dut.h"  // 组件定义（与 tests/test_struct_73_dual.cpp 共用）
#include <cstdio>
#include <string>

using namespace ch::core;
using struct73::WideTop;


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

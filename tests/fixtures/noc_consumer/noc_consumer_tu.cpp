// tests/fixtures/noc_consumer/noc_consumer_tu.cpp
//
// ADR-102 V1 的「安装树（仅 -I<prefix>/include/cpp-hdl）仓外消费编译 + 发射」载体。
//
// 由 `scripts/verify_downstream_consumer.sh` 的 R8 使用：`cmake --install` 到临时
// prefix 后，仅以单一 include 根编译本 TU、链接 `libcpphdl.a`、运行并断言
// `RESULT: PASS`（`toVerilogHierarchical` 发射成功）。
//
// 用法（手工复现，<prefix> = `cmake --install build --prefix <prefix>` 的落点）：
//   c++ -std=c++23 -O2 -I<prefix>/include/cpp-hdl noc_consumer_tu.cpp \
//       -L<prefix>/lib -lcpphdl -lLLVM-<major> -o noc_consumer_tu
//   ./noc_consumer_tu
// （`<major>` = 上游 build 的 LLVM 主版本，见 build/CMakeCache.txt 的 LLVM_DIR。）

#include "noc.h"
#include "interconnect/canonical/packet_channel.h"
#include "hierarchy_verilog.h"
#include <chrono>
#include <filesystem>
#include <iostream>

struct Fields : public ch::core::bundle_base<Fields> {
    using Self = Fields;
    ch::core::ch_uint<8> data;
    CH_BUNDLE_FIELDS_T(data)
};
using Payload = ch::interconnect::canonical::PacketChannelPayload<Fields, void, 2>;
using Route = ch::noc::Mesh2DXY<2, 2>;
using Router = ch::noc::NocRouter<Payload, Route>;

int main() {
    ch::ch_device<Router, uint32_t> dev(static_cast<uint32_t>(0));
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    auto dir = std::filesystem::temp_directory_path() /
               ("noc_consumer_emit_" + std::to_string(stamp));
    std::filesystem::create_directories(dir);
    auto r = ch::toVerilogHierarchical((dir / "router.v").string(), dev.instance());
    if (!r.ok) { std::cerr << "EMIT FAIL: " << r.error << "\n"; return 1; }
    std::cout << "RESULT: PASS\n";
    return 0;
}

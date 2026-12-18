#pragma once
// examples/interconnect/axi4_stream/axi4_stream_example_top.h
// AXI4-Stream 新层适配器最小端到端示例（ADR-094 D2 · ADR-095 D1）。
// 设计定义（**无 `main`**）：外部 AXI4-Stream source（`sink_*`）→ 适配器 →
// StreamLink 规范流 → 适配器 → 外部 AXI4-Stream sink（`src_*`）。
// TLAST 强制；无 TLAST 连续流为排除项；可选 sideband 缺省 tie 见字段契约表。
#include "ch.hpp"
#include "component.h"
#include "interconnect/proto/axi4_stream/axi4_stream_adapter.h"
#include "interconnect/proto/axi4_stream/axi4_stream_ports.h"
#include <string>

namespace axi4_stream_example {

using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

inline constexpr const char *kAxi4StreamRootName = "top";

using Sink = Axi4StreamSinkPorts<32, 4>;
using Source = Axi4StreamSourcePorts<32, 4>;
using Adapter = Axi4StreamAdapter<32, 4>;

class Axi4StreamExampleTop : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; Sink sink{"sink_"}; Source src{"src_"};)
    Axi4StreamExampleTop(ch::Component *parent = nullptr,
                         const std::string &name = "axi4_stream_example_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_stream<StreamLinkBeat<32, 4>> link;
        Adapter::sink_in(io().sink, link);
        Adapter::link_to_source(link, io().src);
        Adapter::sink_out(io().sink, link);
        (void)io().rst_n;
    }
};

} // namespace axi4_stream_example

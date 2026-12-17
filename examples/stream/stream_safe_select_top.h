// examples/stream/stream_safe_select_top.h
//
// Safe-select Mux 示例的**顶层组件**（ADR-091 D3.7 · `joinSel` 式全同步握手）。
// 三角色分离：设计定义 `*_top.h` → 激励驱动 `tb_*.cpp` → 激励源 `tb_*.{verif,sv}`。
//
// ⚠️ **端口 MUST 具名**（ADR-075 E1）：框架无反射 ⇒ 未具名端口的
//   `manifest.cpp_member` 只能是 `unnamed_input` 占位 ⇒ 验证源无法按名寻址。
//
// ⚠️ **端口面（16 根）**：
//   · 3 个输入流 × {payload[7:0], valid, ready}（`ready` 是根自有 **output**）
//   · select 流 {payload[1:0], valid, ready}（`ready` 是根自有 **output**）
//   · 输出流 {payload[7:0], valid, ready}（`ready` 是根自有 **input**）
//
// 语义（capability `chlib-stream-ready-ownership` · ADR-091 D3.7）：
//   · out.valid      = sel.valid & in[sel].valid
//   · out.payload    = in[sel].payload
//   · sel.ready      = in[sel].valid & out.ready
//   · in[i].ready    = (i == sel) & sel.valid & out.ready
//   · 越界 select（≥ 3）⇒ out.valid=0 · 全部 input.ready=0 · sel.ready=0

#pragma once

#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"

#include <array>
#include <string>

namespace stream_example {

using namespace ch::core;

/// **根组件名**（单一真相源：发射 factory 与验证模式的根共用此常量）
inline constexpr const char *kStreamSafeSelectRootName = "top";

/// 3 选 1 safe-select mux（`chlib::stream_mux_with_select` 的具名端口包装）。
class StreamSafeSelectTop : public ch::Component {
  public:
    __io(
        ch_in<ch_uint<8>> in0_payload{"in0_payload"};
        ch_in<ch_bool> in0_valid{"in0_valid"};
        ch_out<ch_bool> in0_ready{"in0_ready"};

        ch_in<ch_uint<8>> in1_payload{"in1_payload"};
        ch_in<ch_bool> in1_valid{"in1_valid"};
        ch_out<ch_bool> in1_ready{"in1_ready"};

        ch_in<ch_uint<8>> in2_payload{"in2_payload"};
        ch_in<ch_bool> in2_valid{"in2_valid"};
        ch_out<ch_bool> in2_ready{"in2_ready"};

        ch_in<ch_uint<2>> sel_payload{"sel_payload"};
        ch_in<ch_bool> sel_valid{"sel_valid"};
        ch_out<ch_bool> sel_ready{"sel_ready"};

        ch_out<ch_uint<8>> out_payload{"out_payload"};
        ch_out<ch_bool> out_valid{"out_valid"};
        ch_in<ch_bool> out_ready{"out_ready"};)

    StreamSafeSelectTop(ch::Component *parent = nullptr,
                        const std::string &name = "stream_safe_select_top")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        std::array<ch_stream<ch_uint<8>>, 3> inputs;
        for (auto &s : inputs) {
            s.as_master();
        }

        inputs[0].payload = ch_uint<8>(io().in0_payload.impl());
        inputs[0].valid = ch_bool(io().in0_valid.impl());
        inputs[1].payload = ch_uint<8>(io().in1_payload.impl());
        inputs[1].valid = ch_bool(io().in1_valid.impl());
        inputs[2].payload = ch_uint<8>(io().in2_payload.impl());
        inputs[2].valid = ch_bool(io().in2_valid.impl());

        ch_stream<ch_uint<2>> sel;
        sel.as_master();
        sel.payload = ch_uint<2>(io().sel_payload.impl());
        sel.valid = ch_bool(io().sel_valid.impl());

        auto mux = chlib::stream_mux_with_select<3, ch_uint<8>>(inputs, sel);

        io().in0_ready <<= mux.input_streams[0].ready;
        io().in1_ready <<= mux.input_streams[1].ready;
        io().in2_ready <<= mux.input_streams[2].ready;
        io().sel_ready <<= mux.select_stream.ready;

        io().out_payload <<= mux.output_stream.payload;
        io().out_valid <<= mux.output_stream.valid;

        // 消费端覆盖默认「恒就绪」驱动（`<<=` 覆盖 ⇒ 单阶段）
        mux.output_stream.ready <<= io().out_ready;
    }
};

} // namespace stream_example

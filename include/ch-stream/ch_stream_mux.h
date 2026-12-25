#pragma once
// include/ch-stream/ch_stream_mux.h —— ChStreamMux：chlib::stream_mux 的薄 Component 包装
//
// ADR-100 D1–D4：
//   · 行为 / 握手 / 时序的唯一持有者 = `chlib::stream_mux`（零行为重实现）
//   · 公开契约：路数支持集 {2,3,4,8}；端口与 C++ 成员**平铺同名**；无 `rst_n`
//   · 表示机制 = **形态 B**（模板特化 + 显式平铺成员）—— Task 1 探针结论
//     （`openspec/changes/stream-component-library-2026-12/design.md` §1）
//
// ── 端口面（公开承诺）──────────────────────────────────────────────────
//   · `in{i}_payload` / `in{i}_valid` / `in{i}_ready`（i ∈ [0,N)）
//   · `select` = `ch_in<ch_uint<compute_idx_width(N)>>`
//   · `out_payload` / `out_valid` / `out_ready`
//   · C++ 访问路径 = `io().ports.<member>`（平铺具名 · 端口名与成员名同名同形）
//
// ── 依赖边界（ADR-100 D5 表 1）────────────────────────────────────────
//   允许：`include/core/**` · `include/ast/**` · `include/lnode/**` ·
//         `include/bundle/**` · `include/chlib/**` · `include/utils/**` +
//         顶层基础设施头（`ch.hpp` / `component.h`）
//   禁止：`include/axi4/**` · `include/interconnect/**` · `include/cpu/**` ·
//         `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**`

#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "lnode/literal_ext.h"

#include <array>
#include <string>

namespace ch::ch_stream_component {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

// ── T 支持包络（本 pilot 的设计范围，非 chlib 的能力边界）──────────────
template <typename T> struct payload_traits {
    static constexpr bool supported = false;
    static constexpr unsigned width = 0;
};
template <unsigned W> struct payload_traits<ch_uint<W>> {
    static constexpr bool supported = true;
    static constexpr unsigned width = W;
};
template <> struct payload_traits<ch_bool> {
    static constexpr bool supported = true;
    static constexpr unsigned width = 1;
};

// ── 平铺端口结构体（形态 B：N ∈ {2,3,4,8} 模板特化 + 显式平铺成员）────
template <unsigned N, typename T> struct ChStreamMuxPorts;

#define CH_STREAM_MUX_PORT_MEMBERS(i)                                          \
    ch_in<T> in##i##_payload{"in" #i "_payload"};                              \
    ch_in<ch_bool> in##i##_valid{"in" #i "_valid"};                            \
    ch_out<ch_bool> in##i##_ready{"in" #i "_ready"};

#define CH_STREAM_MUX_BIND_IN(i)                                               \
    inputs[i].payload = T(in##i##_payload.impl());                             \
    inputs[i].valid = ch_bool(in##i##_valid.impl());

#define CH_STREAM_MUX_DRIVE_READY(i)                                           \
    in##i##_ready <<= mux_inputs[i].ready;

template <typename T> struct ChStreamMuxPorts<2, T> {
    static constexpr unsigned kN = 2;
    CH_STREAM_MUX_PORT_MEMBERS(0)
    CH_STREAM_MUX_PORT_MEMBERS(1)
    ch_in<ch_uint<compute_idx_width(2)>> select{"select"};
    ch_out<T> out_payload{"out_payload"};
    ch_out<ch_bool> out_valid{"out_valid"};
    ch_in<ch_bool> out_ready{"out_ready"};

    void bind_inputs(std::array<ch_stream<T>, 2> &inputs) {
        CH_STREAM_MUX_BIND_IN(0)
        CH_STREAM_MUX_BIND_IN(1)
    }
    void drive_ready(std::array<ch_stream<T>, 2> &mux_inputs) {
        CH_STREAM_MUX_DRIVE_READY(0)
        CH_STREAM_MUX_DRIVE_READY(1)
    }
};

template <typename T> struct ChStreamMuxPorts<3, T> {
    static constexpr unsigned kN = 3;
    CH_STREAM_MUX_PORT_MEMBERS(0)
    CH_STREAM_MUX_PORT_MEMBERS(1)
    CH_STREAM_MUX_PORT_MEMBERS(2)
    ch_in<ch_uint<compute_idx_width(3)>> select{"select"};
    ch_out<T> out_payload{"out_payload"};
    ch_out<ch_bool> out_valid{"out_valid"};
    ch_in<ch_bool> out_ready{"out_ready"};

    void bind_inputs(std::array<ch_stream<T>, 3> &inputs) {
        CH_STREAM_MUX_BIND_IN(0)
        CH_STREAM_MUX_BIND_IN(1)
        CH_STREAM_MUX_BIND_IN(2)
    }
    void drive_ready(std::array<ch_stream<T>, 3> &mux_inputs) {
        CH_STREAM_MUX_DRIVE_READY(0)
        CH_STREAM_MUX_DRIVE_READY(1)
        CH_STREAM_MUX_DRIVE_READY(2)
    }
};

template <typename T> struct ChStreamMuxPorts<4, T> {
    static constexpr unsigned kN = 4;
    CH_STREAM_MUX_PORT_MEMBERS(0)
    CH_STREAM_MUX_PORT_MEMBERS(1)
    CH_STREAM_MUX_PORT_MEMBERS(2)
    CH_STREAM_MUX_PORT_MEMBERS(3)
    ch_in<ch_uint<compute_idx_width(4)>> select{"select"};
    ch_out<T> out_payload{"out_payload"};
    ch_out<ch_bool> out_valid{"out_valid"};
    ch_in<ch_bool> out_ready{"out_ready"};

    void bind_inputs(std::array<ch_stream<T>, 4> &inputs) {
        CH_STREAM_MUX_BIND_IN(0)
        CH_STREAM_MUX_BIND_IN(1)
        CH_STREAM_MUX_BIND_IN(2)
        CH_STREAM_MUX_BIND_IN(3)
    }
    void drive_ready(std::array<ch_stream<T>, 4> &mux_inputs) {
        CH_STREAM_MUX_DRIVE_READY(0)
        CH_STREAM_MUX_DRIVE_READY(1)
        CH_STREAM_MUX_DRIVE_READY(2)
        CH_STREAM_MUX_DRIVE_READY(3)
    }
};

template <typename T> struct ChStreamMuxPorts<8, T> {
    static constexpr unsigned kN = 8;
    CH_STREAM_MUX_PORT_MEMBERS(0)
    CH_STREAM_MUX_PORT_MEMBERS(1)
    CH_STREAM_MUX_PORT_MEMBERS(2)
    CH_STREAM_MUX_PORT_MEMBERS(3)
    CH_STREAM_MUX_PORT_MEMBERS(4)
    CH_STREAM_MUX_PORT_MEMBERS(5)
    CH_STREAM_MUX_PORT_MEMBERS(6)
    CH_STREAM_MUX_PORT_MEMBERS(7)
    ch_in<ch_uint<compute_idx_width(8)>> select{"select"};
    ch_out<T> out_payload{"out_payload"};
    ch_out<ch_bool> out_valid{"out_valid"};
    ch_in<ch_bool> out_ready{"out_ready"};

    void bind_inputs(std::array<ch_stream<T>, 8> &inputs) {
        CH_STREAM_MUX_BIND_IN(0)
        CH_STREAM_MUX_BIND_IN(1)
        CH_STREAM_MUX_BIND_IN(2)
        CH_STREAM_MUX_BIND_IN(3)
        CH_STREAM_MUX_BIND_IN(4)
        CH_STREAM_MUX_BIND_IN(5)
        CH_STREAM_MUX_BIND_IN(6)
        CH_STREAM_MUX_BIND_IN(7)
    }
    void drive_ready(std::array<ch_stream<T>, 8> &mux_inputs) {
        CH_STREAM_MUX_DRIVE_READY(0)
        CH_STREAM_MUX_DRIVE_READY(1)
        CH_STREAM_MUX_DRIVE_READY(2)
        CH_STREAM_MUX_DRIVE_READY(3)
        CH_STREAM_MUX_DRIVE_READY(4)
        CH_STREAM_MUX_DRIVE_READY(5)
        CH_STREAM_MUX_DRIVE_READY(6)
        CH_STREAM_MUX_DRIVE_READY(7)
    }
};

#undef CH_STREAM_MUX_PORT_MEMBERS
#undef CH_STREAM_MUX_BIND_IN
#undef CH_STREAM_MUX_DRIVE_READY

// ── ChStreamMux：薄 Component 包装 ─────────────────────────────────────
template <unsigned N, typename T>
class ChStreamMux : public ch::Component {
    static_assert(N >= 2, "ch_stream_component_n_violation: N MUST be >= 2");
    static_assert(N == 2 || N == 3 || N == 4 || N == 8,
                  "ch_stream_component_n_violation: N MUST be one of {2,3,4,8}");
    static_assert(payload_traits<T>::supported,
                  "ch_stream_component_payload_violation: T MUST be ch_uint<W> or ch_bool");
    static_assert(!payload_traits<T>::supported || payload_traits<T>::width <= 64,
                  "ch_stream_component_payload_violation: payload width MUST be <= 64");

public:
    __io(ChStreamMuxPorts<N, T> ports;);

    ChStreamMux(ch::Component *parent = nullptr,
                const std::string &name = "ch_stream_mux")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        std::array<ch_stream<T>, N> inputs;
        // MUST 先建字段节点（`as_master()`）⇒ 组合子才能把反压钉到这些 ready 上
        for (auto &s : inputs) {
            s.as_master();
        }
        io().ports.bind_inputs(inputs);

        auto mux = chlib::stream_mux<N, T>(
            inputs, ch_uint<compute_idx_width(N)>(io().ports.select.impl()));

        io().ports.drive_ready(mux.input_streams);

        io().ports.out_payload <<= mux.output_stream.payload;
        io().ports.out_valid <<= mux.output_stream.valid;
        // 消费端覆盖默认「恒就绪」驱动（`<<=` 覆盖 ⇒ 单阶段）
        mux.output_stream.ready <<= io().ports.out_ready;
    }
};

} // namespace ch::ch_stream_component

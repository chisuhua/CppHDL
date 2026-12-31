// tests/test_ch_verif_stream_mux.cpp
//
// ADR-105 边界流族 · **表 B 行 5**（`ChStreamMux<N, T>` 的 `in{i}_*` / `out_*` / `select`）：
//   · N ∈ {2,3,4,8} × T = ch_uint<8> 驱动面（StreamProducer × N + StreamConsumer + SelectDriver）
//   · T = ch_bool 一条 smoke
//   · N=3 + select=3 越界（`out_valid=0` 且全部 `in{i}_ready=0`）
//   · DUT 侧负向夹具（select 偏置 +1 / 交换 in0/in1 进线）⇒ 同一场景与手推期望**双后端必红**
//
// ⚠️ 期望全部**手推**（禁抄仿真输出）：`select` 计划值由 `SelectScript` 给出，
//    每路一笔 payload ⇒ 观测序 == 通道 0..N-1 的提交序（`select = cycle % N`）。
// ⚠️ `@observe:` 只填 DUT **输出**端口（`out_payload` / `out_valid` / `in{i}_ready`）。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch_verif_stream_control.h"

#include "ch-verif/ch_verif_stream.h"
#include "ch-stream/ch_stream_mux.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace chs = ch::ch_stream_component;

namespace {

// ── 面类型（payload / valid = 生产侧输入口 · ready = DUT 输出口）──────────
template <typename T> struct MuxInFace {
    ch_in<T> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

template <typename T> struct MuxOutFace {
    ch_out<T> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

/// 按索引取第 i 路输入面（N 支持集 {2,3,4,8}）
template <unsigned N, typename T>
MuxInFace<T> make_in_face(chs::ChStreamMuxPorts<N, T> &p, unsigned i) {
    if (i == 0) {
        return MuxInFace<T>{p.in0_payload, p.in0_valid, p.in0_ready};
    }
    if (i == 1) {
        return MuxInFace<T>{p.in1_payload, p.in1_valid, p.in1_ready};
    }
    if constexpr (N >= 3) {
        if (i == 2) {
            return MuxInFace<T>{p.in2_payload, p.in2_valid, p.in2_ready};
        }
    }
    if constexpr (N >= 4) {
        if (i == 3) {
            return MuxInFace<T>{p.in3_payload, p.in3_valid, p.in3_ready};
        }
    }
    if constexpr (N >= 8) {
        if (i == 4) {
            return MuxInFace<T>{p.in4_payload, p.in4_valid, p.in4_ready};
        }
        if (i == 5) {
            return MuxInFace<T>{p.in5_payload, p.in5_valid, p.in5_ready};
        }
        if (i == 6) {
            return MuxInFace<T>{p.in6_payload, p.in6_valid, p.in6_ready};
        }
        if (i == 7) {
            return MuxInFace<T>{p.in7_payload, p.in7_valid, p.in7_ready};
        }
    }
    throw std::out_of_range("mux_in_face: index out of range");
}

/// 通道句柄（测试侧令牌对象 ⇒ 生命周期限于本 TEST_CASE）
struct ChannelToken {
    int id = 0;
};

// ── 手推输入表（命名空间作用域 ⇒ 避开宏参数按顶层逗号切分）────────────────
inline const std::vector<std::uint64_t> &mux_inputs2() {
    static const std::vector<std::uint64_t> kIn = {0x11, 0x22};
    return kIn;
}
inline const std::vector<std::uint64_t> &mux_inputs3() {
    static const std::vector<std::uint64_t> kIn = {0x11, 0x22, 0x33};
    return kIn;
}
inline const std::vector<std::uint64_t> &mux_inputs4() {
    static const std::vector<std::uint64_t> kIn = {0x11, 0x22, 0x33, 0x44};
    return kIn;
}
inline const std::vector<std::uint64_t> &mux_inputs8() {
    static const std::vector<std::uint64_t> kIn = {0x11, 0x22, 0x33, 0x44,
                                                   0x55, 0x66, 0x77, 0x88};
    return kIn;
}
inline const std::vector<std::uint64_t> &mux_bool_inputs() {
    static const std::vector<std::uint64_t> kIn = {1, 0};
    return kIn;
}

/// 路由场景（`select = cycle % N` · 每路一笔 payload · ready 恒 1）：
/// 观测序 == 通道 0..N-1 的提交序（**手推**）。
/// 期望经由 `StreamScoreboard`（通道句柄单通道）强制序 + 值 + 笔数。
template <unsigned N, typename T, typename DutT>
void run_mux_routing(DutT &dut, ch::Simulator &sim,
                     const std::vector<std::uint64_t> &inputs,
                     const std::vector<std::uint64_t> &expected) {
    auto &ports = dut.io().ports;

    ChannelToken out_chan;
    StreamScoreboard sb;
    MuxOutFace<T> out_face{ports.out_payload, ports.out_valid, ports.out_ready};
    StreamConsumer<MuxOutFace<T>> cons(sim, out_face);
    cons.attach_scoreboard(&sb, &out_chan);
    for (std::uint64_t e : expected) {
        sb.expect(&out_chan, e);
    }

    std::vector<MuxInFace<T>> faces;
    faces.reserve(N);
    for (unsigned i = 0; i < N; ++i) {
        faces.push_back(make_in_face<N, T>(ports, i));
    }
    std::vector<std::unique_ptr<StreamProducer<MuxInFace<T>>>> prods;
    prods.reserve(N);
    for (unsigned i = 0; i < N; ++i) {
        prods.push_back(std::make_unique<StreamProducer<MuxInFace<T>>>(sim, faces[i]));
        prods[i]->submit(inputs[i]);
    }

    SelectScript script = [](std::uint64_t cycle, const PrevScriptState &) -> std::uint32_t {
        return static_cast<std::uint32_t>(cycle % N);
    };
    SelectDriver<decltype(ports.select)> sel(sim, ports.select, script, /*initial_plan=*/0);

    MemMappedScheduler sched(sim);
    for (auto &p : prods) {
        sched.register_bfm(p.get());
    }
    sched.register_bfm(&cons);
    sched.register_bfm(&sel);

    run_until_quiescent(
        sched, [&]() { return cons.observed_count() == expected.size(); },
        [&]() { return cons.observed_count(); }, /*max_cycles=*/64, "mux:out");

    REQUIRE(cons.observed() == expected);
    for (auto &p : prods) {
        REQUIRE(p->accepted() == 1u);
    }
    REQUIRE(sb.pending_total() == 0u);
    sb.finalize();
}

/// 捕获 protocol_error 的 what()（用于断言变异 token）
template <typename Fn> std::string catch_protocol_error(Fn &&fn) {
    try {
        fn();
    } catch (const protocol_error &e) {
        return std::string(e.what());
    }
    return std::string();
}

// ── 场景薄包装（宏参数按顶层逗号切分 ⇒ 模板实参逗号 MUST 留在命名空间作用域）──
template <typename DutT> void run_routing_2w8(DutT &dut, ch::Simulator &sim) {
    run_mux_routing<2, ch_uint<8>>(dut, sim, mux_inputs2(), mux_inputs2());
}
template <typename DutT> void run_routing_3w8(DutT &dut, ch::Simulator &sim) {
    run_mux_routing<3, ch_uint<8>>(dut, sim, mux_inputs3(), mux_inputs3());
}
template <typename DutT> void run_routing_4w8(DutT &dut, ch::Simulator &sim) {
    run_mux_routing<4, ch_uint<8>>(dut, sim, mux_inputs4(), mux_inputs4());
}
template <typename DutT> void run_routing_8w8(DutT &dut, ch::Simulator &sim) {
    run_mux_routing<8, ch_uint<8>>(dut, sim, mux_inputs8(), mux_inputs8());
}
template <typename DutT> void run_routing_2bool(DutT &dut, ch::Simulator &sim) {
    run_mux_routing<2, ch_bool>(dut, sim, mux_bool_inputs(), mux_bool_inputs());
}

/// 负向夹具用：捕获同一路由场景的 protocol_error what()（无异常 ⇒ 空串）
template <typename DutT> std::string run_routing_2w8_token(DutT &dut, ch::Simulator &sim) {
    return catch_protocol_error([&]() { run_mux_routing<2, ch_uint<8>>(dut, sim, mux_inputs2(), mux_inputs2()); });
}


/// N=3 + select=3 越界场景：三路 producer 常 valid · consumer ready=1 ·
/// select 恒 3 ⇒ `out_valid=0` 且全部 `in{i}_ready=0`（**手推**）。
template <typename DutT>
void run_mux_out_of_range_n3(DutT &dut, ch::Simulator &sim) {
    auto &ports = dut.io().ports;

    MuxOutFace<ch_uint<8>> out_face{ports.out_payload, ports.out_valid, ports.out_ready};
    StreamConsumer<MuxOutFace<ch_uint<8>>> cons(sim, out_face);

    std::vector<MuxInFace<ch_uint<8>>> faces;
    faces.reserve(3);
    for (unsigned i = 0; i < 3; ++i) {
        faces.push_back(make_in_face<3, ch_uint<8>>(ports, i));
    }
    std::vector<std::unique_ptr<StreamProducer<MuxInFace<ch_uint<8>>>>> prods;
    prods.reserve(3);
    for (unsigned i = 0; i < 3; ++i) {
        prods.push_back(std::make_unique<StreamProducer<MuxInFace<ch_uint<8>>>>(sim, faces[i]));
        prods[i]->submit(mux_inputs3()[i]);
    }

    // select 恒 = 3（N=3 的 2-bit 编码空间里的越界值）
    SelectScript script = [](std::uint64_t, const PrevScriptState &) -> std::uint32_t {
        return 3u;
    };
    SelectDriver<decltype(ports.select)> sel(sim, ports.select, script, /*initial_plan=*/3);

    MemMappedScheduler sched(sim);
    for (auto &p : prods) {
        sched.register_bfm(p.get());
    }
    sched.register_bfm(&cons);
    sched.register_bfm(&sel);

    for (unsigned i = 0; i < 6; ++i) {
        sched.step_once();
    }

    REQUIRE(pv(sim, ports.out_valid) == 0u);
    REQUIRE(pv(sim, ports.in0_ready) == 0u);
    REQUIRE(pv(sim, ports.in1_ready) == 0u);
    REQUIRE(pv(sim, ports.in2_ready) == 0u);
    REQUIRE(cons.observed_count() == 0u);
}

// ── DUT 类型别名（命名空间作用域 ⇒ 宏第一个实参不含逗号）──────────────────
using Mux2W8 = chs::ChStreamMux<2, ch_uint<8>>;
using Mux3W8 = chs::ChStreamMux<3, ch_uint<8>>;
using Mux4W8 = chs::ChStreamMux<4, ch_uint<8>>;
using Mux8W8 = chs::ChStreamMux<8, ch_uint<8>>;
using Mux2Bool = chs::ChStreamMux<2, ch_bool>;

/// 负向夹具 ①：`select` 偏置 +1（N=2 ⇒ 1 bit 取反）⇒ 恒选到另一路
class MuxSelectBiasDut : public ch::Component {
public:
    __io(chs::ChStreamMuxPorts<2, ch_uint<8>> ports;)
    ch::ch_module<Mux2W8> inner{"mux"};

    explicit MuxSelectBiasDut(ch::Component *parent = nullptr,
                              const std::string &name = "mux_select_bias_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        inner.io().ports.in0_payload <<= io().ports.in0_payload;
        inner.io().ports.in0_valid <<= io().ports.in0_valid;
        io().ports.in0_ready <<= inner.io().ports.in0_ready;
        inner.io().ports.in1_payload <<= io().ports.in1_payload;
        inner.io().ports.in1_valid <<= io().ports.in1_valid;
        io().ports.in1_ready <<= inner.io().ports.in1_ready;
        // 缺陷：select 偏置 +1
        inner.io().ports.select <<= ~io().ports.select;
        inner.io().ports.out_ready <<= io().ports.out_ready;
        io().ports.out_payload <<= inner.io().ports.out_payload;
        io().ports.out_valid <<= inner.io().ports.out_valid;
    }
};

/// 负向夹具 ②：`in0` / `in1` 进线交换
class MuxSwapIn01Dut : public ch::Component {
public:
    __io(chs::ChStreamMuxPorts<2, ch_uint<8>> ports;)
    ch::ch_module<Mux2W8> inner{"mux"};

    explicit MuxSwapIn01Dut(ch::Component *parent = nullptr,
                            const std::string &name = "mux_swap_in01_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        inner.io().ports.in0_payload <<= io().ports.in1_payload;
        inner.io().ports.in0_valid <<= io().ports.in1_valid;
        io().ports.in1_ready <<= inner.io().ports.in0_ready;
        inner.io().ports.in1_payload <<= io().ports.in0_payload;
        inner.io().ports.in1_valid <<= io().ports.in0_valid;
        io().ports.in0_ready <<= inner.io().ports.in1_ready;
        inner.io().ports.select <<= io().ports.select;
        inner.io().ports.out_ready <<= io().ports.out_ready;
        io().ports.out_payload <<= inner.io().ports.out_payload;
        io().ports.out_valid <<= inner.io().ports.out_valid;
    }
};

}  // namespace

// ── 表 B 行 5：N ∈ {2,3,4,8} × T = ch_uint<8> 驱动面 ────────────────────
DUAL_BACKEND_TEST_PAIR(
    Mux2W8,
    "ch-verif stream: mux N=2 routes each selected input to the output in hand-derived order",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        run_routing_2w8(dev.instance(), sim);
    });

DUAL_BACKEND_TEST_PAIR(
    Mux3W8,
    "ch-verif stream: mux N=3 routes each selected input to the output in hand-derived order",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        run_routing_3w8(dev.instance(), sim);
    });

DUAL_BACKEND_TEST_PAIR(
    Mux4W8,
    "ch-verif stream: mux N=4 routes each selected input to the output in hand-derived order",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        run_routing_4w8(dev.instance(), sim);
    });

DUAL_BACKEND_TEST_PAIR(
    Mux8W8,
    "ch-verif stream: mux N=8 routes each selected input to the output in hand-derived order",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        run_routing_8w8(dev.instance(), sim);
    });

// ── T = ch_bool smoke ───────────────────────────────────────────────────
DUAL_BACKEND_TEST_PAIR(
    Mux2Bool,
    "ch-verif stream: mux N=2 with ch_bool payload routes valid and payload in hand-derived order",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        run_routing_2bool(dev.instance(), sim);
    });

// ── N=3 + select=3 越界：out_valid=0 且全部 in{i}_ready=0 ────────────────
DUAL_BACKEND_TEST_PAIR(
    Mux3W8,
    "ch-verif stream: mux N=3 select=3 out of range keeps out_valid and every in_ready low",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_valid / in0_ready / in1_ready / in2_ready
        run_mux_out_of_range_n3(dev.instance(), sim);
    });

// ── DUT 侧负向夹具：select 偏置 +1 ⇒ 双后端必红 ─────────────────────────
DUAL_BACKEND_TEST_PAIR(
    MuxSelectBiasDut,
    "ch-verif stream: mux negative fixture select bias +1 trips the scoreboard",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        const std::string msg = catch_protocol_error([&]() {
            run_routing_2w8(dev.instance(), sim);
        });
        REQUIRE_THAT(msg, Catch::Matchers::ContainsSubstring(kStreamTokenReorder));
    });

// ── DUT 侧负向夹具：in0/in1 进线交换 ⇒ 双后端必红 ────────────────────────
DUAL_BACKEND_TEST_PAIR(
    MuxSwapIn01Dut,
    "ch-verif stream: mux negative fixture swapped in0/in1 wiring trips the scoreboard",
    "[ch-verif][stream][mux][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        const std::string msg = catch_protocol_error([&]() {
            run_routing_2w8(dev.instance(), sim);
        });
        REQUIRE_THAT(msg, Catch::Matchers::ContainsSubstring(kStreamTokenReorder));
    });

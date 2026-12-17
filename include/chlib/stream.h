#pragma once

#include "bundle/flow_bundle.h"
#include "bundle/stream_bundle.h"
#include "ch.hpp"
#include "chlib/combinational.h"
#include "chlib/fifo.h"
#include "chlib/logic.h"
#include "chlib/selector_arbiter.h"
#include "component.h"
#include "core/bool.h"
#include "core/bundle/bundle_base.h"
#include "core/literal.h"
#include "core/lnodeimpl.h"
#include "core/operators.h"
#include "core/operators_runtime.h"
#include "core/uint.h"
#include "lnode/literal_ext.h"
#include "utils/logger.h"
#include <array>
#include <cassert>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

// 添加对bundle/stream_bundle.h的引用，该文件定义了Stream类型
#include "bundle/stream_bundle.h"

namespace chlib {

using namespace ch::core;

namespace detail {

/**
 * payload 表示策略（ADR-091 D3.1）：
 *  - 位向量 payload：恒等（零改动）；
 *  - Bundle payload（`bundle_base` + `CH_BUNDLE_FIELDS_T`）：内部用
 *    `ch::core::serialize` 打包为 `ch_uint<W>` 存储/选择，输出用
 *    `deserialize` 回填字段一等节点（MUST NOT 用 `ch_reg<Bundle>` 直接存储）。
 * 普通 C++ struct 不在支持面（`is_bundle_v` 为 false ⇒ 走位向量分支，
 * 不满足 `ch_width_v` 时编译失败 = 明确不在支持面）。
 */
template <typename T, bool IsBundle = is_bundle_v<std::remove_cvref_t<T>>>
struct stream_payload_traits;

template <typename T> struct stream_payload_traits<T, false> {
    using storage_t = T;
    static constexpr unsigned width = ch_width_v<T>;
    static storage_t pack(const T &v) { return v; }
    static T unpack(const storage_t &bits) { return bits; }
};

template <typename T> struct stream_payload_traits<T, true> {
    using storage_t = ch_uint<get_bundle_width<T>()>;
    static constexpr unsigned width = get_bundle_width<T>();
    static storage_t pack(const T &v) { return ch::core::serialize(v); }
    static T unpack(const storage_t &bits) {
        return ch::core::deserialize<T>(bits);
    }
};

template <typename T>
using stream_storage_t = typename stream_payload_traits<T>::storage_t;

template <typename T>
inline constexpr unsigned stream_payload_width_v =
    stream_payload_traits<T>::width;

template <typename S> struct stream_value_type;
template <typename T> struct stream_value_type<ch_stream<T>> {
    using type = T;
};

// ── stream_join_combine 的编译期展开助手（无嵌套 lambda）──
template <std::size_t I, typename TupleT, std::size_t J>
inline void join_and_other(ch_bool &v, const TupleT &inputs) {
    if constexpr (I != J) {
        v = v & std::get<J>(inputs).valid;
    }
}

template <std::size_t I, typename TupleT, std::size_t... J>
inline ch_bool join_others_valid_impl(const TupleT &inputs,
                                      std::index_sequence<J...>) {
    ch_bool v(true);
    (join_and_other<I, TupleT, J>(v, inputs), ...);
    return v;
}

template <std::size_t I, typename TupleT>
inline ch_bool join_others_valid(const TupleT &inputs) {
    using tuple_t = std::remove_cvref_t<TupleT>;
    return join_others_valid_impl<I>(
        inputs, std::make_index_sequence<std::tuple_size_v<tuple_t>>{});
}

template <std::size_t I, unsigned TOTAL, typename TupleT>
inline void join_combine_pack_one(TupleT &inputs, ch_bool &all_valid,
                                  ch_uint<TOTAL> &combined, unsigned &offset) {
    auto &in = std::get<I>(inputs);
    using S = std::remove_cvref_t<decltype(in)>;
    using PayloadT = typename stream_value_type<S>::type;
    all_valid = all_valid & in.valid;
    auto packed = stream_payload_traits<PayloadT>::pack(in.payload);
    combined = bits_update<stream_payload_width_v<PayloadT>>(combined, packed,
                                                             offset);
    offset += stream_payload_width_v<PayloadT>;
}

template <unsigned TOTAL, typename TupleT, std::size_t... I>
inline void join_combine_pack(TupleT &inputs, ch_bool &all_valid,
                              ch_uint<TOTAL> &combined,
                              std::index_sequence<I...>) {
    unsigned offset = 0;
    (join_combine_pack_one<I, TOTAL>(inputs, all_valid, combined, offset), ...);
}

} // namespace detail

/**
 * Stream FIFO - 带反压的FIFO
 */
template <typename T, unsigned DEPTH> struct StreamFifoResult {
    ch_stream<T> push_stream;                        // 推入端口
    ch_stream<T> pop_stream;                         // 弹出端口
    ch_uint<compute_idx_width(DEPTH) + 1> occupancy; // 占用计数
    ch_bool full;                                    // 满标志
    ch_bool empty;                                   // 空标志

    // ⚠️ **ADR-054 形态 E（默认值 + 可覆盖）**：默认 ready 源的**持有者**
    //
    // ⚠️ **为什么需要它**（实测，design.md §13）：
    //   ① **literal 节点不可被 `set_src(0, …)` 变成数据流边** ⇒ ⇒ 若把默认
    //      驱动**重绑定**到 literal 节点 ⇒ ⇒ 调用方的覆盖是**往常量节点上打**
    //      ⇒ ⇒ **无效** ⇒ ⇒ 「覆盖不传播」（id 相同但行为不变）；
    //   ② `<<=` 的**源** MUST 是**持久有效**的节点 ⇒ ⇒ **临时** `ch_bool(true)`
    //      无效 ⇒ ⇒ 那个 SIGSEGV。
    // ⇒ ⇒ 本成员**持有**那个 literal 节点（与结果对象**同生命周期**
    // ⇒ ⇒ 且节点**不随 C++ 对象析构而失效** —— 框架**无引用计数**、**无析构**）
    // ⇒ ⇒ 于是：源**持久有效** + 目标（`pop_stream.ready` 这个**已存在的**
    // **非 literal** 节点）⇒ ⇒ **覆盖必然传播** ✔
    // ⚠️⚠️ **2026-10-31 订正（ADR-054 §3.2 第 1 条）**：原注释写「目标 = field
    // proxy」⇒ ⇒ **理由错误**（条款本身仍成立）⇒ ⇒ **真实机制** =
    // 「`<<=` 在**已有**目标上 ⇒ ⇒ `set_src(0,…)` ⇒ ⇒ **覆盖生效**；
    //  在**空**目标上 ⇒ ⇒ **另建**一个 assign 节点并绑到 `this`
    //  ⇒ ⇒ **只驱动被 `<<=` 的那个对象** ⇒ ⇒ **调用方持有的节点被孤儿化**」
    // ⇒ ⇒ ⇒ **「用 `<<=`」本身不是「覆盖已生效」的充分条件**
    // ⇒ ⇒ ⇒ 「目标 MUST **已存在**」才是**必要条件**
    // ⇒ ⇒ ⇒ ⚠️ 「`<<=` 在空目标上另建节点」是**实现细节**
    // ⇒ ⇒ ⇒ **MUST NOT** 被当作公开契约语义（ADR-054 §3.1 形态 A「追认」段
    // ⇒ ⇒ ⇒ 已收窄）⇒ ⇒ 正确路径 = 让空目标在调用链中**不可达**。
    ch_bool default_ready_source;
};

// Forward declaration
template <typename T, unsigned DEPTH, typename FlushT = ch_bool>
StreamFifoResult<T, DEPTH> stream_fifo(ch_stream<T> input_stream,
                                       const FlushT &flush_in = ch_bool(false));

/**
 * @brief 把消费端的 ready 接到 FIFO —— **ADR-054 形态 E（默认值 + 可覆盖）**
 *
 * ⚠️ **契约**：
 *   ① `stream_fifo` **立即**建立内部 FIFO ⇒ ⇒ 既有行为**逐位不变** ⇒ ⇒
 *      **存量调用点不需迁移**；读使能的**默认** = **既有旧语义**（恒就绪）；
 *   ② 调用方**可选**调用本函数 ⇒ ⇒ **不调** = 恒就绪（旧语义）⇒ ⇒
 *      **不调不是缺陷**；
 *   ③ 本函数把消费端 ready **覆盖**到 `result.pop_stream.ready` ⇒ ⇒ 而内部
 *      FIFO 的读使能 MUST 引用**该字段节点本身** ⇒ ⇒ 覆盖**必然传播**。
 *
 * ⚠️ **消费端 ready 的形参 MUST 是模板**（ADR-053 / E3 的同型教训）：
 *    `const ch_bool &` ⇒ ⇒ `ch_in<ch_bool>` **端口绑不上** ⇒ ⇒ 模板化 +
 *    `to_operand` 归一化 ⇒ ⇒ 端口 / 硬件类型 / 表达式**都**可用。
 */
template <typename T, unsigned DEPTH, typename C>
void stream_fifo_connect_ready(StreamFifoResult<T, DEPTH> &result,
                               const C &consumer_ready);

/**
 * Stream Queue/Buffer - 创建具有指定深度的流缓冲区（别名为stream_fifo）
 * 类似SpinalHDL的queue()方法
 */
template <typename T, unsigned DEPTH, typename FlushT = ch_bool>
StreamFifoResult<T, DEPTH> stream_queue(ch_stream<T> input_stream,
                                        const FlushT &flush_in = ch_bool(false)) {
    return stream_fifo<T, DEPTH>(input_stream, flush_in);
}

/**
 * @brief 把消费端的 ready 接到 **queue**（= `stream_fifo` 的别名）——
 *   **ADR-054 形态 E**
 *
 * ⚠️ **为什么需要这个薄转发**：`stream_queue` 是 `stream_fifo` 的**别名**
 *   （返回**同一个** `StreamFifoResult` 类型）⇒ ⇒ 类型上可以直接调
 *   `stream_fifo_connect_ready` ⇒ ⇒ 但那要求调用方知道「queue 就是 fifo」
 *   ⇒ ⇒ **API 不自洽** ⇒ ⇒ 提供同名转发 ⇒ ⇒ 与 mux 类的
 *   `<组合子>_connect_ready` 心智模型**一致**。
 */
template <typename T, unsigned DEPTH, typename C>
void stream_queue_connect_ready(StreamFifoResult<T, DEPTH> &result,
                                const C &consumer_ready) {
    stream_fifo_connect_ready(result, consumer_ready);
}

/**
 * Stream throwWhen - 当条件为真时丢弃数据
 * 类似SpinalHDL的throwWhen()
 */
template <typename T>
ch_stream<T> stream_throw_when(ch_stream<T> input_stream, ch_bool condition) {
    ch_stream<T> result;
    
    result.payload = input_stream.payload;
    result.valid = input_stream.valid & !condition;
    
    // 当条件为真时，即使没有有效输出，输入也被消费
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）：`ch_stream` 的**拷贝与
    //   原对象共享同一 ready 节点** ⇒ ⇒ ⇒ `<<=` 能**穿透副本**驱动到**调用方**
    //   ⇒ ⇒ ⇒ ⇒ **调用方真收到反压**（`operator=` 只重绑定**副本** ⇒ ⇒ ⇒
    //   ⇒ ⇒ **调用方被孤儿化** ⇒ ⇒ ⇒ ⇒ **静默**）
    ch_bool default_ready(true);            // 局部 literal 源（探针 ⑩ A：可被覆盖）
    result.ready <<= default_ready;         // ② 默认恒就绪（= 既有旧语义）
    input_stream.ready <<= result.ready | condition;
    
    return result;
}

/**
 * Stream takeWhen - 只在条件为真时传递数据
 * 类似SpinalHDL的takeWhen()
 */
template <typename T>
ch_stream<T> stream_take_when(ch_stream<T> input_stream, ch_bool condition) {
    ch_stream<T> result;
    
    result.payload = input_stream.payload;
    result.valid = input_stream.valid & condition;
    
    // 只有条件为真且输出就绪时，输入才就绪
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.ready <<= default_ready;
    input_stream.ready <<= result.ready & condition;
    
    return result;
}

/**
 * Stream haltWhen - 当条件为真时暂停流
 * 类似SpinalHDL的haltWhen()
 */
template <typename T>
ch_stream<T> stream_halt_when(ch_stream<T> input_stream, ch_bool halt) {
    ch_stream<T> result;
    
    result.payload = input_stream.payload;
    result.valid = input_stream.valid & !halt;
    
    // 当暂停时，输入不就绪
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.ready <<= default_ready;
    input_stream.ready <<= result.ready & !halt;
    
    return result;
}

/**
 * Stream continueWhen - 只在条件为真时继续流
 * 类似SpinalHDL的continueWhen()
 */
template <typename T>
ch_stream<T> stream_continue_when(ch_stream<T> input_stream, ch_bool continue_cond) {
    return stream_halt_when(input_stream, !continue_cond);
}

/**
 * Stream translateWith - 转换payload类型
 * 类似SpinalHDL的translateWith()
 */
template <typename TOut, typename TIn, typename Func>
ch_stream<TOut> stream_translate_with(ch_stream<TIn> input_stream, Func transform) {
    ch_stream<TOut> result;
    
    result.payload = transform(input_stream.payload);
    result.valid = input_stream.valid;
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.ready <<= default_ready;
    input_stream.ready <<= result.ready;
    
    return result;
}

/**
 * Stream map - 映射payload到新值
 * 类似SpinalHDL的map()
 * Accepts any callable (lambda, functor, function pointer)
 */
template <typename TOut, typename TIn, typename Func>
ch_stream<TOut> stream_map(ch_stream<TIn> input_stream, Func transform) {
    ch_stream<TOut> result;
    
    result.payload = transform(input_stream.payload);
    result.valid = input_stream.valid;
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.ready <<= default_ready;
    input_stream.ready <<= result.ready;
    
    return result;
}

/**
 * Stream transpose - 位宽转换/重组
 * 用于改变数据位宽
 */
template <typename TOut, typename TIn>
ch_stream<TOut> stream_transpose(ch_stream<TIn> input_stream) {
    ch_stream<TOut> result;
    
    // 简单的位宽转换 - 实际应用可能需要更复杂的逻辑
    result.payload = TOut(input_stream.payload);
    result.valid = input_stream.valid;
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.ready <<= default_ready;
    input_stream.ready <<= result.ready;
    
    return result;
}

/**
 * Stream combineWith - 组合两个流
 * 当两个流都有效时才输出
 */
// Helper struct for combined payload
template <typename T1, typename T2>
struct StreamCombinePayload {
    T1 _1;
    T2 _2;
};

template <typename T1, typename T2>
struct StreamCombineResult {
    ch_stream<T1> input1;
    ch_stream<T2> input2;
    ch_stream<StreamCombinePayload<T1, T2>> output_stream;
};

template <typename T1, typename T2>
StreamCombineResult<T1, T2> stream_combine_with(ch_stream<T1> input1, ch_stream<T2> input2) {
    StreamCombineResult<T1, T2> result;
    
    result.input1 = input1;
    result.input2 = input2;
    
    // 组合payload
    result.output_stream.payload._1 = input1.payload;
    result.output_stream.payload._2 = input2.payload;
    
    // 当两个输入都有效时输出有效
    result.output_stream.valid = input1.valid & input2.valid;
    
    // 反压：当输出就绪且另一路有效时，该输入就绪
    //
    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //   ⚠️ **MUST 用 `<<=`**（MUST NOT `operator=`）⇒ ⇒ ⇒ **调用方真收到
    //   反压**（详见 `stream_throw_when` 的同型注释）
    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;
    result.input1.ready <<= result.output_stream.ready & input2.valid;
    result.input2.ready <<= result.output_stream.ready & input1.valid;
    
    return result;
}

/**
 * Stream 仲裁策略 / 锁模式（ADR-091 D3.4）
 */
enum class stream_arbiter_policy {
    lower_first,      // 低索引优先
    higher_first,     // 高索引优先（既有 stream_arbiter_priority 语义）
    round_robin,      // 轮转
    sequential_order, // 严格顺序（当前期望口；固有 transaction_lock）
};

enum class stream_arbiter_lock_mode {
    no_lock,
    transaction_lock,
};

template <typename T, unsigned N_INPUTS> struct StreamArbiterResult {
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_stream<T> output_stream;
    ch_uint<compute_idx_width(N_INPUTS)> selected; // 选择的输入索引
};

/**
 * 单一参数化仲裁引擎（策略 × 锁；ADR-091 D3.4）。
 * 既有 `stream_arbiter_priority` / `stream_arbiter_round_robin` /
 * `stream_arbiter_lock` 为薄封装委托，禁止平行实现。
 */
template <typename T, unsigned N_INPUTS,
          stream_arbiter_policy POLICY = stream_arbiter_policy::lower_first,
          stream_arbiter_lock_mode LOCK = stream_arbiter_lock_mode::no_lock>
StreamArbiterResult<T, N_INPUTS>
stream_arbiter_engine(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    static_assert(N_INPUTS >= 2, "arbiter requires at least 2 inputs");
    static_assert(
        !(POLICY == stream_arbiter_policy::sequential_order &&
          LOCK != stream_arbiter_lock_mode::transaction_lock),
        "sequentialOrder 固有 transactionLock（不提供 sequentialOrder x noLock）");
    constexpr unsigned IdxWidth = compute_idx_width(N_INPUTS);
    using IdxT = ch_uint<IdxWidth>;
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;

    StreamArbiterResult<T, N_INPUTS> result;
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        result.input_streams[i] = input_streams[i];
    }

    // valid vector
    ch_uint<N_INPUTS> valid_vector = 0_d;
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        ch_bool is_valid = input_streams[i].valid;
        ch_uint<N_INPUTS> mask =
            ch_uint<N_INPUTS>(1_d) << make_uint<IdxWidth>(i);
        valid_vector = select(is_valid, valid_vector | mask, valid_vector);
    }
    ch_bool has_valid = valid_vector != 0_d;

    // 状态寄存器：**只创建本策略/锁模式实际使用的**（`std::optional` 延迟创建）
    // ⚠️ 未用策略的 reg **不会**被优化期省略 —— `src/codegen_verilog.cpp::print_reg`
    //    对无 `next` 的寄存器仍发射 hold-state `always_ff` ⇒ MUST 条件创建。
    constexpr bool kHasRoundRobin =
        POLICY == stream_arbiter_policy::round_robin;
    constexpr bool kHasExpected =
        POLICY == stream_arbiter_policy::sequential_order;
    constexpr bool kHasLock =
        !kHasExpected && LOCK == stream_arbiter_lock_mode::transaction_lock;

    std::optional<ch_reg<ch_uint<N_INPUTS>>> last_grant_reg;
    std::optional<ch_reg<ch_bool>> locked_reg;
    std::optional<ch_reg<IdxT>> locked_channel_reg;
    std::optional<ch_reg<IdxT>> expected_reg;

    if constexpr (kHasRoundRobin) {
        last_grant_reg.emplace(0_d, "arb_last_grant");
    }
    if constexpr (kHasExpected) {
        expected_reg.emplace(IdxT(0_d), "arb_expected");
    }
    if constexpr (kHasLock) {
        locked_reg.emplace(ch_bool(false), "arb_locked");
        locked_channel_reg.emplace(IdxT(0_d), "arb_locked_channel");
    }

    // 未加锁状态下的策略选择
    IdxT arb_idx = 0_d;
    if constexpr (POLICY == stream_arbiter_policy::round_robin) {
        auto arb_result =
            round_robin_selector<N_INPUTS>(valid_vector, *last_grant_reg);
        arb_idx = priority_encoder<N_INPUTS>(arb_result.grant);
    } else if constexpr (POLICY == stream_arbiter_policy::higher_first) {
        arb_idx = priority_encoder<N_INPUTS>(valid_vector);
    } else if constexpr (POLICY == stream_arbiter_policy::lower_first) {
        // 低索引优先：从高到低迭代，低索引后写（外层）胜出
        IdxT sel = 0_d;
        for (unsigned i = N_INPUTS; i-- > 0;) {
            sel = select(input_streams[i].valid, make_uint<IdxWidth>(i), sel);
        }
        arb_idx = sel;
    } else { // sequential_order
        arb_idx = IdxT(*expected_reg);
    }

    // 锁状态决定最终选中通道
    IdxT selected_idx = arb_idx;
    if constexpr (POLICY == stream_arbiter_policy::sequential_order) {
        selected_idx = IdxT(*expected_reg);
    } else if constexpr (kHasLock) {
        ch_bool locked_now = *locked_reg;
        IdxT locked_idx = *locked_channel_reg;
        if constexpr (POLICY == stream_arbiter_policy::higher_first) {
            // 保持既有 stream_arbiter_lock 的标称路径逐位不变
            selected_idx = select(locked_now, locked_idx,
                                  select(has_valid, arb_idx, locked_idx));
        } else {
            selected_idx = select(locked_now, locked_idx, arb_idx);
        }
    }

    ch_bool selected_valid = bit_select(valid_vector, selected_idx);

    // payload（Bundle ⇒ pack 后 mux，再 unpack）
    std::array<StorageT, N_INPUTS> payloads;
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        payloads[i] = Traits::pack(input_streams[i].payload);
    }
    StorageT selected_payload = mux<N_INPUTS>(payloads, selected_idx);

    result.output_stream.payload = Traits::unpack(selected_payload);
    result.output_stream.valid = selected_valid;

    // 形态 E：输出 ready 默认恒就绪 + 可被消费端覆盖
    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;

    ch_bool out_fire = selected_valid & result.output_stream.ready;

    // 状态更新
    if constexpr (kHasRoundRobin) {
        // ADR-091 D3.3 dated 订正：last_grant 仅在 output.fire 推进
        ch_uint<N_INPUTS> selected_onehot = 0_d;
        for (unsigned i = 0; i < N_INPUTS; ++i) {
            ch_bool is_sel = (selected_idx == make_uint<IdxWidth>(i));
            selected_onehot =
                select(is_sel, ch_uint<N_INPUTS>(1_d) << make_uint<IdxWidth>(i),
                       selected_onehot);
        }
        (*last_grant_reg)->next =
            select(out_fire, selected_onehot,
                   ch_uint<N_INPUTS>(*last_grant_reg));
    }
    if constexpr (kHasExpected) {
        IdxT exp = IdxT(*expected_reg);
        IdxT inc = select(exp == make_uint<IdxWidth>(N_INPUTS - 1),
                          IdxT(0_d), exp + 1_d);
        (*expected_reg)->next = select(out_fire, inc, exp);
    } else if constexpr (kHasLock) {
        ch_bool locked_now = *locked_reg;
        IdxT locked_idx = *locked_channel_reg;
        ch_bool grant_lock = !locked_now & has_valid;
        (*locked_channel_reg)->next = select(grant_lock, arb_idx, locked_idx);
        (*locked_reg)->next =
            select(out_fire, ch_bool(false),
                   select(grant_lock, ch_bool(true), locked_now));
    }

    // 输入 ready（仅选中通道；MUST 用 `<<=`）
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        ch_bool is_selected = (selected_idx == make_uint<IdxWidth>(i));
        if constexpr (POLICY == stream_arbiter_policy::higher_first) {
            // 既有 priority / lock 标称路径逐位不变
            result.input_streams[i].ready <<=
                (is_selected & result.output_stream.ready);
        } else {
            result.input_streams[i].ready <<=
                (is_selected & result.output_stream.ready & selected_valid);
        }
    }

    result.selected = selected_idx;
    return result;
}

/**
 * Stream Priority Arbiter - 固定优先级仲裁器（**高位优先**）
 * `priority_encoder` 选择最高有效索引 ⇒ 较高索引优先级更高。
 */
template <typename T, unsigned N_INPUTS>
struct StreamPriorityArbiterResult {
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_stream<T> output_stream;
    ch_uint<compute_idx_width(N_INPUTS)> selected;
};

template <typename T, unsigned N_INPUTS>
StreamPriorityArbiterResult<T, N_INPUTS>
stream_arbiter_priority(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    static_assert(N_INPUTS >= 2, "Priority arbiter requires at least 2 inputs");
    auto r = stream_arbiter_engine<T, N_INPUTS,
                                   stream_arbiter_policy::higher_first,
                                   stream_arbiter_lock_mode::no_lock>(
        input_streams);
    StreamPriorityArbiterResult<T, N_INPUTS> out;
    out.input_streams = r.input_streams;
    out.output_stream = r.output_stream;
    out.selected = r.selected;
    return out;
}

/**
 * Stream Lower-First Arbiter - 低索引优先（ADR-091 D2#11）
 */
template <typename T, unsigned N_INPUTS>
StreamArbiterResult<T, N_INPUTS>
stream_arbiter_lower_first(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    return stream_arbiter_engine<T, N_INPUTS,
                                 stream_arbiter_policy::lower_first,
                                 stream_arbiter_lock_mode::no_lock>(
        input_streams);
}

/**
 * Stream Sequential-Order Arbiter - 严格顺序（ADR-091 D2#12 / D3.4）
 * 只看当前期望口；仅 out.fire 推进；固有 transactionLock。
 * MUST NOT 复活 `stream_arbiter_sequence`。
 */
template <typename T, unsigned N_INPUTS>
StreamArbiterResult<T, N_INPUTS>
stream_arbiter_sequential_order(
    std::array<ch_stream<T>, N_INPUTS> input_streams) {
    return stream_arbiter_engine<T, N_INPUTS,
                                 stream_arbiter_policy::sequential_order,
                                 stream_arbiter_lock_mode::transaction_lock>(
        input_streams);
}

/**
 * Stream Arbiter Round-Robin - 轮转仲裁（无锁；D3.3 stall 期稳定）
 */
template <typename T, unsigned N_INPUTS>
StreamArbiterResult<T, N_INPUTS>
stream_arbiter_round_robin(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    return stream_arbiter_engine<T, N_INPUTS,
                                 stream_arbiter_policy::round_robin,
                                 stream_arbiter_lock_mode::no_lock>(
        input_streams);
}

/**
 * Stream FIFO implementation - 带反压的FIFO
 *
 * ADR-091 D3.2：任意深度 `DEPTH >= 1`（`DEPTH=1` 容量 MUST 为 1）；
 * 末尾可选 `flush`（`flush=1` 的拍接口无握手、内部同步清空）。
 */
template <typename T, unsigned DEPTH, typename FlushT>
StreamFifoResult<T, DEPTH> stream_fifo(ch_stream<T> input_stream,
                                       const FlushT &flush_in) {
    static_assert(DEPTH > 0, "stream_fifo DEPTH must be greater than 0");

    StreamFifoResult<T, DEPTH> result;

    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;
    constexpr unsigned DATA_WIDTH = detail::stream_payload_width_v<T>;

    // 计算地址宽度：ceil(log2(DEPTH))
    constexpr unsigned ADDR_WIDTH = compute_idx_width(DEPTH);

    // flush 归一化（接受端口 / 表达式 / 常量）
    ch_bool flush_b(to_operand(flush_in).impl());

    // ⚠️ **ADR-054 形态 E（默认值 + 可覆盖）**
    //
    // 读使能 MUST 引用**结果对象自己的字段节点**（`result.pop_stream.ready`）
    // ⇒ ⇒ 调用方覆盖该字段 ⇒ ⇒ 覆盖**必然传播**到内部 FIFO
    // ⇒ ⇒ 若引用**局部**节点 ⇒ ⇒ 覆盖的是字段而内部表达式仍读局部节点
    // ⇒ ⇒ **覆盖不传播 ⇒ 静默失效**（测试可能全绿而功能死）⇒ ⇒ 与现缺陷同型。
    //
    // ⚠️ 默认值 = **既有旧语义**（恒就绪）⇒ ⇒ **不调 `connect_ready` 时行为与
    //    改动前逐位一致** ⇒ ⇒ **存量调用点不需迁移**。
    //
    // ⚠️⚠️ **两个约束**（实测，design.md §13）：
    //   ① **目标** MUST 是**已存在**的**非 literal** 节点 ⇒ ⇒ 用
    //      `pop_stream.ready` 这个**结果对象的字段**（⇒ ⇒ 调用方覆盖**有效**）
    //      ⇒ ⇒ **MUST NOT** 重绑定到 literal 节点（⇒ ⇒ literal 不可被
    //      `set_src` ⇒ ⇒ 覆盖无效）⇒ ⇒ ⚠️ 且目标 MUST **已存在**
    //      ⇒ ⇒（`<<=` 在**空**目标上会**另建**节点 ⇒ ⇒ 只驱动被 `<<=` 的对象
    //      ⇒ ⇒ ⇒ 调用方被**孤儿化** ⇒ ⇒ ⇒ 「用 `<<=`」不是充分条件）；
    //   ② **源** MUST 是**持久有效**的节点 ⇒ ⇒ 用**本结果对象持有的**
    //      `default_ready_source`（⇒ ⇒ **MUST NOT** 用临时 `ch_bool(true)`
    //      ⇒ ⇒ 那个源无效 ⇒ ⇒ 驱动建立失败 ⇒ ⇒ 无效操作数 ⇒ ⇒ 💥 SIGSEGV）。
    result.default_ready_source = ch_bool(true);          // ① 持有 literal 节点（持久）
    // ② 目标 = **已存在的非 literal 节点**（结果对象的 ready 字段）
    //    ⚠️「目标 MUST 已存在」是**必要条件** ⇒ ⇒（`<<=` 在空目标上会**另建**
    //    节点 ⇒ ⇒ 只驱动被 `<<=` 的对象 ⇒ ⇒ 调用方被孤儿化）
    //    ⚠️ 2026-10-31 订正：原注释写「目标 = field proxy」⇒ ⇒ **理由错误**
    //    （条款仍成立）⇒ ⇒ 真实机制 = 「`<<=` 在**已有**目标上 ⇒ ⇒ 覆盖生效」
    result.pop_stream.ready <<= result.default_ready_source;

    // 创建内部FIFO，使用正确的模板参数（数据宽度和地址宽度）
    // ⚠️ 读使能 MUST 是 `pop_ready` 本身，**MUST NOT** 写成
    //    `pop_ready & result.pop_stream.valid` —— 后者是**先读后写**：
    //    `result.pop_stream.valid` 在此处**还没被赋值**（它在下面
    //    `result.pop_stream.valid = !fifo_result.empty;` 才被赋值）
    //    ⇒ 该字段此刻是**空 proxy** ⇒ `&` 运算拿到 null 操作数 ⇒
    //    node_builder 报 "Invalid operands for binary operation"，
    //    随后 `sync_fifo` 拿到无效操作数 ⇒ 运行时抛
    //    "Invalid data parameter" ⇒ **`stream_fifo` 完全不可用**。
    //    （该缺陷此前**零行为覆盖**：`tests/chlib/test_stream.cpp` 的
    //    "Stream: Stream FIFO" 只做结构断言、从不跑仿真。）
    //
    //    ⚠️ 语义（ADR-045 裁决 2.1）：`sync_fifo` 的写口 / 写指针 / 读指针
    //    **全部**由 `will_write` / `will_read` 门控 ⇒ **自保护**：
    //    消费端恒就绪 ⇒ FIFO **非空即弹**；空/满由内部的空/满门处理。
    //    ⚠️ **MUST NOT** 说 `fifo.h:69` 保护读指针 —— 它保护的是**计数器**；
    //    读指针的门在 `fifo.h` 的「更新读指针」段（与写口同一组门控）。
    // ⚠️ **写使能 MUST 只用 `input_stream.valid`**（**不**含 `ready`）：
    //    ① `sync_fifo` 的写口**自保护**（`chlib/fifo.h:74`
    //       `will_write = wren & !is_full(count)`）⇒ ⇒ 满时内部自行拦住；
    //    ② `valid & ready` 是**先读后写** ⇒ ⇒ `ready`（= 调用方的 `in.ready`）
    //       在此**未必被驱动** ⇒ ⇒ 空操作数 ⇒ ⇒ **完全不可用**
    //       （该缺陷此前**零行为覆盖**）。
    //
    // ⚠️ **读使能 MUST 引用「结果对象自己的字段节点」**（见上）⇒ ⇒ 覆盖**传播**。
    StorageT packed_in = Traits::pack(input_stream.payload);
    auto fifo_result = sync_fifo<DATA_WIDTH, ADDR_WIDTH, DEPTH>(
        input_stream.valid,                               // 写使能（自保护）
        packed_in,                                         // 写数据（Bundle ⇒ pack）
        result.pop_stream.ready,                           // 读使能（**字段节点本身**）
        flush_b                                            // flush（末尾实参）
    );

    // 连接输入到FIFO
    result.push_stream.payload = input_stream.payload;
    result.push_stream.valid = input_stream.valid;
    result.push_stream.ready =
        select(flush_b, ch_bool(false), !fifo_result.full); // FIFO未满且非 flush 时就绪

    // 连接FIFO到输出
    //
    // ⚠️ `pop_stream.payload` MUST 用 `q_async`（0-cycle `aread` 组合读），
    //    **MUST NOT** 用 `q`（1-cycle `sread` 寄存读）：
    //    `q` 是「沿弹出」语义（落后一拍），用它 ⇒ `payload` 与 `valid` **不同拍**
    //    ⇒ 消费者读到的是**上一个**元素（实测：推入 0x5A 后前 4 拍 payload 全 0x0）。
    //    `q_async` 是「队首 show-ahead」语义 ⇒ `payload` 与 `valid` **同拍**。
    //    （ADR-045 裁决 2.2 / capability `chlib-stream-semantics`）
    //
    // ⚠️ FIFO 协议：`aread` 是 0-cycle ⇒ `payload` 在 pop 沿**之后**指向
    //    **下一个**队首 ⇒ 消费者 MUST 在 pop 沿**之前**采样才能拿到
    //    **正在被弹出**的那个元素（与 ADR-044 裁决 5 同型）。
    // ⚠️ `empty` 时 `payload` 是 **don't-care**（MUST NOT 被强制为 0）。
    result.pop_stream.payload = Traits::unpack(fifo_result.q_async);
    result.pop_stream.valid =
        select(flush_b, ch_bool(false), !fifo_result.empty);
    // ⚠️ `result.pop_stream.ready` **已在上方驱动**（默认恒就绪 ⇒ ⇒ 可被调用方
    //    覆盖 ⇒ ⇒ 覆盖**传播**到读使能）⇒ ⇒ 此处 MUST NOT 再赋值。

    // 占用计数和状态
    result.occupancy = fifo_result.count;
    result.full = fifo_result.full;
    result.empty = fifo_result.empty;

    return result;
}

template <typename T, unsigned DEPTH, typename C>
void stream_fifo_connect_ready(StreamFifoResult<T, DEPTH> &result,
                               const C &consumer_ready) {
    // ⚠️⚠️ **多驱动守卫**（ADR-054 §3.2 第 1 条）：
    //   `connect_ready` MUST 断言「当前驱动**仍是默认节点**」
    //   ⇒ ⇒ 否则 MUST **`CHFATAL_EXCEPTION`**
    //   ⇒ ⇒ ⚠️ **MUST NOT** 用 `CHERROR` / `CHFATAL` —— 实测**只打日志不抛**
    //   ⇒ ⇒ ⇒ 那是**假安全网** ⇒ ⇒ ADR-050 已踩过 ⇒ ⇒ 本仓「静默失效」家族
    //   ⇒ ⇒ ⇒ MUST 抛异常（构建期**响亮**失败）。
    //
    // ⚠️ **为什么这个守卫是必需的**：`ch_bool::operator<<=` 走
    //    `set_src(0, …)`（`include/lnode/bool.tpp:58`）⇒ ⇒ **last-wins**
    //    ⇒ ⇒ 若调用方**已自行驱动**该字段 ⇒ ⇒ 再调 `connect_ready` 会
    //    ⇒ ⇒ **静默覆盖**调用方的驱动 ⇒ ⇒ 调用方以为「我驱动的是我自己的
    //    信号」而实际被组合子接管 ⇒ ⇒ **静默失效**。
    auto *ready_node = result.pop_stream.ready.impl();
    auto *default_node = result.default_ready_source.impl();
    if (!ready_node || !default_node) {
        CHFATAL_EXCEPTION(
            "[stream_fifo_connect_ready] ready 字段节点缺失"
            "（result.pop_stream.ready / default_ready_source）"
            " ⇒ ⇒ MUST NOT 静默继续");
    }
    if (ready_node->num_srcs() == 0 || ready_node->src(0) != default_node) {
        CHFATAL_EXCEPTION(
            "[stream_fifo_connect_ready] **多驱动检测**："
            "result.pop_stream.ready 的当前驱动已不是默认节点"
            " ⇒ ⇒ 覆盖将是 last-wins ⇒ ⇒ 静默 ⇒ ⇒ MUST NOT 继续"
            "（提示：调用方 MUST NOT 自行驱动该字段，或 MUST NOT 重复调本函数）");
    }

    // ⚠️ **覆盖**默认驱动 ⇒ ⇒ 内部 FIFO 的读使能引用**该字段节点本身**
    //    ⇒ ⇒ 覆盖**必然传播** ⇒ ⇒ 反压真正生效。
    //
    // ⚠️ 归一化（端口 / 硬件类型 / 表达式**都**可用；`const ch_bool &`
    //    ⇒ ⇒ 端口绑不上 ⇒ ⇒ ADR-053 / E3 的同型教训）
    ch_bool cr(to_operand(consumer_ready).impl());
    result.pop_stream.ready <<= cr;
}

namespace detail {

/**
 * @brief 把**上游 master 的 `ready`** 钉到 `driver` 上（demux / fork 共用）。
 *
 * ⚠️ **为什么需要它**（ADR-056 D5 / ADR-057 D5）：`demux` / `fork` 的
 *   `input_stream` 是调用方持有的**上游 master** ⇒ ⇒ 它们的 `ready` MUST 由
 *   组合子驱动。**MUST 用 `<<=`**（数据流边）；`operator=` 只重绑定**本地
 *   句柄** ⇒ ⇒ 调用方持有的是**孤儿节点** ⇒ ⇒ **反压静默丢失**。
 *
 * ⚠️⚠️ **三种「驱动不了」MUST 响亮拒绝**（`CHFATAL_EXCEPTION` ⇒ **抛**；
 *   `CHERROR` / `CHFATAL` 实测**只打日志不抛** ⇒ 用它们做安全网 = 假安全网）：
 *   ① **无节点**（调用方没 `as_master()`）⇒ `<<=` 会另建节点并**只绑本地副本**；
 *   ② **目标是 literal**（调用方用 `operator=` 喂了常量）⇒ literal 的值不随
 *      src 变化 ⇒ 驱动无效；
 *   ③ **已被真信号驱动** ⇒ 再驱动是 `set_src(0, …)` = last-wins ⇒ 静默接管。
 *   ⚠️ 判据 ③ **允许**覆盖「当前驱动是 literal」—— 那是别的组合子的**默认值**
 *      （ADR-054 形态 E）⇒ 与 `stream_pipeline.h` 的
 *      `detail::drive_upstream_ready` **同型同判据**。
 *      ⇒ ⚠️ 为什么**不直接复用**那个 helper：它被护栏 **R11** 钉在
 *      `stream_pipeline.h`（判据要求「3 个 pipe 都调它」），而本文件与
 *      `stream_pipeline.h` 的 include 关系是**反向**的 ⇒ 复用会打破 R11 的
 *      定位。⇒ ⇒ 体量相同、判据相同，**语义不得漂移**（改动 MUST 同步两处）。
 */
template <typename T, typename D>
inline void drive_master_ready(ch_stream<T> &upstream, const D &driver,
                               const char *what) {
    // ⚠️ **判据只有这一处**（B7）：`ch::core::diagnose_drive` 是框架级的
    //    **只读诊断** ⇒ ⇒ 本 helper 与 `stream_pipeline.h` 的
    //    `drive_upstream_ready` **共用**同一判定 ⇒ ⇒ 两份实现不会漂移
    //    ⇒ ⇒ **MUST NOT** 在此重新实现（护栏 R13 会检出）。
    auto *node = upstream.ready.impl();
    switch (ch::core::diagnose_drive(node)) {
    case ch::core::drive_state::no_node:
        CHFATAL_EXCEPTION(
            "[%s] 上游 input_stream.ready **没有节点**：`<<=` 在空目标上会另建"
            "节点并只绑到本地副本 ⇒ ⇒ 调用方收不到反压（静默失效）。"
            "修法：MUST 先对 input_stream 调 as_master()。", what);
        break;
    case ch::core::drive_state::literal:
        CHFATAL_EXCEPTION(
            "[%s] 上游 input_stream.ready 是**字面量**节点 ⇒ ⇒ literal 的值不随"
            " src 变化 ⇒ ⇒ 驱动无效（反压静默丢失）。"
            "修法：MUST NOT 用 operator= 给 input_stream.ready 喂常量。", what);
        break;
    case ch::core::drive_state::driven:
        CHFATAL_EXCEPTION(
            "[%s] 上游 input_stream.ready **已被真信号驱动** ⇒ ⇒ 再驱动是"
            " last-wins ⇒ ⇒ 会静默接管调用方的信号。"
            "修法：input_stream.ready 留给组合子驱动。", what);
        break;
    default:
        // `undriven`（可驱动）/ `driven_by_literal`（= 组合子的默认值 ⇒ 可覆盖）
        break;
    }
    upstream.ready <<= driver;
}

template <std::size_t I, std::size_t N, typename TupleT>
inline void join_combine_ready_one(TupleT &inputs, ch_bool out_ready) {
    auto &in = std::get<I>(inputs);
    ch_bool others =
        join_others_valid<I>(inputs);
    ch_bool ready_i = out_ready & others;
    drive_master_ready(in, ready_i, "stream_join_combine");
}

template <typename TupleT, std::size_t... I>
inline void join_combine_drive_ready(TupleT &inputs, ch_bool out_ready,
                                     std::index_sequence<I...>) {
    (join_combine_ready_one<I, sizeof...(I)>(inputs, out_ready), ...);
}

} // namespace detail

/**
 * Stream Fork - 将输入流复制到多个输出流（**广播**）
 *
 * ⭐ 同步契约见 **ADR-057**：`input_stream.ready = AND(各输出 ready)`；
 *    每个 `output_streams[i].ready` 是**形态 E 字段**（默认恒就绪 + 消费端
 *    `<<=` 覆盖）；`valid` / `payload` **只依赖输入侧**（MUST NOT 依赖任何 ready）。
 *
 * ⭐ 异步语义（`synchronous = false`）见 **ADR-091 D3.6**（dated 订正
 *    ADR-057 D2）：每输出 1 bit `consumed[i]` 状态，输出独立消费，
 *    输入在所有输出消费完（`consumed[i] | ready[i]` 全部成立）后才 ready。
 *
 * ⚠️ **接线纪律**：`input_stream` MUST 先 `as_master()`；
 *    `input_stream.ready` 由本组件驱动 ⇒ 调用方 MUST NOT 自行驱动它。
 */
template <typename T, unsigned N_OUTPUTS> struct StreamForkResult {
    ch_stream<T> input_stream;
    std::array<ch_stream<T>, N_OUTPUTS> output_streams;
};

template <typename T, unsigned N_OUTPUTS>
StreamForkResult<T, N_OUTPUTS> stream_fork(ch_stream<T> input_stream,
                                           bool synchronous = true) {
    static_assert(N_OUTPUTS >= 2, "stream_fork requires at least 2 outputs");

    StreamForkResult<T, N_OUTPUTS> result;

    if (synchronous) {
        // ── 同步 fork（ADR-057 · 语义不变）──
        // ── D3：数据面与反压面分离 ⇒ `valid` / `payload` MUST NOT 依赖任何 `ready` ──
        // ── D1：`input_stream.ready = AND(各输出 ready)` ──
        //
        // ⚠️ 顺序承重：**先**给每个输出建「默认恒就绪」的驱动（形态 E / ADR-054），
        //    **再**读它们的 `ready` ⇒ ⇒ 否则读到的是**空 proxy** ⇒ ⇒ `&` 拿到
        //    null 操作数 ⇒ ⇒ node_builder 报 "Invalid operands"（修复前的老问题）。
        ch_bool all_ready(true);
        for (unsigned i = 0; i < N_OUTPUTS; i++) {
            result.output_streams[i].payload = input_stream.payload;
            result.output_streams[i].valid = input_stream.valid;

            ch_bool default_ready(true); // 局部 literal 源（可被覆盖）
            result.output_streams[i].ready <<= default_ready;

            all_ready = all_ready & result.output_streams[i].ready;
        }

        // D5：上游 ready 由 fork 驱动（MUST `<<=`；带三处响亮拒绝）
        detail::drive_master_ready(input_stream, all_ready, "stream_fork");
    } else {
        // ── 异步 fork（ADR-091 D3.6 · 方程见 ADR）──
        // consumed[i]：该输出是否已经消费过当前这一笔输入（复位 0）
        std::vector<ch_reg<ch_bool>> consumed;
        consumed.reserve(N_OUTPUTS);
        for (unsigned i = 0; i < N_OUTPUTS; ++i) {
            consumed.emplace_back(ch_bool(false),
                                  "fork_consumed_" + std::to_string(i));
        }

        ch_bool all_ready(true);
        for (unsigned i = 0; i < N_OUTPUTS; ++i) {
            ch_bool consumed_i = consumed[i];
            result.output_streams[i].payload = input_stream.payload;
            result.output_streams[i].valid = input_stream.valid & !consumed_i;

            ch_bool default_ready(true); // 局部 literal 源（可被覆盖）
            result.output_streams[i].ready <<= default_ready;

            // in.ready = AND_i(consumed[i] | out[i].ready)
            all_ready =
                all_ready & (consumed_i | result.output_streams[i].ready);
        }

        // in.fire = in.valid & in.ready（in.ready == all_ready）
        ch_bool in_fire = input_stream.valid & all_ready;

        // D5：上游 ready 由 fork 驱动（MUST `<<=`；带三处响亮拒绝）
        detail::drive_master_ready(input_stream, all_ready, "stream_fork");

        for (unsigned i = 0; i < N_OUTPUTS; ++i) {
            ch_bool consumed_i = consumed[i];
            ch_bool out_fire_i = result.output_streams[i].valid &
                                 result.output_streams[i].ready;
            // consumed[i].next = select(in.fire, false, consumed[i] | out[i].fire)
            consumed[i]->next = select(in_fire, ch_bool(false),
                                       consumed_i | out_fire_i);
        }
    }

    // 结果里的 input_stream 只作**只读别名**（整体拷贝 ⇒ 字段共享同一节点）
    // ⚠️ MUST NOT 逐字段写 `result.input_stream.ready = input_stream.ready;`
    //    —— 静态判据 R8 会把「某处的 `.ready =`」读成**上游驱动用了
    //    `operator=`**（它只看 `xxx.ready =` 这个形态，不看前缀）⇒ ⇒ 误报。
    result.input_stream = input_stream;

    return result;
}

/**
 * Stream Join - 等待所有输入流都有效后传输
 */
template <typename T, unsigned N_INPUTS> struct StreamJoinResult {
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_stream<T> output_stream;
};

template <typename T, unsigned N_INPUTS>
StreamJoinResult<T, N_INPUTS>
stream_join(std::array<ch_stream<T>, N_INPUTS> input_streams) {
    StreamJoinResult<T, N_INPUTS> result;

    // 检查所有输入是否都有效
    ch_bool all_valid = true;
    for (unsigned i = 0; i < N_INPUTS; i++) {
        all_valid = all_valid & input_streams[i].valid;
        result.input_streams[i] = input_streams[i];
    }

    // 输出有效当且仅当所有输入都有效
    result.output_stream.valid = all_valid;

    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //
    // ⚠️ **为什么用 `<<=`**（P1-a 探针 ② 实测）：`ch_stream` 的**拷贝与原
    //   对象共享同一 ready 节点** ⇒ ⇒ ⇒ 组合子内部 `<<=` 能**穿透副本**驱动
    //   到**调用方** ⇒ ⇒ ⇒ ⇒ **调用方真收到反压**
    //   ⇒ ⇒ ⇒ ⇒ （`operator=` 只重绑定**副本** ⇒ ⇒ ⇒ **调用方被孤儿化**）
    //
    // ⚠️ **默认驱动 = 恒就绪**（= **既有旧语义**）⇒ ⇒ 未接背压时行为**逐位
    //   不变** ⇒ ⇒ ⇒ **零破坏**
    // ⚠️ **默认驱动的源用【局部】`ch_bool`**（同 mux 的注释 ⇒ ⇒ 探针 ⑩ A
    //   实测：局部源**可被覆盖** ✔ ⇒ ⇒ **零公开 API 变更**）
    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;

    // ADR-091 D3.3（dated 缺陷订正）：input[i].ready = output.ready & AND_{j≠i} valid[j]
    // （修复错拍先到输入被误消费/下游未收到）
    for (unsigned i = 0; i < N_INPUTS; i++) {
        ch_bool others_valid(true);
        for (unsigned j = 0; j < N_INPUTS; j++) {
            if (j != i) {
                others_valid = others_valid & input_streams[j].valid;
            }
        }
        result.input_streams[i].ready <<=
            result.output_stream.ready & others_valid;
    }

    // 合并所有输入的payload（这里简化为取第一个，实际应用可能需要合并函数）
    result.output_stream.payload = input_streams[0].payload;
    // 输出的ready信号由外部连接决定，不再假设总是就绪

    return result;
}

/**
 * Stream Join Combine - N 路异构 payload 汇合（ADR-091 D2#19 / D3.1）
 *
 * `OutBundle` 为输出 payload 的 Bundle 类型（`bundle_base` + `CH_BUNDLE_FIELDS_T`），
 * 其字段按 layout 顺序依次对应各输入 payload（输入按 `Ts...` 顺序打包，
 * 低字段 = 第 0 路输入）。总位宽 MUST 相等。
 */
template <typename OutBundle, typename... Ts> struct StreamJoinCombineResult {
    std::tuple<ch_stream<Ts>...> input_streams;
    ch_stream<OutBundle> output_stream;
};

template <typename OutBundle, typename... Ts>
StreamJoinCombineResult<OutBundle, Ts...>
stream_join_combine(std::tuple<ch_stream<Ts>...> input_streams) {
    static_assert(sizeof...(Ts) >= 2,
                  "stream_join_combine requires at least 2 inputs");
    static_assert(is_bundle_v<OutBundle>,
                  "stream_join_combine output payload MUST be a Bundle");
    constexpr unsigned N_INPUTS = sizeof...(Ts);
    constexpr unsigned TOTAL_WIDTH =
        (detail::stream_payload_width_v<Ts> + ... + 0);
    static_assert(get_bundle_width<OutBundle>() == TOTAL_WIDTH,
                  "stream_join_combine OutBundle width MUST equal sum of input widths");

    StreamJoinCombineResult<OutBundle, Ts...> result;
    result.input_streams = input_streams;

    ch_bool all_valid(true);
    ch_uint<TOTAL_WIDTH> combined = 0_d;

    // 打包 + 拼接（字段顺序 = Ts... 顺序，低位先）
    detail::join_combine_pack<TOTAL_WIDTH>(
        result.input_streams, all_valid, combined,
        std::make_index_sequence<N_INPUTS>{});

    result.output_stream.valid = all_valid;
    result.output_stream.payload =
        ch::core::deserialize<OutBundle>(combined);

    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;

    // ready_i = output.ready & AND_{j≠i} valid[j]
    detail::join_combine_drive_ready(
        result.input_streams, result.output_stream.ready,
        std::make_index_sequence<N_INPUTS>{});

    return result;
}

/**
 * Stream Mux Result - 流多路选择器返回结构体
 */
template <unsigned N_INPUTS, typename T> struct StreamMuxResult {
    ch_stream<T> output_stream;
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_uint<compute_idx_width(N_INPUTS)> select;
};

/**
 * Stream Mux - 流多路选择器
 */
template <unsigned N_INPUTS, typename T>
StreamMuxResult<N_INPUTS, T>
stream_mux(std::array<ch_stream<T>, N_INPUTS> input_streams,
           ch_uint<compute_idx_width(N_INPUTS)> select) {
    StreamMuxResult<N_INPUTS, T> result;
    result.input_streams = input_streams;
    result.select = select;

    // 使用chlib中的mux函数来选择payload（Bundle ⇒ pack/mux/unpack；ADR-091 D3.1）
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;
    std::array<StorageT, N_INPUTS> payloads;
    for (unsigned i = 0; i < N_INPUTS; i++) {
        payloads[i] = Traits::pack(input_streams[i].payload);
    }
    result.output_stream.payload =
        Traits::unpack(mux<N_INPUTS>(payloads, select));

    // 使用chlib中的or gate来计算选中的输入是否有效
    ch_bool selected_valid = false;
    for (unsigned i = 0; i < N_INPUTS; i++) {
        ch_bool is_selected =
            (select == make_uint<compute_idx_width(N_INPUTS)>(i));
        selected_valid =
            selected_valid | (input_streams[i].valid & is_selected);
    }

    result.output_stream.valid = selected_valid;

    // ⚠️⚠️ **ADR-054 形态 E（默认值 + 可覆盖）· P1-a**
    //
    // ⚠️ **为什么在这里建立 ready 链**（P1-a 探针 ②/⑧ 实测）：
    //   ① `ch_stream` 的**拷贝与原对象共享同一 ready 节点** ⇒ ⇒ 组合子内部
    //      用 `<<=` 能**穿透副本**驱动到**调用方** ⇒ ⇒ ⇒ **调用方真收到反压**；
    //   ② `output_stream.ready` MUST **有消费者**才会被求值（探针 ⑧ 反证组）
    //      ⇒ ⇒ 本处的 `is_selected & output_stream.ready` 就是那个消费者
    //      ⇒ ⇒ ⇒ **MUST 在组合子内部建立**（不能只等 `connect_ready`）。
    //
    // ⚠️ **MUST NOT** 用 `operator=`（MUST NOT 重绑定副本 ⇒ ⇒ 调用方被孤儿化）
    //
    // ⚠️ **默认驱动 = 恒就绪**（= **既有旧语义**）⇒ ⇒ 未接背压时行为**逐位
    //   不变**⇒ ⇒ ⇒ **零破坏** ⇒ ⇒ 消费端可直接 `<<=` 覆盖它（**单阶段**）。
    // ⚠️ **默认驱动的源用【局部】`ch_bool`**（P1-a 探针 ⑩ A 实测：局部源
    //   **可被覆盖** ✔）⇒ ⇒ **无需**给结果 struct 加成员 ⇒ ⇒ ⇒ **零公开 API
    //   变更** ✔
    //   ⚠️ **为什么局部源够用**：框架**无引用计数、无析构** ⇒ ⇒ 节点不随
    //   C++ 对象析构而失效 ⇒ ⇒ 源**持久有效** ⇒ ⇒ 覆盖**必然传播** ✔
    //   ⚠️ ⚠️ **与 fifo 的差异**（**如实登记**）：fifo 的
    //   `StreamFifoResult::default_ready_source` 是**成员**（⇒ 源随结果对象
    //   存活）⇒ ⇒ 本处用**局部** ⇒ ⇒ **源与结果对象的生命周期不同**
    //   ⇒ ⇒ ⇒ 但**行为等价**（两者都「持久有效」）⇒ ⇒ ⇒ ⇒ ⇒
    //   ⇒ ⇒ ⇒ ⚠️ **本处 MUST NOT 改成 `operator=`**（⇒ ⇒ 重绑定 ⇒ ⇒ 字段
    //   变成 literal-backed ⇒ ⇒ 覆盖**无效**）
    ch_bool default_ready(true);                         // ① 局部 literal 源
    result.output_stream.ready <<= default_ready;        // ② 默认恒就绪

    for (unsigned i = 0; i < N_INPUTS; i++) {
        ch_bool is_selected =
            (result.select == make_uint<compute_idx_width(N_INPUTS)>(i));
        result.input_streams[i].ready <<=
            (is_selected & result.output_stream.ready);
    }

    return result;
}

/**
 * Stream Mux Connect Ready - 连接 MUX 的 ready 信号
 * 在设置好 output_stream.ready 后调用此函数来连接 input ready 信号
 */
template <unsigned N_INPUTS, typename T>
void stream_mux_connect_ready(StreamMuxResult<N_INPUTS, T>& mux_result) {
    for (unsigned i = 0; i < N_INPUTS; i++) {
        ch_bool is_selected =
            (mux_result.select == make_uint<compute_idx_width(N_INPUTS)>(i));
        // ⚠️⚠️ **连接手段 MUST 是 `<<=`（数据流边），MUST NOT 是 `operator=`**
        //    （ADR-045 决策 0-B 第 2 条 + ADR-054 §3.2 第 2 条）
        //
        //    ⚠️ **为什么 `operator=` 是错的**：`result.input_streams = input_streams;`
        //    拷贝后，**结果对象的 ready 字段与调用方的 ready 字段是【同一个节点】**
        //    ⇒ ⇒ `operator=`（节点**重绑定**）只改**结果对象里那个成员指针**
        //    ⇒ ⇒ 调用方的节点**被孤儿化**（永远没有驱动）
        //    ⇒ ⇒ **调用方的上游永远收不到 ready** ⇒ ⇒ **静默**。
        //    ⇒ ⇒ `<<=` 走 `set_src(0, …)` ⇒ ⇒ 在**共享的那个节点**上建数据流边
        //    ⇒ ⇒ 调用方的上游**真的**收到 ready ✔
        //
        // ⚠️⚠️ **P1-a（ADR-054 形态 E · 单阶段 · architect 裁决 2026-11-01）**：
        //    `stream_mux` **内部已建立**这条 ready 链（⇒ ⇒ 因为
        //    `output_stream.ready` MUST **有消费者**才会被求值 ⇒ ⇒ 探针 ⑧）
        //    ⇒ ⇒ ⇒ **本函数现在是「幂等重连」**（`<<=` = `set_src` 覆盖 ⇒ ⇒
        //    重复调用**不报错**、行为不变）⇒ ⇒ ⇒ **可保留为向后兼容入口**
        //    ⇒ ⇒ ⇒ ⇒ **消费端覆盖 ready MUST 直接 `<<=` 到
        //    `result.output_stream.ready`**（⇒ ⇒ **单阶段** ⇒ ⇒ 无需本函数）
        //    ⇒ ⇒ ⇒ ⇒ ⚠️ **本函数 MUST NOT** 照搬 fifo 的「多驱动拒绝」
        //    守卫（⇒ ⇒ 那样会让重复调用抛异常 ⇒ ⇒ 破坏幂等性）。
        mux_result.input_streams[i].ready <<=
            (is_selected & mux_result.output_stream.ready);
    }
}

/**
 * Stream Demux - 流解复用器
 */
/**
 * Stream Demux Result —— 见下方 `stream_demux` 的契约（**ADR-056**）
 */
template <typename T, unsigned N_OUTPUTS> struct StreamDemuxResult {
    ch_stream<T> input_stream;
    std::array<ch_stream<T>, N_OUTPUTS> output_streams;
    ch_uint<compute_idx_width(N_OUTPUTS)> select;
};

template <typename T, unsigned N_OUTPUTS>
StreamDemuxResult<T, N_OUTPUTS>
stream_demux(ch_stream<T> input_stream,
             ch_uint<compute_idx_width(N_OUTPUTS)> select) {
    StreamDemuxResult<T, N_OUTPUTS> result;
    result.select = select;

    // 使用 chlib 的 demux 处理数据面（**当拍**选通，组合 0-cycle）
    // Bundle ⇒ pack 后 demux，输出逐路 unpack（ADR-091 D3.1）
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;
    StorageT packed_in = Traits::pack(input_stream.payload);
    auto demux_outputs = demux<N_OUTPUTS>(packed_in, select);

    // ── ADR-056 D1：`input_stream.ready` = **被选中**输出的 ready（消费端 ⇒ 上游）──
    // ── D4：`select` 越界 ⇒ 全 `valid = 0` **且** `input.ready = 0` ──
    //
    // ⚠️ 顺序承重：**先**给每个输出建「默认恒就绪」的驱动（形态 E / ADR-054），
    //    **再**读它们的 `ready` ⇒ ⇒ 否则读到空 proxy ⇒ `&` / `|` 拿到 null
    //    操作数 ⇒ node_builder 报 "Invalid operands"。
    ch_bool in_range(false);        // select 是否落在 [0, N_OUTPUTS)
    ch_bool selected_ready(false);  // 被选中输出的 ready

    for (unsigned i = 0; i < N_OUTPUTS; i++) {
        ch_bool is_selected =
            (select == make_uint<compute_idx_width(N_OUTPUTS)>(i));

        // D3：数据面 —— `valid` 只依赖 `input.valid`（MUST NOT 依赖任何 ready）
        result.output_streams[i].payload = Traits::unpack(demux_outputs[i]);
        result.output_streams[i].valid = input_stream.valid & is_selected;

        // D2：形态 E —— 默认恒就绪 + 消费端 `<<=` 覆盖
        ch_bool default_ready(true);   // 局部 literal 源（可被覆盖）
        result.output_streams[i].ready <<= default_ready;

        selected_ready =
            selected_ready | (is_selected & result.output_streams[i].ready);
        in_range = in_range | is_selected;
    }

    // D4：越界时 `in_range == 0` ⇒ ready 落 0（**上游停顿**是可观测的，
    //      而不是「ready=1 并丢弃」那种静默丢数据）
    ch_bool upstream_ready = in_range & selected_ready;

    // D1 / D5：上游 ready 由 demux 驱动（MUST `<<=`；带三处响亮拒绝）
    detail::drive_master_ready(input_stream, upstream_ready, "stream_demux");

    // 结果里的 input_stream 只作**只读别名**（整体拷贝 ⇒ 字段共享同一节点）
    result.input_stream = input_stream;

    return result;
}

/**
 * Stream Mux with Stream-Select —— Safe-select Mux（ADR-091 D3.7）
 * `joinSel` 式全同步握手：select 是一个 Stream token，恰好随一笔输出事务
 * 消费一次；`out.ready=0` 时 select 不消费、路由/payload 稳定；
 * 越界 select ⇒ out.valid=0、全部 input.ready=0、select_stream.ready=0。
 */
template <unsigned N_INPUTS, typename T> struct StreamMuxSelectResult {
    ch_stream<T> output_stream;
    std::array<ch_stream<T>, N_INPUTS> input_streams;
    ch_stream<ch_uint<compute_idx_width(N_INPUTS)>> select_stream;
};

template <unsigned N_INPUTS, typename T>
StreamMuxSelectResult<N_INPUTS, T>
stream_mux_with_select(
    std::array<ch_stream<T>, N_INPUTS> input_streams,
    ch_stream<ch_uint<compute_idx_width(N_INPUTS)>> select_stream) {
    static_assert(N_INPUTS >= 2, "stream_mux_with_select requires N >= 2");
    constexpr unsigned IdxWidth = compute_idx_width(N_INPUTS);
    using IdxT = ch_uint<IdxWidth>;
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;

    StreamMuxSelectResult<N_INPUTS, T> result;
    result.input_streams = input_streams;
    result.select_stream = select_stream;

    IdxT sel_idx = select_stream.payload;

    // in[sel].valid（越界 ⇒ 0）
    ch_bool selected_input_valid(false);
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        ch_bool is_sel = (sel_idx == make_uint<IdxWidth>(i));
        selected_input_valid =
            selected_input_valid | (is_sel & input_streams[i].valid);
    }

    // payload mux（Bundle ⇒ pack/unpack）
    std::array<StorageT, N_INPUTS> payloads;
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        payloads[i] = Traits::pack(input_streams[i].payload);
    }
    result.output_stream.payload =
        Traits::unpack(mux<N_INPUTS>(payloads, sel_idx));

    // out.valid = sel.valid & in[sel].valid
    result.output_stream.valid = select_stream.valid & selected_input_valid;

    // 形态 E：输出 ready 默认恒就绪 + 可被消费端覆盖
    ch_bool default_ready(true);
    result.output_stream.ready <<= default_ready;

    // sel.ready = in[sel].valid & out.ready
    result.select_stream.ready <<=
        selected_input_valid & result.output_stream.ready;

    // in[i].ready = (i == sel) & sel.valid & out.ready
    for (unsigned i = 0; i < N_INPUTS; ++i) {
        ch_bool is_sel = (sel_idx == make_uint<IdxWidth>(i));
        result.input_streams[i].ready <<=
            is_sel & select_stream.valid & result.output_stream.ready;
    }

    return result;
}

/**
 * Stream Demux with Stream-Select —— Safe-select Demux（ADR-091 D3.7）
 * `joinSel` 式全同步握手；越界 select ⇒ 全输出 valid=0、input.ready=0、
 * select_stream.ready=0（不消费 select）。
 */
template <typename T, unsigned N_OUTPUTS> struct StreamDemuxSelectResult {
    ch_stream<T> input_stream;
    std::array<ch_stream<T>, N_OUTPUTS> output_streams;
    ch_stream<ch_uint<compute_idx_width(N_OUTPUTS)>> select_stream;
};

template <typename T, unsigned N_OUTPUTS>
StreamDemuxSelectResult<T, N_OUTPUTS>
stream_demux_with_select(
    ch_stream<T> input_stream,
    ch_stream<ch_uint<compute_idx_width(N_OUTPUTS)>> select_stream) {
    static_assert(N_OUTPUTS >= 2, "stream_demux_with_select requires N >= 2");
    constexpr unsigned IdxWidth = compute_idx_width(N_OUTPUTS);
    using IdxT = ch_uint<IdxWidth>;
    using Traits = detail::stream_payload_traits<T>;
    using StorageT = typename Traits::storage_t;

    StreamDemuxSelectResult<T, N_OUTPUTS> result;
    result.select_stream = select_stream;

    IdxT sel_idx = select_stream.payload;

    StorageT packed_in = Traits::pack(input_stream.payload);
    auto demux_outputs = demux<N_OUTPUTS>(packed_in, sel_idx);

    ch_bool in_range(false);
    ch_bool selected_ready(false);

    for (unsigned i = 0; i < N_OUTPUTS; ++i) {
        ch_bool is_sel = (sel_idx == make_uint<IdxWidth>(i));
        in_range = in_range | is_sel;

        result.output_streams[i].payload = Traits::unpack(demux_outputs[i]);
        result.output_streams[i].valid =
            select_stream.valid & input_stream.valid & is_sel;

        ch_bool default_ready(true);
        result.output_streams[i].ready <<= default_ready;

        selected_ready =
            selected_ready | (is_sel & result.output_streams[i].ready);
    }

    // input.ready = sel.valid & out[sel].ready（越界 ⇒ 0）
    ch_bool upstream_ready =
        select_stream.valid & in_range & selected_ready;
    detail::drive_master_ready(input_stream, upstream_ready,
                               "stream_demux_with_select");

    // select_stream.ready = sel.valid & in.valid & out[sel].ready
    result.select_stream.ready <<= select_stream.valid & input_stream.valid &
                                   in_range & selected_ready;

    result.input_stream = input_stream;

    return result;
}

} // namespace chlib

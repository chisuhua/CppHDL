#pragma once
// include/ch-cpu/core/payload_codec.h —— ISA-independent StagePayload pack/unpack
// ADR-096 D4 / D7 R1:
//   · 级间 StagePayload 宽度达 220 位；库的 serialize/deserialize 起点是
//     `ch_uint<W>(0)` 字面量，而 ch_literal_runtime 把字面量宽度夹到 64 位
//     （`w > 64 ? 64 : w`）⇒ 超过 64 位的 payload 打包结果被截断为 64 位。
//   · 这里用 zext<W>(ch_uint<64>(0)) 作为宽目标位串（W > 64 时），
//     并沿用 get_bundle_layout 的字段顺序做 bits_update / bits 提取。
//   · 语义与 bundle_serialization.h 的 serialize/deserialize 一致（含嵌套字段）。
#include "core/bool.h"
#include "core/bundle/bundle_layout.h"
#include "core/bundle/bundle_meta.h"
#include "core/bundle/bundle_traits.h"
#include "core/operators.h"
#include "core/traits.h"
#include "core/uint.h"
#include <tuple>
#include <type_traits>

namespace ch::ch_cpu {

using ch::core::bit_select;
using ch::core::bits;
using ch::core::bits_update;
using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::core::ch_width_v;
using ch::core::get_bundle_layout;
using ch::core::get_bundle_width;
using ch::core::is_bundle_v;
using ch::core::zext;

// 任意宽度的零值（>64 位不能走字面量路径）
template <unsigned W> inline ch_uint<W> ch_cpu_zero() {
    if constexpr (W <= 64) {
        return ch_uint<W>(0);
    } else {
        return zext<W>(ch_uint<64>(0));
    }
}

template <typename BundleT> inline auto ch_cpu_pack(const BundleT &bundle);

template <typename BundleT, std::size_t I = 0>
inline void ch_cpu_pack_impl(
    const BundleT &bundle,
    ch_uint<get_bundle_width<BundleT>()> &result, unsigned &offset) {
    constexpr auto layout = get_bundle_layout<BundleT>();
    constexpr std::size_t N = std::tuple_size_v<decltype(layout)>;
    if constexpr (I < N) {
        const auto &f = std::get<I>(layout);
        auto &field_ref = bundle.*(f.ptr);
        using FieldType = std::remove_cvref_t<decltype(field_ref)>;
        if constexpr (is_bundle_v<FieldType>) {
            constexpr unsigned fw = get_bundle_width<FieldType>();
            auto sub = ch_cpu_pack<FieldType>(field_ref);
            result = bits_update<fw>(result, sub, offset);
            offset += fw;
        } else {
            constexpr unsigned fw = ch_width_v<FieldType>;
            result = bits_update<fw>(result, field_ref, offset);
            offset += fw;
        }
        ch_cpu_pack_impl<BundleT, I + 1>(bundle, result, offset);
    }
}

template <typename BundleT> inline auto ch_cpu_pack(const BundleT &bundle) {
    static_assert(is_bundle_v<BundleT>,
                  "ch_cpu_pack only works with Bundle types");
    constexpr unsigned W = get_bundle_width<BundleT>();
    ch_uint<W> result = ch_cpu_zero<W>();
    unsigned offset = 0;
    ch_cpu_pack_impl(bundle, result, offset);
    return result;
}

template <typename BundleT, unsigned W, std::size_t I = 0>
inline void ch_cpu_unpack_impl(const ch_uint<W> &src_bits, BundleT &bundle,
                               unsigned &offset) {
    constexpr auto layout = get_bundle_layout<BundleT>();
    constexpr std::size_t N = std::tuple_size_v<decltype(layout)>;
    if constexpr (I < N) {
        const auto &f = std::get<I>(layout);
        auto &field_ref = bundle.*(f.ptr);
        using FieldType = std::remove_reference_t<decltype(field_ref)>;
        if constexpr (is_bundle_v<FieldType>) {
            constexpr unsigned fw = get_bundle_width<FieldType>();
            auto field_bits = bits<fw>(src_bits, offset);
            field_ref.create_field_nodes();
            unsigned sub_off = 0;
            ch_cpu_unpack_impl<FieldType, fw, std::size_t(0)>(
                field_bits, field_ref, sub_off);
            offset += fw;
        } else if constexpr (std::is_same_v<FieldType, ch_bool>) {
            auto field_bit = bit_select(src_bits, offset);
            field_ref <<= field_bit;
            offset++;
        } else {
            constexpr unsigned fw = ch_width_v<FieldType>;
            auto field_bits = bits<fw>(src_bits, offset);
            field_ref <<= field_bits;
            offset += fw;
        }
        ch_cpu_unpack_impl<BundleT, W, I + 1>(src_bits, bundle, offset);
    }
}

// 嵌套字段的 offset 在子 bundle 内部独立计数（0 起），调用方累加 fw；
// 因此提供独立的子解包入口。
template <typename BundleT, unsigned W>
inline void ch_cpu_unpack_to(const ch_uint<W> &src_bits, BundleT &bundle) {
    static_assert(is_bundle_v<BundleT>,
                  "ch_cpu_unpack_to only works with Bundle types");
    bundle.create_field_nodes();
    unsigned offset = 0;
    ch_cpu_unpack_impl<BundleT, W, std::size_t(0)>(src_bits, bundle, offset);
}

template <typename BundleT, unsigned W>
inline BundleT ch_cpu_unpack(const ch_uint<W> &src_bits) {
    static_assert(is_bundle_v<BundleT>,
                  "ch_cpu_unpack only works with Bundle types");
    BundleT bundle;
    ch_cpu_unpack_to(src_bits, bundle);
    return bundle;
}

} // namespace ch::ch_cpu

#pragma once
// ────────────────────────────────────────────────────────────────
// canonical/fields.h —— 规范字段编码常量（ADR-092 D2 / ADR-093 D2）
//
// 规范 Bundle 内 opcode / resp / burst 一律以 `ch_uint<N>` 承载；
// 本头只提供编译期常量（供 L2 适配器与字段契约表引用，不产生协议依赖）。
// 编码 / 保留位登记：`.rddf/checks/interconnect-canonical-fields.md`
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/uint.h"
#include <type_traits>

namespace ch::interconnect::canonical {

using ch::core::ch_bool;
using ch::core::ch_uint;

// 规范字段宽度
inline constexpr unsigned kOpcodeWidth = 4;
inline constexpr unsigned kRespWidth = 3;
inline constexpr unsigned kBurstWidth = 2;
inline constexpr unsigned kSizeWidth = 3;
inline constexpr unsigned kLenWidth = 8;

// opcode 编码（0..5 已定义；6..15 保留）
inline constexpr uint64_t kOpGet = 0;
inline constexpr uint64_t kOpPutFull = 1;
inline constexpr uint64_t kOpPutPartial = 2;
inline constexpr uint64_t kOpHint = 3;
inline constexpr uint64_t kOpArithmetic = 4;
inline constexpr uint64_t kOpLogical = 5;
inline constexpr uint64_t kOpReservedFirst = 6;
inline constexpr uint64_t kOpReservedLast = 15;

// resp 封闭枚举（0..5 已定义；6..7 保留）
inline constexpr uint64_t kRespOkay = 0;
inline constexpr uint64_t kRespExOkay = 1;
inline constexpr uint64_t kRespSlaveErr = 2;
inline constexpr uint64_t kRespDecErr = 3;
inline constexpr uint64_t kRespRetry = 4;
inline constexpr uint64_t kRespDenied = 5;
inline constexpr uint64_t kRespReservedFirst = 6;

// burst 编码（INCR/FIXED 首期支持；WRAP 编译期拒收；3 保留）
inline constexpr uint64_t kBurstIncr = 0;
inline constexpr uint64_t kBurstFixed = 1;
inline constexpr uint64_t kBurstWrap = 2;
inline constexpr uint64_t kBurstReserved = 3;

// 首期最大拍数（len 为 beat 数减一）
inline constexpr unsigned kMaxBeats = 256;

// 编译期受支持 opcode 集合（掩码位 i = 支持 opcode i）
inline constexpr uint64_t kDefaultOpcodeMask =
    (uint64_t(1) << kOpGet) | (uint64_t(1) << kOpPutFull) |
    (uint64_t(1) << kOpPutPartial);

template <uint64_t OPCODE_MASK>
inline ch_bool opcode_supported(ch_uint<kOpcodeWidth> opcode) {
    ch_bool ok = ch_bool(false);
    for (unsigned i = 0; i < 16; ++i) {
        if ((OPCODE_MASK & (uint64_t(1) << i)) != 0) {
            ok = ok | (opcode == ch_uint<kOpcodeWidth>(static_cast<uint64_t>(i)));
        }
    }
    return ok;
}

// ── 编译期能力/边界守卫（A3 负例 TU 的固定诊断 token 载体）──

template <bool SINGLE_BEAT_PROTOCOL, bool REQUESTS_BURST>
struct MemMappedBurstSupport {
    static_assert(!(SINGLE_BEAT_PROTOCOL && REQUESTS_BURST),
                  "interconnect-burst-single-beat: 单拍协议请求 burst 编译期拒收");
    static constexpr bool ok = true;
};

template <unsigned BURST>
struct MemMappedBurstGuard {
    static_assert(BURST != kBurstWrap,
                  "interconnect-wrap-unsupported: WRAP 首期不支持（编译期拒收）");
    static constexpr bool ok = true;
};

template <unsigned OUTSTANDING>
struct MemMappedOutstandingGuard {
    static_assert(OUTSTANDING <= 1,
                  "interconnect-multi-outstanding: 首期多 outstanding 编译期拒收");
    static constexpr bool ok = true;
};

template <uint64_t MASK, unsigned OP>
struct MemMappedOpcodeGuard {
    static_assert(((MASK >> OP) & 1) != 0,
                  "interconnect-opcode-disabled: 编译期禁用 opcode 请求拒收");
    static constexpr bool ok = true;
};

template <typename A, typename B>
struct InterconnectCrossFamilyGuard {
    static_assert(std::is_same_v<A, B>,
                  "interconnect-cross-family: 隐式跨族连接编译期拒收（仅显式桥接）");
    static constexpr bool ok = true;
};

template <unsigned WIDTH_BITS>
struct PacketChannelExtraHeaderGuard {
    static_assert(WIDTH_BITS <= 64,
                  "interconnect-extra-header-too-wide: ExtraHeader 超宽编译期拒收");
    static constexpr bool ok = true;
};

template <bool IN_HOST_IO>
struct InterconnectPortsIoGuard {
    static_assert(IN_HOST_IO,
                  "interconnect-ports-outside-io: XxxPorts MUST 位于宿主 __io 内");
    static constexpr bool ok = true;
};

template <bool RST_N_INSIDE_PORTS>
struct InterconnectRstNPortsGuard {
    static_assert(!RST_N_INSIDE_PORTS,
                  "interconnect-rst-n-in-ports: rst_n MUST 留在 wrapper 根级，不得放进 XxxPorts");
    static constexpr bool ok = true;
};

} // namespace ch::interconnect::canonical

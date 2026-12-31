#pragma once
// tests/ch_verif_stream_codec.h —— ADR-105 边界流族 · **宿主 C++ 编解码**（**测试侧**）
//
// ⚠️ **为什么在测试侧**：CPU-profile 的字段编解码**必须**是纯宿主 `uint64_t` 位运算 ——
//   `include/ch-cpu/core/payload_codec.h` 的 `ch_cpu_pack` / `ch_cpu_unpack` 是
//   **建 HDL 节点**的硬件算子（`bits_update` / `<<=`）⇒ 在验证库的 BFM 驱动路径调用它
//   会**在 context 里新建硬件节点** ⇒ 破 ADR-104「不产生硬件节点」纪律。
//   ⇒ 本头**不** include 任何 ch-cpu 头、不碰任何 HDL 节点。
//
// ⚠️ 本头文件名与导出符号 MUST 出现在 V12① 的**库内禁词表**里（`include/ch-verif/**`
//   内 MUST NOT 出现 `ch_verif_stream_codec`）⇒ 库内一旦出现即判红。
//
// 位段布局（**逐字对应** `include/ch-cpu/core/channel_profile.h` 的字段顺序 +
// `include/interconnect/canonical/packet_channel.h` 的强制字段顺序
// `fields → dst → opcode → last`）：
//
//   A（addr payload · PA=60）：addr@0(32) size@32(3) len@35(8) mask@43(4) tag@47(4)
//                             dst@51(4) opcode@55(4) last@59(1)
//   DW（data payload · PDW=49）：data@0(32) mask@32(4) tag@36(4) dst@40(4)
//                             opcode@44(4) last@48(1)
//   R（rsp payload · PR=53）：data@0(32) mask@32(4) status@36(3) tag@39(4)
//                             bad@43(1) dst@44(4) opcode@48(4) last@52(1)
//
// ⇒ **位段偏移由本表唯一定义**（测试侧单一真相）⇒ 期望值与激励**同源**。
#include <cstdint>

namespace ch_verif_stream_codec {

// ── 位宽（与 ch-cpu 的 profile 一致；`static_assert` 钉死）─────────────────
inline constexpr unsigned kAw = 32;
inline constexpr unsigned kIdw = 4;
inline constexpr unsigned kDw = 32;
inline constexpr unsigned kSw = 4;
inline constexpr unsigned kSizeW = 3;
inline constexpr unsigned kLenW = 8;
inline constexpr unsigned kDstW = 4;
inline constexpr unsigned kOpcodeW = 4;
inline constexpr unsigned kRespW = 3;
inline constexpr unsigned kLastW = 1;

inline constexpr unsigned kAddrPayloadW = 60;
inline constexpr unsigned kDataPayloadW = 49;
inline constexpr unsigned kRspPayloadW = 53;

static_assert(kAw + kSizeW + kLenW + kSw + kIdw + kDstW + kOpcodeW + kLastW == kAddrPayloadW,
              "ch-verif-stream-codec: A payload width MUST be 60");
static_assert(kDw + kSw + kIdw + kDstW + kOpcodeW + kLastW == kDataPayloadW,
              "ch-verif-stream-codec: DW payload width MUST be 49");
static_assert(kDw + kSw + kRespW + kIdw + 1 + kDstW + kOpcodeW + kLastW == kRspPayloadW,
              "ch-verif-stream-codec: R payload width MUST be 53");

// ── 位段偏移（**逐字**对应上面的布局表）──────────────────────────────────
inline constexpr unsigned kAddrOff = 0;
inline constexpr unsigned kSizeOff = kAddrOff + kAw;                       // 32
inline constexpr unsigned kLenOff = kSizeOff + kSizeW;                      // 35
inline constexpr unsigned kMaskOff = kLenOff + kLenW;                       // 43
inline constexpr unsigned kTagOff = kMaskOff + kSw;                         // 47
inline constexpr unsigned kDstOff = kTagOff + kIdw;                         // 51
inline constexpr unsigned kOpOff = kDstOff + kDstW;                         // 55
inline constexpr unsigned kLastOff = kOpOff + kOpcodeW;                     // 59

inline constexpr unsigned kDataOff = 0;
inline constexpr unsigned kDataMaskOff = kDataOff + kDw;                   // 32
inline constexpr unsigned kDataTagOff = kDataMaskOff + kSw;                 // 36
inline constexpr unsigned kDataDstOff = kDataTagOff + kIdw;                 // 40
inline constexpr unsigned kDataOpOff = kDataDstOff + kDstW;                 // 44
inline constexpr unsigned kDataLastOff = kDataOpOff + kOpcodeW;              // 48

inline constexpr unsigned kRspDataOff = 0;
inline constexpr unsigned kRspMaskOff = kRspDataOff + kDw;                  // 32
inline constexpr unsigned kRspStatusOff = kRspMaskOff + kSw;                // 36
inline constexpr unsigned kRspTagOff = kRspStatusOff + kRespW;             // 39
inline constexpr unsigned kRspBadOff = kRspTagOff + kIdw;                  // 43
inline constexpr unsigned kRspDstOff = kRspBadOff + 1;                     // 44
inline constexpr unsigned kRspOpOff = kRspDstOff + kDstW;                 // 48
inline constexpr unsigned kRspLastOff = kRspOpOff + kOpcodeW;             // 52

inline constexpr std::uint64_t mask_of(unsigned width, unsigned off) {
    return (width >= 64) ? ~0ull : ((1ull << width) - 1ull) << off;
}

inline constexpr std::uint64_t pack_field(std::uint64_t value, unsigned width, unsigned off) {
    return (value << off) & mask_of(width, off);
}

// ── A 通道（请求）─────────────────────────────────────────────────────────
inline constexpr std::uint64_t pack_addr(std::uint64_t addr, std::uint64_t size,
                                          std::uint64_t len, std::uint64_t mask,
                                          std::uint64_t tag, std::uint64_t dst,
                                          std::uint64_t opcode, bool last) {
    return pack_field(addr, kAw, kAddrOff) | pack_field(size, kSizeW, kSizeOff) |
           pack_field(len, kLenW, kLenOff) | pack_field(mask, kSw, kMaskOff) |
           pack_field(tag, kIdw, kTagOff) | pack_field(dst, kDstW, kDstOff) |
           pack_field(opcode, kOpcodeW, kOpOff) | pack_field(last ? 1ull : 0ull, kLastW, kLastOff);
}

// ── DW 通道（写数据）──────────────────────────────────────────────────────
inline constexpr std::uint64_t pack_data(std::uint64_t data, std::uint64_t mask,
                                          std::uint64_t tag, std::uint64_t dst,
                                          std::uint64_t opcode, bool last) {
    return pack_field(data, kDw, kDataOff) | pack_field(mask, kSw, kDataMaskOff) |
           pack_field(tag, kIdw, kDataTagOff) | pack_field(dst, kDstW, kDataDstOff) |
           pack_field(opcode, kOpcodeW, kDataOpOff) |
           pack_field(last ? 1ull : 0ull, kLastW, kDataLastOff);
}

// ── R 通道（响应）─────────────────────────────────────────────────────────
inline constexpr std::uint64_t pack_rsp(std::uint64_t data, std::uint64_t mask,
                                        std::uint64_t status, std::uint64_t tag, bool bad,
                                        std::uint64_t dst, std::uint64_t opcode, bool last) {
    return pack_field(data, kDw, kRspDataOff) | pack_field(mask, kSw, kRspMaskOff) |
           pack_field(status, kRespW, kRspStatusOff) | pack_field(tag, kIdw, kRspTagOff) |
           pack_field(bad ? 1ull : 0ull, 1, kRspBadOff) | pack_field(dst, kDstW, kRspDstOff) |
           pack_field(opcode, kOpcodeW, kRspOpOff) |
           pack_field(last ? 1ull : 0ull, kLastW, kRspLastOff);
}

// ── 解包（断言侧：把观测到的字拆回字段）─────────────────────────────────
inline constexpr std::uint64_t field_of(std::uint64_t packed, unsigned width, unsigned off) {
    return (packed >> off) & ((width >= 64) ? ~0ull : ((1ull << width) - 1ull));
}

inline constexpr std::uint64_t rsp_data(std::uint64_t p) { return field_of(p, kDw, kRspDataOff); }
inline constexpr std::uint64_t rsp_mask(std::uint64_t p) { return field_of(p, kSw, kRspMaskOff); }
inline constexpr std::uint64_t rsp_status(std::uint64_t p) {
    return field_of(p, kRespW, kRspStatusOff);
}
inline constexpr std::uint64_t rsp_tag(std::uint64_t p) { return field_of(p, kIdw, kRspTagOff); }
inline constexpr bool rsp_bad(std::uint64_t p) { return field_of(p, 1, kRspBadOff) != 0; }

// ── A / DW 通道解包（断言侧 · 与 pack_* 同源位段）────────────────────────
inline constexpr std::uint64_t a_addr(std::uint64_t p) { return field_of(p, kAw, kAddrOff); }
inline constexpr std::uint64_t a_size(std::uint64_t p) {
    return field_of(p, kSizeW, kSizeOff);
}
inline constexpr std::uint64_t a_mask(std::uint64_t p) { return field_of(p, kSw, kMaskOff); }
inline constexpr std::uint64_t a_tag(std::uint64_t p) { return field_of(p, kIdw, kTagOff); }
inline constexpr std::uint64_t a_opcode(std::uint64_t p) {
    return field_of(p, kOpcodeW, kOpOff);
}
inline constexpr bool a_last(std::uint64_t p) { return field_of(p, 1, kLastOff) != 0; }

inline constexpr std::uint64_t dw_data(std::uint64_t p) { return field_of(p, kDw, kDataOff); }
inline constexpr std::uint64_t dw_mask(std::uint64_t p) {
    return field_of(p, kSw, kDataMaskOff);
}
inline constexpr std::uint64_t dw_tag(std::uint64_t p) {
    return field_of(p, kIdw, kDataTagOff);
}
inline constexpr std::uint64_t dw_opcode(std::uint64_t p) {
    return field_of(p, kOpcodeW, kDataOpOff);
}
inline constexpr bool dw_last(std::uint64_t p) { return field_of(p, 1, kDataLastOff) != 0; }

// ── IF/ID 级间载荷（`IfIdPayloadT`：pc@0(32) instr@32(32)）───────────────
// ⚠️ 该端口组属**内部级间 stage token**（不在流族覆盖表 B 内）⇒ 仅作
//    fetch 单元观测口的解码用。
inline constexpr std::uint64_t pack_if_id(std::uint64_t pc, std::uint64_t instr) {
    return (pc & 0xFFFFFFFFull) | ((instr & 0xFFFFFFFFull) << 32);
}

}  // namespace ch_verif_stream_codec

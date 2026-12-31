#pragma once
// tests/ch_verif_stream_faces.h —— ADR-105 边界流族 · **测试侧**面类型（纯端口叶引用）
//
// CPU-profile 三通道的「面」：`{payload, valid, ready}` 三个**端口叶引用**，
// 直接喂给 `ch::ch_verif::StreamProducer` / `StreamConsumer`（traits 只做纯叶映射）。
//
//   · `AOutFace`  —— `a_out` / `i_a` / `d_a`（`StreamOutPorts<PA>`）⇒ **consumer** 面
//   · `DwOutFace` —— `dw_out` / `d_dw`（`StreamOutPorts<PDW>`）⇒ **consumer** 面
//   · `RInFace`   —— `r_in` / `i_r` / `d_r`（`StreamInPorts<PR>`）⇒ **producer** 面
//
// ⚠️ 测试侧支持头（**不是库**）：允许 include `ch-verif/**` 与 CPU-profile 位宽常量
//    （来自 `ch_verif_stream_codec.h`）—— 库内无 codec 是 ADR-105 的纪律。
#include "ch.hpp"
#include "core/bool.h"
#include "core/io.h"
#include "core/uint.h"

#include "ch_verif_stream_codec.h"

namespace ch_verif_test {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;

struct AOutFace {
    ch_out<ch_uint<ch_verif_stream_codec::kAddrPayloadW>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

struct DwOutFace {
    ch_out<ch_uint<ch_verif_stream_codec::kDataPayloadW>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

struct RInFace {
    ch_in<ch_uint<ch_verif_stream_codec::kRspPayloadW>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

}  // namespace ch_verif_test

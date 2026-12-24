#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_compat.h
//
// ⚠️ 兼容垫片（**只在本示例的 TU 内**生效）：`include/core/operators_runtime.h`
// 的 `bit_select(const ch_uint<N>&, unsigned)` 重载会遮蔽 `operators_logic.h`
// 的通用 `bit_select(const T&, unsigned)`（聚合初始化时后者才支持任意位宽）。
// `include/ch-cpu/core/payload_codec.h` 的宽 payload（IdEx/ExMem > 64 bit）在
// `bit_select(src_bits, offset)` 处会因重载决议落到 runtime 版；其 `switch`
// 只覆盖 0..63 ⇒ 高位 ch_bool 字段退化为常量 0（实测：RV32I 流水线控制位
// 全丢）。两者同时进入同一个 TU 时必然触发（本示例需要 ch-cpu + AXI4-Lite
// adapter（→ chlib/stream.h → operators_runtime.h））。
//
// 处置：在 `operators_runtime.h` 首次被包含之前，把其 `bit_select` 标识符
// 改名（macro 只作用于该头内部 · 离开后立即 `#undef`）⇒ 通用版 `bit_select`
// 保持唯一可见 ⇒ 与 `ch-cpu` 既有单测（不经 chlib）行为一致。
// 保护面（`include/**`）零改动；修复归上游（记入本 change 的 notes）。
#include "ch.hpp"

#define bit_select ch_riscv_soc_legacy_runtime_bit_select
#include "core/operators_runtime.h"
#undef bit_select

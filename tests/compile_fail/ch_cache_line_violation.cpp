// tests/compile_fail/ch_cache_line_violation.cpp
// 负例：LINE_SIZE 非 2 的幂 / 小于 DW/8 / 不整除 CAPACITY/ASSOC
// ⇒ 固定诊断 token `ch_cache_line_violation`
#include "ch-cache/ch_cache_config.h"

using Bad = ch::ch_cache::ChCacheConfig<32, 4, 32, 4, 4096, 2, 24>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

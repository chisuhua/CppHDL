// tests/compile_fail/ch_cache_cap_pow2_violation.cpp
// 负例：CAPACITY 非 2 的幂 ⇒ 固定诊断 token `ch_cache_cap_pow2_violation`
#include "ch-cache/ch_cache_config.h"

using Bad = ch::ch_cache::ChCacheConfig<32, 4, 32, 4, 3000, 2, 16>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

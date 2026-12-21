// tests/compile_fail/ch_cache_assoc_violation.cpp
// 负例：ASSOC 非 2 的幂 ⇒ 固定诊断 token `ch_cache_assoc_violation`
#include "ch-cache/ch_cache_config.h"

using Bad = ch::ch_cache::ChCacheConfig<32, 4, 32, 4, 4096, 3, 16>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

// tests/compile_fail/ch_cache_strb_width_violation.cpp
// 负例：SW != DW/8（DW=32 ⇒ SW 必须是 4）⇒ 固定诊断 token `ch_cache_strb_width_violation`
#include "ch-cache/ch_cache_config.h"

using Bad = ch::ch_cache::ChCacheConfig<32, 4, 32, 2>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

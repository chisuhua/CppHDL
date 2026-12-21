// tests/compile_fail/ch_cache_window_violation.cpp
// 负例：cache 窗口非法（size < LINE_SIZE）⇒ 消费方的 static_assert 命中
// ⇒ 固定诊断 token `ch_cache_window_violation`
#include "ch-cache/ch_cache_config.h"

namespace {
struct BadWindow {
    // size = 8 < LINE_SIZE(16) ⇒ 窗口覆盖不到一整行 ⇒ 非法
    static constexpr ch::interconnect::WindowDesc window{0x1000, 8};
};
} // namespace

static_assert(ch::ch_cache::ch_cache_window_ok<BadWindow, 32, 16>(),
              "ch_cache_window_violation: cache window MUST be valid "
              "(window_is_valid && window_fits && size >= LINE_SIZE)");
static_assert(sizeof(BadWindow) > 0, "ok");

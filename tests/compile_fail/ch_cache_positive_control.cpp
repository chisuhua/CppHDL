// tests/compile_fail/ch_cache_positive_control.cpp
// 正例对照：合法宽度 + 合法几何 + 合法窗口 ⇒ 可实例化且窗口助手为真
#include "ch-cache/ch_cache_config.h"

namespace {
struct GoodWindow {
    static constexpr ch::interconnect::WindowDesc window{0x8000'0000ull, 0x1000};
};
struct GoodFabric {
    static constexpr ch::interconnect::WindowDesc windows[1] = {
        {0x8000'0000ull, 0x4000},
    };
};
} // namespace

using Ok = ch::ch_cache::ChCacheConfig<32, 4, 32, 4>;
static_assert(Ok::NUM_SETS == 128, "geometry");
static_assert(Ok::BEATS_PER_LINE == 4, "geometry");
static_assert(Ok::OFF_BITS == 4 && Ok::IDX_BITS == 7 && Ok::TAG_BITS == 21, "bit fields");
static_assert(ch::ch_cache::ch_cache_window_ok<GoodWindow, 32, Ok::LINE_SIZE>(),
              "window must be valid");
static_assert(ch::ch_cache::ch_cache_window_subset_of_fabric<GoodWindow, GoodFabric>(),
              "cache window must be a subset of the fabric window");
static_assert(sizeof(Ok) > 0, "ok");

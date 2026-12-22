#include "ch-cache/ch_cache_config.h"
#include "interconnect/window_desc.h"

namespace {
struct BadWindow {
    // size < LINE_SIZE ⇒ 仅 size 条件失败；window_is_valid/window_fits 为真（隔离）
    static constexpr ch::interconnect::WindowDesc window{0x1000, 0x8};
};
static_assert(ch::interconnect::window_is_valid(BadWindow::window) == true,
              "isolation: valid");
static_assert(ch::interconnect::window_fits(BadWindow::window, 32) == true,
              "isolation: fits");
static_assert(BadWindow::window.size < 16, "isolation: size<line");
static_assert(ch::ch_cache::ch_cache_window_ok<BadWindow, 32, 16>(),
              "ch_cache_window_violation");
} // namespace

int main() { return 0; }

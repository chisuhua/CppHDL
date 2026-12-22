#include "ch-cache/ch_cache_config.h"
#include "interconnect/window_desc.h"

namespace {
struct BadWindow {
    // base 未按 size 对齐 ⇒ window_is_valid 失败；但 window_fits(32) 为真、size>=16 为真
    static constexpr ch::interconnect::WindowDesc window{0x1001, 0x1000};
};
static_assert(ch::interconnect::window_is_valid(BadWindow::window) == false,
              "isolation: invalid");
static_assert(ch::interconnect::window_fits(BadWindow::window, 32) == true,
              "isolation: fits");
static_assert(BadWindow::window.size >= 16, "isolation: size>=line");
static_assert(ch::ch_cache::ch_cache_window_ok<BadWindow, 32, 16>(),
              "ch_cache_window_violation");
} // namespace

int main() { return 0; }

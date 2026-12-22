#include "ch-cache/ch_cache_config.h"
#include "interconnect/window_desc.h"

namespace {
struct BadWindow {
    // base 超出 32-bit 地址空间 ⇒ window_fits(...,32) 失败；但 window_is_valid 为真、size>=16
    static constexpr ch::interconnect::WindowDesc window{0x1'0000'0000ull, 0x1000};
};
static_assert(ch::interconnect::window_is_valid(BadWindow::window) == true,
              "isolation: valid");
static_assert(ch::interconnect::window_fits(BadWindow::window, 32) == false,
              "isolation: fits");
static_assert(BadWindow::window.size >= 16, "isolation: size>=line");
static_assert(ch::ch_cache::ch_cache_window_ok<BadWindow, 32, 16>(),
              "ch_cache_window_violation");
} // namespace

int main() { return 0; }

// tests/compile_fail/ch_stream_positive_control.cpp
// 正例对照：合法参数实例化（N=4 · T=ch_uint<8>）⇒ 编译通过
#include "ch-stream/ch_stream_mux.h"

using Good = ch::ch_stream_component::ChStreamMux<4, ch::core::ch_uint<8>>;
static_assert(sizeof(Good) > 0, "good config must instantiate");

// tests/compile_fail/ch_stream_n_set_violation.cpp
// 负例：N=5（不在支持集 {2,3,4,8}）⇒ 固定诊断 token `ch_stream_component_n_violation`
#include "ch-stream/ch_stream_mux.h"

using Bad = ch::ch_stream_component::ChStreamMux<5, ch::core::ch_uint<8>>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

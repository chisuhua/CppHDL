// tests/compile_fail/ch_stream_n_violation.cpp
// 负例：N=1 ⇒ 固定诊断 token `ch_stream_component_n_violation`
#include "ch-stream/ch_stream_mux.h"

using Bad = ch::ch_stream_component::ChStreamMux<1, ch::core::ch_uint<8>>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

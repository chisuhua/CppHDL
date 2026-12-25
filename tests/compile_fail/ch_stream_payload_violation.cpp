// tests/compile_fail/ch_stream_payload_violation.cpp
// 负例：T=int（不在支持包络 ch_uint<W> / ch_bool）⇒ 固定诊断 token `ch_stream_component_payload_violation`
#include "ch-stream/ch_stream_mux.h"

using Bad = ch::ch_stream_component::ChStreamMux<4, int>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");

#pragma once
// include/ch-stream.h —— ch-stream 库的仓外聚合入口（ADR-100 D1 / D7）
//
// 公开类型：`ch::ch_stream_component::ChStreamMux<N, T>` / `ChStreamMuxPorts<N, T>`
// 公开几何：N ∈ {2,3,4,8}；T ∈ {ch_uint<W> (W<=64), ch_bool}

#include "ch-stream/ch_stream_mux.h"

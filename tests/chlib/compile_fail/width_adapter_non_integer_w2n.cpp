// 负例（ADR-091 D3.5）：padding=false 默认对非整数倍宽度 MUST 编译期拒收
#include "ch.hpp"
#include "chlib/stream.h"
#include "chlib/stream_width_adapter.h"

using namespace ch;
using namespace ch::core;
using namespace chlib;

int main() {
    ch_stream<ch_uint<16>> in;
    in.as_master();
    auto out = stream_wide_to_narrow<ch_uint<6>, ch_uint<16>>(in);
    (void)out;
    return 0;
}

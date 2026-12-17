// 负例（ADR-091 D3.4 / V4）：sequential_order × no_lock MUST 编译期拒收
#include "ch.hpp"
#include "chlib/stream.h"

using namespace ch;
using namespace ch::core;
using namespace chlib;

int main() {
    std::array<ch_stream<ch_uint<8>>, 2> ins;
    for (auto &s : ins) s.as_master();
    auto r = stream_arbiter_engine<ch_uint<8>, 2,
                                   stream_arbiter_policy::sequential_order,
                                   stream_arbiter_lock_mode::no_lock>(ins);
    (void)r;
    return 0;
}

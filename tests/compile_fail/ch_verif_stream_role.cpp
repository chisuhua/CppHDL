// tests/compile_fail/ch_verif_stream_role.cpp
//
// ADR-105 V2 负例 ②：**角色方向不符** ——
//   · 把 DUT **输出**侧（`payload`/`valid` = `ch_out` · `ready` = `ch_in`）绑 producer
//   · 把 DUT **输入**侧（`payload`/`valid` = `ch_in` · `ready` = `ch_out`）绑 consumer
// ⇒ 编译期失败，token = `ch-verif-stream-role-dir`。
//
// ⚠️ 面形状成立且叶位宽合法（payload 8-bit · valid/ready 1-bit）⇒ 只有方向那条
//    `static_assert` 触发（零级联硬错误）。
#include "ch-verif/ch_verif_stream.h"

#include <type_traits>

using namespace ch::core;
using namespace ch::ch_verif;

namespace {

/// DUT 输出侧形状（payload/valid 是 `ch_out` · ready 是 `ch_in`）
struct OutputSideFace {
    ch_out<ch_uint<8>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

/// DUT 输入侧形状（payload/valid 是 `ch_in` · ready 是 `ch_out`）
struct InputSideFace {
    ch_in<ch_uint<8>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

using BadProducer = StreamProducer<OutputSideFace>;
using BadConsumer = StreamConsumer<InputSideFace>;

}  // namespace

static_assert(sizeof(BadProducer) > 0, "instantiate class template to fire the guard");
static_assert(sizeof(BadConsumer) > 0, "instantiate class template to fire the guard");

int main() { return 0; }

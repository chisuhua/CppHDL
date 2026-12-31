// tests/compile_fail/ch_verif_stream_width.cpp
//
// ADR-105 V2 负例 ③：**叶位宽不符** ——
//   · payload 宽度 > 64（`ch_uint<65>`）
//   · `valid` 宽度 != 1（`ch_uint<2>`）
// ⇒ 编译期失败，token = `ch-verif-stream-leaf-width`。
//
// ⚠️ 面形状与角色方向都合法（producer 面 = DUT 输入侧）⇒ 只有位宽那条
//    `static_assert` 触发（零级联硬错误）。
#include "ch-verif/ch_verif_stream.h"

#include <type_traits>

using namespace ch::core;
using namespace ch::ch_verif;

namespace {

/// producer 面 · payload 65 bit（> 64 上限）
struct WidePayloadFace {
    ch_in<ch_uint<65>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

/// producer 面 · `valid` 2 bit（!= 1）
struct WideValidFace {
    ch_in<ch_uint<8>> &payload;
    ch_in<ch_uint<2>> &valid;
    ch_out<ch_bool> &ready;
};

using BadPayloadWidth = StreamProducer<WidePayloadFace>;
using BadValidWidth = StreamProducer<WideValidFace>;

}  // namespace

static_assert(sizeof(BadPayloadWidth) > 0, "instantiate class template to fire the guard");
static_assert(sizeof(BadValidWidth) > 0, "instantiate class template to fire the guard");

int main() { return 0; }

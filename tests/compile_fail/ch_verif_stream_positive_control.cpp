// tests/compile_fail/ch_verif_stream_positive_control.cpp
//
// ADR-105 V2 正例对照：三物理维度（面形状 / 角色方向 / 叶位宽）全部合法 ⇒
// MUST 编译通过。
//
// ⚠️ MUST **显式实例化被测方法体**（`template class ...;` ⇒ 成员函数体真被编译）
//    —— 否则只做 `sizeof` 时成员体不被实例化 ⇒ 正例假绿。
#include "ch-verif/ch_verif_stream.h"

namespace cf_positive {

using namespace ch::core;

/// DUT 输入侧面 ⇒ producer（payload/valid = `ch_in` · ready = `ch_out`）
struct GoodInFace {
    ch_in<ch_uint<8>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

/// DUT 输出侧面 ⇒ consumer（payload/valid = `ch_out` · ready = `ch_in`）
struct GoodOutFace {
    ch_out<ch_uint<8>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

}  // namespace cf_positive

// 显式实例化（方法体真被编译）—— MUST 在模板所在命名空间内
namespace ch::ch_verif {
template class StreamProducer<::cf_positive::GoodInFace>;
template class StreamConsumer<::cf_positive::GoodOutFace>;
}  // namespace ch::ch_verif

int main() { return 0; }

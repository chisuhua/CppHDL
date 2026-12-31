// tests/compile_fail/ch_verif_stream_face.cpp
//
// ADR-105 V2 负例 ①：**面形状不符** —— 把整束端口结构（`MemMappedMasterPorts`）
// 当单通道三叶面（`{payload, valid, ready}`）传入 ⇒ 编译期失败，token =
// `ch-verif-stream-face-shape`。
//
// ⚠️ 只用 `sizeof` 触发类模板实例化（**不**实例化成员函数体）⇒ 诊断只有那条
//    `static_assert`，不产生 `no member named` 形状硬错误（诊断行判据要求）。
#include "ch-verif/ch_verif.h"

#include <type_traits>

using namespace ch::ch_verif;
using ch::interconnect::canonical::MemMappedMasterPorts;

namespace {
using NotAFace = MemMappedMasterPorts<32, 1, 32, 4>;
using BadProducer = StreamProducer<NotAFace>;
using BadConsumer = StreamConsumer<NotAFace>;
}  // namespace

static_assert(sizeof(BadProducer) > 0, "instantiate class template to fire the guard");
static_assert(sizeof(BadConsumer) > 0, "instantiate class template to fire the guard");

int main() { return 0; }

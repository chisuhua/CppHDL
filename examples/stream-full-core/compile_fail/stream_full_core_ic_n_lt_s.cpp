// compile_fail/stream_full_core_ic_n_lt_s.cpp —— N<S 反例（ADR-090 V2 · ADR-081 D1′）
//
// 由 `scripts/verify_stream_ic_compile_guards.sh` 驱动（产品表 full-core）：
// 期望编译失败且 stderr 含专属 token `stream-full-core-ic-guard-n-lt-s`。
// 失败形态：表 1 窗（N=1）而引擎接 2 从口（S=2）⇒ 未命中返回 1 = 合法从口下标
// ⇒ 未映射访问被 s1 按 OKAY 接收（静默错路由）；且引擎 mapped=(tgt!=S) 永不判未映射。
#include "stream-full-core/src/stream_full_core_map.h"

namespace stream_full_core {

struct MapNLess {
    static constexpr axi4::AxiAddrWindow windows[1] = {
        {riscv::kItcm.base, riscv::kItcm.size},
    };
};
using DescNLess = axi4::FullWindowDesc<MapNLess>;
using Dut = DescNLess;
using EngS2 = axi4::EngineMS<1, 2, 32, 4, 32, 4, DescNLess>;
static_assert(sizeof(Dut) > 0, "");
static_assert(DescNLess::N == EngS2::kS,
              "stream-full-core-ic-guard-n-lt-s: N<S MUST 被编译期拒绝");

}  // namespace stream_full_core

// compile_fail/stream_ic_n_lt_s.cpp —— A8=V8 反例①：`N < S` MUST 编译失败
//
// 由 `scripts/verify_stream_ic_compile_guards.sh` 驱动（`-fsyntax-only` 期望**非零退出**
// 且 stderr 含专属 token `stream-ic-guard-n-lt-s`）。
// 失败形态（ADR-088 D3）：表 3 窗（N=3）而引擎接 4 从口（S=4）⇒ `decode` 未命中返回 3
// = 合法从口下标 ⇒ 未映射访问被 s3 按 OKAY 接收（静默错路由/写坏主存），
// 且引擎 mapped=(tgt!=S) 永不判未映射 ⇒ ERR 档不可达。
#include "stream-full-soc/src/stream_full_soc_map.h"

namespace stream_full_soc {

struct MapNLess {
    static constexpr axi4::AxiAddrWindow windows[3] = {
        {riscv::kItcm.base, riscv::kItcm.size},
        {riscv::kDtcm.base, riscv::kDtcm.size},
        {riscv::kDram.base, riscv::kDram.size},
    };
};
using DescNLess = axi4::FullWindowDesc<MapNLess>;
using EngS4 = axi4::EngineMS<3, 4, 32, 4, 32, 4, DescNLess>;
static_assert(DescNLess::N == EngS4::kS,
              "stream-ic-guard-n-lt-s: N<S MUST 被编译期拒绝");

}  // namespace stream_full_soc

int main() { return 0; }

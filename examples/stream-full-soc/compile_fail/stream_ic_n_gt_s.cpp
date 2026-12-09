// compile_fail/stream_ic_n_gt_s.cpp —— A8=V8 反例②：`N > S` MUST 编译失败
//
// 由 `scripts/verify_stream_ic_compile_guards.sh` 驱动（期望非零退出 + token
// `stream-ic-guard-n-gt-s`）。
// 失败形态（ADR-088 D3）：表 5 窗（N=5）而引擎 4 从口（S=4）⇒ 未命中返回 5 ≠ S ⇒
// `mapped=(tgt!=S)` 把未命中**误判为已映射** ⇒ 请求路由到不存在的下标（挂死）；
// 且命中下标 == 4 的窗口被误判未映射。
#include "stream-full-soc/src/stream_full_soc_map.h"

namespace stream_full_soc {

struct MapNGreater {
    static constexpr axi4::AxiAddrWindow windows[5] = {
        {riscv::kItcm.base, riscv::kItcm.size},
        {riscv::kDtcm.base, riscv::kDtcm.size},
        {riscv::kDram.base, riscv::kDram.size},
        {riscv::kDma.base, riscv::kDma.size},
        {0x0000'0000ull, 0x1000ull},  // 第五段（不与既有段重叠 · 纯构造 N>S）
    };
};
using DescNGreater = axi4::FullWindowDesc<MapNGreater>;
using EngS4b = axi4::EngineMS<3, 4, 32, 4, 32, 4, DescNGreater>;
static_assert(DescNGreater::N == EngS4b::kS,
              "stream-ic-guard-n-gt-s: N>S MUST 被编译期拒绝");

}  // namespace stream_full_soc

int main() { return 0; }

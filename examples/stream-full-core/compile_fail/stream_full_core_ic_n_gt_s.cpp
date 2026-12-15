// compile_fail/stream_full_core_ic_n_gt_s.cpp —— N>S 反例（ADR-090 V2 · ADR-081 D1′）
//
// 由 `scripts/verify_stream_ic_compile_guards.sh` 驱动（产品表 full-core）：
// 期望编译失败且 stderr 含专属 token `stream-full-core-ic-guard-n-gt-s`。
// 失败形态：表 3 窗（N=3）而引擎接 2 从口（S=2）⇒ 未命中返回 3 ≠ S ⇒
// mapped=(tgt!=S) 把未命中误判为已映射 ⇒ 路由到不存在下标（挂死）。
#include "stream-full-core/src/stream_full_core_map.h"

namespace stream_full_core {

struct MapNGreater {
    static constexpr axi4::AxiAddrWindow windows[3] = {
        {riscv::kItcm.base, riscv::kItcm.size},
        {riscv::kDtcm.base, riscv::kDtcm.size},
        {riscv::kDram.base, riscv::kDram.size},
    };
};
using DescNGreater = axi4::FullWindowDesc<MapNGreater>;
using Dut = DescNGreater;
using EngS2 = axi4::EngineMS<2, 2, 32, 4, 32, 4, DescNGreater>;
static_assert(sizeof(Dut) > 0, "");
static_assert(DescNGreater::N == EngS2::kS,
              "stream-full-core-ic-guard-n-gt-s: N>S MUST 被编译期拒绝");

}  // namespace stream_full_core

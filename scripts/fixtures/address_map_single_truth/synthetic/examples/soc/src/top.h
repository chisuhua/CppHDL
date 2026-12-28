// 合成夹具（**仅供 `--self-test` 的表 A 用**）—— 一个「下游」站点文件。
//
// 它引用 3 个库层地址符号：
//   * `riscv::kGpio.base`   （**直接**的库层表达式）
//   * `riscv::kClint.base`  （**直接**的库层表达式）
//   * `ADDR_CLINT_BASE`     （**别名** ⇒ 追溯到 `riscv::kClint.base`）
// ⇒ ⇒ 合成登记表 MUST 登记这 3 个站点（各 1 行）⇒ ⇒ 否则 P2′ 会判「命中但未登记」。

#include "ch-cpu/riscv/rv32i_mem_map.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "../../../fixtures/address_decoder.h"

namespace fake_soc {

inline constexpr uint64_t kGpioBase  = riscv::kGpio.base;
inline constexpr uint64_t kClintBase = riscv::kClint.base;
inline constexpr uint64_t kClintAliasBase = ADDR_CLINT_BASE;
inline constexpr uint64_t kToHostAddrRef = ch::ch_cpu::kToHostAddr;

}  // namespace fake_soc

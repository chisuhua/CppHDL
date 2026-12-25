/**
 * AXI 字节道（byte lane）写掩码工具 —— **转发头**（ADR-094 §7 G5）
 *
 * 实现位于中立位置 `include/chlib/byte_lane_mask.h`（namespace `::chlib::detail`）；
 * 本头经 `using` 保持 `axi4::detail::*` 旧符号路径可用 ⇒ 既有消费者零改动。
 *
 * 语义（登记于 `include/axi4/AGENTS.md` CONVENTIONS → 字节道语义）：
 * 1. `WSTRB` 位 i ↔ 字节道 i（bit0 → byte0 …），每道 8 bit；
 *    `WSTRB` 宽度 = `DATA_WIDTH / 8`，即一条总线有 `DATA_WIDTH / 8` 条字节道
 * 2. 写路径：`new = (old & ~mask) | (wdata & mask)`，`mask` 由 `WSTRB` 逐字节展开
 * 3. `mask` 再与目标寄存器的**有效字节道**相交：宽度 W 的寄存器有效道数为
 *    `ceil(W / 8)`（W=8 → 仅 byte0；W=16 → byte0..1；W=32 → byte0..3）。
 *    落在无效道上的写被忽略（寄存器值不变，不报错）
 * 4. 结果按寄存器宽度 W 截断
 * 5. `WSTRB == 0` → 无字节被选中 → 寄存器保持原值（地址已解码，响应仍 `OKAY`）
 * 6. 只读寄存器不在写路径内（写其地址 → `DECERR`，值不变）
 *
 * 总线宽度由模板参数 `DATA_WIDTH` 决定（8 / 16 / 32 / 64）。
 */

#pragma once

#include "chlib/byte_lane_mask.h"

namespace axi4 {
namespace detail {

using ::chlib::detail::byte_lane_mask;
using ::chlib::detail::byte_lane_valid_mask;
using ::chlib::detail::byte_lane_apply;

} // namespace detail
} // namespace axi4

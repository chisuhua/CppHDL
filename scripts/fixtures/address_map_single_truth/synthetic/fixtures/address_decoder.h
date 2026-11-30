// 合成夹具（**仅供 `--self-test` 的表 A 用**）—— 别名定义源。
//
// ⚠️ **为什么它不在扫描路径集内**：`fixtures/` **不属于** P2′ 的扫描路径集
//    （`include/**` + `src/**` + `examples/**` + `tests/**`）⇒ ⇒ 否则它自己的 16 个
//    别名定义会变成 P2′ 命中 ⇒ ⇒ 合成树也得登记 16 行 ⇒ ⇒ 夹具失去可读性。
// ⚠️ **只含 ADR-083 符号清单里的 16 个 MMIO 派生别名**（`ADDR_*_BASE` 8 个 + `ADDR_*_SIZE` 8 个）
//    ⇒ ⇒ `ADDR_NULL_BASE` / `ADDR_ITCM_*` / `ADDR_DTCM_*`（**非 MMIO**）**刻意缺席**
//    ⇒ ⇒ 分析器的「别名清单 ⇔ 实际定义」双向 1:1 必须绿。

#include <cstdint>

namespace riscv {

constexpr uint32_t ADDR_CLINT_BASE = static_cast<uint32_t>(riscv::kClint.base);
constexpr uint32_t ADDR_UART_BASE  = static_cast<uint32_t>(riscv::kUart.base);
constexpr uint32_t ADDR_GPIO_BASE  = static_cast<uint32_t>(riscv::kGpio.base);
constexpr uint32_t ADDR_SPI_BASE   = static_cast<uint32_t>(riscv::kSpi.base);
constexpr uint32_t ADDR_I2C_BASE   = static_cast<uint32_t>(riscv::kI2c.base);
constexpr uint32_t ADDR_PWM_BASE   = static_cast<uint32_t>(riscv::kPwm.base);
constexpr uint32_t ADDR_DMA_BASE   = static_cast<uint32_t>(riscv::kDma.base);
constexpr uint32_t ADDR_TIMER_BASE = static_cast<uint32_t>(riscv::kTimer.base);

constexpr uint32_t ADDR_CLINT_SIZE = static_cast<uint32_t>(riscv::kClint.size);
constexpr uint32_t ADDR_UART_SIZE  = static_cast<uint32_t>(riscv::kUart.size);
constexpr uint32_t ADDR_GPIO_SIZE  = static_cast<uint32_t>(riscv::kGpio.size);
constexpr uint32_t ADDR_SPI_SIZE   = static_cast<uint32_t>(riscv::kSpi.size);
constexpr uint32_t ADDR_I2C_SIZE   = static_cast<uint32_t>(riscv::kI2c.size);
constexpr uint32_t ADDR_PWM_SIZE   = static_cast<uint32_t>(riscv::kPwm.size);
constexpr uint32_t ADDR_DMA_SIZE   = static_cast<uint32_t>(riscv::kDma.size);
constexpr uint32_t ADDR_TIMER_SIZE = static_cast<uint32_t>(riscv::kTimer.size);

}  // namespace riscv

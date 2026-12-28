// 探针：**打印库层地址表的实际取值**（编译期常量 ⇒ 打印出来的就是编译器的值）。
//
// 用途：地址映射登记表的 **P1-b**（期望值 == 表值）需要一个**可信的表值来源**。
// ⇒ ⇒ 本探针是那个来源（而不是 Python 里手写一份表值拷贝 —— 那会变成第二份真相）。
// ⚠️ 本文件**不是**产品代码（**不参与任何构建**）⇒ ⇒ 只被
// `scripts/verify_address_map_single_truth.sh` 以独立编译命令调用。
// ⚠️ 本文件落在 `scripts/fixtures/**` ⇒ ⇒ **不在** P2′ 的扫描路径集内
//     （`include/**` + `src/**` + `examples/**` + `tests/**`）⇒ ⇒ 不需要手写排除。

#include "ch-cpu/riscv/rv32i_mem_map.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdio>

int main() {
#define CH_PRINT(name, expr) \
  std::printf("%s=%llu\n", (name), static_cast<unsigned long long>(expr))

    CH_PRINT("kMmioBase", riscv::kMmioBase);
    CH_PRINT("kMmioBytes", riscv::kMmioBytes);
    CH_PRINT("kMmioSegmentBytes", riscv::kMmioSegmentBytes);

    CH_PRINT("kClint.base", riscv::kClint.base);
    CH_PRINT("kClint.size", riscv::kClint.size);
    CH_PRINT("kUart.base", riscv::kUart.base);
    CH_PRINT("kUart.size", riscv::kUart.size);
    CH_PRINT("kGpio.base", riscv::kGpio.base);
    CH_PRINT("kGpio.size", riscv::kGpio.size);
    CH_PRINT("kSpi.base", riscv::kSpi.base);
    CH_PRINT("kSpi.size", riscv::kSpi.size);
    CH_PRINT("kI2c.base", riscv::kI2c.base);
    CH_PRINT("kI2c.size", riscv::kI2c.size);
    CH_PRINT("kPwm.base", riscv::kPwm.base);
    CH_PRINT("kPwm.size", riscv::kPwm.size);
    CH_PRINT("kDma.base", riscv::kDma.base);
    CH_PRINT("kDma.size", riscv::kDma.size);
    CH_PRINT("kTimer.base", riscv::kTimer.base);
    CH_PRINT("kTimer.size", riscv::kTimer.size);

    // ch::ch_cpu 命名空间：归一后键（不带 `ch::ch_cpu::` 前缀）
    CH_PRINT("kToHostAddr", ch::ch_cpu::kToHostAddr);

#undef CH_PRINT
    return 0;
}

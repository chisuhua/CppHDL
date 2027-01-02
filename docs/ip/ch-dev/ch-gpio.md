# `ChGpio` —— GPIO 外设 IP：设计与集成指南

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)，寄存器速查在
  [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)
- **实现**：[`include/ch-dev/peripherals/ch_gpio.h`](../../../include/ch-dev/peripherals/ch_gpio.h)
- **相关**：[`ch-memmapped-device` 共享骨架](../../../include/ch-dev/ch_dev_slave_core.h) ·
  [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（请求支持集 / 副作用时点）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的 GPIO 控制器 —— 输出数据 `DATA_OUT`、方向 `DIRECTION`、输入采样
`DATA_IN`（组合直读外部引脚）、软件可写覆盖的 `INTERRUPT` → `irq`。

- **是**：协议无关、SoC 无关（窗口几何由模板实参注入）；一个 IP = 一个组件 = 一个 MMIO 窗口
- **不是**：没有边沿/电平中断触发或屏蔽逻辑（`irq = (INTERRUPT != 0)`，由软件写 `INTERRUPT` 控制）；
  没有引脚复用 / 电气配置；`DIRECTION` 只是输出引脚值（不负责三态门控）
- **边界**：只依赖 `interconnect/canonical/**` + core / chlib / bundle / utils（ADR-099 D4）

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, unsigned NUM_GPIOS = 8>
class ChGpio : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| `NUM_GPIOS` | `1..DW`（`1..32`） | `ch_dev_width_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)`（`WindowBase` 对齐、`WindowSize` 为 2 的幂） | `ch_dev_window_violation` |
| 寄存器表 | `0x0C + 4 <= WindowSize` | `ch_dev_reg_window_violation` |

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `gpio_out` | `ch_out<ch_uint<NUM_GPIOS>>` | 输出 | = `DATA_OUT[NUM_GPIOS-1:0]` |
| `gpio_in` | `ch_in<ch_uint<NUM_GPIOS>>` | 输入 | 外部输入引脚（组合读入 `DATA_IN`） |
| `gpio_dir` | `ch_out<ch_uint<NUM_GPIOS>>` | 输出 | = `DIRECTION[NUM_GPIOS-1:0]` |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | `irq = rst_n & (INTERRUPT != 0)` |

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `DATA_OUT` | 0 | RW | 写按 `wstrb` 字节道合并；低 `NUM_GPIOS` 位输出到 `gpio_out`（读回 32 位全宽） |
| `0x04` | `DATA_IN` | — | RO（组合） | 读值 = `ch_uint<32>(gpio_in)`（低 `NUM_GPIOS` 位有效，高位 0）；写 RO ⇒ `Okay` 不改值 |
| `0x08` | `DIRECTION` | 0 | RW | 低 `NUM_GPIOS` 位输出到 `gpio_dir` |
| `0x0C` | `INTERRUPT` | 0 | RW（覆盖写） | 纯软件 RW；`irq = (INTERRUPT != 0)` |
| `>= 0x10` | — | — | 未映射 | 读/写 ⇒ `SlaveErr`（**禁低位截断别名**） |

**共享协议面**（所有 `ch-dev` 外设统一，由 `ChDevSlaveCore` 承担）：读在 `rd_accept` 拍取快照；
写在 `wr_commit` 拍提交；非法请求（窗口外 / 未对齐 / 未命中偏移 / `size!=2` / `len!=0` / 非法 opcode）
⇒ 读 `SlaveErr`（`data=0`/`corrupt=0`/`id` 回显）· 写排空 `wr_beat` 至 `last` 后保持型 `SlaveErr`。
详见 [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)。

---

## 4. 内部设计

```
 up (canonical 从端侧)
   │
   ├─ rd_off / wr_off = addr - WindowBase
   ├─ rd_hit / wr_hit = 偏移命中 {0x00,0x04,0x08,0x0C}
   │
   ▼
 ChDevSlaveCore<AW,IDW,DW,SW,WindowBase,WindowSize>
   │  out.wr_commit / out.wr_offset_latched / out.wr_data_raw / out.wr_byte_mask
   │  out.rd_accept / out.rd_accept_offset
   ▼
 寄存器：data_out_r / direction_r / interrupt_r（ch_reg<32>，写 = merge_bytes）
   │
   ├─ gpio_out  <<= data_out_r[NUM_GPIOS-1:0]
   ├─ gpio_dir  <<= direction_r[NUM_GPIOS-1:0]
   ├─ irq       <<= (interrupt_r != 0)
   └─ rd_data   mux：0x00→data_out_r · 0x04→gpio_in · 0x08→direction_r · 0x0C→interrupt_r
```

- `case` 都是用 `select(...)` 组合出来的（硬件值不参与 C++ 控制流 —— 见根 `AGENTS.md` 高频缺陷族）。
- 所有寄存器 `rst_n == 0` 清 0（`DATA_IN` 是组合值无复位）。
- 没有硬件自动更新的寄存器 / 没有同拍竞争。

---

## 5. SoC 集成

- **`up` 接入**：与其它 `ch-dev` IP 相同 —— via `MemMappedCore`（`read_ssig_from_up` + `drive_up_from_ssig`）
  或经 L2 适配器（`interconnect/proto/axi4_lite/axi4_lite_adapter.h`）在装配层转到 canonical `up`。
  示例见 [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **窗口**：`WindowBase` / `WindowSize` 须与地址映射表一致；`WindowSize >= 0x10`。
- **外部引脚**：`gpio_in` / `gpio_out` / `gpio_dir` / `irq` 接 SoC 顶层根端口（bundle 成员不会成为顶层端口 —— 见根 `AGENTS.md`）。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同用一个 `rst_n` 信号。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_gpio.h"
#include "ch-dev/ch_dev_slave_core.h"
#include "interconnect/core/mem_mapped_core.h"

using Gpio = ch::ch_dev::ChGpio<32, 4, 32, 4, 0x1000'0000ull, 0x1000, 8>;

// describe() 内：
ch::ch_module<Gpio> gpio{"gpio"};
gpio.io().rst_n <<= io().rst_n;
gpio.io().gpio_in <<= io().gpio_in;
io().gpio_out <<= gpio.io().gpio_out;
io().gpio_dir <<= gpio.io().gpio_dir;
io().irq <<= gpio.io().irq;
// up：read_ssig_from_up(ss, gpio.io().up) → MemMappedCore → drive_up_from_ssig(ss, gpio.io().up)
```

完整可编译示例：[`tests/test_ch_dev_periph_gpio.cpp`](../../../tests/test_ch_dev_periph_gpio.cpp) ·
装配级 [`tests/test_ch_dev_periph_assembly.cpp`](../../../tests/test_ch_dev_periph_assembly.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

1. 写 `DATA_OUT`（要驱动的引脚电平）；写 `DIRECTION`（方向输出引脚）
2. 读 `DATA_IN`（外部引脚当前电平，组合值）
3. `irq`：写 `INTERRUPT` 非 0 ⇒ `irq=1`；写 0 ⇒ `irq=0`（纯软件覆盖，无硬件置位）

注意：
- 所有寄存器读回 32 位全宽（`NUM_GPIOS=8` 时读回高 24 位为 0，写高位无效果于引脚）。
- `DATA_IN` 是 RO（写返回 `Okay` 不改值）。
- 窗口外 / 未对齐 / 偏移 `>= 0x10` ⇒ `SlaveErr`（不会别名到已映射寄存器）。

---

## 7. 限制与已知 delta

- `NUM_GPIOS` 只能 `1..32`；无引脚电平中断边沿检测（`irq` 由 `INTERRUPT` 寄存器决定）。
- 相对旧 `AxiLiteGpio` 的 delta（ADR-106 D5 白名单）：低位截断别名去掉（窗口外/未对齐 `SlaveErr`）、
  读数据 `rd_accept` 快照、未命中读 `SlaveErr`（旧恒 `OKAY`）、RO 写 `Okay`（旧 `DECERR`）。

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策（ADR-106） | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-1 · D-01..D-24） |
| 判据用例 | [`tests/test_ch_dev_periph_gpio.cpp`](../../../tests/test_ch_dev_periph_gpio.cpp) · [`tests/test_ch_dev_periph_contention.cpp`](../../../tests/test_ch_dev_periph_contention.cpp) · [`tests/test_ch_dev_periph_guards.cpp`](../../../tests/test_ch_dev_periph_guards.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp) |

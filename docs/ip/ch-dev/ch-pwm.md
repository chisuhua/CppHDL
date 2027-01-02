# `ChPwm` —— 4 通道 PWM 外设 IP：设计与集成指南

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)
- **实现**：[`include/ch-dev/peripherals/ch_pwm.h`](../../../include/ch-dev/peripherals/ch_pwm.h)
- **相关**：[`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（共享协议面）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的 **4 通道 PWM 发生器** —— 单个共享计数器 + `PERIOD` 比较回绕，
每通道 `pwm_out_n = enable[n] & (counter < DUTY_CYCLE_n)`；溢出置 `INTERRUPT[0]` → `irq`。

- **是**：4 固定通道（`NUM_CHANNELS == 4`）、共享时基、独立占空比、逐通道输出使能
- **不是**：通道独立周期、死区/互补输出、外部触发、极性配置、捕获；通道数不能改（静态断言）

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize,
          unsigned COUNTER_WIDTH = 16, unsigned NUM_CHANNELS = 4>
class ChPwm : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| `NUM_CHANNELS == 4` | 必选（唯一合法值） | `ch_dev_pwm_channel_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)` | `ch_dev_window_violation` |
| 寄存器表 | `0x24 + 4 <= WindowSize` | `ch_dev_reg_window_violation` |

`COUNTER_WIDTH`（默认 16）生效：计数器位宽、`PERIOD`/`DUTY` 比较时截断到该位宽（读回仍是 32 位全宽）。

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `pwm_out_0` … `pwm_out_3` | `ch_out<ch_bool>`（根级） | 输出 | 4 个通道输出 |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | `irq = INTERRUPT[0]` |

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `PERIOD` | **255** | RW | 比较基准：`counter >= PERIOD[COUNTER_WIDTH-1:0]` ⇒ 回绕到 0 |
| `0x10` | `DUTY_CYCLE0` | **128** | RW | 通道 0 占空比 |
| `0x14` | `DUTY_CYCLE1` | **128** | RW | 通道 1 |
| `0x18` | `DUTY_CYCLE2` | **128** | RW | 通道 2 |
| `0x1C` | `DUTY_CYCLE3` | **128** | RW | 通道 3 |
| `0x20` | `ENABLE` | 0 | RW | bit0..3 通道输出使能 |
| `0x24` | `INTERRUPT` | 0 | RW（覆盖写） | 溢出（`counter >= PERIOD` **且 `ENABLE != 0`**）⇒ 置 bit0；**写优先于溢出**；`irq = rst_n & INTERRUPT[0]` |
| `0x04`..`0x0C`、`>= 0x28` | — | — | 未映射 | 读/写 ⇒ `SlaveErr`（偏移 0x04–0x0C 是空洞，别当保留区写） |

- `pwm_out_n = enable[n] & (counter < DUTY_CYCLE_n[COUNTER_WIDTH-1:0])`（`enable[n]=0` ⇒ 恒 0）。
- 同拍竞争：**`INTERRUPT` 写与溢出同拍 ⇒ 写优先**（等价旧行为）：写 0 可同时清掉同拍溢出。
- `DUTY >= PERIOD` ⇒ 比较式恒真（使能后恒 1）；`DUTY == 0` ⇒ 恒 0。
- `irq` 高有效；清中断 = 写 `INTERRUPT = 0`（覆盖写）。

---

## 4. 内部设计

```
 up ──► ChDevSlaveCore ──► wr_commit / wr_offset_latched / wr_data_raw / wr_byte_mask
                              │
   period_r(32,255)  duty0..3_r(32,128)  enable_r(32,0)  interrupt_r(32,0)
                              │
   counter(COUNTER_WIDTH, 0)
     counter_max = counter >= period_r[COUNTER_WIDTH-1:0]
     counter_next = counter_max ? 0 : counter + 1        // 自由运行，不受 enable 门控
     overflow     = counter_max & (enable_r != 0)   // 受 ENABLE 门控（2027-01-02）
                              │
   pwm_out_n = enable_r[n] & (counter < duty_n_r[COUNTER_WIDTH-1:0])
   interrupt_r_next = wr_int(0x24) ? merged_wdata
                                   : overflow ? (interrupt_r | 1) : interrupt_r
   irq = rst_n & interrupt_r[0]
```

- 计数器**复位 0**、**自由运行**（始终计数/回绕，不因 `ENABLE=0` 停）；`ENABLE` 门控输出引脚 **与 overflow 中断**（`ENABLE==0` 不置 `INTERRUPT`）。
- 所有 RW 寄存器写 = `merge_bytes`（按 `wstrb` 字节道合并）+ `rst_n` 清回复位值
  （`PERIOD`→255、`DUTY*`→128、`ENABLE`/`INTERRUPT`→0）。
- `INTERRUPT` 更新：`wr_int` 优先于 `overflow`（同拍写覆盖）。

---

## 5. SoC 集成

- **`up` 接入**：经 `MemMappedCore`（`read_ssig_from_up` / `drive_up_from_ssig`）或经 L2 适配器
  （`Axi4LiteAdapter`）在装配层接 canonical `up`；示例见
  [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **引脚**：`pwm_out_0..3` 接顶层根端口（4 个独立具名端口）；`irq` 接中断线（电平）。
- **窗口**：`WindowSize >= 0x28`（寄存器表到 0x24+4）。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同一个复位。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_pwm.h"

using Pwm = ch::ch_dev::ChPwm<32, 4, 32, 4, 0x1003'0000ull, 0x1000, 16, 4>;

// describe() 内：
ch::ch_module<Pwm> pwm{"pwm"};
pwm.io().rst_n <<= io().rst_n;
io().pwm_out_0 <<= pwm.io().pwm_out_0;   // 顶层根端口名自定，此处与 IP 同名示意
io().pwm_out_1 <<= pwm.io().pwm_out_1;
io().pwm_out_2 <<= pwm.io().pwm_out_2;
io().pwm_out_3 <<= pwm.io().pwm_out_3;
io().irq       <<= pwm.io().irq;
// up 接入同其它 ch-dev IP
```

可编译示例：[`tests/test_ch_dev_periph_pwm.cpp`](../../../tests/test_ch_dev_periph_pwm.cpp) ·
同拍竞争 [`tests/test_ch_dev_periph_contention.cpp`](../../../tests/test_ch_dev_periph_contention.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

1. 写 `PERIOD`（周期拍数）与各 `DUTY_CYCLE_n`（占空比，建议 `0..PERIOD`）
2. 写 `ENABLE`（bit n 使能通道 n）—— 通道输出立即生效（比较器是组合的）
3. 读 `INTERRUPT` / 等 `irq` 判溢出中断；写 `INTERRUPT = 0` 清（覆盖写；同拍溢出会被这次写清掉）
4. 停输出：写 `ENABLE = 0`（计数器仍在跑，只是输出为 0）

注意：
- 复位后 `PERIOD=255`、`DUTY*=128`、`ENABLE=0`，输出全 0、`irq=0`。
- `DUTY` 超过 `PERIOD` 时比较恒真（恒 1）；`DUTY=0` 恒 0。
- 比较时 `PERIOD`/`DUTY` 截断到 `COUNTER_WIDTH`（默认 16）位；读回仍是 32 位全宽。

---

## 7. 限制与已知 delta

- **不做**：通道独立周期、死区、互补输出、外部触发、通道数可配（`NUM_CHANNELS` 必须 = 4）。
- **相对旧 `AxiLitePwm`**：
  - `NUM_CHANNELS != 4` 不再静默接受 ⇒ `ch_dev_pwm_channel_violation`
  - 2027-01-02 用户裁决 delta：`overflow` 增 `ENABLE != 0` 门控（禁用时不再自发置中断）；6 外设 `irq` 统一 `rst_n` 门控
  - 等价保留：`INTERRUPT` 写优先于溢出；32 位全宽读回（仅比较时截断）；`PERIOD`/`DUTY` 复位值；`ENABLE` 门控输出
  - 公共 delta（canonical 强制）：去低位别名、`rd_accept` 快照、未命中读 `SlaveErr`、RO 写 `Okay`

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策 | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-4 · D-19/D-20） |
| 判据用例 | [`tests/test_ch_dev_periph_pwm.cpp`](../../../tests/test_ch_dev_periph_pwm.cpp) · [`tests/test_ch_dev_periph_contention.cpp`](../../../tests/test_ch_dev_periph_contention.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp) |

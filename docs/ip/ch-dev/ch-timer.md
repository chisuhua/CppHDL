# `ChTimer` —— Timer 外设 IP：设计与集成指南

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)
- **实现**：[`include/ch-dev/peripherals/ch_timer.h`](../../../include/ch-dev/peripherals/ch_timer.h)
- **相关**：[`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（共享协议面）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的**递减计数器 / 超时定时器** —— `LOAD` 设重载值，`CTRL.enable` 启动计数，
`COUNT` 读到 0 时置 `STATUS.TIMEOUT`（W1C 清）并拉高 `irq`。

- **是**：32 位递减计数器 + 单次超时标志 + 超时自动重载 `LOAD`
- **不是**：没有比较匹配（compare）、多通道、捕获、预分频寄存器；`AUTO_RELOAD` 位**存而不用**
  （保持旧行为等价）；`LOAD` 写入**不**立刻装载 `COUNT`

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, unsigned COUNTER_WIDTH = 32>
class ChTimer : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| `COUNTER_WIDTH == 32` | 必选（唯一合法值） | `ch_dev_timer_width_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)` | `ch_dev_window_violation` |
| 寄存器表 | `0x0C + 4 <= WindowSize` | `ch_dev_reg_window_violation` |

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | `irq = rst_n & STATUS.TIMEOUT`（电平） |

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `LOAD` | 0 | RW | 重载值（超时当拍 `COUNT` 装 `LOAD`）。**写 `LOAD` 不立即改 `COUNT`** |
| `0x04` | `COUNT` | 0 | RO | 当前计数值；`enable=1` 时每拍 `count==0 ? LOAD : count-1`，`enable=0` 保持。RO 写 ⇒ `Okay` 不改值 |
| `0x08` | `CTRL` | 0 | RW | bit0 = `enable` 门控计数与超时（其余位只存储、无功能；`AUTO_RELOAD` 保持不生效） |
| `0x0C` | `STATUS` | 0 | **W1C**（bit0 `TIMEOUT`） | 硬件置位源 = `enable & (count==0)`；写 `wstrb[0] & wdata[0]` ⇒ 清 bit0 |
| `>= 0x10` | — | — | 未映射 | 读/写 ⇒ `SlaveErr` |

- `irq = STATUS.TIMEOUT`（高有效）。
- 同拍竞争：**`STATUS.TIMEOUT` 硬件置位优先于同拍 W1C 写清（set-over-clear）**。
- write `CTRL` 按 `wstrb` 字节道合并（RW）。

---

## 4. 内部设计

```
 up ──► ChDevSlaveCore ──► wr_commit / wr_offset_latched
                              │
   load_r(32)   ctrl_r(32)    │
       │            │        │
       │       enable = ctrl_r[0]
       │            ▼
       │   timeout = enable & (count == 0)
       │            │
       ▼            ▼
   count_r(32) 下一拍 = enable ? (count==0 ? load_r : count-1) : count
   timeout_r(bool) 下一拍 = timeout ? 1 : (w1c_clear ? 0 : timeout_r)   // 置位优先
   irq <<= timeout_r
   STATUS 读值 = {31'b0, timeout_r}
```

- 复位（`rst_n==0`）清 `load_r` / `count_r` / `ctrl_r` / `timeout_r`（`irq=0`）。
- `LOAD == 0` 时：`enable=1` 且 `count==0` ⇒ `timeout` 每拍成立（`timeout_r` 被持续置位，写 1 清
  在 `enable=1` 且 `count==0` 时会被同拍置位压过）—— 需要清 `TIMEOUT` 时先 `enable=0` 再 W1C。
- 周期：每次超时当拍 `COUNT` 重载 `LOAD`（`LOAD>0` 时相邻两次超时间隔 `LOAD+1` 拍）。

---

## 5. SoC 集成

- **`up` 接入**：经 `MemMappedCore`（`read_ssig_from_up` / `drive_up_from_ssig`）或经 L2 适配器
  （`Axi4LiteAdapter`）转 canonical `up`；示例见
  [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **`irq`**：电平信号（= `STATUS.TIMEOUT`，粘滞直到 W1C 清或复位）⇒ 接 level 型中断控制器。
- **时钟/拍**：`COUNT` 每**仿真拍**（`tick()`）递减 1；没有预分频 ⇒ 软件按系统时钟换算 `LOAD`。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同一个复位。
- **窗口**：`WindowSize >= 0x10`，与地址映射一致。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_timer.h"

using Timer = ch::ch_dev::ChTimer<32, 4, 32, 4, 0x1002'0000ull, 0x1000, 32>;

// describe() 内：
ch::ch_module<Timer> timer{"timer"};
timer.io().rst_n <<= io().rst_n;
io().irq <<= timer.io().irq;
// up 接入同其它 ch-dev IP
```

可编译示例：[`tests/test_ch_dev_periph_timer.cpp`](../../../tests/test_ch_dev_periph_timer.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

1. 写 `LOAD`（重载值）
2. 写 `CTRL = 1`（bit0 enable）启动计数（`enable=0` 时 `COUNT` 保持不变、不超时）
3. 等 `irq==1` 或轮询 `STATUS` bit0（`TIMEOUT`）== 1
4. 清超时：先写 `CTRL = 0` 停 `enable`，再写 `STATUS = 1`（W1C，`wstrb[0]` 必须置位）
   —— 若 `enable` 仍为 1 且 `COUNT==0`，同拍硬件置位优先 ⇒ 写 1 清不掉
5. 复位后 `STATUS=0`、`irq=0`（旧 `AxiLiteTimer` 的「复位后 STATUS=1 / irq=1 不可清」已修）

注意：
- 写 `COUNT`（RO）⇒ `Okay` 不改值。
- 写 `LOAD` 不会立即装载 `COUNT`；立即生效需等下一次超时自动重载（或复位后 `count` 从 0 开始）。

---

## 7. 限制与已知 delta

- **不做**：比较匹配寄存器、多通道、捕获/ PWM 复用、预分频、`COUNTER_WIDTH != 32`（静态断言拒绝）。
- **相对旧 `AxiLiteTimer` 的 delta**：
  - `timeout` 受 `enable` 门控（旧：不受门控）
  - `STATUS.TIMEOUT` 改 **W1C**、复位 0；`irq = TIMEOUT`（旧：复位后恒 1 且 RO 不可清）
  - `COUNTER_WIDTH` 不再静默忽略：`!=32` ⇒ `ch_dev_timer_width_violation`
  - 等价保留：写 `LOAD` 不立即装载、`AUTO_RELOAD` 不生效

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策 | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-3 · D-08/D-09/D-10） |
| 判据用例 | [`tests/test_ch_dev_periph_timer.cpp`](../../../tests/test_ch_dev_periph_timer.cpp) · [`tests/test_ch_dev_periph_contention.cpp`](../../../tests/test_ch_dev_periph_contention.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp) |

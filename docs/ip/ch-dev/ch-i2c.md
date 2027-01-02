# `ChI2c` —— I2C 外设 IP：设计与集成指南（路线 A）

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)
- **实现**：[`include/ch-dev/peripherals/ch_i2c.h`](../../../include/ch-dev/peripherals/ch_i2c.h)
- **相关**：[`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（共享协议面）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的 **I2C 寄存器占位 IP（路线 A）** —— 只保留旧 `AxiLiteI2c` 的**实际 MMIO
行为**（寄存器读写 / `CTRL` 掩码），**串行引擎未工作**（引脚恒空闲值、`irq` 恒 0）。

- ⚠️ **已知缺口**：**I2C 串行引擎未实现**（这是旧代码的实际行为，非新引入；ADR-106 路线 A 明确
  「MMIO 对齐旧实际行为 + 登记已知缺口」）⇒ **不构成完整 I2C 功能继任**。需要真实 I2C 事务的
  SoC 不能用本 IP 替代，须另立项实现串行引擎。
- **是**：可读写的寄存器窗口（`CTRL` / `STATUS` / `TX_DATA` / `RX_DATA` / `PRESCALE`），端口封闭清单已去掉
  旧头声明但从未读取的两个 `_in` 引脚
- **不是**：I2C 主发器/主收器；没有真正产生 START/STOP/SCL/SDA 波形；无 `i2c_sda_in`/`i2c_scl_in`

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, unsigned PRESCALE_WIDTH = 16>
class ChI2c : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)` | `ch_dev_window_violation` |
| 寄存器表 | `0x10 + 4 <= WindowSize` | `ch_dev_reg_window_violation` |

`PRESCALE_WIDTH`（默认 16）生效：`PRESCALE` 存储位宽（读回 `ch_uint<32>(prescale_r)`，高
`32-PRESCALE_WIDTH` 位 0；写时截断到该位宽）。

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `i2c_sda` | `ch_out<ch_bool>`（根级） | 输出 | **恒 1**（空闲高；路线 A 无引擎驱动） |
| `i2c_scl` | `ch_out<ch_bool>`（根级） | 输出 | **恒 1** |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | **恒 0**（`rst_n` 门控下亦恒 0） |

> 旧 `AxiLiteI2c` 的 `i2c_sda_in` / `i2c_scl_in` 已删除（声明后从未被读取；ADR-106 D5 白名单 D-12）。

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `CTRL` | 0 | RW（写掩码 `wdata & ~0x6`） | `START`(bit1)/`STOP`(bit2) 恒被清 ⇒ 写 `0x07` 读回 `0x01`（旧实际行为，等价保留） |
| `0x04` | `STATUS` | 0（**复位后下一拍稳态读 `0x08`**） | RO（寄存镜像） | 复位时 0；`rst_n=1` 后每拍写 `0x08` ⇒ bit3 `TX_EMPTY = 1`、bit0 `BUSY = 0`、其余 0 |
| `0x08` | `TX_DATA` | 0 | RW | **仅低 8 位存储**；写按 `wstrb` 合并后截 8 位；读回零扩展 |
| `0x0C` | `RX_DATA` | 0 | RO | **恒 0**（写 RO ⇒ `Okay` 不改值） |
| `0x10` | `PRESCALE` | **100** | RW（`PRESCALE_WIDTH` 位） | 写按 `wstrb` 合并后截到 `PRESCALE_WIDTH` 位 |
| `>= 0x14` | — | — | 未映射 | 读/写 ⇒ `SlaveErr` |

**共享协议面**：读在 `rd_accept` 拍取快照；写在 `wr_commit` 拍提交；非法请求（窗口外 / 未对齐 /
未命中 / 非法 opcode / `size!=2` / `len!=0`）⇒ 读 `SlaveErr`、写排空至 `last` 后保持型 `SlaveErr`
（详见 [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)）。

---

## 4. 内部设计

```
 up ──► ChDevSlaveCore ──► wr_commit / wr_offset_latched / wr_data_raw / wr_byte_mask
                              │
   ctrl_r(32,0)     写：merge_bytes(cur, wdata & ~0x6, mask)
   status_r(32)     下一拍 = rst_n ? 0x08 : 0            // 恒 TX_EMPTY=1
   tx_data_r(8,0)   写：merge_bytes 后取低 8 位
   prescale_r(16,100) 写：merge_bytes 后取低 PRESCALE_WIDTH 位
   读 mux：0x00→ctrl_r · 0x04→status_r · 0x08→zero_ext(tx_data_r)
           0x0C→0 · 0x10→zero_ext(prescale_r)
   引脚：i2c_sda <<= 1 ; i2c_scl <<= 1 ; irq <<= 0
```

- 无 FSM / 无串行引擎（旧 `AxiLiteI2c` 的 FSM 恒 IDLE ⇒ 本 IP 直接以常量引脚 + 静态 STATUS 等价它）。
- `rst_n==0` 清 `ctrl_r` / `tx_data_r` / `rx`（无存储）· `prescale_r` 复位到 100 · `status_r` 复位 0
  （复位释放后第一拍被写 `0x08`）· 引脚保持 1/1。

---

## 5. SoC 集成

- **`up` 接入**：与其它 `ch-dev` IP 同 —— `MemMappedCore`（`read_ssig_from_up` / `drive_up_from_ssig`）
  或装配层经 L2 适配器（`Axi4LiteAdapter`）转 canonical `up`；示例
  [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **引脚**：`i2c_sda` / `i2c_scl` 输出恒 1（接顶层根端口或 tie-off 均可）；`irq` 恒 0。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同一个复位。
- **窗口**：`WindowSize >= 0x14`（寄存器表到 0x10+4）。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_i2c.h"

using I2c = ch::ch_dev::ChI2c<32, 4, 32, 4, 0x1004'0000ull, 0x1000, 16>;

// describe() 内：
ch::ch_module<I2c> i2c{"i2c"};
i2c.io().rst_n <<= io().rst_n;
// i2c_sda / i2c_scl / irq 按需接顶层（路线 A 下恒 1/1/0）
// up 接入同其它 ch-dev IP
```

可编译示例：[`tests/test_ch_dev_periph_i2c.cpp`](../../../tests/test_ch_dev_periph_i2c.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

仅寄存器占位（无真实总线事务语义）：

1. 写 `PRESCALE`（分频值，默认 100）· 写 `TX_DATA`（低 8 位）
2. 写 `CTRL`（注意 `wdata & ~0x6`：写 `0x07` 读回 `0x01`，START/STOP 位永远读 0）
3. 读 `STATUS`（稳态 `0x08` = `TX_EMPTY`）· 读 `RX_DATA`（恒 0）

⚠️ **不能**通过本 IP 完成真实 I2C 读写（引擎未实现）。

---

## 7. 限制与已知 delta

- **已知缺口（重要）**：I2C 串行引擎未工作（旧 `AxiLiteI2c` 实际行为的等价保留，不是新缺陷）。
  SoC 若需要真实 I2C 功能，须另立 architect 决策 + 实现 change。
- **相对旧 `AxiLiteI2c` 的 delta**：
  - 删除 `i2c_sda_in` / `i2c_scl_in` 两个从未读取的 `_in` 引脚（用户裁决 · D-12）
  - 等价保留：`CTRL` 写掩码 `~6`（`0x07→0x01`）、`STATUS` 稳态 `0x08`、`RX_DATA=0`、`irq=0`、
    引脚恒 1、FSM 恒空闲
  - 公共 delta（canonical 强制）：去低位别名、`rd_accept` 快照、未命中读 `SlaveErr`、RO 写 `Okay`

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策 | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-5 · D-11/D-12/D-13） |
| 判据用例 | [`tests/test_ch_dev_periph_i2c.cpp`](../../../tests/test_ch_dev_periph_i2c.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp) |

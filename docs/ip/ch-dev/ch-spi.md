# `ChSpi` —— SPI 外设 IP：设计与集成指南（Mode 0）

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)
- **实现**：[`include/ch-dev/peripherals/ch_spi.h`](../../../include/ch-dev/peripherals/ch_spi.h)
- **相关**：[`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（共享协议面）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的 **SPI Mode 0 主端 IP** —— 写 `TX_DATA` + 写 `CTRL`（ENABLE|START）启动一次
全双工移位（`DATA_WIDTH` = 8 或 32 位，MSB 先），完成后 `RX_DATA` 得接收字并置 `RX_FULL`。

- **是**：单次全双工传输（无 FIFO）、MSB-first、Mode 0 语义（`sclk` 空闲低；位周期内前半高、后半低；
  移位/采样事件在 `baud_divider == BAUD` 的沿——见 §4）、`spi_cs` 传输期间低、完成回高
- **不是**：没有 CPOL/CPHA 配置（Mode 0 固定）、无 DMA、无 multi-master、无 slave 模式、无中断屏蔽细节
  （只有 `CTRL.INT_EN` 门控 `irq`）
- **`DATA_WIDTH` 只能是 8 或 32**（静态断言）；`BAUD` 可配

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize,
          unsigned DATA_WIDTH = 8, unsigned BAUD_WIDTH = 16>
class ChSpi : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| `DATA_WIDTH == 8 \|\| DATA_WIDTH == 32` | 必选 | `ch_dev_spi_width_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)` | `ch_dev_window_violation` |
| 寄存器表 | `0x10 + 4 <= WindowSize` | `ch_dev_reg_window_violation` |

`BAUD_WIDTH`（默认 16）生效：`BAUD` 存储位宽（读回低 `BAUD_WIDTH` 位、高清零；默认 100）。

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `spi_mosi` | `ch_out<ch_bool>`（根级） | 输出 | 主出从入：`shift_reg[DATA_WIDTH-1]`（MSB 先） |
| `spi_miso` | `ch_in<ch_bool>`（根级） | 输入 | 主入从出（在下降沿被移入 `shift_reg` 低位） |
| `spi_sclk` | `ch_out<ch_bool>`（根级） | 输出 | 串行时钟（传输期间产生；空闲 0） |
| `spi_cs` | `ch_out<ch_bool>`（根级） | 输出 | 片选：**`spi_cs = is_idle`** ⇒ 传输期间低、空闲高 |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | `irq = rst_n & INT_EN & (rx_valid \| rx_overrun)`（电平，2027-01-02 起） |

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `TX_DATA` | 0 | RW | 移位装载源：**启动拍取本寄存器低 `DATA_WIDTH` 位**（之后改写不影响已启动帧） |
| `0x04` | `RX_DATA` | 0 | RO | 收完的字（高 `32-DATA_WIDTH` 位 0）。**读不清 `rx_valid`**（旧读清已废） |
| `0x08` | `STATUS` | 0（复位释放后镜像为 `0x2`：`TX_EMPTY=1`） | RO（寄存镜像） | bit0 `BUSY = transfer_active` · bit1 `TX_EMPTY = !transfer_active & is_idle` · bit2 `RX_FULL = rx_valid` · bit3 `RX_OVERRUN = rx_overrun` |
| `0x0C` | `CTRL` | 0 | RW（事件位） | **存储位**：bit0 `ENABLE`、bit2 `INT_EN`；**写触发事件位（读回 0）**：bit1 `START`、bit3 `CLR_RX` |
| `0x10` | `BAUD` | **100** | RW（`BAUD_WIDTH` 位） | 位周期分频（见 §4） |
| `>= 0x14` | — | — | 未映射 | 读/写 ⇒ `SlaveErr` |

写 `CTRL` 触发规则（均需 `wr_commit & offset==0x0C & wstrb[0]`）：

- **`START`**（bit1）：`wdata[1] & wdata[0] & !transfer_active` ⇒ 启动一次传输。
  ⚠️ **同一次写里 bit0（ENABLE）必须为 1**（例：`CTRL = 0x3` 一次完成 ENABLE+START）；`transfer_active`
  时写 START 被忽略
- **`CLR_RX`**（bit3）：清 `rx_valid` 与 `rx_overrun`；**不受 `transfer_active` 门控**（旧行为保留）
- `CTRL` 读数：只有 ENABLE(bit0) / INT_EN(bit2) 会读回，START/CLR_RX 恒 0（旧 `0x3` 读回 `0x1`）
- 同拍竞争：`rx_overrun` 置位（本次 `capture_rx` 且上一拍 `rx_valid==1`）与 `CLR_RX` 清同拍 ⇒
  **置位优先（set-over-clear）**

---

## 4. 内部设计

```
 up ──► ChDevSlaveCore ──► wr_commit / wr_offset_latched / wr_data_raw / wr_byte_mask
                              │
   tx_data_r(32) · rx_data_r(32) · status_r(32 镜像) · ctrl_r(32) · baud_r(BAUD_WIDTH,100)
   spi_state[2]：0 idle · 1 start · 2 transfer · 3 stop
   transfer_active ⇔ 非 idle（idle_to_start 置 1；is_stop 时清 0）

   start_pulse = wr_ctrl & wdata[1] & wdata[0] & !transfer_active
   idle --start_pulse--> start --(1 拍)--> transfer --(bit_counter==DATA_WIDTH-1)--> stop --> idle

   start 拍：shift_reg <= tx_data_r[DATA_WIDTH-1:0]；bit_counter=0；baud_divider=0
   transfer：baud_divider 0..BAUD 循环（每 bit 周期 = BAUD + 1 拍）
     spi_sclk   = is_transfer ? (baud_divider < (BAUD>>1)+1) : 0     // 前半高、后半低
     spi_mosi   = shift_reg[DATA_WIDTH-1]                             // MSB 先
     bit_done = is_transfer & (baud_divider == BAUD)   // 位周期末（采样沿；下一拍 divider 回卷 0）
     shift_reg  <= bit_done ? (shift_reg << 1) | spi_miso : shift_reg
     bit_counter 在 bit_done 时递增；到 DATA_WIDTH-1 且 bit_done ⇒ transfer_complete 收尾
     capture_rx = is_transfer & transfer_complete & (baud_divider == BAUD) // 末拍位周期末
        ⇒ rx_data_r <= (shift_reg << 1) | spi_miso ; rx_valid <= 1   // 含最后移入的 MISO 位
        ⇒ rx_overrun <= 旧 rx_valid (若上次未清)
   spi_cs = is_idle（传输中为低）
```

- **传输长度**：`DATA_WIDTH` 位（8 个完整位周期，每个 = `BAUD + 1` 拍）；`bit_counter` 从 0 计到 `DATA_WIDTH-1`，
  末位在 `bit_done`（`baud_divider == BAUD`）时才置 `transfer_complete` 并转 `stop`（2027-01-02 修正：
  原实现 `baud_divider==0` 就递增 bit_counter、`transfer_complete` 早停 ⇒ 少移 1 位且 `BAUD>1` 时
  `capture_rx` 永不触发）。
- **`TX_DATA` 装载时点**：只在 `is_start` 拍装载 `shift_reg`（取 `tx_data_r` 低 `DATA_WIDTH` 位）——
  启动之后写 `TX_DATA` 不影响进行中的帧（旧「采活 `wdata`」缺陷已修，D-14）。
- **`RX_DATA` 捕获**：末位位周期末（`bit_done`）把**已移入该位 MISO** 的 `(shift_reg << 1) | spi_miso` 写入 `rx_data_r`。
- **`STATUS` 寄存镜像**：`status_r` 每拍由组合位重写（读到的 `STATUS` 相对真实状态晚 1 拍）。
- **`irq`**：`rst_n & INT_EN & (rx_valid | rx_overrun)` —— **电平**（`RX_FULL` 或 `RX_OVERRUN` 在则保持高，直到 `CLR_RX` / 关 `INT_EN` / 复位）；2027-01-02 用户裁决从旧的 `capture_rx` 单拍脉冲改为电平。
- **复位**（`rst_n==0`）：清 `tx_data_r` / `rx_data_r` / `status_r` / `ctrl_r`、`spi_state=idle`、
  `shift_reg`、`bit_counter`、`baud_divider`、`transfer_active`、`rx_valid`、`rx_overrun`；
  `baud_r` 复位到 **100**；`spi_cs=1`、`spi_sclk=0`。

---

## 5. SoC 集成

- **`up` 接入**：经 `MemMappedCore`（`read_ssig_from_up` / `drive_up_from_ssig`）或装配层 L2 适配器
  （`Axi4LiteAdapter`）转 canonical `up`；示例
  [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **引脚**：`spi_mosi` / `spi_miso` / `spi_sclk` / `spi_cs` / `irq` 接顶层根端口。`spi_cs` 空闲高
  （注意极性：片选**低**有效，传输期间才拉低）。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同一个复位。
- **窗口**：`WindowSize >= 0x14`（寄存器表到 0x10+4）。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_spi.h"

using Spi = ch::ch_dev::ChSpi<32, 4, 32, 4, 0x1005'0000ull, 0x1000, /*DATA_WIDTH=*/8, /*BAUD_WIDTH=*/16>;

// describe() 内：
ch::ch_module<Spi> spi{"spi"};
spi.io().rst_n <<= io().rst_n;
spi.io().spi_miso <<= io().spi_miso;
io().spi_mosi <<= spi.io().spi_mosi;
io().spi_sclk <<= spi.io().spi_sclk;
io().spi_cs   <<= spi.io().spi_cs;
io().irq      <<= spi.io().irq;
// up 接入同其它 ch-dev IP
```

可编译示例：[`tests/test_ch_dev_periph_spi.cpp`](../../../tests/test_ch_dev_periph_spi.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

1. 写 `BAUD`（位周期分频，复位 100）
2. 写 `TX_DATA`（发送字低 `DATA_WIDTH` 位）
3. 写 `CTRL = 0x3`（bit0 `ENABLE` + bit1 `START` —— 同一次写必须同时带 ENABLE；若想用 `irq`，
   同时置 bit2 `INT_EN` ⇒ `CTRL = 0x7`）
4. 轮询 `STATUS`：`BUSY`（bit0）变 0 / `RX_FULL`（bit2）变 1（或等 `irq`——电平，保持到 `CLR_RX`）
5. 读 `RX_DATA`（**不会**清 `RX_FULL`）
6. 清接收标志：写 `CTRL` 带 `CLR_RX`（bit3，`wstrb[0]` 置位）—— 例：`CTRL = 0x9`（ENABLE+CLR_RX）
7. 下一次传输：更新 `TX_DATA` → 再写 `CTRL = 0x3`

注意：
- `TX_DATA` 只在启动拍被装载 ⇒ 启动后改 `TX_DATA` 不影响当前帧。
- `CLR_RX` 不受 `transfer_active` 门控（传输中写也会清 `rx_valid`/`rx_overrun`）。
- 传输中再写 `START` 被忽略（`!transfer_active` 条件）。
- 若上一帧 `RX_FULL` 未清又收完一帧 ⇒ `RX_OVERRUN` 置 1（粘滞到 `CLR_RX` / 复位）。

---

## 7. 限制与已知 delta

- **不做**：CPOL/CPHA 模式配置（固定 Mode 0）、slave 模式、FIFO / 多字连续传输、DMA 接口。
- **`DATA_WIDTH` 只能 8 或 32**（`ch_dev_spi_width_violation`）。
- **2027-01-02 用户裁决 delta**：`irq` 改电平 `rst_n & INT_EN & (rx_valid | rx_overrun)`（旧 `capture_rx | rx_overrun` 单拍脉冲）；6 外设 `irq` 统一 `rst_n` 门控
- **2027-01-02 时序修正**：位计数改在 `bit_done`（`baud_divider==BAUD`）递增、移位/采样在 `bit_done`、末位捕获含最后 MISO 位；修掉「少移 1 位 + `BAUD>1` 无 RX 捕获」缺陷
- **相对旧 `AxiLiteSpi` 的 delta**：
  - 移位数据源改为 `TX_DATA` 寄存器（旧：采活 `wdata` 且写提交后 ≥2 拍才装载）
  - `CTRL.START` / `CLR_RX` 改为**写触发事件位**（读回 0）；`START` 在 busy 时忽略
  - `RX_DATA` 读**不**清 `rx_valid`（旧：`rx_read` 用活 `arvalid` 读清）= `canonical强制` + 预授权修复
  - `DATA_WIDTH` 任意值不再静默接受 ⇒ 静态断言
  - 公共 delta（canonical 强制）：去低位别名、`rd_accept` 快照、未命中读 `SlaveErr`、RO 写 `Okay`

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策 | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-6 · D-14..D-18） |
| 判据用例 | [`tests/test_ch_dev_periph_spi.cpp`](../../../tests/test_ch_dev_periph_spi.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp) |

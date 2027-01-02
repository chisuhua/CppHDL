# `ChUart` —— UART 外设 IP：设计与集成指南

- **Status**：**当前态**（2027-01-02 归档落地；ADR-106 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 契约在
  [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md)，
  决策在 [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)，寄存器速查在
  [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)
- **实现**：[`include/ch-dev/peripherals/ch_uart.h`](../../../include/ch-dev/peripherals/ch_uart.h)
- **相关**：[`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)（共享协议面）

---

## 1. 定位与边界

**一句话**：一个 MMIO 窗口的 **8N1 UART** —— 写 `TX_DATA` 发一帧串行帧，`uart_rx` 收一帧后写入
`RX_DATA` 并置 `RX_VALID`（读 `RX_DATA` 清 `RX_VALID`），`irq = rx_valid`。

- **是**：真实串行 8N1 收发引擎（起始位 0 + 8 数据位 LSB 先 + 停止位 1）；位周期 = `UART_BIT_PERIOD` 拍
- **不是**：不支持波特率动态配置（无分频寄存器）、无校验位 / 2 停止位 / 流控 / FIFO / 中断使能位 /
  `CTRL` 不参与门控（纯保留 RW 存储）
- 一个 IP = 一个组件 = 一个 MMIO 窗口；协议无关（窗口几何用模板实参注入）

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize, unsigned UART_BIT_PERIOD = 16>
class ChUart : public ch::Component;
```

| 约束 | `static_assert` | 诊断 token |
|---|---|---|
| `DW == 32 && SW == 4` | 必选 | `ch_dev_width_violation` |
| `AW >= 8 && IDW >= 1` | 必选 | `ch_dev_width_violation` |
| 窗口 | `window_is_valid` 且 `window_fits(AW)` | `ch_dev_window_violation` |
| 寄存器表 | `0x0C + 4 <= WindowSize` | `ch_dev_reg_window_violation` |
| `UART_BIT_PERIOD` | 不报错；**内部下限 2**（`< 2` 按 2 用） | — |

### 2.2 端口封闭清单（`__io`）

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | MMIO 寄存器窗口 |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `uart_tx` | `ch_out<ch_bool>`（根级） | 输出 | 串行发送线（空闲高） |
| `uart_rx` | `ch_in<ch_bool>`（根级） | 输入 | 串行接收线（空闲高） |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | `irq = rst_n & rx_valid`（电平） |

---

## 3. 寄存器表（`offset = addr - WindowBase`，32 位宽）

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `TX_DATA` | 0 | RW | 低 8 位有效（高 24 位可读回）。**写触发**：`wr_commit & offset==0 & wstrb[0] & !tx_busy` ⇒ 以**合并后** `TX_DATA[7:0]` 发一帧（8N1） |
| `0x04` | `RX_DATA` | 0 | RO | 收到的字节（高 24 恒 0）。**读清**：`rd_accept & offset==0x04` ⇒ 清 `rx_valid`（每次读受理拍各触发一次） |
| `0x08` | `STATUS` | 0（复位释放后镜像为 `0x1`：`TX_EMPTY=1`） | RO（寄存视图） | bit0 `TX_EMPTY = !tx_busy` · bit1 `RX_VALID = rx_valid` · bit2 `RX_FRAME_ERROR = rx_frame_err`；其余 0。⚠ 是**寄存器镜像**（跟随状态晚 1 拍） |
| `0x0C` | `CTRL` | 0 | RW（保留） | 纯存储，不参与任何门控 |
| `>= 0x10` | — | — | 未映射 | 读/写 ⇒ `SlaveErr`（禁别名） |

- `wstrb == 0` 写 `TX_DATA`：不改值、不触发 TX；只写 byte0（`wstrb=0x1`）也触发。
- `irq = rx_valid`（高有效）。
- 同拍竞争：**读清 × 新帧完成同拍 ⇒ 置位优先（set-over-clear）**：`rx_frame_ok` 优先于 `rx_read`。

---

## 4. 内部设计

```
 up ──► ChDevSlaveCore ── out.wr_commit / wr_offset_latched / wr_data_raw / wr_byte_mask
                         out.rd_accept / rd_accept_offset
                              │
        ┌─────────────────────┼─────────────────────────┐
        ▼                     ▼                         ▼
   tx_data_r(32)        rx_data_r(32)             status_r(32 镜像)
        │
   tx_start = wr_commit & (off==0) & wstrb[0] & !tx_busy
        ▼
   TX 引擎：tx_busy / tx_sr[8] / tx_phase[4] / tx_div[16]
     phase 0 = 起始位(0) · phase 1..8 = 数据位 LSB 先 · phase 9 = 停止位(1)
     每 bit = kBitPeriod 拍（tx_div 计到 kBitPeriod-1 进一位）
   uart_tx = tx_busy ? tx_out_bit : 1

   RX 引擎：rx_state[4]（0 idle /1 start /2 data /3 stop）· rx_div[16] · rx_bits[4] · rx_sr[8]
     idle 检测到 uart_rx==0 ⇒ start
     start 采样点 = rx_div == kBitPeriod + kBitPeriod/2（1.5 bit）
     data 每 kBitPeriod 采样一位（LSB 先）· 8 位后 → stop
     stop 采样点 = rx_div == kBitPeriod-1：
       uart_rx==1 ⇒ rx_data_r = rx_sr ; rx_valid = 1
       uart_rx==0 ⇒ rx_frame_err = 1（仅 rst_n 清）
```

- **TX 计时**：bit 周期 `kBitPeriod = max(2, UART_BIT_PERIOD)` 拍；`tx_phase` 到 10 时清 `tx_busy`
  （有效输出相位为 0..9 = 10 个位周期）；`tx_start` 同时重置 `tx_phase` 与 `tx_div`（2027-01-02 起）。
- **RX 采样**：`rx_div` 在起始位确认采样（1.5 bit）后清零，之后每 bit 周期采样一位；
  `rx_sr` 右移、采样值填最高位（LSB 先）；停止位高才写 `rx_data_r` 并置 `rx_valid`。
- **RX 帧错误**：`rx_frame_err` 是粘滞位，**只有 `rst_n` 清**（不会在之后的正常帧自动清）。
- **`STATUS` 镜像**：`status_r` 每拍由 `{tx_empty, rx_valid, rx_frame_err}` 组合位重写
  （所以读 `STATUS` 看到的 `TX_EMPTY`/`RX_VALID` 相对真实状态晚 1 拍；测试中读 `STATUS` 前
  通常已等了一拍）。
- **复位**：`rst_n==0` ⇒ 清 `tx_data_r`/`rx_data_r`/`ctrl_r`/`status_r`、`tx_busy`/`tx_sr`/`tx_phase`/`tx_div`、
  `rx_state`/`rx_div`/`rx_bits`/`rx_sr`/`rx_valid`/`rx_frame_err`；`uart_tx` 空闲高。

---

## 5. SoC 集成

- **`up` 接入**：经 `MemMappedCore`（`read_ssig_from_up` / `drive_up_from_ssig`）或经 L2 适配器（AXI4-Lite
  经 `Axi4LiteAdapter`）在装配层接 canonical `up`；示例见
  [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)。
- **外部引脚**：`uart_tx` / `uart_rx` / `irq` 接 SoC 顶层根端口；空闲时 `uart_rx` 须为高。
- **位周期**：`UART_BIT_PERIOD` 是**仿真拍数**参数（每 bit 多少拍），不是波特率寄存器；仿真中按
  系统时钟换算（如 16 拍 ⇒ 位周期 = 16 个 `tick()`）。
- **共享 `rst_n`**：与 `MemMappedCore` / 下游同一个复位。
- **窗口**：`WindowSize >= 0x10`；与地址映射一致。
- **最小实例化**：

```cpp
#include "ch-dev/peripherals/ch_uart.h"

using Uart = ch::ch_dev::ChUart<32, 4, 32, 4, 0x1001'0000ull, 0x1000, /*UART_BIT_PERIOD=*/16>;

// describe() 内：
ch::ch_module<Uart> uart{"uart"};
uart.io().rst_n <<= io().rst_n;
uart.io().uart_rx <<= io().uart_rx;   // 空闲高
io().uart_tx <<= uart.io().uart_tx;
io().irq <<= uart.io().irq;
// up 接入同其它 ch-dev IP（MemMappedCore + 两 helper）
```

可编译示例：[`tests/test_ch_dev_periph_uart.cpp`](../../../tests/test_ch_dev_periph_uart.cpp) ·
ch-verif 场景 [`examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp)。

---

## 6. 软件使用流程（MMIO）

**发送**：

1. 写 `TX_DATA = 字节`（需 `wstrb[0] != 0`，常规 32 位写 `wstrb=0xF`）⇒ 若 `tx_busy==0`，立即启动一帧
2. 轮询 `STATUS.TX_EMPTY`（bit0）变 1 ⇒ 帧发完（`tx_busy=0`）；`tx_busy==1` 期间写 `TX_DATA`
   只更新寄存器值、**不**启动新帧

**接收**：

1. 等 `STATUS.RX_VALID`（bit1）== 1（或等 `irq==1`）
2. 读 `RX_DATA` ⇒ 返回收到的字节；该次读的 `rd_accept` 拍**清 `rx_valid`**（⇒ `irq` 变 0）
3. 若 `STATUS.RX_FRAME_ERROR`（bit2）== 1 ⇒ 曾收到停止位为低的坏帧；该位**只有 `rst_n` 清**

注意：`RX_DATA` 读清的副作用在**读请求被受理的拍**（不是响应握手拍）；连续两次读会各清一次。
`wstrb==0` 的写既不触发 TX 也不改 `TX_DATA`。

---

## 7. 限制与已知 delta

- **不做**：非 8N1 帧、奇偶校验、流控、FIFO、可编程波特率（`UART_BIT_PERIOD` 是编译期参数）。
- **2027-01-02 用户裁决 delta**：`tx_start` 现在重置 `tx_phase`（`tx_div` 原本就重置）⇒ 同一次复位内**第二帧**
  立即出起始位（旧行为要等 4-bit `tx_phase` 绕回 0 约 6 个 bit 周期）；6 外设 `irq` 统一 `rst_n` 门控
- **相对旧 `AxiLiteUart` 的 delta**：
  - `wstrb==0` 写不再触发 TX；TX 数据取**合并后** `TX_DATA[7:0]`（旧：不看 wstrb、取原始 `wdata`）
  - RX 读清时点统一到 `rd_accept` 拍（旧：R 握手完成拍）
  - 低位截断别名去掉；读 `rd_accept` 快照；未命中读 `SlaveErr`；RO 写 `Okay`

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约 | [`openspec/specs/ch-memmapped-device/spec.md`](../../../openspec/specs/ch-memmapped-device/spec.md) |
| 决策 | [`docs/adr/ADR-106-ch-dev-peripheral-ip.md`](../../adr/ADR-106-ch-dev-peripheral-ip.md) |
| 语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-peripherals-2027-01/design.md)（S-2 · D-06/D-07） |
| 判据用例 | [`tests/test_ch_dev_periph_uart.cpp`](../../../tests/test_ch_dev_periph_uart.cpp) |
| ch-verif 场景 | [`examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp) |

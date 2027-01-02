# design.md — ch-dev 外设 IP（6 个 AXI4-Lite 外设迁入 `include/ch-dev`）

> 决策权威 = `docs/adr/ADR-106-ch-dev-peripheral-ip.md`（Accepted 2027-01-01）。
> 本文件的两个具名小节 **`## 语义表（事前冻结）`** 与 **`## delta 表（事前冻结）`** MUST 在
> 首笔 RTL 文件之前落盘并评审（判据 = 表所在 commit 早于首笔 RTL 文件 commit）。
>
> ⚠ **2027-01-02 订正（builder · 不改冻结表正文）**：语义表 S-2 `ChUart.STATUS` 与 S-6 `ChSpi.STATUS`
> 写「RO（组合视图）/RO（组合）」，但实现是 `ch_reg` **寄存镜像（1 拍滞后）**（`status_r`）；S-5 `ChI2c.STATUS`
> 同为寄存镜像。现行表述以 `include/ch-dev/AGENTS.md` 与头文件为准。
>
> ⚠ **2027-01-02 行为 delta（用户裁决 · 4 项 · 冻结表正文不改）**：
> ① `ChPwm` 溢出中断受 `ENABLE != 0` 门控（`enable_any`）；
> ② `ChSpi.irq` 改电平 `rst_n & INT_EN & (rx_valid | rx_overrun)`（旧为 `capture_rx` 单拍脉冲）；
> ③ `ChUart.tx_phase` 在 `tx_start` 重置（第二帧不再等 4-bit 相位绕回）；
> ④ 6 个外设 `irq` 统一加 `rst_n` 门控（与 `ChDma` 对齐）；\n> ⑤ `ChSpi` 时序修正：`bit_counter` 在 `bit_done`（`baud_divider==BAUD`）递增、末位同拍
> 完成并捕获（旧实现 `divider==0` 即递增 ⇒ 少移 1 位且 `BAUD>1` 时 `capture_rx` 永不触发）。

## 1. 组件清单与落点

| 落点 | 类（namespace `ch::ch_dev`） | 模板参数（顺序） |
|---|---|---|
| `include/ch-dev/ch_dev_slave_core.h` | `ChDevSlaveCore`（非 Component）+ cross-view helper（自由函数） | `<AW, IDW, DW, SW, WindowBase, WindowSize>` |
| `include/ch-dev/peripherals/ch_gpio.h` | `ChGpio` | `<AW, IDW, DW, SW, WindowBase, WindowSize, NUM_GPIOS = 8>` |
| `include/ch-dev/peripherals/ch_uart.h` | `ChUart` | `<AW, IDW, DW, SW, WindowBase, WindowSize, UART_BIT_PERIOD = 16>` |
| `include/ch-dev/peripherals/ch_timer.h` | `ChTimer` | `<AW, IDW, DW, SW, WindowBase, WindowSize, COUNTER_WIDTH = 32>` |
| `include/ch-dev/peripherals/ch_pwm.h` | `ChPwm` | `<AW, IDW, DW, SW, WindowBase, WindowSize, COUNTER_WIDTH = 16, NUM_CHANNELS = 4>` |
| `include/ch-dev/peripherals/ch_i2c.h` | `ChI2c` | `<AW, IDW, DW, SW, WindowBase, WindowSize, PRESCALE_WIDTH = 16>` |
| `include/ch-dev/peripherals/ch_spi.h` | `ChSpi` | `<AW, IDW, DW, SW, WindowBase, WindowSize, DATA_WIDTH = 8, BAUD_WIDTH = 16>` |

- **一个 IP = 一个组件 = 一个 MMIO 窗口**；寄存器存储 + 语义 + 功能逻辑同组件。
- `ChMemMappedRegBlock`（`ch_mem_mapped_reg_block.h`）内部委托 `ChDevSlaveCore`（公开契约不变）。

## 2. 端口封闭清单（V1 判据）

每 IP 的 `__io` 成员集合 MUST 精确等于下表（全部具名 `ident{"ident"}`）：

| 组件 | `__io` 成员（除 `up` / `rst_n` 外） |
|---|---|
| `ChGpio` | `gpio_out`(out `<NUM_GPIOS>`) · `gpio_in`(in `<NUM_GPIOS>`) · `gpio_dir`(out `<NUM_GPIOS>`) · `irq`(out 1) |
| `ChUart` | `uart_tx`(out 1) · `uart_rx`(in 1) · `irq`(out 1) |
| `ChTimer` | `irq`(out 1) |
| `ChPwm` | `pwm_out_0` · `pwm_out_1` · `pwm_out_2` · `pwm_out_3`（out 1）· `irq`(out 1) |
| `ChI2c` | `i2c_sda`(out 1) · `i2c_scl`(out 1) · `irq`(out 1)　**（已删 `i2c_sda_in` / `i2c_scl_in`）** |
| `ChSpi` | `spi_mosi`(out 1) · `spi_miso`(in 1) · `spi_sclk`(out 1) · `spi_cs`(out 1) · `irq`(out 1) |

公共成员：`up` = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` · `ch_in<ch_bool> rst_n`。
**禁止**：`ChMemMappedRegBlock` 类型名/子实例 · AXI4-Lite 端口面 · `reg_*`/`status_*` 裸线 ·
`ChRegSpec`/`RegEntry` 引用（6 外设不得退化通用寄存器 DSL）· SoC 基地址字面量。

## 3. 共享骨架 `ChDevSlaveCore`（非 Component）

### 3.1 职责边界

- **持有**：协议 FSM（7 态：`kIdle/kRd/kRdErr/kWrBeat/kWrResp/kWrErrDrain/kWrErrResp`）、
  地址/ID/读数据锁存、`rd_err_rem` 错误拍计数、`in_window`/对齐/合法性检查、非法写
  `wr_beat` 排空至 `last`、保持型响应、`id` 回显、`wstrb` → `byte_mask` 展开。
- **不持有**：任何业务寄存器存储 / 读写副作用语义（由 IP 持有）。

### 3.2 接口（describe() 内构造）

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          uint64_t WindowBase, uint64_t WindowSize>
class ChDevSlaveCore {
public:
    struct In {
        // 当前拍 up 输入（IP 从 io().up.*.impl() 传入）
        ch_uint<AW> rd_addr; ch_uint<kOpcodeWidth> rd_opcode; ch_uint<kSizeWidth> rd_size;
        ch_uint<kLenWidth> rd_len; ch_uint<kBurstWidth> rd_burst; ch_uint<IDW> rd_id;
        ch_bool rd_valid;
        ch_uint<AW> wr_addr; ch_uint<kOpcodeWidth> wr_opcode; ch_uint<kSizeWidth> wr_size;
        ch_uint<kLenWidth> wr_len; ch_uint<kBurstWidth> wr_burst; ch_uint<IDW> wr_id;
        ch_bool wr_valid;
        ch_uint<DW> wr_beat_data; ch_uint<SW> wr_beat_wstrb;
        ch_bool wr_beat_last; ch_bool wr_beat_valid;
        ch_bool rd_beat_ready; ch_bool wr_resp_ready;
        ch_bool rst_n;
        // IP 的地址相静态译码（对「当前请求地址」的当拍偏移）
        ch_bool rd_hit;        // 当前 rd 偏移命中某寄存器
        ch_bool wr_hit;        // 当前 wr 偏移命中某寄存器
        ch_uint<DW> rd_data_in; // 组合读值（IP 按当前 rd 偏移 mux）
    };

    struct Out {
        // 应答面（IP <<= 到 io().up.*）
        ch_bool rd_req_ready, wr_addr_ready;
        ch_bool rd_beat_valid, wr_beat_ready, wr_resp_valid;
        ch_uint<DW> rd_beat_data;
        ch_uint<kRespWidth> rd_beat_resp, wr_resp_resp;
        ch_bool rd_beat_corrupt, rd_beat_last, wr_resp_corrupt;
        ch_uint<IDW> rd_beat_id, wr_resp_id;
        // 值通道（一次性事件 + 载荷）
        ch_bool rd_accept;            // 合法读受理拍（= rd_req 握手 & legal）
        ch_uint<AW> rd_accept_offset; // 本次受理读的窗口内偏移（仅在 rd_accept 拍有效）
        ch_bool wr_commit;            // 合法写提交拍（= wr_beat 握手 & last & k_wr_beat）
        ch_uint<AW> wr_offset_latched; // 锁存写偏移（wr_addr 握手拍锁存）
        ch_uint<DW> wr_data_raw;      // 提交拍原始 wdata（= 当拍 wr_beat_data）
        ch_uint<SW> wr_wstrb;         // 提交拍 wstrb（= 当拍 wr_beat_wstrb）
        ch_uint<DW> wr_byte_mask;     // wstrb 展开为逐位掩码
    };

    ChDevSlaveCore(const std::string &prefix = "core");
    Out step(const In &in);  // 组合输出 + 全部状态寄存器 ->next 赋值
};
```

`step()` 每拍调用一次（在 IP 的 describe() 内建图期）。

### 3.3 关键语义（与 `ChMemMappedRegBlock` 现状逐位等价）

- 读/写请求合法性 = `in_window(addr) & aligned(addr) & hit & opcode 合法 & size == log2(DW/8)
  & len == 0 & burst == INCR`（写 opcode ∈ {`kOpPutFull`, `kOpPutPartial`}）。
- 接受：`rd_req_ready = rst_n & st_idle`；`wr_addr_ready = rst_n & st_idle & !rd_valid`（读优先）。
- 读应答：合法 → 1 拍 `Okay` + `rd_data_r`（在 `rd_accept` 沿 = `rd_fire & rd_legal` 采样 `rd_data_in`）；
  非法 → `len+1` 拍 `SlaveErr`、`data=0`、`corrupt=0`、`id` 回显、末拍 `last=1`。
- 写：合法 → 等到 `wr_beat` 的 `last` 拍（`wr_commit` 脉冲）→ 保持型 `wr_resp` `Okay`；
  中途 `last=0`（坏 last）→ 转 `kWrErrDrain`；非法地址 → 直接进 `kWrErrDrain`（排空 `wr_beat`
  至 `last`）→ `kWrErrResp`；`wr_commit` **只在合法写提交拍**产生。
- `wr_offset_latched = wr_addr_r - WindowBase`（`wr_addr_r` 在 `wr_addr` 握手拍锁存）。
- `wr_byte_mask`：`wstrb[i]` ⇒ `mask |= 0xFF << (8*i)`。

### 3.4 `up ↔ SSig` cross-view helper（同一头，纯非 Component、零协议依赖）

```cpp
// 驱动设备 `up`（MemMappedMasterPorts）的输入面 ← MemMappedCore 下游 SSig
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_up_from_ssig(const canonical::MemMappedSlaveSignals<AW,IDW,DW,SW> &ss,
                               canonical::MemMappedMasterPorts<AW,IDW,DW,SW> &up);
// 把 `up` 的应答输出面读回 SSig 的输入面（ss.rd_req_ready / rd_beat_* / wr_addr_ready / ...）
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_ssig_from_up(canonical::MemMappedSlaveSignals<AW,IDW,DW,SW> &ss,
                              const canonical::MemMappedMasterPorts<AW,IDW,DW,SW> &up);
```

- 落 `include/ch-dev/ch_dev_slave_core.h`（不落 `include/interconnect/**` ⇒ 不触发协议隔离护栏）。
- 消费者 MUST NOT include `examples/**`。

## 4. `ChMemMappedRegBlock` 内部委托（V6）

- 用 `ChDevSlaveCore` 替换本文件内的协议 FSM / 锁存 / 错误排空 / 保持 / 合法性检查。
- 公开模板签名 `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpecT>`、`up` 端口、`rd_se_*` / `wr_se_*`
  端口、`RegEntry` 语义（RO/RW/W1C · 按 `wstrb` 字节道 · 读副作用 `rd_accept` 拍 · 写副作用 `wr_commit`
  拍且 `wstrb==0` 不触发）与观测行为**逐位不变**（既有 `test_ch_dev` 为 golden）。
- 映射：`rd_hit = (offset == E::offset 的 OR)`（**不含** `rd_base_ok`，由 core 判）；`rd_data_in = rd_mux`；
  读副作用 = `rd_accept & (rd_accept_offset == E::offset) & E::read_side_effect`；
  写更新 = `wr_commit & (wr_offset_latched == E::offset)`；写副作用 = `wr_commit &
  (wr_offset_latched == E::offset) & E::write_side_effect & (wr_wstrb != 0)`。

## 5. 编译期守卫（固定 token + 负例 TU + 正例对照 · 类作用域 `static_assert`）

| 约束 | token | 适用 |
|---|---|---|
| `DW == 32 && SW == 4` | `ch_dev_width_violation` | 6 IP + core |
| `AW >= 8 && IDW >= 1` | `ch_dev_width_violation` | 6 IP + core |
| 窗口 pow2 / 对齐 / 不越 AW | `ch_dev_window_violation` | 6 IP + core |
| 寄存器表 `offset + 4 <= WindowSize`（新增） | `ch_dev_reg_window_violation` | 6 IP（core 构造处） |
| `NUM_CHANNELS == 4` | `ch_dev_pwm_channel_violation` | `ChPwm` |
| `DATA_WIDTH ∈ {8, 32}` | `ch_dev_spi_width_violation` | `ChSpi` |
| `COUNTER_WIDTH == 32` | `ch_dev_timer_width_violation` | `ChTimer` |

负例 TU：`tests/compile_fail/ch_dev_periph_*.cpp`（每类 ≥1）；正例对照 TU 同目录
（`ch_dev_periph_positive.cpp`）。

## 语义表（事前冻结）

> 每行：`偏移` / `宽度` / `复位` / `属性` / `读副作用` / `写副作用` / `功能逻辑更新源` / `功能侧驱动`。
> 机制词汇：`RO` / `RW`（按 `wstrb` 字节道合并后按宽度掩码） / `W1C` / 读清（`rd_accept` 拍） /
> 写触发脉冲（事件位读回 0） / 硬件更新源 / 组合输入源。**读回宽度保留旧 32 位全宽**。

### S-1 `ChGpio`（窗口 16 B 起；寄存器表 4 项 · `NUM_GPIOS` 生效）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `DATA_OUT` | 32 | 0 | RW | 无 | 无 | — | `gpio_out = DATA_OUT[NUM_GPIOS-1:0]` |
| 0x04 | `DATA_IN` | 32 | — | RO（组合） | 无 | — | 组合输入 `gpio_in` | 读值 = `ch_uint<32>(gpio_in)` |
| 0x08 | `DIRECTION` | 32 | 0 | RW | 无 | 无 | — | `gpio_dir = DIRECTION[NUM_GPIOS-1:0]` |
| 0x0C | `INTERRUPT` | 32 | 0 | RW（覆盖写） | 无 | 无 | — | `irq = (INTERRUPT != 0)` |

- 同拍竞争：无（`INTERRUPT` 纯软件 RW 覆盖写）。
- `NUM_GPIOS` 生效：只截断到功能引脚（`gpio_out`/`gpio_dir`），读回仍 32 位全宽。

### S-2 `ChUart`（`UART_BIT_PERIOD` 生效 · 8N1）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `TX_DATA` | 32（仅低 8 有效） | 0 | RW | 无 | **写触发**：`wr_commit & (offset==0) & wstrb[0] & !tx_busy` ⇒ 发一帧（数据 = 合并后 `TX_DATA[7:0]`） | — | `uart_tx`（8N1：起始 0 + 8 位 LSB 先 + 停止 1） |
| 0x04 | `RX_DATA` | 32（高 24 恒 0） | 0 | RO | **读清**：`rd_accept & (offset==4)` ⇒ 清 `rx_valid` | — | 收帧完成（停止位高）写 `rx_sr` 并置 `rx_valid` | — |
| 0x08 | `STATUS` | 32 | 0 | RO（组合视图） | 无 | — | bit0 `TX_EMPTY = !tx_busy`；bit1 `RX_VALID = rx_valid`；bit2 `RX_FRAME_ERROR = rx_frame_err`（仅 `rst_n` 清） | — |
| 0x0C | `CTRL` | 32 | 0 | RW（保留，不参与门控） | 无 | 无 | — | — |

- `irq = rx_valid`。
- 同拍竞争：读清（`rx_valid`）与「新帧完成置位」同拍 ⇒ **置位优先**（set-over-clear）。
- `wstrb==0` 写 ⇒ 不改值、不触发 TX。

> **观察项（非 delta · 保持旧行为）**：旧 `AxiLiteUart` 的 `tx_phase` 不在 `tx_start` 复位（只在
> `rst_n` 复位）⇒ 同一次复位内第二帧要在 `tx_phase` 4-bit 回绕（约 6 个 bit 周期）后才发。新
> `ChUart` 逐位保留该行为（等价 · 未扩白名单）。若后续要修，须走 architect dated addendum。

### S-3 `ChTimer`（`COUNTER_WIDTH == 32`）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `LOAD` | 32 | 0 | RW | 无 | 无（写 `LOAD` **不**立即装载 `COUNT`） | — | 超时重载源 |
| 0x04 | `COUNT` | 32 | 0 | RO | 无 | — | `enable` 时每拍 `count==0 ? LOAD : count-1`；否则保持 | — |
| 0x08 | `CTRL` | 32 | 0 | RW | 无 | 无 | — | bit0 `enable` 门控计数与超时；`AUTO_RELOAD` 位**保持不生效**（等价） |
| 0x0C | `STATUS` | 32 | 0 | **W1C**（bit0 `TIMEOUT`） | 无 | `wstrb[0] & wdata[0]` ⇒ 清 bit0 | 硬件置位源 = `enable & (count==0)` | `irq = STATUS[0]` |

- 同拍竞争（`STATUS.TIMEOUT`）：**硬件置位优先于同拍 W1C 写清**（`set-over-clear`）。
- RO 写（`COUNT`）⇒ `Okay` 不改值。

### S-4 `ChPwm`（`NUM_CHANNELS == 4` 静态断言；`COUNTER_WIDTH` 生效 · 默认 16）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `PERIOD` | 32 | 255 | RW | 无 | 无 | — | 比较基准 `counter >= PERIOD[COUNTER_WIDTH-1:0]` ⇒ 回绕 |
| 0x10 | `DUTY_CYCLE0` | 32 | 128 | RW | 无 | 无 | — | `pwm_out_0 = enable[0] & (counter < DUTY0[COUNTER_WIDTH-1:0])` |
| 0x14 | `DUTY_CYCLE1` | 32 | 128 | RW | 无 | 无 | — | 同上通道 1 |
| 0x18 | `DUTY_CYCLE2` | 32 | 128 | RW | 无 | 无 | — | 同上通道 2 |
| 0x1C | `DUTY_CYCLE3` | 32 | 128 | RW | 无 | 无 | — | 同上通道 3 |
| 0x20 | `ENABLE` | 32 | 0 | RW | 无 | 无 | — | bit0..3 通道输出使能 |
| 0x24 | `INTERRUPT` | 32 | 0 | RW（覆盖写） | 无 | 无 | 溢出（`counter >= PERIOD`）⇒ 置 bit0 | `irq = INTERRUPT[0]` |

- 计数器：`counter` 复位 0；`counter >= PERIOD[COUNTER_WIDTH-1:0]` ⇒ 下一拍 0，否则 `+1`。
- 同拍竞争：`INTERRUPT` 写与溢出同拍 ⇒ **写优先**（等价旧代码）。
- 不新增 delta：32 位全宽读回（比较时才截断）。

### S-5 `ChI2c`（路线 A：MMIO 对齐旧实际行为 · 串行引擎缺口已登记）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `CTRL` | 32 | 0 | RW（写掩码 `wdata & ~0x6` ⇒ START/STOP 恒 0） | 无 | 无 | — | （引擎缺口：FSM 恒 IDLE） |
| 0x04 | `STATUS` | 32 | 0（稳态读 0x08） | RO（组合） | 无 | — | bit3 `TX_EMPTY = 1`（IDLE）；bit0 `BUSY = 0`；其余 0 | — |
| 0x08 | `TX_DATA` | 32（仅低 8 位存储） | 0 | RW | 无 | 无 | — | — |
| 0x0C | `RX_DATA` | 8（读回零扩展） | 0 | RO（恒 0） | 无 | — | — | — |
| 0x10 | `PRESCALE` | `PRESCALE_WIDTH`（默认 16） | 100 | RW | 无 | 无 | — | — |

- `i2c_sda = 1`、`i2c_scl = 1`（复位值保持）、`irq = 0`（恒 0）。
- **已知缺口**：I2C 串行引擎未工作（旧代码实际行为；不构成旧 I2C 完整功能继任）。
- 写 `CTRL = 0x07` ⇒ 读回 `0x01`（证 `~6` 掩码生效）。

### S-6 `ChSpi`（`DATA_WIDTH ∈ {8,32}` 静态断言 · Mode 0）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 | 功能侧 |
|---|---|---|---|---|---|---|---|---|
| 0x00 | `TX_DATA` | 32 | 0 | RW | 无 | 无 | — | 移位装载源：`TX_DATA[DATA_WIDTH-1:0]`（**不再**采活 `wdata`） |
| 0x04 | `RX_DATA` | 32（高 32-DATA_WIDTH 位 0） | 0 | RO | 无（清 `rx_valid` 改为 `CLR_RX` 写触发 / 旧 `rx_read` 已废） | — | 传完最后一拍捕获 `shift_reg` 存入 | — |
| 0x08 | `STATUS` | 32 | 0 | RO（组合） | 无 | — | bit0 `BUSY = transfer_active`；bit1 `TX_EMPTY = !transfer_active & idle`；bit2 `RX_FULL = rx_valid`；bit3 `RX_OVERRUN` | — |
| 0x0C | `CTRL` | 32 | 0 | RW（`ENABLE`/`INT_EN` 存储；**`START`/`CLR_RX` 写触发事件位读回 0**） | 无 | `START`（wstrb[0] & wdata[1] & 生效 `ENABLE` & `!transfer_active`）⇒ 启动传输；`CLR_RX`（wstrb[0] & wdata[3]）⇒ 清 `rx_valid` / `rx_overrun`（**不**受 `transfer_active` 门控） | — | `spi_cs`/`spi_sclk`/`spi_mosi`/`spi_miso` |
| 0x10 | `BAUD` | `BAUD_WIDTH`（默认 16） | 100 | RW | 无 | 无 | — | 时钟分频 |

- `spi_sclk`（Mode 0）：`is_transfer & (baud_divider < (BAUD>>1)+1)`；`spi_cs = is_idle`；`spi_mosi = shift_reg[DATA_WIDTH-1]`。
- `irq = (capture_rx | rx_overrun) & INT_EN`。
- 同拍竞争：`rx_overrun` 置位（传完且旧 `rx_valid==1`）与 `CLR_RX` 清 ⇒ **置位优先**（set-over-clear）。
- `RX_DATA` 读**不**再清 `rx_valid`（旧 `rx_read` 的 `arvalid` 活值读清除去；改 `CLR_RX`）。

## delta 表（事前冻结）

> 类别（**四类互斥**）：`canonical强制` / `预授权缺陷修复` / `等价` / `总线粒度 delta`。
> 未标 delta 的项 MUST 与旧代码实际行为一致。**白名单外 ⇒ 红**（不得由 design 自行扩权）。
> 每行格式：`旧代码 file:line` | 旧实际行为 | 新行为 | 类别。

| # | 旧代码 file:line | 旧实际行为 | 新行为 | 类别 |
|---|---|---|---|---|
| D-01 | `axi_gpio.h:100-146` 等 6 头 `addr >> 2 & 3/7/15` | 低位截断别名（窗口外地址映射到寄存器） | 窗口外/未对齐 ⇒ `SlaveErr`，禁别名 | canonical强制 |
| D-02 | `axi_gpio.h:119` 等 6 头 `bresp = write_mapped ? 0 : 3` | 未映射写回 AXI `DECERR(3)` | 设备对到达 `up` 的非法请求回保持型 `SlaveErr(2)`；`DecErr(3)` 仅由 Core/L2 产生 | canonical强制 |
| D-03 | `axi_gpio.h:119` 等（RO 写） | 写 RO 寄存器返回 `DECERR(3)`（GPIO 0x04 / Timer 0x04,0x0C / UART 0x04,0x08 / PWM 无 / I2C 0x04,0x0C / SPI 0x04,0x08） | RO 写 ⇒ `Okay` 且不改值 | canonical强制 |
| D-04 | `axi_gpio.h:150` 等 `rresp = 0`（读侧恒 OKAY） | 未映射读恒 `OKAY`（GPIO/UART/Timer/SPI 读 `rresp=0`） | 未命中偏移/非法读 ⇒ `SlaveErr`（读错 `data=0`/`corrupt=0`/`len+1` 拍/末拍 last=1/id 回显） | canonical强制 |
| D-05 | `axi_gpio.h:158-164` 等（读 mux 组合直出） | `rdata` 随寄存器活值变化（反压期非快照） | 读数据在 `rd_accept` 沿锁存为快照（`rd_data_r`），`ready==0` 期间保持 | canonical强制 |
| D-06 | `axi_uart.h:340-344`（`r_valid && rready` 读清 RX_VALID） | 读清在 R 握手完成拍 | 读清统一在 `rd_accept` 拍（`rd_req` 受理拍）触发一次 | canonical强制 |
| D-07 | `axi_uart.h:155-163`（`we_tx_data` 不看 `wstrb`） | `wstrb==0` 写也触发 TX；TX 数据取原始 `wdata[7:0]`（无视 `wstrb`） | `wstrb==0` 不触发 TX；触发条件 = `wstrb[0]`（byte0 使能）；数据 = 合并后 `TX_DATA[7:0]` | 预授权缺陷修复 |
| D-08 | `axi_timer.h:157-166`（`timeout` 不受 `enable` 门控；`status` 复位后恒 1 且 RO 不可清） | 复位后 `STATUS=1`/`irq=1` 且不可清 | `enable` 门控 `timeout`；`STATUS.TIMEOUT` 改 W1C（复位 0）；`irq = TIMEOUT` | 预授权缺陷修复 |
| D-09 | `axi_timer.h:157-163`（`COUNTER_WIDTH` 模板参数未 honor） | 常量 32 硬编码；`COUNTER_WIDTH != 32` 静默接受 | `COUNTER_WIDTH == 32` 静态断言（`ch_dev_timer_width_violation`） | 预授权缺陷修复 |
| D-10 | `axi_timer.h:157-163`（写 `LOAD` 不立即装载 `COUNT`；`AUTO_RELOAD` 不生效） | 等价 | 等价（保持） | 等价 |
| D-11 | `axi_i2c.h:153-156`（`ctrl_wdata = wdata & ~6`） | 写 `CTRL` 恒清 START/STOP（`0x07 → 读回 0x01`） | 保持（路线 A 对齐旧实际行为） | 等价 |
| D-12 | `axi_i2c.h:81-84`（`i2c_sda_in` / `i2c_scl_in` 声明后从未读取） | 两个未读 `_in` 引脚存在 | **删除**两个 `_in` 引脚（端口封闭清单） | 预授权缺陷修复（用户裁决） |
| D-13 | `axi_i2c.h:170-172,290-316`（`RX_DATA=0`、`irq=0`、FSM 恒 IDLE、STATUS 稳态 `0x08`） | 串行引擎未工作 | 保持 MMIO 实际行为 + 登记已知缺口（不声称功能继任） | 等价 |
| D-14 | `axi_spi.h:252-263`（`shift_reg` 装活 `io().wdata`，写提交后 ≥2 拍） | 移位数据源采活 `wdata`（写提交后 ≥2 拍才装载） | 移位数据源 = `TX_DATA` 寄存器（装载拍取寄存器值，提交后改写 `wdata` 不影响已启动帧） | 预授权缺陷修复 |
| D-15 | `axi_spi.h:301-308,411`（`CTRL.START` 位驻留 + 自清） | `START` 位驻留会延迟补发；读回位 1 | `CTRL.START` 写触发事件位（读回 0；`SPI` `busy` 时再写忽略） | 预授权缺陷修复 |
| D-16 | `axi_spi.h:306-307,412`（`CLR_RX` 行为） | `CLR_RX` 位驻留清除；不清 busy 门控 | `CLR_RX` 写触发事件位（读回 0；**保持旧代码 = 不受 `transfer_active` 门控**，照常清 `rx_valid`/`rx_overrun`） | 预授权缺陷修复 |
| D-17 | `axi_spi.h:45-48`（`DATA_WIDTH` 模板参数无断言） | `DATA_WIDTH` 任意值静默接受 | `DATA_WIDTH ∈ {8, 32}` 静态断言（`ch_dev_spi_width_violation`） | 预授权缺陷修复 |
| D-18 | `axi_spi.h:389-390`（`rx_read` 用活 `arvalid` 读清 `rx_valid`） | 读 `RX_DATA` 由 `arvalid` 当拍（非握手）清 `rx_valid` | `RX_DATA` 读**不**清 `rx_valid`；只由 `CLR_RX` 事件清 | canonical强制（读清时点）+ 预授权缺陷修复 |
| D-19 | `axi_pwm.h:32,62-65`（`NUM_CHANNELS` 模板参数未 honor） | `NUM_CHANNELS` 任意值静默接受 | `NUM_CHANNELS == 4` 静态断言（`ch_dev_pwm_channel_violation`） | 预授权缺陷修复 |
| D-20 | `axi_pwm.h:181-184`（`interrupt_reg` 写覆盖 vs 溢出同拍） | 写优先于溢出 | 保持（写优先于溢出） | 等价 |
| D-21 | `axi_gpio.h:160` / 各头（读回宽度） | 32 位全宽读回（`DATA_OUT`/`PERIOD`/`TX_DATA` 等不按功能位宽掩码） | 保持 32 位全宽读回（只在引脚/比较器截断） | 等价 |
| D-22 | 各头（`wstrb` 字节道合并） | 按 `wstrb` 逐字节合并（`byte_lane_apply`） | 保持（同字节道语义，`wstrb==0` 不改值不触发副作用） | 等价 |
| D-23 | 各头（复位值） | 逐寄存器复位值见语义表 S-1..S-6 | 保持 | 等价 |
| D-24 | 各头（IRQ 极性） | `gpio`/`uart`/`timer`/`pwm`/`spi` 高有效；`i2c` 恒 0 | 保持 | 等价 |

> 新增校验（非旧行为 delta · 属 ADR-106 D1 守卫）：寄存器表 `offset + 4 <= WindowSize`
> ⇒ `ch_dev_reg_window_violation`（旧头无窗口概念）。

## 同拍竞争 / 事件位 / 反压（D6 落点）

- **硬事件位 set-over-clear**（硬件置位优先于同拍写清/读清）：`ChUart.rx_valid` 读清×新帧、
  `ChTimer.STATUS.TIMEOUT` W1C×超时置位、`ChSpi.rx_overrun` CLR_RX×overrun 置位。
- **RW 覆盖存储逐项**：`ChPwm.INTERRUPT` = 写优先于溢出（等价）。
- **事件位读回 0**：`ChSpi.CTRL.START` / `CLR_RX` 写触发事件位；`ChI2c.CTRL` START/STOP 恒 0。
- **写副作用恰好一次**：全部接 `wr_commit` 一次性脉冲；`wstrb==0` 不触发。
- **跨拍反压**：读快照（`rd_accept` 拍锁存）+ 写提交事件（`wr_commit` 拍）⇒ 不丢事件。

## 判据映射（V1–V10 → 测试/护栏落点）

| V | 落点 |
|---|---|
| V1 组件/端口/编译守卫 | `tests/test_ch_dev_periph_compile_guards.cpp`（compile-fail TU + 正例）+ 静态扫描 |
| V2 依赖/冻结/命名 | `scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）· 命名约定 |
| V3 寄存器语义 + 行为（双后端） | `tests/test_ch_dev_periph.cpp` + `tests/test_ch_dev_periph_*.cpp`（手推期望） |
| V4 语义/delta 表冻结 | 本文件（`## 语义表（事前冻结）` / `## delta 表（事前冻结）`） |
| V5 同拍竞争 | `tests/test_ch_dev_periph_contention.cpp` |
| V6 RegBlock 收敛 | `tests/test_ch_dev.cpp`（既有 golden）零回归 |
| V7 登记面 | 见下节 |
| V9 装配级链路 | 两腿两载体（ADR-106 dated addendum 2027-01-01 · V9 两腿载体分离）：`IDW≠1` 腿 `tests/test_ch_dev_periph_assembly.cpp`（canonical-only · 禁 proto）；AXI 腿 `examples/ch-dev/tests/test_periph_assembly_axi.cpp`（target `test_periph_assembly_axi` · `Axi4LiteAdapter` ingress + emit/lint） |
| V10 ch-verif 场景 | `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（6 个） |

## 登记面清单（V7）

`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md`（只改数字 + 一行指针；
当前 ~71KB / FAIL 73,728 B）· `docs/architecture/generic-interconnect-architecture.md` ·
`input-port-required-registry.md`（6 组件行 + `verify_rst_n_wiring.sh` 注释禁类名）·
`example-only-headers.tsv` + `EXPECTED 71 → 77`（只登 6 叶头；骨架头不登）·
字段契约 `core:ch_dev` 6 新行 · `verify_port_naming.sh` · `address-map-sites.tsv`（实跑决定）·
`ch-verif-coverage.tsv`（`kind=baseline` + excluded 行，与 `__io` 头同批）·
`verify_interconnect_fabric_boundary.sh` · 计数锚点（取合入后实测值）· `verify_public_api_visibility.sh` ·
`verify_header_self_contained.sh` + 2-TU ODR 目标 · OpenSpec delta（`ch-memmapped-device` ADDED）。

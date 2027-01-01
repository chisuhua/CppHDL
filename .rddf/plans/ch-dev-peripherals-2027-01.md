# ch-dev-peripherals-2027-01 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 6 个 AXI4-Lite 外设迁入 `include/ch-dev/peripherals/`，共享 canonical 从端骨架（非 Component）并让 `ChMemMappedRegBlock` 内部委托同一骨架。

**Architecture:** `ChDevSlaveCore<AW,IDW,DW,SW,WindowBase,WindowSize>` 持协议 FSM/锁存/错误排空/保持/id/掩码；6 个 IP 持业务 `ch_reg` 与各寄存器唯一 `next`，经值通道（`rd_hit`/`wr_hit`/`rd_data_in` → `rd_accept`/`wr_commit`/`wr_offset_latched`/`wr_data_raw`/`wr_wstrb`/`wr_byte_mask`）接入；`up↔SSig` cross-view helper 同头。

**Tech Stack:** C++23, CppHDL (`ch.hpp`), Catch2 v3, canonical MemMapped (`interconnect/canonical/mem_mapped.h`), dual backend (`DUAL_BACKEND_TEST_PAIR`).

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-dev/ch_dev_slave_core.h` | `ChDevSlaveCore`（协议 FSM + 锁存 + 值通道）+ `up↔SSig` cross-view helper + `merge_bytes` 字节道助手 |
| `include/ch-dev/ch_mem_mapped_reg_block.h` | 内部委托 `ChDevSlaveCore`（公开契约不变） |
| `include/ch-dev/peripherals/ch_gpio.h` | `ChGpio`（4 寄存器 · `NUM_GPIOS` 生效） |
| `include/ch-dev/peripherals/ch_uart.h` | `ChUart`（4 寄存器 · 8N1 TX/RX） |
| `include/ch-dev/peripherals/ch_timer.h` | `ChTimer`（4 寄存器 · `enable` 门控 + TIMEOUT W1C） |
| `include/ch-dev/peripherals/ch_pwm.h` | `ChPwm`（7 寄存器 · 4 通道 · `NUM_CHANNELS==4`） |
| `include/ch-dev/peripherals/ch_i2c.h` | `ChI2c`（5 寄存器 · 路线 A · 已删 `_in` 引脚） |
| `include/ch-dev/peripherals/ch_spi.h` | `ChSpi`（5 寄存器 · Mode 0 · START/CLR_RX 事件位） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_dev_periph_core.cpp` | 骨架值通道 / 读快照 / 写提交 / 错误格式 / 保持 / 排空（双后端） |
| `tests/test_ch_dev_periph_gpio.cpp` | GPIO 寄存器语义 + 引脚/irq（双后端） |
| `tests/test_ch_dev_periph_uart.cpp` | UART 8N1 波形 + 读清/写触发（双后端） |
| `tests/test_ch_dev_periph_timer.cpp` | Timer enable/重载/超时/W1C（双后端） |
| `tests/test_ch_dev_periph_pwm.cpp` | PWM 周期/占空比/IRQ（双后端） |
| `tests/test_ch_dev_periph_i2c.cpp` | I2C 路线 A（CTRL `0x07→0x01`）+ 事件抑制（双后端） |
| `tests/test_ch_dev_periph_spi.cpp` | SPI cs/sclk/mosi + START/CLR_RX 事件位（双后端） |
| `tests/test_ch_dev_periph_contention.cpp` | 同拍竞争（set-over-clear / 写优先）+ 通用机制最小夹具（W1C） |
| `tests/test_ch_dev_periph_assembly.cpp` | V9 装配级链路 · IDW≠1 腿（canonical-only · 禁 proto） |
| `examples/ch-dev/tests/test_periph_assembly_axi.cpp` | V9 装配级链路 · AXI 腿（`Axi4LiteAdapter` ingress + emit/lint） |
| `tests/test_ch_dev_periph_guards.cpp` | V1 端口封闭清单 / 无 RegBlock / 无 SoC 字面量 静态判据 |
| `tests/compile_fail/ch_dev_periph_*.cpp` | 编译期守卫负例 TU（每类 ≥1）+ `ch_dev_periph_positive.cpp` |
| `examples/ch-dev/tests/test_ch_verif_{gpio,uart,timer,pwm,i2c,spi}_scenario.cpp` | V10 ch-verif 场景（6 个） |

---

### Task 1: 共享骨架 `ChDevSlaveCore` + cross-view helper

**Files:**
- Create: `include/ch-dev/ch_dev_slave_core.h`
- Test: `tests/test_ch_dev_periph_core.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_core.cpp`：构造一个最小 IP（用 `ChDevSlaveCore` + 两个 RW 寄存器），断言：
① 合法读答应 `Okay` 且读数据在 `rd_accept` 拍锁存（改寄存器后反压期 `rd_beat_data` 不变）；
② 窗口外/未对齐/未命中偏移/坏 opcode/坏 size/坏 len/坏 burst ⇒ `SlaveErr(2)`（读 `len+1` 拍、末拍 `last=1`、`data=0`、`corrupt=0`、`id` 回显）；
③ 非法写先排空 `wr_beat` 至 `last` 再回保持型 `wr_resp` `SlaveErr`；
④ 合法写 `wr_commit` 恰好 1 拍（`wr_resp_ready=0` ≥2 拍时计数 ==1）；
⑤ `wr_offset_latched` 在 `wr_addr` 握手后不随活地址变化（改活 `wr_addr_addr` 为 B ⇒ 写只落 A）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_core 2>&1 | tail -5`
Expected: FAIL（`ch_dev_slave_core.h` 不存在 / 未定义符号）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/ch_dev_slave_core.h`：
- `template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, uint64_t WindowBase, uint64_t WindowSize> class ChDevSlaveCore`（非 Component、无 `ch_in`/`ch_out`；`static_assert` 宽度/窗口/`offset+4<=WindowSize` 守卫）
- `struct In { ... }` / `struct Out { ... }`（字段见 `design.md` §3.2）
- `Out step(const In &in)`：7 态 FSM（`kIdle/kRd/kRdErr/kWrBeat/kWrResp/kWrErrDrain/kWrErrResp`）+ 读快照锁存 + `wr_addr_r` 锁存 + `wr_commit` 脉冲 + `rd_accept` 脉冲 + `wr_byte_mask` 展开
- 自由函数 `drive_up_from_ssig` / `read_ssig_from_up`（`up ↔ SSig` cross-view）
- 字节道助手 `merge_bytes(old, wdata, wstrb)`（`new = (old & ~mask) | (wdata & mask)`）

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_core && ctest --test-dir build -R '^test_ch_dev_periph_core$' --output-on-failure`
Expected: PASS（双后端）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

### Task 2: `ChMemMappedRegBlock` 内部委托收敛（golden 零回归）

**Files:**
- Modify: `include/ch-dev/ch_mem_mapped_reg_block.h`
- Test: `tests/test_ch_dev.cpp`（既有 golden，不改断言）

- [ ] **Step 1: Write the failing test**

既有 `tests/test_ch_dev.cpp` 的观测断言不改；新增一条静态判据（放 `tests/test_ch_dev_periph_guards.cpp`）：`ch_mem_mapped_reg_block.h` must 引用 `ch_dev_slave_core.h`（委托已发生）。

- [ ] **Step 2: Run test to verify it fails**

Run: `ctest --test-dir build -R '^test_ch_dev$' --output-on-failure`
Expected: 现有测试绿（baseline）；新增静态判据 FAIL（尚未 include 骨架头）

- [ ] **Step 3: Write minimal implementation**

改 `ch_mem_mapped_reg_block.h`：协议 FSM / 锁存 / 错误排空 / 保持 / 合法性检查 / `wstrb` 映射 全部改用 `ChDevSlaveCore::step()`；保留 `rd_se_*` / `wr_se_*` 观测（改由 `rd_accept` / `wr_commit` 驱动）；寄存器语义（RO/RW/W1C · 按 `wstrb` 字节道 · 读副作用 `rd_accept` 拍 · 写副作用 `wr_commit` 拍且 `wstrb != 0`）不变；公开模板签名/端口不变。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ctest --test-dir build -R '^test_ch_dev$' --output-on-failure`
Expected: PASS（既有 golden 零回归）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 3: `ChGpio`

**Files:**
- Create: `include/ch-dev/peripherals/ch_gpio.h`
- Test: `tests/test_ch_dev_periph_gpio.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_gpio.cpp`（双后端 · 手推期望）：`DATA_OUT`/`DIRECTION`/`INTERRUPT` 读写往返（非零手推值）、`DATA_IN` 组合读 `gpio_in`、`irq = (INTERRUPT != 0)`、RO 写 `DATA_IN` ⇒ `Okay` 不改值、未映射偏移 ⇒ `SlaveErr(2)`、`gpio_out`/`gpio_dir` 截断到 `NUM_GPIOS`。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_gpio 2>&1 | tail -5`
Expected: FAIL（`ch_gpio.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_gpio.h`：`ChGpio<AW,IDW,DW,SW,WindowBase,WindowSize,NUM_GPIOS=8>`（Component）；`__io` 成员 = `up` + `rst_n` + `gpio_out`/`gpio_in`/`gpio_dir`/`irq`；4 寄存器语义按 `design.md` S-1。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_gpio && ctest --test-dir build -R '^test_ch_dev_periph_gpio$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 4: `ChUart`

**Files:**
- Create: `include/ch-dev/peripherals/ch_uart.h`
- Test: `tests/test_ch_dev_periph_uart.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_uart.cpp`（双后端 · 手推期望）：写 `TX_DATA=0xA5` 触发 TX 8N1 波形逐拍（起始 0 + 8 位 LSB 先 + 停止 1，bit 周期 = `UART_BIT_PERIOD`）；`wstrb==0` 不触发 TX；部分 `wstrb`（仅 byte0）才触发；`RX_DATA` 读清在 `rd_accept` 拍（读后 `STATUS.RX_VALID` 0）；`STATUS` bit0/1/2；`irq = RX_VALID`；`CTRL` 保留 RW。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_uart 2>&1 | tail -5`
Expected: FAIL（`ch_uart.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_uart.h`：`ChUart<AW,IDW,DW,SW,WindowBase,WindowSize,UART_BIT_PERIOD=16>`；TX/RX 串行引擎沿用旧 8N1 算法（bit 周期 = max(2, `UART_BIT_PERIOD`)）；寄存器语义按 `design.md` S-2（TX 触发 = `wr_commit & offset==0 & wstrb[0] & !tx_busy`，数据 = 合并后 `TX_DATA[7:0]`）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_uart && ctest --test-dir build -R '^test_ch_dev_periph_uart$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 5: `ChTimer`

**Files:**
- Create: `include/ch-dev/peripherals/ch_timer.h`
- Test: `tests/test_ch_dev_periph_timer.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_timer.cpp`（双后端 · 手推期望）：`enable` 门控计数与超时（enable=0 不超时/不置位）；`LOAD` → `COUNT` 递减；`STATUS.TIMEOUT` W1C（写 1 清）；`irq = TIMEOUT`；写 `LOAD` 不立即装载 `COUNT`；RO 写 `COUNT` ⇒ `Okay` 不改值。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_timer 2>&1 | tail -5`
Expected: FAIL（`ch_timer.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_timer.h`：`ChTimer<AW,IDW,DW,SW,WindowBase,WindowSize,COUNTER_WIDTH=32>`；`static_assert(COUNTER_WIDTH == 32, "ch_dev_timer_width_violation...")`；寄存器语义按 `design.md` S-3。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_timer && ctest --test-dir build -R '^test_ch_dev_periph_timer$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 6: `ChPwm`

**Files:**
- Create: `include/ch-dev/peripherals/ch_pwm.h`
- Test: `tests/test_ch_dev_periph_pwm.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_pwm.cpp`（双后端 · 手推期望）：`PERIOD`/`DUTY_CYCLE0..3`/`ENABLE`/`INTERRUPT` 读写往返；`pwm_out_i` 周期/占空比逐拍手推；`INTERRUPT` 写覆盖 vs 溢出同拍（写优先）；`irq = INTERRUPT[0]`；复位值（255 / 128 / 0）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_pwm 2>&1 | tail -5`
Expected: FAIL（`ch_pwm.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_pwm.h`：`ChPwm<AW,IDW,DW,SW,WindowBase,WindowSize,COUNTER_WIDTH=16,NUM_CHANNELS=4>`；`static_assert(NUM_CHANNELS == 4, "ch_dev_pwm_channel_violation...")`；寄存器语义按 `design.md` S-4。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_pwm && ctest --test-dir build -R '^test_ch_dev_periph_pwm$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 7: `ChI2c`（路线 A）

**Files:**
- Create: `include/ch-dev/peripherals/ch_i2c.h`
- Test: `tests/test_ch_dev_periph_i2c.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_i2c.cpp`（双后端 · 手推期望）：`CTRL` 写 `0x07` 读回 `0x01`（`~6` 掩码）；`TX_DATA`/`PRESCALE` 读写（PRESCALE 复位 100）；`STATUS` 稳态 `0x08`；`RX_DATA` 恒 0；`i2c_sda==1`/`i2c_scl==1`/`irq==0`；端口面**无** `_in` 引脚。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_i2c 2>&1 | tail -5`
Expected: FAIL（`ch_i2c.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_i2c.h`：`ChI2c<AW,IDW,DW,SW,WindowBase,WindowSize,PRESCALE_WIDTH=16>`；`__io` 只含 `up`/`rst_n`/`i2c_sda`/`i2c_scl`/`irq`；寄存器语义按 `design.md` S-5（路线 A）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_i2c && ctest --test-dir build -R '^test_ch_dev_periph_i2c$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 8: `ChSpi`

**Files:**
- Create: `include/ch-dev/peripherals/ch_spi.h`
- Test: `tests/test_ch_dev_periph_spi.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_spi.cpp`（双后端 · 手推期望）：`TX_DATA` 写 → `CTRL=0x3`（ENABLE+START）→ `spi_cs==0` 逐拍（提交后立即改写 `wdata` 不影响已启动帧）；`CTRL.START`/`CLR_RX` 读回 0；`busy` 时再写 `START` 忽略；`CLR_RX` busy 时照常清 `rx_valid`/`rx_overrun`；`STATUS` 位定义；`irq = (capture_rx | rx_overrun) & INT_EN`；`BAUD` 默认 100。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_spi 2>&1 | tail -5`
Expected: FAIL（`ch_spi.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_spi.h`：`ChSpi<AW,IDW,DW,SW,WindowBase,WindowSize,DATA_WIDTH=8,BAUD_WIDTH=16>`；`static_assert(DATA_WIDTH == 8 || DATA_WIDTH == 32, "ch_dev_spi_width_violation...")`；移位源 = `TX_DATA` 寄存器；`START`/`CLR_RX` 写触发事件位；寄存器语义按 `design.md` S-6。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_spi && ctest --test-dir build -R '^test_ch_dev_periph_spi$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 9: 编译期守卫负例 TU + 正例对照 + 端口封闭清单判据

**Files:**
- Create: `tests/compile_fail/ch_dev_periph_*.cpp`（`DW!=32` / `SW!=4` / 窗口非法 / 寄存器表超窗 / `NUM_CHANNELS!=4` / `DATA_WIDTH` 非法 / `COUNTER_WIDTH!=32` / `AW<8` / `IDW<1`）
- Create: `tests/compile_fail/ch_dev_periph_positive.cpp`
- Create: `tests/test_ch_dev_periph_guards.cpp`
- Modify: `tests/CMakeLists.txt` + `cmake/expect_compile_failure.cmake`

- [ ] **Step 1: Write the failing test**

新增 compile-fail TU（每类一个 · 诊断 token 固定）+ 正例对照 TU；`tests/test_ch_dev_periph_guards.cpp` 静态判据：6 组件 `__io` 成员集合 == 封闭清单 · 无 `ChMemMappedRegBlock` 类型名/子实例 · 无 `ChRegSpec`/`RegEntry` · `ch-dev` 内无 SoC 基地址字面量 · 骨架头非 Component 且无 `ch_in`/`ch_out`。

- [ ] **Step 2: Run test to verify it fails**

Run: `ctest --test-dir build -R '^test_ch_dev_periph_guards$' --output-on-failure`
Expected: FAIL（尚未注册 target）

- [ ] **Step 3: Write minimal implementation**

`tests/CMakeLists.txt` 注册 `ch_dev_periph_*` compile-fail targets（用 `expect_compile_failure.cmake` 的 `STRICT_STATIC_ASSERT` 诊断校验）+ `test_ch_dev_periph_guards`（`add_dual_backend_test` 不适用 → 单测 target 名含 `ch_dev`）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ctest --test-dir build -R '^test_ch_dev_periph_(guards|.*compile.*)$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 10: 同拍竞争 + 通用机制最小夹具（V5）

**Files:**
- Create: `tests/test_ch_dev_periph_contention.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_contention.cpp`（双后端）：UART `rx_valid` 读清 × 新帧同拍（set-over-clear）；Timer `TIMEOUT` W1C × 超时置位同拍；SPI `rx_overrun` CLR_RX × 置位同拍；通用机制最小夹具（W1C 用 `ChMemMappedRegBlock` 的 W1C 条目验证）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_contention 2>&1 | tail -5`
Expected: FAIL（测试文件未建）

- [ ] **Step 3: Write minimal implementation**

补同拍竞争用例（手推期望：置位优先 / 写优先）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_contention && ctest --test-dir build -R '^test_ch_dev_periph_contention$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 11: V9 装配级链路（两条腿 · 两载体）

> 载体分离 = ADR-106 dated addendum（2027-01-01 · V9 两腿载体分离）：AXI 腿必然 include
> `interconnect/proto/**` ⇒ 落 examples 侧（不入 ADR-099 D7 ⑥ 护栏扫描面）；IDW≠1 腿
> canonical-only ⇒ 留 `tests/`。

**Files:**
- Create: `tests/test_ch_dev_periph_assembly.cpp`（IDW≠1 腿 · canonical-only）
- Create: `examples/ch-dev/tests/test_periph_assembly_axi.cpp`（AXI 腿）
- Modify: `examples/ch-dev/CMakeLists.txt`（新增 target `test_periph_assembly_axi` 四件套）

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_periph_assembly.cpp`（双后端 · **`IDW≠1` 腿**）：`IDW=4` 的 `MemMappedCore` 上同 `IDW` canonical 信号驱动/监测，`rd_beat_id`/`wr_resp_id` 逐笔回显；禁 include `interconnect/proto/**`（含间接闭包）。
`examples/ch-dev/tests/test_periph_assembly_axi.cpp`（双后端 · **AXI 腿**，`Axi4LiteAdapter` ingress，`IDW=1`）：≥2 代表 IP 合法读写 `Okay`、RO 写 `BRESP=0`、窗口内未命中 `SLVERR(2)`、fabric 窗口外/`kErr` `DECERR(3)` 且设备请求计数 0、L2 窄 `awsize` 拦截 `SLVERR`；共享 `rst_n` 无死锁；`toVerilog` + `verilator --lint-only` 无 `WIDTHEXPAND`/`WIDTHTRUNC` 且顶层端口 ≤64 位。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_assembly test_periph_assembly_axi 2>&1 | tail -5`
Expected: FAIL

- [ ] **Step 3: Write minimal implementation**

按 `examples/ch-riscv-soc-common` 既有装配先例接线（helper 走 `ch_dev_slave_core.h` 的 `up↔SSig`）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_periph_assembly test_periph_assembly_axi && ctest --test-dir build -R '^(test_ch_dev_periph_assembly|test_periph_assembly_axi)$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

### Task 12: V10 ch-verif 场景（6 IP）+ coverage tsv + CMake + CI EXPECT

**Files:**
- Create: `examples/ch-dev/tests/test_ch_verif_{gpio,uart,timer,pwm,i2c,spi}_scenario.cpp`
- Modify: `examples/ch-dev/CMakeLists.txt` · `.rddf/checks/ch-verif-coverage.tsv` · `.github/workflows/ci.yml`（`EXPECT`）· `scripts/verify_example_assertion_quality.sh`（`CH4_ANCHOR`）
- Modify: `scripts/verify_ch_verif_coverage.sh` 关联的 tsv 行（`kind=baseline` + excluded）

- [ ] **Step 1: Write the failing test**

每 IP 一个 `test_ch_verif_<ip>_scenario.cpp`（`MemMappedDriver` 绑 `up`、`total_single_outstanding(true)`、面外 `ch_in` 全显式驱动、`@observe` 只列 DUT `ch_out`、`@expect-source: hand-derived`；手推非零写值）：读写往返 + 写副作用/事件锚点 + 真实未映射偏移错误路径（`kRespSlaveErr(2)` 精确 + 错后合法读 `kRespOkay`）。按 ADR-106 V10 表：Gpio `0x5A`/`0x0F`/`INTERRUPT`→`irq`；Uart `0xA5` + `uart_rx=1`；Timer enable→W1C；Pwm `INTERRUPT` 1/0；I2c `CTRL 0x07 → 0x01` + 事件抑制；Spi `CTRL=0x3` + `spi_miso=0`。

- [ ] **Step 2: Run test to verify it fails**

Run: `ctest --test-dir build -R '^test_ch_verif_(gpio|uart|timer|pwm|i2c|spi)_scenario$' --output-on-failure`
Expected: FAIL（target 未注册）

- [ ] **Step 3: Write minimal implementation**

CMake 四件套（`add_executable` 单行 · 同名 `add_test` · `LABELS "base;verilator_e2e"` · `RESOURCE_LOCK "verilator_backend"` · PATH · `TIMEOUT 600` · 禁 `add_dual_backend_test` · target 名以 `test_ch_verif_` 开头不含 `ch_dev`）；`ch-verif-coverage.tsv` `kind=baseline` 行（6 器件 up）+ `kind=excluded` 行（`rst_n`/`irq`/功能引脚展开为字面名）；CI `EXPECT[test_ch_verif_<ip>_scenario]=该文件 DUAL_BACKEND_TEST_PAIR 调用数`；`CH4_ANCHOR` 增行；计数锚点同步（取实测值）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_verif_gpio_scenario test_ch_verif_uart_scenario test_ch_verif_timer_scenario test_ch_verif_pwm_scenario test_ch_verif_i2c_scenario test_ch_verif_spi_scenario && ctest --test-dir build -R '^test_ch_verif_.*_scenario$' --output-on-failure`
Expected: PASS；`bash scripts/verify_ch_verif_coverage.sh` PASS

- [ ] **Step 5: Defer commit**

### Task 13: 登记面 / 文档 / 锚点 / CHANGELOG（V7）

**Files:**
- Modify: `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · `AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` · `docs/CHANGELOG.md`
- Modify: `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/example-only-headers.tsv`（`EXPECTED 71 → 77`）· `.rddf/checks/interconnect-adapter-field-contracts.md`（`core:ch_dev` 6 新行）· `.rddf/checks/address-map-sites.tsv`（实跑决定）· `.rddf/checks/guard-reachability.md`（若新增护栏）
- Modify: `scripts/verify_input_port_required_registry.sh`（6 组件行）· `scripts/verify_rst_n_wiring.sh`（组件清单）· `scripts/lib/interconnect_field_contracts.py`（扫描 glob）· `scripts/verify_example_assertion_quality.sh`（`CH4_ANCHOR` 已在上任务）· `scripts/verify_test_counts.sh` 锚点所在 `AGENTS.md`

- [ ] **Step 1: Write the failing test**

跑登记面护栏（`verify_input_port_required_registry.sh` / `verify_rst_n_wiring.sh` / `verify_example_only_headers.sh` / `verify_interconnect_field_contracts.sh` / `verify_port_naming.sh` / `verify_agent_size` 等）以暴露缺项。

- [ ] **Step 2: Run test to verify it fails**

Run: `bash scripts/verify_input_port_required_registry.sh; bash scripts/verify_example_only_headers.sh`
Expected: FAIL（6 组件未登记 / `EXPECTED` 未升）

- [ ] **Step 3: Write minimal implementation**

按 `design.md` §登记面清单 逐项补齐：根 `AGENTS.md` **只改数字 + 一行指针**；`include/ch-dev/AGENTS.md` 写细节；`example-only-headers.tsv` `EXPECTED 71 → 77`（只登 6 叶头，骨架头不登）；字段契约 6 新行（10 列全非空）；`input-port-required-registry.md` 6 组件行；`ch-verif-coverage.tsv` 已在任务 12；`docs/CHANGELOG.md` 一条；`## 用户可见变更` 已在 proposal；2-TU ODR 目标（新头）。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/verify_input_port_required_registry.sh && bash scripts/verify_example_only_headers.sh && bash scripts/verify_interconnect_field_contracts.sh && bash scripts/verify_test_counts.sh && bash scripts/verify_agents_size.sh && bash scripts/verify_docs_links.sh`
Expected: PASS（各 `--self-test` 亦绿）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

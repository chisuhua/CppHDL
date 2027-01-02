# include/ch-dev — 片上从端设备库（ADR-099 D4 · ADR-106）

独立、协议无关、SoC 无关的 canonical 片上设备库（namespace `ch::ch_dev`）：
`ChMemMappedRamSlave`（4 字节银行 RAM 从端）与 `ChMemMappedRegBlock`（`RegSpec` 驱动寄存器块）
+ **6 个外设 IP**（ADR-106 · 2027-01-01）：`ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`
（`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`）
+ **双面 DMA IP**（ADR-107 · 2027-01-02）：`ChDma`（`include/ch-dev/peripherals/ch_dma.h` · `up` 从端 + `down` 主端单拍数据面）
+ 共享 canonical 从端骨架 `ch_dev_slave_core.h`（非 Component · 含 `up↔SSig` 与 `down↔MSig` cross-view helper）。

- 设计权威：`docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md` D4 / D7 ③⑥⑨⑩⑪⑰ ·
  `docs/adr/ADR-106-ch-dev-peripheral-ip.md`（6 外设 IP · D1–D7 · V1–V10 · dated addendum 2027-01-01）
- 实施形态：`openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/design.md`（§3 存储 / §4 FSM / §5 寄存器模型）·
  `openspec/changes/ch-dev-peripherals-2027-01/design.md`（外设 `## 语义表` S-1..S-6 / `## delta 表` D-01..D-24 · 事前冻结）
- 常驻护栏：`scripts/verify_ch_dev_no_forbidden_dep.sh`（零禁止依赖 · 正反向 + `.d` 闭包 + `--self-test`）
- 判据用例：`tests/test_ch_dev.cpp`（双后端 · 手推期望）+ `tests/compile_fail/ch_dev_*`（4 负例 + 正例对照）
  + `tests/test_ch_dev_periph_*.cpp`（V1/V3/V5）+ `tests/test_ch_dev_periph_assembly.cpp`（V9 IDW≠1 腿 · canonical-only）
  + `examples/ch-dev/tests/test_periph_assembly_axi.cpp`（V9 AXI 腿）+ `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（V10 6 场景）

## 边界

- **只允许依赖**：`include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
- **禁止 include**：`cpu/**` · `ch-cpu/**` · `ch-cache/**` · `axi4/**` ·
  `interconnect/proto/**` · `include/interconnect.h` 聚合头。
- **反向同守**：`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include `ch-dev/**`。
- **不含 SoC 专属语义**：tohost 命中判定 / 装载窗口 / `prog_*` 根端口属装配层
  （`examples/ch-riscv-soc-common/`）。

## 文件

| 文件 | 职责 |
|---|---|
| `ch_dev_common.h` | 内部公共头（库内互 include · 不计 example-only 豁免）：几何/窗口助手 + `RegAccess` / `RegEntry` / `ChRegSpec` / `ChDevBasicRegSpec` |
| `ch_dev_slave_core.h` | 共享 canonical 从端骨架（协议 FSM / 反压 / 单 outstanding / 错误分层 / 字节道）+ `up↔SSig` + `down↔MSig` cross-view helper（纯非 Component · 零协议依赖） |
| `ch_mem_mapped_ram_slave.h` | `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` |
| `ch_mem_mapped_reg_block.h` | `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>`（内部委托共享骨架 · 公开契约不变） |
| `peripherals/ch_gpio.h` | `ChGpio<AW,IDW,DW,SW,WindowBase,WindowSize,NUM_GPIOS=8>` |
| `peripherals/ch_uart.h` | `ChUart<AW,IDW,DW,SW,WindowBase,WindowSize,UART_BIT_PERIOD=16>` |
| `peripherals/ch_timer.h` | `ChTimer<AW,IDW,DW,SW,WindowBase,WindowSize,COUNTER_WIDTH=32>` |
| `peripherals/ch_pwm.h` | `ChPwm<AW,IDW,DW,SW,WindowBase,WindowSize,COUNTER_WIDTH=16,NUM_CHANNELS=4>` |
| `peripherals/ch_i2c.h` | `ChI2c<AW,IDW,DW,SW,WindowBase,WindowSize,PRESCALE_WIDTH=16>` |
| `peripherals/ch_spi.h` | `ChSpi<AW,IDW,DW,SW,WindowBase,WindowSize,DATA_WIDTH=8,BAUD_WIDTH=16>` |
| `peripherals/ch_dma.h` | `ChDma<AW,IDW,DW,SW,MAX_BURST_LEN,WindowBase,WindowSize>`（双面：`up` 从端 + `down` 主端 · 寄存器归本体） |

## 端口方向表

### RAM 从端

| 端口 | 方向 | 说明 |
|---|---|---|
| `rst_n` | `ch_in<ch_bool>`（根级） | 同步复位（低有效） |
| `up` = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | 收请求 / 发响应（`rd_req_*` in · `rd_beat_*` out · `wr_addr_*` in · `wr_beat_*` in · `wr_resp_*` out） |
| `direct_we` / `direct_addr` / `direct_data` | 根级 in | 直接写口（绝对字节地址 · 4B 对齐 · 单拍脉冲 · 不受 `rst_n` 影响） |
| `wr_obs_valid` / `wr_obs_addr` / `wr_obs_data` | 根级 out | 总线写提交观测（单拍脉冲 · 绝对字节地址） |

### 寄存器块

| 端口 | 方向 | 说明 |
|---|---|---|
| `rst_n` | `ch_in<ch_bool>`（根级） | 同步复位（低有效） |
| `up` | 从端侧 | 同上（canonical 从端侧接口） |
| `rd_se_valid` / `rd_se_addr` / `rd_se_count` | 根级 out | 读副作用脉冲 + 地址 + 累计计数 |
| `wr_se_valid` / `wr_se_addr` / `wr_se_count` | 根级 out | 写副作用脉冲 + 地址 + 累计计数 |

## 双面 DMA IP（ADR-107 · `ChDma` · 一个组件 = MMIO 窗口 + 主端数据面）

端口封闭清单（`__io` == {`up`,`down`,`rst_n`,`irq`} · 全具名）：
`up` = `MemMappedMasterPorts<AW,IDW,DW,SW>`（MMIO 从端 · 共享骨架）· `down` = `MemMappedSlavePorts<AW,IDW,DW,SW>`
（主端数据面 · 单 outstanding）· 根级 `ch_in<ch_bool> rst_n` · 根级 `ch_out<ch_bool> irq`。
**无** `ChMemMappedRegBlock` 子实例 / 无 `reg_*`·`status_*` 裸线 / 无 AXI4 端口面；`up` 与 `down` 独立
（搬运期 MMIO 照常完成）。`WindowBase`/`WindowSize` 只约束 `up`；`down` 为普通系统绝对地址。

模板守卫（`static_assert` · token 沿用）：`AW==32` · `DW==32 && SW==4` · `IDW>=1` ·
`MAX_BURST_LEN∈[1,16]` ⇒ `ch_dev_width_violation`；窗口合法 ⇒ `ch_dev_window_violation`；
`0x10+4 <= WindowSize` ⇒ `ch_dev_regspec_violation`。

寄存器表（`offset = addr - WindowBase`）：

| 偏移 | 名 | 属性 | 语义 |
|---|---|---|---|
| 0x00 | `CTRL` | 写触发事件位（读恒 0） | `wr_commit & wstrb[0]`：IDLE ⇒ bit0 start（`LENGTH!=0` 才生效；锁存配置 + 清 done/error）· busy ⇒ bit1 stop（置 `stop_pending`）· **按态互斥** |
| 0x04 | `STATUS` | RO（`{27'b0, irq, error, done, busy}`） | `rd_accept` 拍快照；RO 写 ⇒ `Okay` 不改值；`irq = done \| error`；`busy = dstate != IDLE`（含排干期） |
| 0x08 | `SRC_ADDR` | RW（按 `wstrb`） | start 锁存 → `src_al = SRC & ~3` |
| 0x0C | `DST_ADDR` | RW（按 `wstrb`） | start 锁存 → `dst_al = DST & ~3` |
| 0x10 | `LENGTH` | RW（按 `wstrb`） | 字数 `w_total = {L[31:2]} + (\|L[1:0])`（`LENGTH==0` 忽略 start） |
| 0x14+ | — | 未映射 ⇒ `SlaveErr` | 禁低位截断别名 |

数据面（每字一笔 canonical 单拍请求）：`opcode ∈ {Get, PutFull}` · `size==2` · `len==0` · `burst==INCR` ·
写 `wstrb==0xF` · `last==1` · `id==0`；`MAX_BURST_LEN` = 内部 store-and-forward 分组深度
（组内先读齐再写 · 组间串行）；7 态 `dstate_`（`kIdle/kRdReq/kRdData/kRdDrain/kWrAddr/kWrData/kWrResp`）
+ `stop_pending_` 锁存标志 + `ch_mem` 组缓冲；`valid` 不组合依赖 `ready`；`down↔MSig` helper
（`read_msig_from_down` / `drive_down_from_msig`）用于挂 `MemMappedCore` M 侧。

行为 delta 白名单（事前冻结 · 四类互斥 · 详见 `openspec/changes/ch-dev-dma-2027-01/design.md` `## delta 表`）：
缺陷修复三项（`CTRL` 触发要求 `wstrb[0]==1` · `stop` 排干不丢已接受响应 · `LENGTH` 顶端值无回绕计数）
+ 总线粒度 delta（单拍请求 · `MAX_BURST_LEN` 内部分组 · `id` 恒 0 · 写错可部分写入 · `corrupt==1` 判错 ·
协议守卫 · 读错停发剩余读 + 排干）+ `canonical强制`（`up` 错误格式/快照/反压）。

## 4 字节银行 / 字节序

- 存储 = 4 × `ch_mem<ch_uint<8>, Words>`（bank0..bank3）；**bank i = 每字第 i 字节**。
- **字节序 = 小端**：`addr[1:0]` 为字节偏移；`wstrb` bit i ↔ byte i。
- 字行 = `addr[AW-1:2]`；相对字索引 = `addr[log2(WindowSize)-1:2]`。
- 读 = 4 银行**并行 `sread`**（读 1 拍 · 读恒为全字 · 首期窄读 ⇒ `SlaveErr`）；写 = 按 `wstrb[i]` 选银行
  （`enable=0` 的银行不写）⇒ **无 RMW** · 邻字节天然保持。

## 请求支持集

`opcode ∈ {Get, PutFull, PutPartial}` · `size == log2(DW/8) == 2` · `len == 0` · `burst == INCR` ·
`last == 1` · 窗口内且 4B 对齐（寄存器块另需命中某 `RegEntry::offset`）。**其余** ⇒ 显式失败：
读 = `len+1` 拍 `SlaveErr`（末拍 `last=1` · id 回显 · data=0）；写 = 排空 `wr_beat` 至 `last` 后
保持型 `wr_resp` `SlaveErr`（id 回显）。**禁止低位截断别名**（窗口外地址 MUST 显式失败）。

- 共享骨架 `ChDevSlaveCore` **读优先、无轮转仲裁**（`wr_addr_ready = idle & !rd_valid`）：
  上游若持续拉高 `rd_req_valid`，写请求可能被饿死（单 outstanding 主端一般不触发）。
- 活性依赖上游：合法/非法写都需等 `wr_beat` 的 `last=1` 才推进；上游发完 `wr_addr` 握手后
  不发完 beat ⇒ 外设停滞（`wr_addr_ready=0`），仅 `rst_n` 可恢复（无超时路径）。

## `wr_obs` 语义

- `wr_obs_valid` = **总线写提交拍**寄存的单拍脉冲；`wr_obs_addr` = 绝对字节地址；
  `wr_obs_data` = 该次写数据整字。
- **仅「已接受且已提交」的合法总线写**产生；非法写 / 错误应答的写 **不产生**；
  `wstrb == 0` 的合法写 **产生**（算已接受写）；**direct 写不产生**（⇒ 装载不误触发 tohost）。

## 复位边界

- `rst_n == 0` ⇒ 清空**控制状态**（FSM 回 `kIdle` · 全部锁存 / 待应答寄存器清零 ·
  `rd_beat_valid` / `wr_resp_valid` / `wr_obs_valid` = 0；寄存器块另恢复 `RegEntry::reset` 与
  清副作用计数）。
- **4 个字节银行内容保持**（`ch_mem` 无复位）；**direct 写在复位期间仍生效**。

## direct 写并发禁止

- `direct_*` 写口 × 总线写：**同一拍写同一地址 = 行为未定义，调用方 MUST NOT 依赖**
  （4 银行写口 mux 取 direct 优先，仅为确定输出；不承诺任何并发结果）。
- **SoC 装配层 MUST 保证二者不重叠**（装载仅在 `rst_n == 0`；`rst_n == 1` 时 `prog_we` 无效果）。

## 寄存器访问属性 / 副作用时点

- `RO`：写不改值 · 响应仍 `Okay`。`RW`：按 `wstrb` 字节道合并后按 `width` 掩码。
  `W1C`：写 1 清位 · 写 0 保持。保留位：写忽略 · 读 0。
- 读副作用（`RegEntry::read_side_effect`）：触发时点 = 该次读的 **`rd_req` 握手成功拍**；
  重复读每次各触发一次；`rst_n == 0` 期间不接受读 ⇒ 不触发。
- 写副作用（`RegEntry::write_side_effect`）：触发时点 = 该次写的**提交拍**；`wstrb == 0` 的写不触发。

## 外设 IP（ADR-106 · 6 个 · 一个组件 = 一个 MMIO 窗口）

端口面（每 IP 封闭清单 · 端口全具名）：`up`（`canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`）+ 根级 `ch_in<ch_bool> rst_n` + 功能引脚：

| IP | 功能引脚（根级） |
|---|---|
| `ChGpio` | `gpio_out` out · `gpio_in` in · `gpio_dir` out · `irq` out（`irq = rst_n & INTERRUPT != 0`） |
| `ChUart` | `uart_tx` out · `uart_rx` in · `irq` out（`irq = rst_n & rx_valid`） |
| `ChTimer` | `irq` out（`irq = rst_n & STATUS[0]`） |
| `ChPwm` | `pwm_out_0..3` out · `irq` out（`irq = rst_n & INTERRUPT[0]` · 溢出受 `ENABLE != 0` 门控） |
| `ChI2c` | `i2c_sda` out · `i2c_scl` out · `irq` out（路线 A：恒 `1`/`1`/`0` · 无 `_in` 引脚）· ⚠ **已知缺口：串行引擎未工作（不构成完整 I2C 功能继任）** |
| `ChSpi` | `spi_mosi` out · `spi_miso` in · `spi_sclk` out · `spi_cs` out（idle=高）· `irq` out（`irq = rst_n & (rx_valid \| rx_overrun) & INT_EN` · 电平） |

寄存器表（逐行语义见 `openspec/changes/ch-dev-peripherals-2027-01/design.md` `## 语义表` S-1..S-6；`up` 地址 = **绝对字节地址**，设备内 `offset = addr - WindowBase`）：

| IP | 偏移 → 寄存器 |
|---|---|
| `ChGpio` | 0x00 `DATA_OUT` RW · 0x04 `DATA_IN` RO（组合 = `gpio_in`）· 0x08 `DIRECTION` RW · 0x0C `INTERRUPT` RW 覆盖写 |
| `ChUart` | 0x00 `TX_DATA`（写触发：`wr_commit & wstrb[0] & !tx_busy` 发一帧 8N1）· 0x04 `RX_DATA`（**读清** `rd_accept` 拍清 `rx_valid`）· 0x08 `STATUS` RO **寄存镜像（1 拍滞后）** · 0x0C `CTRL` RW 保留 |
| `ChTimer` | 0x00 `LOAD` RW（写不立即装载）· 0x04 `COUNT` RO · 0x08 `CTRL` bit0 `enable` 门控计数与超时 · 0x0C `STATUS` **W1C** bit0 `TIMEOUT`；⚠ `LOAD==0` 且 `enable==1` ⇒ `TIMEOUT` 持续置位、W1C 被同拍置位压过（先 `enable=0` 再清） |
| `ChPwm` | 0x00 `PERIOD` · 0x10..0x1C `DUTY_CYCLE0..3` · 0x20 `ENABLE` · 0x24 `INTERRUPT` RW 覆盖写（溢出置 bit0 · 写优先于溢出）；`PERIOD` 复位 255 · `DUTY` 复位 128 |
| `ChI2c` | 0x00 `CTRL`（写掩码 `wdata & ~6` ⇒ START/STOP 恒 0 · `0x07 → 读回 0x01`）· 0x04 `STATUS`（稳态读 `0x08`）· 0x08 `TX_DATA`（仅低 8 位存储）· 0x0C `RX_DATA`（恒 0）· 0x10 `PRESCALE`；**路线 A**：串行引擎恒 IDLE（⚠ 已知缺口：引擎未工作 · 不构成完整 I2C 功能继任） |
| `ChSpi` | 0x00 `TX_DATA`（移位装载源）· 0x04 `RX_DATA` RO（读**不**清）· 0x08 `STATUS` RO **寄存镜像（1 拍滞后）** · 0x0C `CTRL`（bit0 `ENABLE`/bit2 `INT_EN` 存储 · bit1 `START`/bit3 `CLR_RX` 写触发事件位读回 0）· 0x10 `BAUD` |

时序 / 竞争（D6 钉死）：
- 副作用时点统一：读副作用 = `rd_accept` 拍；写副作用 = `wr_commit` 拍（`wstrb == 0` 不触发）。
- 同拍竞争：**set-over-clear**（`ChUart.rx_valid` 读清×新帧 / `ChTimer.STATUS.TIMEOUT` W1C×超时 / `ChSpi.rx_overrun` CLR_RX×overrun）；`ChPwm.INTERRUPT` **写优先于溢出**。
- 请求合法性：`DW==32 && SW==4` · `size == 2` · `len == 0` · `burst == INCR` · 窗口内 4B 对齐 · 命中寄存器偏移（否则 `SlaveErr(2)` · 读错 `data=0`/`corrupt=0`/`id` 回显；写排空至 `last` 后保持型 `SlaveErr`）；**禁低位截断别名**。
- **窗口几何以模板实参注入**（`WindowBase`/`WindowSize`）；`ch-dev` 内**不得**出现 SoC 基地址字面量（ADR-099 D4/G-9）。
- 行为 delta 白名单（事前冻结 · 四类互斥）：`design.md` `## delta 表` D-01..D-24（`canonical强制` / `预授权缺陷修复` / `等价` / `总线粒度 delta`）；白名单外 delta ⇒ 红。

## 字段契约表

逐字段处置登记在 `.rddf/checks/interconnect-adapter-field-contracts.md` 的 **`core:ch_dev`** 行
（10 列全非空 + 捕获测试名）。`scripts/lib/interconnect_field_contracts.py` 扫描面含
`tests/test_ch_dev*.cpp`。

## 护栏 / 登记对应

| 义务 | 载体 |
|---|---|
| 零禁止依赖（正反向 + `.d` 闭包 + 正反例投毒） | `scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）⇒ `ci.yml` · `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md §护栏索引` |
| example-only 豁免 | `.rddf/checks/example-only-headers.tsv` + `scripts/verify_example_only_headers.sh` `EXPECTED` |
| 字段契约 | `.rddf/checks/interconnect-adapter-field-contracts.md`（`core:ch_dev`）+ `scripts/lib/interconnect_field_contracts.py` |
| `rst_n` 必需端口 | `.rddf/checks/input-port-required-registry.md`（`ChMemMappedRamSlave` / `ChMemMappedRegBlock` + 6 外设 IP 行） |
| ODR 双 TU 链接 | `tests/odr/test_ch_dev_odr_{a,b}.cpp`（target `test_ch_dev_periph_odr`）· `tests/odr/test_ch_dev_dma_odr_{a,b}.cpp`（target `test_ch_dev_dma_odr`） |
| 计数锚点 | 根 `AGENTS.md` 的 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` |

# design.md — DMA 继任 IP `ChDma`（双面 canonical IP · 寄存器与数据面同体）

> 决策权威 = `docs/adr/ADR-107-dma-successor-ip.md`（Accepted 2027-01-01）。
> 本文件的两个具名小节 **`## 语义表（事前冻结）`** 与 **`## delta 表（事前冻结）`** MUST 在
> 首笔 RTL 文件之前落盘并评审（判据 = 表所在 commit 早于首笔 RTL 文件 commit）。
> 前置依赖 `ch-dev-peripherals-2027-01` 已归档（main `d05413da`）：共享骨架
> `include/ch-dev/ch_dev_slave_core.h`、`up↔SSig` helper、`ChMemMappedRegBlock` 委托收敛均已落地。

## 1. 组件清单与落点

| 落点 | 类（namespace `ch::ch_dev`） | 说明 |
|---|---|---|
| `include/ch-dev/peripherals/ch_dma.h` | `ChDma<AW, IDW, DW, SW, MAX_BURST_LEN, WindowBase, WindowSize>` | 单组件双面 IP：`up`（canonical 从端）+ `down`（canonical 主端）+ 寄存器表 + 搬运控制/状态逻辑 |
| `include/ch-dev/ch_dev_slave_core.h`（追加） | `read_msig_from_down` / `drive_down_from_msig`（自由函数，非 Component） | `down↔MSig` cross-view helper（与 `up↔SSig` 同头；唯一新增授权 · ADR-107 D2） |

- **一个 IP = 一个组件 = 一个 MMIO 窗口 + 一个主端数据面**；寄存器与功能逻辑同属 `ChDma`。
- **无** `ChMemMappedRegBlock` 子实例 / 类型名；**不**引入通用「双面设备」基类/框架头；
  **不** include `axi4/**` · `interconnect/proto/**` · `interconnect.h` · 旧 `axi_dma*.h`。
- **不**内嵌 `MemMappedCore`/路由（`down` 由装配层挂接）。

## 2. 端口封闭清单（V1 判据）

`__io` 成员集合 MUST 精确等于 {`up`, `down`, `rst_n`, `irq`}（全部具名）：

```cpp
__io(ch_in<ch_bool> rst_n{"rst_n"};
     canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};       // 从端侧（MMIO 从口）
     canonical::MemMappedSlavePorts<AW, IDW, DW, SW> down{"down_"};    // 主端侧（数据面主口）
     ch_out<ch_bool> irq{"irq"};)
```

- **禁止**：`ChMemMappedRegBlock` 类型名/子实例 · AXI4 端口面 · `reg_*` / `status_*` 裸线 ·
  `ChRegSpec`/`RegEntry` 引用 · SoC 专属基址字面量（`ch-dev` 内无 `riscv::k*`）。
- `up` 地址 = 绝对字节地址；窗口判定/对齐/译码由 `ChDevSlaveCore` 完成（`offset = addr - WindowBase`）。
- `WindowBase`/`WindowSize` 只约束 `up`；`down` 为普通系统绝对地址，组件自身
  **不做**窗口检查/重定位（越界/未路由错误由 `MemMappedCore` 或下游从端产生）。
- `up` 与 `down` **独立**：搬运期间 `up` MMIO 读写照常完成（各自单 outstanding、互不阻塞）。

## 3. 共享骨架复用 + `down↔MSig` cross-view helper

### 3.1 `up` 面接入 `ChDevSlaveCore`（不重复创建骨架）

- `ChDma` 在 `describe()` 内构造 `ChDevSlaveCore<AW, IDW, DW, SW, WindowBase, WindowSize>`，
  经 `make_core_in(...)` / `core.step(in)` / `drive_up_from_core(...)` 接入（与 6 外设同款）。
- 寄存器表语义由本 IP 手写接入骨架值通道（`rd_accept` / `rd_accept_offset` / `wr_commit` /
  `wr_offset_latched` / `wr_data_raw` / `wr_byte_mask`），**不自创寄存器 DSL**。
- `up` 错误格式由骨架统一给出（`SlaveErr(2)` 保持型；读 `len+1` 拍末拍 `last=1` · `data=0` ·
  `corrupt=0` · `id` 回显；写排空 `wr_beat` 至 `last` 后 `wr_resp`；`up` 绝不回 `DecErr`）。

### 3.2 `down ↔ MSig` helper（唯一新增授权 · 落 `ch_dev_slave_core.h`）

`MemMappedCore` 的 `M` 侧 signals 类型 = `canonical::MemMappedMasterSignals<AW,IDW,DW,SW>`；
DMA 的 `down` = `MemMappedSlavePorts<AW,IDW,DW,SW>`。交叉接线复用
`examples/ch-riscv-soc-common/ch_riscv_soc_port_wiring.h` 已验证逻辑，上移为库层自由函数
（**消费者不得 include `examples/**`**；不落 `include/interconnect/**` ⇒ 不触发协议隔离护栏）：

```cpp
// 把 DUT `down`（主端侧 ports：请求 ch_out / 应答 ch_in）的请求面读入 MSig 输入面
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void read_msig_from_down(
    canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m,
    const canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &down);
// 把 MSig 的应答面驱动到 DUT `down` 的输入面（rd_req_ready / rd_beat_* / wr_*_ready / wr_resp_*）
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
inline void drive_down_from_msig(
    canonical::MemMappedSlavePorts<AW, IDW, DW, SW> &down,
    const canonical::MemMappedMasterSignals<AW, IDW, DW, SW> &m);
```

- 命名与 `up↔SSig`（`drive_up_from_ssig` / `read_ssig_from_up`）对偶；
- **`up↔SSig` 直接消费已落地那份**（不重复创建/不改位置）。

## 4. 模板守卫（V2 · 类作用域 `static_assert` + 固定 token）

模板参数顺序：`ChDma<AW, IDW, DW, SW, MAX_BURST_LEN, WindowBase, WindowSize>`（ADR-107 D1）。
token **沿用** ADR-106 三 token（ADR-107 D2）：

| 约束 | token | 适用 |
|---|---|---|
| `AW == 32` | `ch_dev_width_violation` | `ChDma` |
| `DW == 32 && SW == 4` | `ch_dev_width_violation` | `ChDma` |
| `IDW >= 1` | `ch_dev_width_violation` | `ChDma` |
| `MAX_BURST_LEN >= 1 && MAX_BURST_LEN <= 16`（非 2 的幂合法：1/3/16） | `ch_dev_width_violation` | `ChDma` |
| 窗口合法（`window_is_valid && window_fits(window, AW)`） | `ch_dev_window_violation` | `ChDma` |
| 寄存器表 `0x10 + 4 <= WindowSize` | `ch_dev_regspec_violation` | `ChDma` |

负例 TU：`tests/compile_fail/ch_dev_dma_*.cpp`（每类 ≥1）；正例对照 TU：
`tests/compile_fail/ch_dev_dma_positive.cpp`（`MAX_BURST_LEN=1/3/16` 三档 + 最小合法窗口）。

## 5. 寄存器表与语义（逐字保留旧映射 · 寄存器归 IP 本体）

字节偏移（相对 `<<WindowBase>>`）；32 位宽；`wstrb` 字节道合并用骨架 `merge_bytes`：

| 偏移 | 名 | 复位 | 属性 | 读 | 写 |
|---|---|---|---|---|---|
| `0x00` | `CTRL` | 0 | 写触发事件位（读恒 0） | 恒 0 | `wr_commit & wo==0x00 & wstrb[0]`：bit0=start（仅 IDLE）/ bit1=stop（仅 busy），**按态互斥** |
| `0x04` | `STATUS` | 0 | RO（`{27'b0, irq, error, done, busy}`；bit0=busy, bit1=done, bit2=error, bit3=irq） | `rd_accept` 拍快照（骨架 `rd_data_r`） | RO 写 ⇒ `Okay` 且不改值 |
| `0x08` | `SRC_ADDR` | 0 | RW | 当前值 | 按 `wstrb` 合并；busy 期间可写但只影响下一次 start |
| `0x0C` | `DST_ADDR` | 0 | RW | 同上 | 同上 |
| `0x10` | `LENGTH` | 0 | RW | 同上 | 同上 |
| `>= 0x14` | — | — | 未映射 | 骨架 `rd_hit=0` ⇒ `SlaveErr` | 骨架 `wr_hit=0` ⇒ `SlaveErr` |

- `irq = done | error`（电平）。
- `start`（锁存启动）：`!busy & wdata[0] & (LENGTH != 0)`（IDLE 含 `done=1` 的空闲）⇒
  锁存 `src_r/dst_r/len_r`（取 `wr_commit` 拍的 `SRC/DST/LENGTH` 寄存器当前值），清 `done`/`error`；
  `LENGTH == 0` ⇒ 忽略（不改状态、不清粘滞）；busy ⇒ 忽略。
- `stop`（锁存排干）：`busy & wdata[1]` ⇒ 置 `stop_pending`（见 §6）。
- `wstrb[0] == 0`（含 `wstrb==0` / 仅非 byte0 道）⇒ **不触发**任何 start/stop 副作用。
- 写命中/更新目标一律取 `out.wr_offset_latched`（禁活 `up.wr_addr_addr`）。
- `done`/`error` 粘滞：仅下一次 `start`（或 `rst_n`）清除。

## 6. 控制状态机（逐相位表 · ADR-107 D4）

`down` 侧 7 态（寄存器 `dstate_`）：`kIdle(0)` / `kRdReq(1)` / `kRdData(2)` / `kRdDrain(3)` /
`kWrAddr(4)` / `kWrData(5)` / `kWrResp(6)`。

| 相位 | DUT 驱动 | 握手/转移 | 备注 |
|---|---|---|---|
| `kIdle` | `rd_beat_ready=1`、`wr_resp_ready=1`（stray 丢弃） | `start` 接受 ⇒ 置计数器/地址、清 `stop_pending` ⇒ `kRdReq` | IDLE stray 丢弃**不改** `done/error/irq` |
| `kRdReq` | `rd_req_valid=1` + payload（`addr=raddr_r, opcode=Get, size=2, len=0, burst=INCR, id=0`） | `rd_req_ready` 握手 ⇒ `kRdData` | `stop_pending` 已置 ⇒ 仍保持 valid 直到握手（不撤已拉高 valid）；握手后进 `kRdData` 消费该笔响应再回 IDLE error |
| `kRdData` | `rd_beat_ready=1` | `rd_beat_valid` 握手：正常（`resp==Okay & !corrupt & id==0 & last==1`）⇒ 写缓冲[idx]；`ri+1<g` ⇒ `kRdReq`（`raddr_r+=4`），否则 ⇒ `kWrAddr` | `last!=1` ⇒ `kRdDrain`（协议异常 · **本组零写**）；`last==1` 但 `resp!=Okay` / `corrupt` / `id!=0` ⇒ 直接回 IDLE `error=1`；`stop_pending` 且该拍正常/末拍 ⇒ 回 IDLE `error=1` |
| `kRdDrain` | `rd_beat_ready=1` | 逐拍消费直到 `rd_beat_valid & last==1` 握手 ⇒ 回 IDLE `error=1, done=0, busy=0` | `last==1` 拍数据丢弃；不提前退出 |
| `kWrAddr` | `wr_addr_valid=1` + payload（`addr=waddr_r, opcode=PutFull, size=2, len=0, burst=INCR, id=0`） | `wr_addr_ready` 握手 ⇒ `kWrData` | `stop_pending` 已置 ⇒ 保持 valid 直到握手，之后仍发完对应 `wr_beat`+`wr_resp` 再回 IDLE `error=1` |
| `kWrData` | `wr_beat_valid=1`（`data=buf[idx]`, `wstrb=4'hF`, `last=1`） | `wr_beat_ready` 握手 ⇒ `kWrResp` | |
| `kWrResp` | `wr_resp_ready=1` | `wr_resp_valid` 握手：正常 ⇒ `wi+1<g` ⇒ `kWrAddr`（下一字 · `waddr_r+=4`）或下一组（`kRdReq`）/完成（`kIdle, done=1`）；错误（`resp!=Okay` / `corrupt` / `id!=0`）⇒ 回 IDLE `error=1, done=0` | 写错：终止后续写、已写字不回滚；`stop_pending` ⇒ 本拍结清后回 IDLE `error=1, done=0` |

- **完成**（最后一笔 `wr_resp` 正常握手 & 无 `stop_pending`）⇒ 回 IDLE：`done=1, error=0, busy=0, irq=1`。
- **`stop` 与正常完成同拍 ⇒ stop 优先**：`error=1, done=0`。
- **`stop_pending` 是锁存标志**（非单拍线网），回 IDLE 沿清零 + `rst_n==0` 清；错误终止路径由 `kRdDrain` 状态编码（无独立 `fail` 寄存器 —— 语义等价：进入 drain / 直接回 IDLE error）。
- **`busy = (dstate_ != kIdle)`**（含排干期）。
- **在途请求 ≤ 1**：FSM 逐相位等待结清，结构上单 outstanding；`up`/`down` 各自独立。
- **全相位 `ready` 确定值**：`rd_beat_ready = (kIdle|kRdData|kRdDrain)`；`wr_resp_ready = (kIdle|kWrResp)`；
  其余 0。`valid` 只在其相位为 1，**不组合依赖 `ready`**。
- `rst_n==0`：`up` 全部 ready/valid=0、`down` 全部请求 valid=0、`rd_beat_ready`/`wr_resp_ready`=0、
  `irq=0`；控制态 + 配置寄存器清零（暂存 `ch_mem` 内容不要求清零，只复位索引/计数/状态）。

## 7. 数据面计数与地址公式（ADR-107 D4）

- 启动锁存：`src_al = src_r & ~32'd3`、`dst_al = dst_r & ~32'd3`（32 位）；`raddr_r`/`waddr_r` 初始化为
  `src_al`/`dst_al`，每字握手后 `+4`（自然回绕）。
- 总字数：`w_total = {len_r[31:2]} + (len_r[1:0] != 0 ? 1 : 0)`（31 位，最大 `2^30` 不回绕）。
- 分组：每轮 `g = min(words_rem, MAX_BURST_LEN)`；组内读相 g 字（索引 `ri`，0..g-1）全部读齐入缓冲
  后才进组写相 g 字（索引 `wi`，0..g-1）；组间严格串行。`g` 由普通计数器比较 `idx < g`（不假设 2 的幂）。
- 缓冲：`ch_mem<ch_uint<DW>, MAX_BURST_LEN> buf`（写口 = `kRdData` 握手拍按 `ri` 写入；
  写相读口 = `aread(wi)` —— 组读齐后才进写相，索引为寄存器，读出稳定）。
- 协议守卫：`rd_beat` 在 `kRdData` 收到 `last!=1` ⇒ 转 `kRdDrain` 排空至 `last=1`；
  `id != 0`（请求 id 恒 0）⇒ 协议异常按 error；任何 `resp != Okay`（非枚举白名单，含保留码）或
  `corrupt==1` ⇒ 按 error。
- 读错：不再发本组后续未发读；本组零写；已接受读响应排干至 `last`；前组保留；不继续下一组。
- 写错：第 k 笔响应出错后终止后续写（不再发第 k+1 笔 `wr_addr`）；前 k 笔已写不回滚。

## 语义表（事前冻结）

> 每行：`偏移` / `名` / `宽` / `复位` / `属性` / `读副作用` / `写副作用` / `功能侧`。
> 机制词汇同 ADR-106 design：`RO` / `RW`（按 `wstrb` 字节道合并） / 写触发事件位（读回 0） /
> 硬件更新源 / 组合输出。**未标 delta 的项 MUST 与旧代码实际行为一致**（`axi_dma_lite_regs.h` +
> `axi_dma.h` 实际行为）。

### S-1 `ChDma` 寄存器表（窗口 4KB 起；`offset+4 <= WindowSize` 静态守卫）

| 偏移 | 名 | 宽 | 复位 | 属性 | 读副作用 | 写副作用 | 功能更新源 / 功能侧 |
|---|---|---|---|---|---|---|---|
| 0x00 | `CTRL` | 32 | 0 | 写触发事件位（读恒 0） | 无 | `wr_commit & wo==0x00 & wstrb[0]`：IDLE ⇒ bit0=start（锁存配置、清 done/error、`LENGTH!=0` 才生效）；busy ⇒ bit1=stop（置 `stop_pending`）；bit0/bit1 按态互斥 | 控制状态机启动/排干 |
| 0x04 | `STATUS` | 32 | 0 | RO（`{27'b0, irq, error, done, busy}`） | 无（骨架 `rd_accept` 拍快照） | RO 写 ⇒ `Okay`、不改值 | `busy=dstate!=IDLE`；`done`/`error` 粘滞（start 清）；`irq=done\|error` |
| 0x08 | `SRC_ADDR` | 32 | 0 | RW（按 `wstrb`） | 无 | 合并写（busy 期间可写，只影响下次 start） | start 锁存 → `src_al = src & ~3` |
| 0x0C | `DST_ADDR` | 32 | 0 | RW（按 `wstrb`） | 无 | 同上 | start 锁存 → `dst_al = dst & ~3` |
| 0x10 | `LENGTH` | 32 | 0 | RW（按 `wstrb`） | 无 | 同上 | start 锁存 → `w_total = {L[31:2]} + \|L[1:0]` |
| 0x14+ | — | — | — | 未映射 | `SlaveErr`（`rd_hit=0`） | `SlaveErr`（`wr_hit=0`，排空 `wr_beat` 至 `last`） | — |

### S-2 `down` 数据面请求形态（每字一笔）

| 字段 | 值 |
|---|---|
| 读请求 | `opcode=kOpGet`、`size=2`、`len=0`、`burst=kBurstIncr`、`id=0`、`addr=src_al+4k` |
| 写请求 | `opcode=kOpPutFull`、`size=2`、`len=0`、`burst=kBurstIncr`、`id=0`、`addr=dst_al+4k` |
| 写拍 | `wr_beat_wstrb=4'hF`、`wr_beat_last=1`、`data=buf[idx]` |
| 期望读拍 | `rd_beat_last=1`（`last!=1` ⇒ 排干至 `last=1` 后按 error） |
| 响应校验 | `resp != Okay`（含保留码）或 `corrupt==1` 或 `id != 0` ⇒ 按 error |

## delta 表（事前冻结）

> 类别（**四类互斥**）：`canonical强制` / `本 ADR 签批的缺陷修复 delta` / `等价` / `总线粒度 / canonical 数据面 delta`。
> 每行格式：`旧代码 file:line` | 旧实际行为 | 新行为 | 类别（逐行回引 ADR-107 D5 组号）。

### 组 A — `canonical强制`（ADR-107 D5 ①）

| # | 旧代码 file:line | 旧实际行为 | 新行为 | 类别 |
|---|---|---|---|---|
| D-01 | `axi_dma_lite_regs.h:169-173`（`w_mapped` 内未命中写） | 未映射写回 `DECERR(3)` | 到达 `up` 的非法/未映射写回保持型 `SlaveErr(2)`（排空 `wr_beat` 至 `last`）；`DecErr` 仅由 Core/L2 产生 | canonical强制 |
| D-02 | `axi_dma_lite_regs.h`（读未映射 `DECERR`） | 未映射读回 `DECERR(3)` | 未命中偏移/窗口外/未对齐读 ⇒ `SlaveErr(2)`（`len+1` 拍末拍 `last=1`、`data=0`、`corrupt=0`、`id` 回显） | canonical强制 |
| D-03 | `axi_dma_lite_regs.h:179`（`addr & (kWindowBytes-1)` 低位别名） | 窗口外地址高位被忽略 ⇒ 别名到寄存器 | 窗口外/未对齐 ⇒ `SlaveErr`，**禁别名**（`WindowBase+WindowSize` 不命中 CTRL） | canonical强制 |
| D-04 | `axi_dma_lite_regs.h`（读 mux 组合直出） | 读数据随寄存器活值变化（反压期非快照） | `STATUS`（及全部寄存器）读在 `rd_accept` 拍锁存为快照，`ready==0` 期间保持 | canonical强制 |
| D-05 | `axi_dma_lite_regs.h:127`（`w_handshake` 握手拍） | 写副作用在 AXI W 握手拍即时发生 | 写副作用统一在 `wr_commit` 拍（= 骨架 `wr_beat` 末拍握手 & 合法）且取锁存偏移 `wr_offset_latched` | canonical强制 |

### 组 B — `本 ADR 签批的缺陷修复 delta`（仅三项 · ADR-107 D5 ②）

| # | 旧代码 file:line | 旧实际行为 | 新行为 | 类别 |
|---|---|---|---|---|
| D-10 | `axi_dma_lite_regs.h`（`ctrl_write = w_handshake & w_ctrl` 不看 `wstrb`） | `wstrb==0` / 仅非 byte0 道写也触发 start/stop | `CTRL` 写触发要求 `wstrb[0]==1`；`wstrb==0` 或仅非 byte0 道 ⇒ 不触发 | 本 ADR 签批的缺陷修复 delta |
| D-11 | `axi_dma.h:113,127,171-172`（`stop` 直接跳态） | `stop` 立即回 idle，可能弃在途请求 | `stop_pending` 排干：未拉高不新拉 / 已拉高保持到握手 / 在途排干结清后回 IDLE 再置 `error=1`、`done=0`（排干期 `busy=1`）；`stop` 与正常完成同拍 ⇒ stop 优先 | 本 ADR 签批的缺陷修复 delta |
| D-12 | `axi_dma.h`（`bytes_rem + 3` 顶端值有回绕风险） | `LENGTH` 顶端值计数可能回绕 | `w_total = {L[31:2]} + (|L[1:0])`（31 位，最大 `2^30` 不回绕） | 本 ADR 签批的缺陷修复 delta |

### 组 C — `等价`（保留旧行为 · ADR-107 D5 ③）

| # | 旧行为 | 新行为 | 类别 |
|---|---|---|---|
| D-20 | 寄存器偏移/位域/复位值（`0x00 CTRL` / `0x04 STATUS` / `0x08 SRC` / `0x0C DST` / `0x10 LENGTH`；`STATUS={27'b0,irq,error,done,busy}`） | 保持一致 | 等价 |
| D-21 | `CTRL` 读恒 0 | 保持 | 等价 |
| D-22 | `CTRL` bit0+bit1 按态互斥（IDLE 只取 start / busy 只取 stop / 绝不并发） | 保持 | 等价 |
| D-23 | `STATUS` 写回 `Okay` 且不改值 | 保持（RO 写 `Okay` 不改值） | 等价 |
| D-24 | `STATUS` 位定义与 `irq = done \| error` | 保持 | 等价 |
| D-25 | `done`/`error` 粘滞、仅 `start` 清；`LENGTH==0` 忽略 start | 保持 | 等价 |
| D-26 | `start` 接受时锁存 `SRC/DST/LENGTH` | 保持 | 等价 |
| D-27 | 低 2 位截断 / `ceil(length/4)` / 尾部整字写 | 保持（`src_al = SRC & ~3` 等） | 等价 |
| D-28 | `SRC/DST/LENGTH` busy 期间可写但不影响当前事务 | 保持 | 等价 |
| D-29 | 正常时读齐本组再写；读错整组不写目标 | 保持 | 等价 |
| D-30 | `stop` 置 `error`（`busy=0`、`done=0`、`irq=1`） | 保持（回 IDLE 沿置） | 等价 |

### 组 D — `总线粒度 / canonical 数据面 delta`（ADR-107 D5 ④）

| # | 旧行为 | 新行为 | 类别 |
|---|---|---|---|
| D-40 | AXI4 Full burst 请求（`arlen/awlen = burst_len`、`id_reg` 每次 start 自增） | 单拍请求（`opcode` Get/PutFull、`size=2`、`len=0`、`burst=INCR`、`wstrb=0xF`、`last=1`）；总线请求笔数由 burst 数变为 `ceil(length/4)` | 总线粒度 delta |
| D-41 | `MAX_BURST_LEN` 为 AXI burst 长度 | `MAX_BURST_LEN` 改为内部 store-and-forward 分组深度（组内先读齐再写、组间串行） | 总线粒度 delta |
| D-42 | `id_reg` 每次 start 自增 | `down` 请求 `id` 恒 0；响应 `id` 必须回显请求 id，不符 ⇒ 协议异常按 error | 总线粒度 delta |
| D-43 | 整 burst 单 B 响应、写全才判错 | 每字独立 `wr_resp`；写错误可部分写入（已写字不回滚） | 总线粒度 delta |
| D-44 | 旧 `rresp!=0`/`bresp!=0` 判错 | `resp != Okay`（非枚举白名单，含 `ExOkay/Retry/Denied`/保留码）或 `corrupt==1` / `id` 不符 ⇒ 按 error | 总线粒度 delta |
| D-45 | 旧 `arlen` 读错时在途 burst 由 AXI 协议自行排干 | 读错不再发本组后续未发读、本组零写、已接受读响应排干至 `last`（`last!=1` 继续排干至 `last==1`）；IDLE stray 丢弃不置 error | 总线粒度 delta |

> 进 `include/ch-dev/AGENTS.md` 与 capability spec 的 delta 摘要 = 上表四组；白名单外 ⇒ 判红。

## 编译期守卫（V2）

见 §4（token 表 + 负例 TU 清单 + 正例对照）。

## 判据映射（V1–V10 → 测试/护栏落点）

| V | 落点 |
|---|---|
| V1 组件/端口封闭清单 | `tests/test_ch_dev_dma_guards.cpp`（静态扫描：`__io` 集合 == {up, down, rst_n, irq} · 无 `ChMemMappedRegBlock`/`reg_*`/`status_*`/`axi4/**`/`riscv::k` · 无通用双面基类头） |
| V2 编译期守卫 | `tests/compile_fail/ch_dev_dma_*.cpp`（负例 TU）+ `tests/compile_fail/ch_dev_dma_positive.cpp`（正例对照）+ `tests/CMakeLists.txt` 的 `expect_compile_failure.cmake` 循环 + 正例 `expect_compile_success.cmake` |
| V3 寄存器语义 + 行为（双后端） | `tests/test_ch_dev_dma_up.cpp`（CTRL/STATUS/SRC/DST/LENGTH · 反压快照 · 地址锁存 · 非法请求 · 合单互斥 · id 回显 · 未映射禁别名 · 64 拍反压 start 一次 · rst_n 静默） |
| V4 数据面请求形态 + 在途计数 | `tests/test_ch_dev_dma_engine.cpp`（直连 `down` harness · 形态/相位/在途 ≤ 1 / 组间不重叠） |
| V5 搬运/分组/错误/协议异常 | 同文件（`LENGTH` 边界 · `MBL=1/3/16` · 读错/写错/注入 · stray · `last=0` 排干 · `id` 错 · 非枚举 resp · 大数探针） |
| V6 控制状态机 | 同文件（逐相位临界态 · stop 各相位 · start 忽略/重启 · 粘滞 · 中途复位） |
| V7 挂接/装配级 | `tests/test_ch_dev_dma.cpp`（Core 拓扑：`down` 经 `read_msig_from_down`/`drive_down_from_msig` 挂 `MemMappedCore<1,2,…>` M 侧 + 两个 `ChMemMappedRamSlave`（窗口在 `WindowBase` 窗口外）；路由未命中 `DecErr` ⇒ `STATUS.error=1`；`up` `SlaveErr` vs `DecErr` 分层；`IDW=4` id 回显 + `down` id=0；直连拓扑（harness 逐字段 `<<=`，不新增库 helper）；`toVerilog` + `verilator --lint-only` 无宽度告警/`%Error`） |
| V8 合同与登记 | 见下「登记面清单」；`include/axi4/**` 零 diff；旧 `test_axi_dma*.cpp` / `test_dma_boot.cpp` 不动且仍绿；新测试命名 `tests/test_ch_dev_dma*.cpp`（不 include `axi4/**`、不引用 ch-verif） |
| V9a/V9b | ADR 收口（已闭）· 实施 change 承接（本 change）+ 前置断言（`ch_dev_slave_core.h` / `up↔SSig` / `ChMemMappedRegBlock` 委托 = 已存在） |
| V10 ch-verif 三场景 | `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（`MemMappedDriver` 绑 `up` + `MemMappedResponder` 绑 `down` 同实例 + 测试侧 spy + 单 `Scheduler`；3 个 `DUAL_BACKEND_TEST_PAIR`：① 搬运闭环 `MBL=4, LENGTH=20` ② `down` 源读错 ③ `stop` 排干；`ch-verif-coverage.tsv` `up`/`down` baseline 行 + excluded `irq,rst_n` 行） |

### 变异自证清单（≥5 条 · ADR-107 V8）

1. 读错仍写当前组（错误路径不禁写）⇒ 必红
2. 组内未读齐提前写（组读/组写交错）⇒ 必红
3. `start` 不锁存（采活配置）⇒ 必红
4. `wr_commit` 接 `wr_resp` 电平或活地址译码 ⇒ 必红
5. `up` 合计互斥去掉跨方向 `ready` 门控（读在途时 `wr_addr_ready=1`）⇒ 必红

还原源码后**全量重建**再复绿（二进制也是状态）。

## 登记面清单（V8）

- `include/ch-dev/AGENTS.md`（`ChDma` 端口/寄存器表/语义/delta 摘要/坑位）· `include/AGENTS.md`
  · 根 `AGENTS.md`（只改计数数字 + 一行指针；勿超 72KB FAIL 线）·
  `docs/architecture/generic-interconnect-architecture.md`
- `.rddf/checks/input-port-required-registry.md`：`ChDma` `rst_n` 1 行 + `verify_rst_n_wiring.sh`
  （**测试注释不写 `ChDma` 类名，用「DMA 本体」角色名**）
- `.rddf/checks/example-only-headers.tsv` + `EXPECTED`：只登 `include/ch-dev/peripherals/ch_dma.h`
  （**基线 77 → 78**，因 `ch-dev-peripherals-2027-01` 已合入）
- `.rddf/checks/interconnect-adapter-field-contracts.md`：`core:ch_dev` 新行（覆盖 `up` 转接面 +
  `down` 生成面 · 10 列 · 捕获测试名在 `tests/test_ch_dev_dma*.cpp` · 错转接变异）
- `.rddf/checks/ch-verif-coverage.tsv`：`ChDma` `up`/`down` baseline 行 + excluded `irq,rst_n` 行
  （与 `__io` 头同批原子落地）
- `.rddf/checks/address-map-sites.tsv` + `verify_address_map_single_truth.sh`：若扫到 `riscv::k*`
  引用（本 change 不引用 ⇒ 预计无增量，实跑确认）
- 计数锚点（**基线取 peripherals 合入后实测**）：`CTEST_TOTAL`（lib 数）· `VERILATOR_E2E_TOTAL`
  （lib 数）· `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`（新增测试源/宏调用）·
  `EXAMPLES_TEST_SOURCES`（`ch-dev` 组 +1）· `non-perf` 快照 · `tests/test_*.cpp` 快照
- CI `.github/workflows/ci.yml`：`EXPECT[test_ch_verif_dma_scenario]=3` 下界 +
  `docs/architecture/ch-verif-traffic-library-contract.md` §10.1 dated 注
- `scripts/verify_example_assertion_quality.sh` 的 `CH4_ANCHOR` 增行（`test_ch_verif_dma_scenario`）
- `tests/odr/test_ch_dev_dma_odr_a.cpp` + `_b.cpp`（2-TU include `ch_dma.h` 的 ODR 链接目标）
- `docs/CHANGELOG.md` + proposal `## 用户可见变更`（已在 P0 落 proposal）
- `include/ch-dev/ch_dev_slave_core.h` 的 `down↔MSig` helper（库侧消费者 = `tests/test_ch_dev_dma.cpp`，
  **不**登 example-only）

## 实施约束（写 RTL 前必须照做的纪律）

- 硬件值不参与 C++ 控制流：全部条件用 `select(...)` / `&` / `|` / `!`；每个 `ch_out` 无条件驱动。
- `CHWARN/CHERROR/CHFATAL` 实参变量不命名 `msg`。
- 不写死并发：构建统一 `-j"$($HOME/.config/opencode/scripts/build-budget.sh)"` + `nice -n 10`。
- 首笔 RTL 文件（`include/ch-dev/peripherals/ch_dma.h`）之前，本 design 的语义表 / delta 表须已
  在独立 commit 落盘（P1 commit）。
- 变异自证后必须**全量重建**再复绿。

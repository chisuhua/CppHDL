# `ChDma` —— 双面 canonical DMA IP：内部设计与 SoC 集成指南

- **Status**：**当前态**（2027-01-02 归档落地；ADR-107 Accepted 2027-01-01）
- **性质**：IP 模块讲解（内部设计 + 集成 / 使用）；**无规范力** —— 行为契约在
  [`openspec/specs/ch-dev-dma/spec.md`](../../../openspec/specs/ch-dev-dma/spec.md)，
  决策在 [`ADR-107`](../../adr/ADR-107-dma-successor-ip.md)，端口/寄存器速查在
  [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)
- **实现**：[`include/ch-dev/peripherals/ch_dma.h`](../../../include/ch-dev/peripherals/ch_dma.h)
- **相关**：[`generic-interconnect-architecture.md`](../../architecture/generic-interconnect-architecture.md)（canonical 模型 / `MemMappedCore`）·
  [`ADR-106`](../../adr/ADR-106-ch-dev-peripheral-ip.md)（ch-dev 外设 IP 框架与共享骨架）

---

## 1. 定位与边界

**一句话**：`ChDma` 是**单个组件**的 DMA IP —— 同一组件里同时有
「**MMIO 寄存器面**（`up`，canonical 从端）」与「**主端数据面**（`down`，canonical 主端）」，
寄存器与功能逻辑同属 DMA 本体（取代旧 `AxiDma` + `AxiDmaLiteRegs` 两组件 + 裸线控制面形态）。

- **是**：协议无关 | 单 outstanding（`down` 逐字串行）| 内部 store-and-forward 分组（`MAX_BURST_LEN`）|
  数据搬运方向 = `down` 上**读源 → 写目标**（源/目标均为系统绝对字节地址）
- **不是**：多通道 / scatter-gather / 描述符链 / `len>0` 多拍 burst / 窄读写 / 任意 `DW` /
  generic「双面设备框架」/ 内嵌 `MemMappedCore`（`down` 的路由挂接**由装配层做**，见 §5）
- **无关**：不含 SoC 专属基址字面量（窗口几何由模板实参注入）；不依赖 `ch-dev` 库外的协议层

---

## 2. 接口面

### 2.1 模板参数与编译期守卫

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          unsigned MAX_BURST_LEN, uint64_t WindowBase, uint64_t WindowSize>
class ChDma : public ch::Component;
```

| 参数 | 约束（`static_assert`） | 诊断 token |
|---|---|---|
| `AW` | `== 32` | `ch_dev_width_violation` |
| `DW` / `SW` | `DW == 32 && SW == 4` | `ch_dev_width_violation` |
| `IDW` | `>= 1` | `ch_dev_width_violation` |
| `MAX_BURST_LEN` | `1..16`（= 内部分组深度，不要求 2 的幂） | `ch_dev_width_violation` |
| `WindowBase` / `WindowSize` | 窗口合法且能装进 `AW`（`WindowBase` 按 `WindowSize` 对齐、`WindowSize` 为 2 的幂） | `ch_dev_window_violation` |
| 寄存器表 | `0x10 + 4 <= WindowSize`（`LENGTH` 偏移 + 4 字节） | `ch_dev_regspec_violation` |

`WindowBase` / `WindowSize` **只约束 `up`**（MMIO 窗口）；`down` 为普通系统绝对地址（不受窗口约束）。
合法/非法实例见 `tests/compile_fail/ch_dev_dma_positive.cpp` 与 8 个负例 TU。

### 2.2 端口封闭清单（`__io` 精确等于 4 项，全具名）

| 端口 | 类型 | 方向（器件视角） | 用途 |
|---|---|---|---|
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧（收请求 / 发响应） | MMIO 寄存器窗口（`rd_req_*` in · `rd_beat_*` out · `wr_addr_*`/`wr_beat_*` in · `wr_resp_*` out） |
| `down` | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>` | 主端侧（发请求 / 收响应） | 数据面：`rd_req_*` out · `rd_beat_*` in · `wr_addr_*` out · `wr_beat_*` out · `wr_resp_*` in |
| `rst_n` | `ch_in<ch_bool>`（根级） | 输入 | 同步复位（低有效） |
| `irq` | `ch_out<ch_bool>`（根级） | 输出 | 电平中断 = `done | error`（`rst_n==0` 时为 0） |

⚠️ **命名易混点**：canonical 的 `MemMappedMasterPorts` 是「**主端信号束**」⇒ 装在**从端器件**上（如 `ChDma.up`）；
`MemMappedSlavePorts` 是「从端信号束」⇒ 装在**主端器件**上（如 `ChDma.down`）。即 `up` / `down` 的**方向名字**与端口束名字相反，
这是 canonical 的约定，不是笔误。

**没有**：`ChMemMappedRegBlock` 子实例 / `reg_*`、`status_*` 裸线控制面 / AXI4 端口面。
`up` 与 `down` 各自独立单 outstanding —— **搬运期间 MMIO 照常完成**（不被 `down` 阻塞）。

---

## 3. 寄存器表（`up` 窗口内，`offset = addr - WindowBase`）

32 位宽；`off >= 0x14` 未映射（读/写均 `SlaveErr`，**禁低位截断别名**：窗口外/未对齐/未命中都不别名到别的寄存器）。

| 偏移 | 名 | 复位 | 属性 | 说明 |
|---|---|---|---|---|
| `0x00` | `CTRL` | 0 | 写触发事件位（**读恒 0**） | 写提交拍 + `wstrb[0]!=0` 生效：**IDLE 时 bit0=start**（`LENGTH != 0` 才启动；锁存 `SRC/DST/LENGTH` 并清 `done/error`）· **busy 时 bit1=stop**（置 `stop_pending`）· **按态互斥**：busy 写 start 忽略、IDLE 写 stop 忽略 |
| `0x04` | `STATUS` | 0 | **RO** | `{27'b0, irq, error, done, busy}`：bit0=`busy`、bit1=`done`、bit2=`error`、bit3=`irq`；`irq = done \| error`；`busy = (dstate_ != kIdle)`（含排干期）。**`rd_accept` 拍快照**（骨架 `rd_data_r`）：反压/等待期完成的翻转不会体现在本次读值里；写 RO ⇒ 响应 `Okay` 且不改值 |
| `0x08` | `SRC_ADDR` | 0 | RW（按 `wstrb` 字节道合并） | 源地址（绝对字节地址）；start 时锁存对齐值 `src_al = SRC & ~3` |
| `0x0C` | `DST_ADDR` | 0 | RW | 目标地址；start 锁存 `dst_al = DST & ~3` |
| `0x10` | `LENGTH` | 0 | RW | 字节长度；字数 `w_total = {L[31:2]} + (L[1:0] != 0 ? 1 : 0)`（= `ceil(L/4)`；`LENGTH==0` ⇒ start 忽略） |

- **副作用时点**（统一口径）：写触发（`CTRL`）= 该次写的**提交拍**（`wr_commit`）；`wstrb==0` 不触发。
- **粘滞位**：`done` / `error` 只在下一次成功 `start` 或 `rst_n` 时清除。
- **busy 期间写 `SRC/DST/LENGTH` 合法**，但只影响**下一次** start（已锁存的本次事务走内部寄存器 `raddr_r/waddr_r/words_rem_`）。
- `RW` 寄存器写用 `wstrb` 字节道合并（`merge_bytes`），即支持部分字节写。

---

## 4. 内部设计

### 4.1 结构总览

```
                     up（canonical 从端侧，MMIO 窗口）
   ┌────────────────────────┬─────────────────────────────────────────────┐
   │  ChDevSlaveCore (up)   │  寄存器译码：rd_sel/wr_sel → src_r/dst_r/   │
   │  · 请求合法性 / 错误分层 │  len_r · CTRL 写触发 · STATUS 快照         │
   │  · rd_accept 快照 / wr_commit                                          │
   └────────────┬───────────┴──────────────────┬──────────────────────────┘
                │ rd_data（0x00..0x10）         │ wr_commit / wr_offset_latched
                ▼                              ▼
          [ STATUS 读数 ]            [ src_r / dst_r / len_r / start_fire / stop_fire ]
                                               │
                                               ▼
   ┌────────────────────────────────────────────────────────────────────────────┐
   │ 搬运引擎（down 侧）                                                         │
   │   dstate_（7 态 FSM：kIdle/kRdReq/kRdData/kRdDrain/kWrAddr/kWrData/kWrResp）│
   │   raddr_r / waddr_r / words_rem_ / ri_ / wi_ / stop_pending_ / done_/error_ │
   │   buf = ch_mem<ch_uint<32>, MAX_BURST_LEN>（组缓冲 · store-and-forward）    │
   └────────────────────────────────┬───────────────────────────────────────────┘
                                    ▼
                    down（canonical 主端侧）：每字一笔单拍请求
```

- **`up` 面**：复用共享骨架 `ChDevSlaveCore<AW,IDW,DW,SW,WindowBase,WindowSize>`
  （`ch_dev_slave_core.h`，非 Component 值通道；`make_core_in` / `core.step` / `drive_up_from_core`）。
  本组件只做：地址偏移译码（`rd_sel` / `wr_sel`）、读数据 mux、`CTRL` 写触发、配置寄存器的 `wstrb` 合并写。
- **`down` 面**：7 态 FSM + 组缓冲 `ch_mem` + `ch_reg` 状态；所有 `down` 输出 `valid` 只在其相位为 1
  （**组合上不依赖 `ready`**）。
- **两个面共用的只有 `rst_n`（以及 `up` 写寄存器带来的配置）** —— `up` 请求进度与 `down` 搬运相位互不阻塞。

### 4.2 数据面请求形态（每字一笔 canonical 单拍）

| 通道 | 固定字段 |
|---|---|
| `down.rd_req_*` | `opcode=Get` · `size=2`(4B) · `len=0` · `burst=INCR` · `id=0` · `addr=raddr_r` |
| `down.rd_beat_*`（期望） | `resp==Okay` · `corrupt==0` · `id==0` · `last==1` |
| `down.wr_addr_*` | `opcode=PutFull` · `size=2` · `len=0` · `burst=INCR` · `id=0` · `addr=waddr_r` |
| `down.wr_beat_*` | `data = buf[wi]` · `wstrb = 4'hF` · `last=1` |
| `down.wr_resp_*`（期望） | `resp==Okay` · `corrupt==0` · `id==0` |

`last != 1`（读）、`resp != Okay`（非枚举白名单，含保留码）、`corrupt == 1`、`id != 0` 一律视为**错误 / 协议异常**（见 §4.5）。

### 4.3 搬运算法（store-and-forward 分组）

启动时（`start_fire`）：

```
src_al    = src_r & ~3            // 低 2 位被截掉（不四舍五入）
dst_al    = dst_r & ~3
raddr_r   = src_al
waddr_r   = dst_al
words_rem = w_total = {len_r[31:2]} + (|len_r[1:0])   // ceil(L/4) 字
ri = wi = 0 ; stop_pending_ = 0 ; done = 0 ; error = 0
```

每轮组：

```
g = min(words_rem, MAX_BURST_LEN)          // 组大小（普通计数器比较，不假设 2 的幂）
组读相：g 次  rd_req → rd_beat 握手 → buf[ri] = beat_data ; raddr_r += 4 ; ri++
组写相：g 次  wr_addr → wr_beat → wr_resp 握手 → waddr_r += 4 ; wi++
组结束：words_rem -= g ; 若 words_rem != 0 ⇒ 下一组（回读相） ; 否则完成（done=1）
```

**组内先读齐再写、组间严格串行** ⇒ 任一时刻 `down` 在途请求 ≤ 1（单 outstanding）。
`buf` 是 `ch_mem<ch_uint<32>, MAX_BURST_LEN>`：写相用 `aread(wi)` 读（进入写相前组读已齐，索引是寄存器值 ⇒ 读出稳定）。

举例：`MAX_BURST_LEN=4`、`LENGTH=20`（= 5 字）⇒ 组 1 读 4 字 → 写 4 字，组 2 读 1 字 → 写 1 字；
`down` 上可见事件序列为 `R×4, W×4, R, W`（V10 场景①的 spy 断言）。

### 4.4 控制状态机（7 态）

`dstate_` 编码：`kIdle=0` · `kRdReq=1` · `kRdData=2` · `kRdDrain=3` · `kWrAddr=4` · `kWrData=5` · `kWrResp=6`。

| 状态 | DUT 驱动 | 转移 |
|---|---|---|
| `kIdle` | `rd_beat_ready=1`、`wr_resp_ready=1`（stray 丢弃） | `start_fire` ⇒ `kRdReq` |
| `kRdReq` | `rd_req_valid=1` + payload | `rd_req_ready` 握手 ⇒ `kRdData`（`stop_pending` 时也**保持 valid 直到握手**） |
| `kRdData` | `rd_beat_ready=1` | 正常拍（`Okay`/`!corrupt`/`id==0`/`last==1`）且 `ri+1<g` ⇒ 写 `buf[ri]` 后回 `kRdReq`；且 `ri+1==g` ⇒ `kWrAddr`；`last!=1` ⇒ `kRdDrain`（本组零写）；`last==1` 但 `resp!=Okay`/`corrupt`/`id!=0` ⇒ 直接 `kIdle`（`error=1, done=0`）；`stop_pending` 且该拍正常或末拍 ⇒ `kIdle`（`error=1, done=0`） |
| `kRdDrain` | `rd_beat_ready=1` | 逐拍消费直到 `rd_beat_valid & last==1` 握手 ⇒ `kIdle`（`error=1, done=0`）；不提前退出 |
| `kWrAddr` | `wr_addr_valid=1` + payload | `wr_addr_ready` 握手 ⇒ `kWrData`（`stop_pending` 时也保持 valid 直到握手，之后仍发完对应 `wr_beat` / `wr_resp` 再回 IDLE） |
| `kWrData` | `wr_beat_valid=1`（`buf[wi]`，`wstrb=4'hF`，`last=1`） | `wr_beat_ready` 握手 ⇒ `kWrResp` |
| `kWrResp` | `wr_resp_ready=1` | 正常：`wi+1<g` ⇒ `kWrAddr`；组结束且 `words_rem != g` ⇒ `kRdReq`（下一组）；组结束且是最后一组 ⇒ `kIdle`（`done=1, error=0`）；错误 ⇒ `kIdle`（`error=1, done=0`）；`stop_pending` ⇒ 本拍结清后 `kIdle`（`error=1, done=0`） |

- **`busy = (dstate_ != kIdle)`**（含 `kRdDrain` 等排干期）。
- **`stop` 锁存**：`stop_pending_` 是锁存标志（不是单拍线网）；已拉高的 `valid` 不撤（等握手），未拉高的不再新拉；
  已接受的在途请求**必被消费完**（读排干至 `last=1` / 写收完 `wr_resp`）后才回 IDLE。
- **`stop` 与正常完成同拍 ⇒ `stop` 优先**（`error=1, done=0`）。
- **全相位 `ready` 确定值**：`rd_beat_ready = (kIdle|kRdData|kRdDrain)`；`wr_resp_ready = (kIdle|kWrResp)`；其余为 0。

### 4.5 错误与异常语义

| 场景 | 行为 |
|---|---|
| **读错**（`rd_beat` 任一好拍 `resp!=Okay` / `corrupt==1` / `id!=0`） | **不再发本组后续未发读**；本组**零写**；已接受读响应排干至 `last`（`last!=1` 先转 `kRdDrain`）；之前已完成组保留；不继续下一组；回 IDLE `error=1, done=0, busy=0, irq=1` |
| **写错**（`wr_resp` 非 `Okay` / `corrupt==1` / `id!=0`） | 终止后续写（不再发下一笔 `wr_addr`）；**已写出的字不回滚**（可部分写入，ADR-107 delta）；回 IDLE `error=1, done=0` |
| **`stop`**（busy 时写 `CTRL` bit1，且 `wstrb[0]!=0`） | 排干在途请求后回 IDLE `error=1, done=0`（**不是** `done`） |
| **stray**（IDLE 时收到 `rd_beat_valid`/`wr_resp_valid`） | `ready=1` 握手丢弃；`done/error/irq` **不变** |

### 4.6 复位

- `rst_n == 0` ⇒ 清全部控制态（`dstate_ → kIdle`、全部锁存/计数/`stop_pending`/`done`/`error` 清零）、
  配置寄存器（`SRC/DST/LENGTH`）清零、`down` 全部请求 `valid=0`、`rd_beat_ready=0`、`wr_resp_ready=0`、
  `up` 全 `ready/valid=0`、`irq=0`。
- 组缓冲 `buf`（`ch_mem`）**内容不清**（无复位）——只复位索引与计数（不影响功能：进入写相前组内有效索引必已写过）。
- 复位窗口须与下游 / `MemMappedCore` **共享同一 `rst_n`**（见 §5.3）。

---

## 5. SoC 集成

### 5.1 两种 `down` 挂接拓扑

**(a) 推荐：`down` 经 `MemMappedCore`**（路由到多个从端：RAM / 其他）—— 用库层 cross-view helper 做信号形态转换：

```
MSig  ms_down;   ch::ch_dev::read_msig_from_down<AW,IDW,DW,SW>(ms_down, dma.io().down);
SSig  ss_src, ss_dst;
ch::ch_dev::read_ssig_from_up(ss_src, src_ram.io().up);
ch::ch_dev::read_ssig_from_up(ss_dst, dst_ram.io().up);
std::array<MSig*,1> down_ma = {&ms_down};
std::array<SSig*,2> down_sa = {&ss_src, &ss_dst};
ch::interconnect::MemMappedCore<1, 2, AW, IDW, DW, SW, DownMap>::build(
    down_ma, down_sa, DownMap{}, rst_n);
ch::ch_dev::drive_down_from_msig(dma.io().down, ms_down);
ch::ch_dev::drive_up_from_ssig(ss_src, src_ram.io().up);
ch::ch_dev::drive_up_from_ssig(ss_dst, dst_ram.io().up);
```

`down` 是**普通系统绝对地址**（不受 `WindowBase` 限制）⇒ `SRC_ADDR`/`DST_ADDR` 写的是下游路由窗口里的真实地址。
路由未命中（或窗口配成 `kErr`）⇒ 下游回 `DecErr` ⇒ 按 §4.5「读错/写错」处理（`error=1`）。

**(b) 直连**（仅测试 harness 或单从端场景）：直接逐字段 `<<=` 驱动 `down` 的输入面。

完整可编译示例见 [`tests/test_ch_dev_dma.cpp`](../../../tests/test_ch_dev_dma.cpp)（`DmaCoreHarness` = 拓扑 a；
直连拓扑同文件另一用例）与 [`tests/test_ch_verif_dma_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp)
（Driver 绑 `up` + Responder 绑 `down` 的整链场景）。

### 5.2 `up`（MMIO）接入

`up` 是 canonical 从端，接入方式与其余 `ch-dev` IP 相同：

- **canonical 主端**（如 SoC 内部互联 / `MemMappedCore`）：`read_ssig_from_up(ss_up, dma.io().up)`
  把 `up` 的应答面读进 `SSig`，`MemMappedCore` 的路由表里登记 DMA 窗口，再用
  `drive_up_from_ssig(ss_up, dma.io().up)` 回驱输入面。
- **AXI4-Lite 等协议总线**：在**装配层**（examples / SoC）经 L2 适配器（如
  `interconnect/proto/axi4_lite/axi4_lite_adapter.h` 的 `Axi4LiteAdapter` + `MemMappedCore`）
  转到 canonical `up` ⇒ 见 [`examples/ch-dev/tests/test_periph_assembly_axi.cpp`](../../../examples/ch-dev/tests/test_periph_assembly_axi.cpp)
  （同型装配链路；`ch-dev` 库内**不得** include `interconnect/proto/**`）。

窗口 `WindowBase`/`WindowSize` 必须与你在路由表 / 地址映射里登记的 MMIO 段**一致**（`offset = addr - WindowBase`）。

### 5.3 共享约束（集成时 MUST 遵守）

| 约束 | 说明 |
|---|---|
| **共享 `rst_n`** | `ChDma` 与 `MemMappedCore`、下游从端用**同一** `rst_n` 信号（同一复位窗口）。中途复位后两侧一起归零，才可重启无陈旧响应 |
| **单 outstanding** | `down` 逐字串行；下游从端可以按单 outstanding 设计（`ChMemMappedRamSlave` 即满足） |
| **地址对齐** | `SRC_ADDR` / `DST_ADDR` 低 2 位在 start 时被截掉（`& ~3`），不会自动四舍五入；如需按字节精确长度用 `LENGTH` |
| **窗口几何** | `WindowBase` 按 `WindowSize` 对齐、`WindowSize` 是 2 的幂，且 `WindowSize >= 0x14`（实际一般用 4KB） |
| **`irq`** | 电平信号 `done | error`；下一次成功 `start` 会清两者 ⇒ `irq` 随之拉低（中断控制器用 level 型） |
| **别做的** | 不要把 `MemMappedCore` / 路由塞进 `ChDma`；不要在 `ch-dev` 内写 SoC 基址字面量；`up` 与 `down` 不要混接同一信号 |

### 5.4 最小实例化骨架

```cpp
#include "ch-dev/peripherals/ch_dma.h"
#include "ch-dev/ch_dev_slave_core.h"
#include "interconnect/core/mem_mapped_core.h"
#include "ch-dev/ch_mem_mapped_ram_slave.h"

using Dma    = ch::ch_dev::ChDma<32, 4, 32, 4, 4, 0x1000'0000ull, 0x1000>;
using SrcRam = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 1024, 0x2000'0000ull, 0x1000>;
using DstRam = ch::ch_dev::ChMemMappedRamSlave<32, 4, 32, 4, 1024, 0x3000'0000ull, 0x1000>;

class MySoc : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::interconnect::canonical::MemMappedMasterPorts<32, 4, 32, 4> up{"up_"};
         ch_out<ch_bool> irq{"irq"};)
    MySoc(ch::Component *parent = nullptr, const std::string &name = "my_soc")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<Dma>    dma{"dma"};     // ch_module 只能在 describe() 内
        ch::ch_module<SrcRam> src{"src_ram"};
        ch::ch_module<DstRam> dst{"dst_ram"};
        dma.io().rst_n <<= io().rst_n;        // 共享 rst_n
        src.io().rst_n <<= io().rst_n;
        dst.io().rst_n <<= io().rst_n;
        io().irq <<= dma.io().irq;
        // … 接 up（§5.2）与 down（§5.1 a）…
    }
};
```

---

## 6. 软件使用流程（MMIO）

寄存器偏移相对 `WindowBase`（例：`WindowBase=0x1000_0000` ⇒ `CTRL` 在 `0x1000_0000`）。

**一次搬运**：

1. 写 `SRC_ADDR`（源字节地址）、`DST_ADDR`（目标字节地址）、`LENGTH`（字节数，`0` 表示不启动）
2. 写 `CTRL = 0x1`（bit0 start；**写需要带 byte0 的 strobe**，即常规 32 位写 `wstrb=0xF`）
   —— 仅在 `busy==0` 且 `LENGTH != 0` 时生效；同时清 `done`/`error` 粘滞位
3. 等待完成：轮询 `STATUS` 直到 `busy==0`（bit0），或等 `irq` 拉高（bit3）
   - `STATUS == 0xA` ⇒ `done=1, error=0, irq=1`（正常完成）
   - `STATUS == 0xC` ⇒ `error=1, done=0, irq=1`（读错 / 写错 / 被 `stop` 排干）
4. 下一次搬运直接回到第 1 步（新的 `start` 会清粘滞位）；若需要中途取消见下

**中途停止**：写入 `CTRL = 0x2`（bit1 stop；同样需 `wstrb[0]`）⇒ `busy` 保持 1 直到在途请求排干完
→ 回 IDLE 时 `error=1, done=0`。**排干期间不要假设立刻停**（已有拉高的 `valid` 会等握手、已接受请求要消费完）。

**几点注意**：

- `STATUS` 是**读请求接受拍的快照**：连续轮询时看到的值对应那一次读的时刻，不影响下一次读。
- `done`/`error` 粘滞到下一次 `start` 才清（或 `rst_n`）；`stop` 结束后也是 `error=1`。
- 写 `SRC/DST/LENGTH` 在 `busy` 期间不影响当前事务（只对下一次 start 生效）。
- `LENGTH` 低 2 位参与计算：`words = ceil(LENGTH/4)`；地址低 2 位被截掉（4B 对齐执行）。
- `LENGTH` 若误写 0：`start` 被忽略（状态不变，不清粘滞位）。

---

## 7. 限制与已知 delta

- **不做（ADR-107 D6，列后续泛化）**：`len>0` 多拍 / `len=0` 读多 outstanding 流水 / 窄读窄写 / 多 outstanding /
  任意 `DW` / scatter-gather / 描述符链 / 多通道 / `MAX_BURST_LEN>16` / 通用双面设备框架 / 内嵌 Core。
  后续泛化候选已登记在 `.rddf/improvement-suggestions.md`（`dma-generic-transfer-extensions-2027-01`）。
- **写错可部分写入**（delta）：写到第 k 字才收到错误响应 ⇒ 前 k 字已写不回滚。
- **读错零写（本组）**：出错组一个目标字都不写（之前完成的组保留）。
- **吞吐**：store-and-forward + 单 outstanding ⇒ 读 4 拍 + 写 4 拍串行；`MAX_BURST_LEN` 越大组越大（延迟/缓冲权衡）。
- **寄存器映射 delta（相对旧 `AxiDmaLiteRegs`）**：逐字保留旧偏移/语义，仅两项已签批修复 ——
  `CTRL` 写触发要求 `wstrb[0]==1`；`stop` 改排干语义；另有 `LENGTH` 顶端值不回绕计数（详见
  [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-dma-2027-01/design.md) 的「delta 表」）。
- **SoC 现状**：`examples/riscv-full-soc` / `stream-full-soc` 仍接旧 `AxiDma*`；迁移与旧头退役是后续 change
  （已登记 backlog `dma-soc-cutover-and-legacy-retirement-2027-01`）。

---

## 8. 验证与参考

| 内容 | 位置 |
|---|---|
| 行为契约（capability） | [`openspec/specs/ch-dev-dma/spec.md`](../../../openspec/specs/ch-dev-dma/spec.md) |
| 决策（ADR-107 · Accepted） | [`docs/adr/ADR-107-dma-successor-ip.md`](../../adr/ADR-107-dma-successor-ip.md) |
| 事前冻结语义 / delta 表 | [`design.md`](../../../openspec/changes/archive/2027-01-02-ch-dev-dma-2027-01/design.md) |
| 端口 / 寄存器速查 | [`include/ch-dev/AGENTS.md`](../../../include/ch-dev/AGENTS.md)「双面 DMA IP」节 |
| 寄存器行为 / 数据面 / 状态机判据 | `tests/test_ch_dev_dma_up.cpp` · `tests/test_ch_dev_dma_engine.cpp` · `tests/test_ch_dev_dma_guards.cpp` |
| 装配级（Core / 直连两拓扑 + emit/lint） | [`tests/test_ch_dev_dma.cpp`](../../../tests/test_ch_dev_dma.cpp) |
| ch-verif 三场景 | [`examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`](../../../examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp) |
| 验收报告 | `.rddf/reviews/ch-dev-dma-2027-01-verify.md` |

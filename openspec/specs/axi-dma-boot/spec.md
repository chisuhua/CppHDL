# axi-dma-boot Specification

## Purpose
定义 CppHDL 中 **DMA boot 链路**的语义契约：DMA 引擎（`AxiDma`）的地址 / burst 切分与
完成状态语义、它的 AXI4-Lite 寄存器外壳（`AxiDmaLiteRegs`）的寄存器映射与从口形态，
以及「DMA 把镜像搬进指令 TCM 后**核能真实取到并执行**」这一端到端闭环。

这条链路的三种错法都是**静默**的：burst 地址步进错 ⇒ 搬进 TCM 的是错位镜像；
寄存器外壳的地址译码错 ⇒ MMIO 写被吞、状态读恒 0（DMA 永不启动，且**零报错**）；
boot 时序错 ⇒ 核取到的仍是初值镜像残留。因此本 capability 把它们写成可验证的
Requirement，并要求判据用手推期望值（禁抄仿真输出）。

适用对象：

- `include/axi4/peripherals/axi_dma.h` 的 `AxiDma`（AXI4 读 + AXI4 写双通道搬运引擎）
- `include/axi4/peripherals/axi_dma_lite_regs.h` 的 `AxiDmaLiteRegs`（AXI4-Lite 寄存器从口）
- `examples/riscv-full-soc/` 的 SoC 装配（CPU → 互联 → DMA 寄存器 → DMA → I-TCM 从口）
- 判据用例：`tests/test_axi_dma.cpp` · `tests/test_axi_dma_lite_regs.cpp` ·
  `examples/riscv-full-soc/tests/test_dma_boot.cpp`

## Requirements

### Requirement: `AxiDma` 的地址与 burst 切分 MUST 与配置一致

`AxiDma` 在 `reg_start` 被接受的那一拍 MUST 用**当拍**的 `reg_src_addr` / `reg_dst_addr` 装载内部地址
（MUST NOT 使用寄存器的旧值），且：

- 单次 burst 的字数 MUST ≤ `MAX_BURST_LEN`（`arlen` / `awlen` ≤ `MAX_BURST_LEN-1`）；
- 多 burst 时第 k 笔 burst 的地址 MUST = 起始地址 + **前 k 笔实际搬运的字节数**（不是固定步长）；
- `arvalid` MUST 只在读地址相位为高、`awvalid` 只在写地址相位、`wvalid` 只在写数据相位
  ⇒ MUST NOT 出现「地址被驱成 0 却仍 `valid`」的幻影请求。

#### Scenario: 单 burst 的地址与参数

- **WHEN** 空闲态给出 `reg_src_addr` / `reg_dst_addr` / `reg_length` 并拉高一拍 `reg_start`
- **THEN** 首个 `araddr` MUST 是 `reg_src_addr` 的 `NUM_BYTES` 对齐值
- **AND** `arlen` / `arsize` / `arburst` MUST 与 `reg_length` 推导出的值一致
- **AND** 写侧 `awaddr` MUST 是 `reg_dst_addr` 对齐值，`wdata` 序列 MUST 等于读回的数据序列

#### Scenario: 长度跨多个 burst 时的切分与地址步进

- **WHEN** `reg_length` > `MAX_BURST_LEN * NUM_BYTES`
- **THEN** 每笔 burst 的 `len` MUST ≤ `MAX_BURST_LEN-1`
- **AND** 第 k 笔 burst 的地址 MUST = 起始地址 + 前 k 笔实际搬运字节数

### Requirement: `AxiDma` 的完成与状态语义 MUST 可判

- 事务完成（或出错 / `reg_stop`）后 FSM MUST 回到空闲态，MUST NOT 停在还需下游再回一次响应的状态；
- `status_busy` = 事务进行中；`status_done` / `status_error` MUST 是**粘滞位**（下一次 `reg_start` 清零）；
- `irq` MUST 反映 `(done | error)`；
- `rst_n`（低有效 · 时钟沿生效）⇒ FSM 与内部寄存器 MUST 回复位值，且复位后 MUST 能再启动完整事务。

#### Scenario: 同一实例可连续做第二次事务

- **WHEN** 第一次事务完成后再次拉高 `reg_start`（`reg_*` 换成新值）
- **THEN** 第二次事务 MUST 使用**新的** `reg_src_addr` / `reg_dst_addr`
- **AND** `status_done` MUST 在第二次 `reg_start` 时被清零
- **AND** 事务完成后 `status_busy` MUST 为 0

#### Scenario: 复位后重新启动

- **WHEN** 事务中途 `rst_n` 被拉低并经至少 1 个时钟沿
- **THEN** `status_busy` / `status_done` / `status_error` MUST 全为 0
- **AND** 释放后 MUST 能启动一次完整事务

### Requirement: `AxiDma` 的读错误 MUST 不污染目标

读数据相位的 `rresp` 为 `SLVERR` / `DECERR` 时，`status_error` MUST 置位，
且 MUST NOT 把出错数据写进 `reg_dst_addr` 指向的目标（写侧 MUST 被抑制）。

#### Scenario: 读错误时目标未被写

- **WHEN** 读数据相位返回非 OKAY
- **THEN** `status_error` MUST 为 1
- **AND** 目标侧 MUST NOT 收到对应写数据

### Requirement: `AxiDmaLiteRegs` 的寄存器映射 MUST 按下表实现

`AxiDmaLiteRegs` MUST 按下列偏移实现寄存器映射（偏移相对 `s6` 窗口基址）：

| 偏移 | 名字 | 写 | 读 |
|---|---|---|---|
| `0x00` | `CTRL` | bit0 start（单拍脉冲）· bit1 stop（单拍脉冲）· 其余忽略 | 恒 0 |
| `0x04` | `STATUS` | 无副作用 | `{27'b0, irq, error, done, busy}` |
| `0x08` | `SRC_ADDR` | 32 位（按 `wstrb`） | 最近写入值 |
| `0x0C` | `DST_ADDR` | 32 位（按 `wstrb`） | 最近写入值 |
| `0x10` | `LENGTH` | 32 位（按 `wstrb`） | 最近写入值 |
| `0x14`–`0x1F` | — | DECERR · 无副作用 | DECERR |

#### Scenario: 写控制寄存器产生单拍启动脉冲

- **WHEN** 主机向偏移 `0x00` 写 `0x1`
- **THEN** `AxiDma.reg_start` MUST 恰好在**一个时钟周期**为高
- **AND** 再读 `0x00` MUST 返回 0

#### Scenario: 状态位可被判据读出

- **WHEN** DMA 处于传输中 / 成功完成 / 出错
- **THEN** `STATUS` 的 `busy` / `done` / `error` 位 MUST 分别反映该状态
- **AND** 写入 `STATUS` MUST NOT 改变任何状态

### Requirement: `AxiDmaLiteRegs` MUST 满足通用 AXI4-Lite 从口形态

`AxiDmaLiteRegs` MUST 满足 `axi-slave-conformance` 的通用形态：AW 与 W **相位分离** ·
地址在握手时**锁存** · `bvalid` / `rvalid` **保持到** `bready` / `rready` · `rst_n` 低有效且
全部状态寄存器带复位 pattern · 未映射地址回 **DECERR**。

- 地址译码 MUST 按**窗口内偏移**判定（`addr & (段大小 − 1)`）：上游互联**不剥离基址**
  ⇒ ⇒ 从设备看到的是**全局地址** ⇒ ⇒ 同一从设备在**任意 4 KiB 对齐基址**下 MUST 命中同一组偏移。
  ⚠️ MUST NOT 用**整条地址**与偏移全等比较 —— 那会让**所有**事务被判成未映射
  （2026-12-02 由 DMA boot 的端到端用例暴露：MMIO 写被吞、状态读恒 0）。

#### Scenario: 基址非 0 时寄存器仍可访问

- **WHEN** 主机以 `kDma.base + 0x08` 写 `SRC_ADDR`，再以同一地址读
- **THEN** 写 MUST 命中 `SRC_ADDR`（`bresp = OKAY`）· 读 MUST 返回最近写入值
- **AND** 以 `kDma.base + 0x20` 访问 MUST 回 **DECERR**（段内偏移比较 ⇒ `0x20` **不**别名到 `0x00`）

#### Scenario: 未映射偏移返回 DECERR 且不改任何寄存器

- **WHEN** 主机读写偏移 `0x14`~`0x1F`
- **THEN** `bresp` / `rresp` MUST 为 `DECERR`
- **AND** 任何寄存器 MUST NOT 被改变

### Requirement: DMA boot 链 MUST 让装载后的指令被核真实取到

SoC MUST 提供运行期装载路径：CPU 经 MMIO 配置 `AxiDmaLiteRegs`，DMA 把镜像写进 **I-TCM**，
随后核从 I-TCM 取指执行装载后的指令。

- MUST 与初值装载（`ch_mem::init_data`）和 `prog_*` 后门**并存**且不夺权（装载期 DMA 的写被背压）；
- DMA 的数据面 MUST 以 **I-TCM** 为**目标**（**拓扑不限**：直连 I-TCM 从口，或经 SoC 级 full 互连
  路由到 I-TCM）⇒ ⇒ **决策面 = 目标是谁**，不是「走哪条线」；
- DMA 的读源 MUST 是 I-TCM **之外**的存储。

#### Scenario: 一级固件配置 DMA 后二级镜像被搬进 I-TCM

- **WHEN** 一级固件依次写 `SRC_ADDR` / `DST_ADDR` / `LENGTH`，再写 `CTRL.start`
- **THEN** DMA MUST 把源存储的 `LENGTH` 字节写到 I-TCM 的 `DST_ADDR`
- **AND** 完成后 `STATUS.done` MUST 为 1

#### Scenario: 核取到并执行装载后的指令

- **WHEN** 一级固件在 `done` 之后跳转到二级镜像入口
- **THEN** 核 MUST 取到**二级镜像**的指令（不是初值镜像残留）
- **AND** 二级镜像的写回 / store 事件 MUST 等于**手推值**

#### Scenario: DMA 的写目标 MUST 是 I-TCM（不论拓扑）

- **WHEN** DMA 完成一笔写事务
- **THEN** 被写入的存储 MUST 是 **I-TCM**（`DST_ADDR` 落在 I-TCM 窗口内）
- **AND** MUST NOT 写入任何其它存储（I-TCM 之外的存储 MUST 内容不变）
- **AND** 该性质 MUST 在「直连」与「经互连」两种拓扑下**都**成立

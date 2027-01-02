# ch-dev-dma Specification

## Purpose

定义 DMA 继任 IP **`ChDma`**（`include/ch-dev/peripherals/ch_dma.h` · namespace `ch::ch_dev` · ADR-107）的 canonical 双面设备契约 —— 单个组件同时拥有 canonical 从端 `up`（MMIO 寄存器面）与 canonical 主端 `down`（数据面），寄存器与功能逻辑同属 DMA 本体。

- **覆盖**：① **单组件双面形态**（`__io` 封闭清单 `{up, down, rst_n, irq}`、无 `ChMemMappedRegBlock` 子实例 / 无 AXI4 端口面 / 无裸线控制面、`up` 绝对字节地址 + 窗口约束仅作用于 `up`、`ch-dev` 内无 SoC 专属基址字面量）⇒ ⇒ ② **模板守卫与 MMIO 寄存器语义**（`static_assert` 守卫 `AW==32` / `DW==32&&SW==4` / `MAX_BURST_LEN∈[1,16]` / `IDW>=1` / 窗口 pow2 对齐、`CTRL/STATUS/SRC_ADDR/DST_ADDR/LENGTH` 逐字保留旧映射与 `wstrb` 语义、错误分层回保持型 `SlaveErr`）⇒ ⇒ ③ **canonical 单拍主端数据面**（单拍 `len==0` 请求 + 内部分组 store-and-forward、读错不写目标、状态粘滞、`irq=done|error`、复位与 `stop` 排干）⇒ ⇒ ④ **ch-verif 驱动场景与登记闭合**（三场景：搬运闭环 / `down` 源读错 / `stop` 排干）。
- **为什么存在**：DMA 是含主端数据面的双面设备，不属从端设备库（ADR-099 D4 范围扩展为「片上设备库」），且旧 `AxiDma`（AXI4 Full 主端）+ `AxiDmaLiteRegs`（裸线控制面）两组件形态把寄存器与功能逻辑拆离 ⇒ 收敛为单个协议无关 IP，沿用 canonical 家族口径。
- **边界**：本 capability **只管** `ChDma` 自身的形态、寄存器与搬运语义；**不**管辖旧 `AxiDma*` 的物理退役（另立退役 ADR + 独立移除 change）⇒ **不**管辖 SoC 示例迁移 ⇒ **不**管辖 `len>0` 多拍 / 窄读写 / 多 outstanding / scatter-gather / 多通道等后续扩展项。

## Requirements

### Requirement: DMA 继任 IP MUST 为单组件双面 canonical 设备（寄存器与数据面同体）

DMA 继任 IP MUST 落 `include/ch-dev/peripherals/ch_dma.h`，组件类 MUST 为 `ChDma`
（namespace `ch::ch_dev`）。**一个 IP = 一个组件 = 一个 MMIO 窗口 + 一个主端数据面**：
组件 MUST 同时含 canonical 从端 `up` = `MemMappedMasterPorts<AW,IDW,DW,SW>`、canonical 主端
`down` = `MemMappedSlavePorts<AW,IDW,DW,SW>`、根级 `ch_in<ch_bool> rst_n`、根级
`ch_out<ch_bool> irq`；`__io` 成员集合 MUST 精确等于 {`up`, `down`, `rst_n`, `irq`}。
组件 MUST NOT 内含 `ChMemMappedRegBlock` 类型名/子实例、MUST NOT 暴露 AXI4 端口面、
MUST NOT 出现 `reg_*` / `status_*` 裸线控制面、MUST NOT include 旧 `axi_dma*.h`。
`up` 地址 MUST 为绝对字节地址（`offset = addr - WindowBase`）；`WindowBase`/`WindowSize`
仅约束 `up`；`down` 为普通系统绝对地址。`ch-dev` 内 MUST NOT 出现 SoC 专属基址字面量。

#### Scenario: 端口封闭清单与双面同体

- **WHEN** 静态检查 `ChDma` 的 `__io` 成员集合与依赖
- **THEN** 成员集合 MUST 精确等于 {`up`, `down`, `rst_n`, `irq`}
- **AND** 出现 `ChMemMappedRegBlock` / AXI4 端口 / `reg_*` / `status_*` 裸线 / `axi4/**` include / SoC 基址字面量 MUST 判红

#### Scenario: up 与 down 独立（搬运期间 MMIO 照常完成）

- **WHEN** DMA 处于 busy 搬运期间，主端经 `up` 发起合法 MMIO 读写
- **THEN** `up` 的读写请求 MUST 按单 outstanding 契约完成（不被 `down` 搬运阻塞到无响应）
- **AND** `down` 在途请求数 MUST 保持 `0 ≤ 在途 ≤ 1`

### Requirement: DMA 模板守卫与 MMIO 寄存器语义 MUST 受静态约束并保持旧映射

`ChDma` MUST 以类作用域 `static_assert` 拒绝非法模板参数：`AW==32`、`DW==32 && SW==4`、
`MAX_BURST_LEN ∈ [1,16]`（1/3/16 合法）、`IDW>=1`、窗口 pow2/对齐/不越 AW、寄存器表
`offset+4<=WindowSize`。寄存器映射 MUST 保留旧语义：`0x00 CTRL`（写触发 bit0=start / bit1=stop，
`wstrb[0]==1` 才生效，读恒 0）、`0x04 STATUS` RO（`{27'b0, irq, error, done, busy}`，
`irq=done|error`）、`0x08 SRC_ADDR` / `0x0C DST_ADDR` / `0x10 LENGTH`（32 位 RW 按 `wstrb`）。
未命中/窗口外/未对齐 MUST 回保持型 `SlaveErr` 且禁低位截断别名。

#### Scenario: CTRL 写触发与按态互斥

- **WHEN** 在 IDLE（含 done=1 空闲）写入 `CTRL` 且 `wstrb[0]==1` 同时给出 bit0/bit1
- **THEN** 只取 start（锁存 SRC/DST/LENGTH 并清 done/error）
- **AND** 在 busy 写入 stop 时只取 stop（进入 stop_pending 排干）
- **AND** `wstrb[0]==0` 或非 byte0 道写 MUST NOT 触发任何 start/stop 副作用

#### Scenario: STATUS 快照与 RO 写

- **WHEN** `rd_req` 握手后但响应被反压期间 DMA 完成或出错
- **THEN** 本次读 MUST 返回握手拍快照值（不提前暴露新状态）
- **AND** 释放反压后下一次读 MUST 看到新状态
- **AND** 对 STATUS 写入 MUST 返回 `Okay` 且不改值

### Requirement: DMA 主端数据面 MUST 使用 canonical 单拍请求并按分组 store-and-forward 搬运

`down` 主端 MUST 只发 canonical 单拍请求：每笔 `opcode ∈ {Get, PutFull}`、`size==2`、`len==0`、
`burst==kBurstIncr`、写 `wstrb==4'hF`、`last==1`、`id==0`。`MAX_BURST_LEN` MUST 仅作为内部
store-and-forward 分组深度：组内先读齐再写、组间串行；任意时刻 `down` 在途请求 `0 ≤ 在途 ≤ 1`。
读错误 MUST 不再发本组后续未发读、本组零写、已接受读响应排干至 `last`，最终 `error=1`/`done=0`；
写错误 MUST 终止后续写且已写字不回滚。`stop_pending` MUST 排干已发出请求响应而不撤已拉高
valid、不丢已接受响应，最终回 IDLE 且 `error=1`/`done=0`。

#### Scenario: 读错本组零写并排干

- **WHEN** 某组读请求返回错误响应（或 corrupt/异常 last/id）
- **THEN** 控制器 MUST 不再发本组后续未发读，MUST 不发本组任何写
- **AND** 已接受读响应 MUST 被排干至 `last`
- **AND** 前面已完成组的数据 MUST 保留；最终 `STATUS==error|irq`（busy=0,done=0）

#### Scenario: stop 排干不丢已接受响应

- **WHEN** busy 期间写 CTRL.stop 且存在已发出未完成的 `down` 请求
- **THEN** `rd_req_valid`/`wr_*_valid` MUST 保持直到对应握手完成（不得撤销已拉高 valid）
- **AND** 排干期间 `STATUS.busy==1`，排干完成后回 IDLE 且 `error=1`/`done=0`/`irq=1`
- **AND** 已接受请求响应 MUST 被消费，不得遗留到下一次搬运

### Requirement: DMA MUST 提供 ch-verif 驱动场景与登记闭合

DMA MUST 提供 `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（双后端、`MemMappedDriver` 绑 `up` +
`MemMappedResponder` 绑 `down` 同实例、单 Scheduler），覆盖搬运闭环、`down` 源读错、`stop` 排干三场景；
`.rddf/checks/ch-verif-coverage.tsv` MUST 登记 `kind=baseline` 的 `up`/`down` 行与 excluded `irq,rst_n` 行并同批原子落地。
字段契约/输入端口必需登记/example-only/ODR/锚点/护栏 MUST 按 ADR-107 V7/V8/V10 闭合。

#### Scenario: DMA ch-verif 三场景闭环

- **WHEN** 运行 `test_ch_verif_dma_scenario`
- **THEN** 搬运闭环场景 MUST 观察到 `R×4,W×4,R,W`（`MBL=4,LENGTH=20`）且 `STATUS==0xA`、`irq==1`
- **AND** 读错场景 MUST 观察到读向量 `[src+0,src+4]`、写握手 `==0`、`STATUS==0xC`
- **AND** stop 排干场景 MUST 观察到排干中 `STATUS==0x01` 且释放后读握手 `==1`、写握手 `==0`、终态 `STATUS==0xC`

# rv32i-full-memory-bus Specification

## Purpose

规定 **full 线核复合体的对外内存总线面契约**：核 MUST 把访存路径暴露为**两组 AXI4-full 主口**
（D 侧 **22** 根 · 无 ID 无 B 通道；I 侧 **29** 根 · 含 ID），且核 MUST **不再持有任何 TCM**
（I-TCM / D-TCM 归 SoC 级）⇒ ⇒ 换内存 MUST 只改 **SoC 侧装配**，不改核内部。

本 capability 只约束**核与内存总线之间的边界**（端口集合与方向 / ID 面的有无 / 换内存后行为
**逐字不变**），不规定 SoC 侧窗口表的数值（那由库层地址表 `rv32i_mem_map.h` 派生），
也不规定从设备的实现（那由各从设备自己的 capability 规定）。

## Requirements

### Requirement: full 核 MUST 把内存访问路径暴露为**对外的 AXI4-full 主口**

`riscv_full::Rv32iFullCoreTop` MUST 把核内的访存路径暴露为**两组 AXI4-full 主口**：

- **D 侧主口 = 22 根**（前缀 `d_`）：`AR` 6 根 + `R` 5 根 + `AW` 6 根 + `W` 5 根。
- **I 侧主口 = 29 根**（前缀 `i_`）：`AR` 7 根 + `R` 6 根 + `AW` 7 根 + `W` 5 根 + `B` 4 根
  ⇒ ⇒ **含 4 位 ID**（该面是**共口 mux 的 s 面** ⇒ 取指与 DMA 写共用 ⇒ 由 mux 单事务串行化）。
- 新增端口 MUST **全部具名**（标识符 == 显式名字串）⇒ ⇒ 端口命名棘轮 MUST 报 **0** 条新增债。

#### Scenario: 两组主口齐全且信号集正确

- **WHEN** 解析核的 `__io`
- **THEN** MUST 有 **22** 根 `d_*`（`araddr`/`arlen`/`arsize`/`arburst`/`arvalid`/`arready` ·
  `rdata`/`rresp`/`rlast`/`rvalid`/`rready` · `awaddr`/`awlen`/`awsize`/`awburst`/`awvalid`/`awready` ·
  `wdata`/`wstrb`/`wlast`/`wvalid`/`wready`）与 **29** 根 `i_*`
- **AND** D 侧 MUST NOT 出现 `awid` / `arid` / `wid` / `bid` / `bresp` / `bvalid` / `bready`
  （D-L1 是 **write-through** ⇒ 不等写响应）
- **AND** I 侧 MUST 出现 `awid` / `arid` / `rid` / `bid`（**各 4 位**）· 且 MUST NOT 出现 `wid`
  （核 I 侧 = 共口 mux 的 **s 面**，**不带 W 数据 ID** ⇒ 互连侧 `m1_wid` MUST tie 0）

#### Scenario: 端口命名棘轮零新增债

- **WHEN** 运行端口命名护栏
- **THEN** 新增的 51 根端口 MUST **全部**在豁免表之外（皆具名）
- **AND** 豁免表 MUST NOT 新增条目

### Requirement: full 核 MUST **不再持有任何 TCM**，且端口面 MUST 为 117

核的 TCM MUST 归 **SoC 级**（TCM 是 SoC 的从口件，不是核的子件）：

- 核的 `describe()` MUST NOT 出现 I-TCM / D-TCM 的存储件与 `TcmAxiSlave` 从口。
- 核 MUST 仍存在 `pipeline` / `icache` / 共口 mux / `dcache` / MMIO master（**零功能删减**）。
- 核的产品端口面 MUST 从 **69** 变为 **117**（框架 2 + 核自有 **115**）。
- 核 MUST **不再**拥有 `prog_we` / `prog_addr` / `prog_data`（TCM 移走后核内无装载目标）。

#### Scenario: 核的组成里没有 TCM

- **WHEN** 检查 `Rv32iFullCoreTop` 的 `describe()`
- **THEN** MUST NOT 出现 I-TCM / D-TCM 的存储件与 `TcmAxiSlave` 从口
- **AND** MUST 仍存在 `pipeline` / `icache` / 共口 mux / `dcache` / MMIO master

#### Scenario: 端口面为 117 且三方逐字一致

- **WHEN** 解析核的 `__io`
- **THEN** 端口总数 MUST 为 **117**（框架 2 + 核自有 115）
- **AND** MUST NOT 有 `prog_we` / `prog_addr` / `prog_data`
- **AND** 端口契约表 · per-line 快照 · 护栏期望表 MUST **三方逐字一致**

### Requirement: 核的内存路径 MUST 可被 SoC 侧的**互连**替换，且行为**逐字不变**

把核的 D 侧 / I 侧访问从「核内直连 TCM」改成「经 SoC 级 AXI4-full 互连」MUST **不改变**任何
可观测行为：

- 互连 MUST 是**组合路由**（不引入额外拍）⇒ ⇒ 访存的**拍数** MUST 与改路径前一致。
- 固件在改路径前后的 **store 事件次数** / **写回事件次数** / **取指地址序列** / **TCM 内容**
  MUST **逐项相等**。
- 期望值 MUST **手推**（MUST NOT 抄仿真输出）⇒ ⇒ 判据 MUST 同时含「**相对**（改前 == 改后）」
  与「**绝对**（手推值）」两条。
- 改路径**不得**引入新的未驱动端口（未接线的输入端口读到未定义值 ⇒ ⇒ 行为破坏）。

#### Scenario: 改路径后的事件计数与内容不变

- **WHEN** 同一固件分别在「核内直连」与「经互连」两种装配下运行
- **THEN** `store_count` / `writeback_count` MUST 逐项相等
- **AND** 取指地址序列 MUST 逐拍相等
- **AND** I-TCM 与 D-TCM 的内容 MUST 逐字相等

#### Scenario: 未映射地址 MUST 回 DECERR 而不是挂死

- **WHEN** D 侧访问一个**不在**互连窗口表内的地址（例如 MMIO 段地址）
- **THEN** MUST **收到**响应且 `rresp` MUST 为 **DECERR**
- **AND** D-TCM 内容 MUST 不变

#### Scenario: D 侧无 ID 时互连面 MUST 显式补齐

- **WHEN** 核的 D 侧主口（无 ID）接到互连的 master 面（有 ID）
- **THEN** 该面的 `awid` / `arid` MUST 被 tie 为 **0**
- **AND** 该面的 `bready` MUST 被 tie 为 **1**（否则从口的写响应永不被消费 ⇒ 写通道挂死）

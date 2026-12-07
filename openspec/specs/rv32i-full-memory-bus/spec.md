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

### Requirement: L2 MUST 挂在 SoC 级互连的从口上、**DRAM MUST 私有于 L2**，且 MUST NOT 改核的内部组成

full 线的**多级内存层次** MUST 完全落在 **SoC 级**：核 MUST 保持**零 TCM**且**端口面不变**
⇒ ⇒ L2 MUST 作为**互连的一个从口**（`s3`）· DRAM MUST **私有于 L2**（**不占**互连从口）
⇒ ⇒ 地址视图**单一**（同一地址既读又写 · **不得**做别名视图）
⇒ ⇒ 「换内存」 MUST 只改 **SoC 侧装配**， MUST NOT 要求改核。

#### Scenario: 挂 L2 / DRAM 时核零改动

- **WHEN** SoC 侧新增 L2 与 DRAM 从设备
- **THEN** 核的产品端口面 MUST **逐字不变**
  （MUST 仍是「框架 2 + 核自有 115」的既定值）
- **AND** 核 MUST NOT 持有任何 TCM 实例
- **AND** 既有判据的期望值 MUST **逐字未变**且仍绿

#### Scenario: L2 MUST 是 write-through

- **WHEN** 一次写经 L2
- **THEN** 该写 MUST 在**下一级**（DRAM）可见
- **AND** L2 MUST **不持 dirty line** ⇒ ⇒ 因此 MUST NOT 引入任何一致性协议
- **AND** **副本新鲜度**：一次写 MUST 使 L2 中该行的副本**同步更新或作废**
  （MUST NOT 留下「clean 但陈旧」的行）⇒ ⇒ 「无 dirty 协议」只指**无 dirty 状态驱动的协议**，
  **不是**「无副本新鲜度义务」⇒ ⇒ **只转发、不动副本**是**错误的 write-through 读法**
- **AND** 写 MUST 使 DRAM 侧收到**同址同值**写（覆盖 **AW/W 异拍**这一生产形态 ⇒ 地址来源 MUST 为锁存的 AW 偏移）；
  **写后同址读回** MUST 返回**新值**

#### Scenario: 单 outstanding = **接受互斥**（同拍至多一笔）

- **WHEN** 上游在 `busy=0` 的拍上同拍给出 `aw_valid` 与 `ar_valid`
- **THEN** `aw_ready` 与 `ar_ready` MUST NOT 同拍为高（至多接受一笔上游事务）
- **AND** 「响应一一对应」是**必要非充分**条件 —— 接受互斥 + 数据通路 MUST NOT 隐式丢弃并发事务
- **AND** 若未来改为多 outstanding（私有 ID 空间）⇒ 数据通路 MUST 在并发下仍正确
  （MUST NOT 靠「写优先」mux 静默丢弃填充拍）
- **AND** **上游 burst 形态**：读 MUST 正确供数 —— 行基址读（含单 beat / 4-beat）按 beat 序供字；
  **非行基址偏移读**（`ar_off[3:2] ≠ 0`）MUST 按行内偏移供数 ⇒ MUST NOT 静默返回行首字

### Requirement: DRAM 段与**预留段** MUST 派生自库层地址表

DRAM 段与预留段 MUST 由**库层地址表**给出 ⇒ ⇒ 窗口表 MUST **由它派生**（MUST NOT 手写地址）
⇒ ⇒ 与既有段 MUST **两两不重叠** ⇒ ⇒ 既有段的地址与大小 MUST **逐字不变**。

#### Scenario: 既有段不得因扩段而移动

- **WHEN** 地址表新增 DRAM 段与预留段
- **THEN** 既有段的基址与大小 MUST **逐字不变**
- **AND** 由它派生的窗口表 MUST 仍然**两两不重叠**

### Requirement: full 线 SoC 根的**运行期装载口** MUST 用**绝对字节地址**译码装载目标

full 线 SoC 根的 `prog_addr` MUST 是**绝对字节地址**（**不是**区域内字索引）
⇒ ⇒ 装载目标 MUST 由**同一张地址表**（`include/cpu/riscv/rv32i_mem_map.h`）译码
（I-TCM 段 ⇒ I-TCM · 主存段 ⇒ **DRAM**）⇒ ⇒ 顶层端口面 MUST **不变**（仍是 9 根
⇒ ⇒ **MUST NOT** 新增装载端口）⇒ ⇒ 装载值 MUST 能经**真实读通路**读回**同值**。

⚠️ **与发射期装载并存**：capability `rv32i-firmware-loading` 规定的是**发射期**装载
（`ch_mem::init_data`）⇒ ⇒ 本条**不弱化**其任何一句 ⇒ ⇒ 两者是**两条不同的链路**。

#### Scenario: 装载目标由同一张表译码

- **WHEN** 装载期 `prog_addr` 落在 I-TCM 段
- **THEN** 该字 MUST 写进 I-TCM 的**对应字**（段内字节偏移 ⇒ 字索引）
- **AND** 装载期 `prog_addr` 落在主存段
- **THEN** 该字 MUST 写进 **DRAM**（**私有于 L2** · 装载期 L2 处于复位 ⇒ ⇒ **直写** DRAM 记忆体
  ⇒ ⇒ 装载后 MUST NOT 存在**陈旧行**）
- **AND** 装载值 MUST 能经**真实读通路**读回**同值**；未装载处 MUST 读回 **0**

#### Scenario: 装载 MUST NOT 新增端口

- **WHEN** 装载语义由「区域内字索引」改为「绝对字节地址」
- **THEN** 顶层端口表 MUST **逐字不变**（9 根）
- **AND** MUST NOT 出现任何装载专用端口

#### Scenario: 装载口 MUST 仅在复位期使用（运行期装载 = 第二条失效路径）

- **WHEN** `ext_rst = 1`（装载期）
- **THEN** `prog_*` MUST 直写记忆体；装载期 L2 处于复位 ⇒ tag 失效 ⇒ 装载后无陈旧行
- **WHEN** `ext_rst = 0`（运行期）驱动 `prog_*`
- **THEN** 硬件 SHOULD 以 `prog_active & !ext_rst` 拒绝（或同拍作废目标行）
  ⇒ ⇒ **运行期装载**是**第二条**需要失效的路径（`prog_*` 长期保留为 SoC 根端口）
  ⇒ ⇒ 「无 invalidate/flush 通路」**不**只对 write-back 成立

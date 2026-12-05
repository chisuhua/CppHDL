## ADDED Requirements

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

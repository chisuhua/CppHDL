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

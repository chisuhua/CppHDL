# rv32i-firmware-loading Specification

## Purpose

规定 RV32I SoC 的**固件装载链路**契约 —— 即「固件（`.text` + `.data`）**怎么进内存**」
⇒ ⇒ 覆盖：存储映射 MUST **显式声明**且越界 MUST 报错 · 装载 MUST 经**内存初值**完成
（`ch_mem::init_data` ⇒ 产物自带 `initial` ⇒ **TB 零装载** · 顶层端口面 MUST 不变）·
固件转储器 MUST 产出**可寻址**产物 · ELF 装载 MUST 覆盖 `PT_LOAD` 且异常 MUST 报错
· 装载后的值 MUST 走**真实**读通路可读回。

本 capability 源于 change `firmware-load-chain-2026-11`（2026-11-14 归档），
装载路线 = **路线 A**（内存初值；2026-11-14 用户裁决 ⇒ ⇒ 运行期装载口 = 「可装载性接口」
独立立项）· 地址映射的单一真相 = `include/cpu/riscv/rv32i_mem_map.h`。

## Requirements

### Requirement: SoC 的存储映射 MUST **显式声明**，且越界访问 MUST 报错

RV32I SoC MUST 以**显式映射表**声明其存储区域，每个区域 MUST 携带 `{base, size}`
⇒ ⇒ `base` MUST 是**字节地址**，`size` MUST **由该区域的容量派生**（禁手写字面量）。

⇒ ⇒ 访问**落在区域外**的地址时 MUST **报错**（诊断）⇒ ⇒ **MUST NOT** 静默截断地址高位
⇒ ⇒ 理由：静默截断会把访问导向**错误的区域**，而**无任何报错**。

| 区域 | base | size 来源 |
|---|---|---|
| `itcm` | `0x8000_0000` | I-TCM 容量（16 KB） |
| `dtcm` | `0x8001_0000` | D-TCM 容量（由 TCM 地址宽度派生） |

#### Scenario: 区域大小 MUST 由容量派生

- **WHEN** SoC 声明其存储区域
- **THEN** 每个区域的 `size` MUST 由该区域的**容量**派生
- **AND** MUST NOT 出现与容量无关的手写大小字面量

#### Scenario: 越界访问 MUST 报错

- **WHEN** 一次访问的地址落在**所有已声明区域之外**
- **THEN** MUST 产生**诊断**
- **AND** MUST NOT 静默丢弃地址高位（⇒ ⇒ 那会把访问导向错误区域）
- **AND** 投毒自证：把地址设到区域外 ⇒ ⇒ **MUST 有诊断**（不是静默通过）

#### Scenario: 预留区 MUST 只留位

- **WHEN** 映射表包含 MMIO 预留区
- **THEN** 该区 MUST **只占位**（声明 base / size）
- **AND** MUST NOT 接入任何设备

### Requirement: 固件装载 MUST 经**内存初值**完成，MUST NOT 要求新增装载端口

固件（`.text` + **`.data`**）MUST 能以**内存初值**的形式进入对应 TCM
⇒ ⇒ 载体 = `ch_mem::init_data`（构造参数）⇒ ⇒ 发射时落成 Verilog `initial` 块。

⇒ ⇒ 顶层**端口面 MUST 保持不变** ⇒ ⇒ **MUST NOT** 为装载新增 / 修改任何 `ch_in`
⇒ ⇒ 理由：装载是**发射期**的事，不是运行期协议；给 RTL 加装载口会把「端口契约」
和「固件内容」耦合在一起。

⇒ ⇒ **运行期装载口**（不重发射即可灌固件）**不在**本 capability 内 ⇒ ⇒ 若需要 ⇒ ⇒ 独立立项。

⇒ ⇒ **初值镜像 MUST 可由 ELF 派生**（`PT_LOAD` 段 ⇒ ⇒ 按区域拆分）⇒ ⇒ 转换器 MUST
以**区域内的字索引**为镜像下标（空洞 MUST 补零），且字节地址 → 区域字索引的换算
MUST 在**唯一一处**完成（禁各处自行解释）。

⇒ ⇒ **SoC 级产品单元 MUST 也能携带初值**（此前只有 IP 级能带 ⇒ ⇒ 产品单元只能跑
纯 `.text` 程序）⇒ ⇒ 该能力同样 MUST 经**构造参数**进入 ⇒ ⇒ **MUST NOT** 因此新增端口。

#### Scenario: `.text` 与 `.data` MUST 都能装载

- **WHEN** 一个固件同时含 `.text`（I-TCM）与 `.data`（D-TCM）
- **THEN** 两段 MUST 分别落进对应 TCM 的**初值镜像**
- **AND** MUST NOT 出现「`.data` 无处可装」的情况

#### Scenario: 产物 MUST 自带初值块

- **WHEN** 发射一个**带初值**的 SoC
- **THEN** 产物的对应内存 MUST 出现 `initial begin … end` 且**逐字**等于初值镜像
- **AND** 产物**不带初值**时 MUST **一条** init 赋值都没有
  （⇒ ⇒ 否则「初值只来自 `init_data`」不成立）

#### Scenario: 顶层端口面 MUST 不变

- **WHEN** 对比「带初值」与「不带初值」两次发射的产物
- **THEN** 两者的**顶层端口表** MUST **逐字相同**
- **AND** MUST NOT 出现装载专用端口

#### Scenario: ELF 派生的镜像 MUST 能进 init_data 并被执行

- **WHEN** 一个 ELF 被转换成按区域拆分的初值镜像并被装载进核
- **THEN** 核取指到的第一条指令 MUST 等于 I-TCM 镜像的首字（⇒ ⇒ 证明取指**来自镜像**）
- **AND** `.data` 的值 MUST 能经 `lw` 读回并被**寄存器写回**观测到
- **AND** 镜像的行号 MUST 等于该区域内的**字索引**（空洞补零 ⇒ ⇒ 索引与地址不错位）
- **AND** 投毒自证：改坏镜像首字 / 改坏 `.data` 的值 / 去掉 `.data` 段
  ⇒ ⇒ 判据 MUST 各自转红

### Requirement: 装载后的值 MUST 走**真实**读通路可读回

装载完成后，判据 MUST 能断言「装进内存的值 == 经流水线读通路读回的值」
⇒ ⇒ **不是**「装载器返回成功」。

#### Scenario: `.data` 经 load 指令读回

- **WHEN** `.data` 的某字经初值镜像装载进 D-TCM
- **THEN** 一条 `lw` 从该地址读回 MUST 得到该值
- **AND** 该值 MUST 由**寄存器写回**观测到（⇒ ⇒ 不是直接读内存模型）

### Requirement: 固件转储器 MUST 产出**可寻址**的产物

转储器 MUST 支持至少四种输出格式：
`vh`（Verilog `$readmemh` 可读）· `mem`（纯 hex）· `manifest`（段 / 符号 / 入口 / 字索引映射）
· `mem-split`（**按区域拆分**的字镜像）。

⇒ ⇒ 输入 MUST 是**固件清单**（含 `name` / `words[]` / `base_addr`）
⇒ ⇒ 输出 MUST **可寻址**（含基址信息）⇒ ⇒ 装载器 MUST NOT 靠猜。

⇒ ⇒ `mem-split` 的**行号 MUST 等于区域内的字索引** ⇒ ⇒ 空洞 MUST 补零
（否则索引与地址错位 ⇒ ⇒ 固件被装到**错误**的位置）。

⇒ ⇒ `mem` / `vh` 这两种**无地址**字流遇**多区域**固件时 MUST **报错**
⇒ ⇒ **MUST NOT** 静默拼接（单条无地址的字流无法表达「哪一段属于哪个区域」
⇒ ⇒ 消费者 MUST NOT 靠猜）。

#### Scenario: manifest MUST 携带基址与入口

- **WHEN** 转储器输出 `manifest` 格式
- **THEN** 输出 MUST 携带每个段的**基址**
- **AND** MUST 携带**入口地址**
- **AND** MUST 携带「字索引 → 地址」的映射（⇒ ⇒ 装载器 MUST NOT 靠猜）
- **AND** 固件覆盖的**每一个**区域 MUST 都被登记（⇒ ⇒ 双区域固件的登记数 MUST == 2）

#### Scenario: 多区域固件 MUST 用带地址语义的格式

- **WHEN** 一个固件同时覆盖 I-TCM 与 D-TCM
- **THEN** `mem` / `vh` 输出 MUST **失败**（诊断点名「多区域」）
- **AND** `mem-split` / `manifest` MUST **成功**
- **AND** 单区域固件的 `mem` 输出 MUST **仍然成功**（⇒ ⇒ 拒绝条件 MUST 是「多区域」而不是「一律拒绝」）

### Requirement: ELF 装载 MUST 覆盖 `PT_LOAD` 且 MUST **报错**而非静默忽略异常

ELF 装载 MUST 解析 ELF32 header 与 program headers ⇒ ⇒ 取 `PT_LOAD` 段的
`p_paddr` / `p_filesz` / `p_memsz` ⇒ ⇒ 按映射表写入 ⇒ ⇒ `.bss`
（`p_memsz > p_filesz`）MUST **补零**。

⇒ ⇒ **不解析符号表**（本契约不要求）⇒ ⇒ **不做重定位**
⇒ ⇒ 若遇到**非零重定位**，MUST **报错** ⇒ ⇒ **MUST NOT** 静默忽略。

⇒ ⇒ 重定位的**判据载体 MUST 可执行**：ELF32 的重定位表在 **section header** 里
（program header **看不到**）⇒ ⇒ 检查 MUST 读 section header ⇒ ⇒
存在**非空**的 `SHT_RELA` / `SHT_REL` 节 ⇒ ⇒ MUST **报错**。
（`e_shnum == 0`（节头被 strip）⇒ ⇒ 无从查起 ⇒ ⇒ 接受 ⇒ ⇒ 属**已知边界**。）

⇒ ⇒ **入口 MUST 等于 PC 复位值**（= I-TCM 的 `base`）⇒ ⇒ 否则 MUST **报错**
⇒ ⇒ 理由：核的 PC 复位值硬连线为 I-TCM 的 `base` ⇒ ⇒ 入口落在别处 ⇒ ⇒ 核从
`base` 取指 ⇒ ⇒ 装出来的固件**无法启动**，且 I-TCM 初值 `0` 是**未知 opcode**
⇒ ⇒ 流水线在首条未知指令处**冻结** ⇒ ⇒ **零报错**（静默失配）。

#### Scenario: `.bss` MUST 补零

- **WHEN** 装载一个 `p_memsz > p_filesz` 的 `PT_LOAD` 段
- **THEN** `p_filesz` 之后的字节 MUST 被写为 **0**
- **AND** MUST NOT 保留该区域的**旧内容**

#### Scenario: 非零重定位 MUST 报错

- **WHEN** 输入 ELF 含**非空**的 `SHT_RELA` / `SHT_REL` 节
- **THEN** 装载 MUST **报错**（诊断点名「重定位」）
- **AND** MUST NOT 静默忽略（⇒ ⇒ 静默忽略会产出「看起来装好了、实际地址全错」的固件）
- **AND** **空**的重定位节（`sh_size == 0`）MUST **不影响**装载（⇒ ⇒ 拒绝条件 MUST 是「非空」）

#### Scenario: 入口 MUST 等于 PC 复位值

- **WHEN** 输入 ELF 的 `e_entry` ≠ I-TCM 的 `base`
- **THEN** 装载 MUST **报错**（诊断点名「入口」）
- **AND** 同一内容的 ELF 在入口改对后 MUST **成功**（⇒ ⇒ 拒绝条件 MUST 是「入口」而不是别的）

### Requirement: 装载 MUST 有**可观测**的读回路径

装载完成后 MUST 提供「读回某地址」的路径，且该路径 MUST 走**真实**读通路
⇒ ⇒ 判据 MUST 能断言「装进去的值 == 期望值」⇒ ⇒ **不是**「loader 返回成功」。

#### Scenario: 读回 MUST 走真实读通路

- **WHEN** 一个值被装载进某地址
- **THEN** 通过**真实**读通路读回该地址 MUST 得到该值
- **AND** MUST NOT 以「loader 的返回值」作为「装载成功」的证据

### Requirement: SoC 的存储映射与 PC 复位值 MUST 一致

SoC MUST 显式声明其存储映射 ⇒ ⇒ 且 **PC 的复位值 MUST 等于映射中 I-TCM 的 `base`**
⇒ ⇒ 两者 MUST NOT 各自独立硬编码。

⇒ ⇒ 理由：二者**恰好**都是 `0x8000_0000` ⇒ ⇒ 任何一侧改动而另一侧未改
⇒ ⇒ **静默失配** ⇒ ⇒ 从零取指 ⇒ ⇒ 无任何报错。

#### Scenario: PC 复位值 MUST 等于 I-TCM 的 base

- **WHEN** SoC 声明了存储映射
- **THEN** PC 的复位值 MUST 等于映射中 **I-TCM 的 `base`**
- **AND** MUST NOT 出现两个**各自独立**的字面量（⇒ ⇒ 那会静默失配）

### Requirement: 本 capability 规定的是**发射期**装载；运行期装载口由各自 capability 规定（交叉指引）

本 capability 的装载链路 = **发射期**（`ch_mem::init_data` ⇒ 产物自带 `initial` ⇒ 顶层端口面
MUST 不变 ⇒ ⇒ 运行期装载口**不在**本 capability 内）⇒ ⇒ **本条不弱化上述任何一句**。

⇒ ⇒ **运行期**装载口（SoC 根的 `prog_*` · ADR-077 D3 钉住其**存在性**）的**地址语义**
由各产品线自己的 capability 规定：full 线 = capability **`rv32i-full-memory-bus`**
（`prog_addr` = **绝对字节地址** · 装载目标由**同一张地址表**译码 · 顶层端口面 MUST 不变）。

⇒ ⇒ 两条链路**并存且互不替代**：发射期装载 ≠ 运行期装载 ⇒ ⇒ 「本 capability 不管运行期装载」
这句话**不因**本条而失效 ⇒ ⇒ 交叉指引只补「谁管运行期装载」这一指路信息。

#### Scenario: 运行期装载的语义 MUST 有明确归属

- **WHEN** 一个产品线把 SoC 根的 `prog_addr` 语义从「区域内字索引」改为「绝对字节地址」
- **THEN** 该语义 MUST 由该产品线的 capability **明文规定**
- **AND** 本 capability 的**发射期**装载要求 MUST **逐字未被弱化**
- **AND** 顶层端口面 MUST **不变**（装载语义变更 **MUST NOT** 转化为新端口）

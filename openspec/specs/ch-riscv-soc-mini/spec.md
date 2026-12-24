# ch-riscv-soc-mini Specification

## Purpose

定义 mini 档 ch-riscv SoC 的**产品形态契约**（ADR-099 D1–D7）：`examples/ch-riscv-soc-common/` 承载全仓**唯一一份**共享 SoC core（`ChCpuCoreT` + 每腿 `ChCpuMemBridge` + 每腿 cache 接缝组件 + `MemMappedCore<M=2, S=3>` + 三窗口 `WindowTable` + s0 片上 RAM / s1 片上 MMIO 从端实例 + s2 canonical 主端侧接口），mini 产品顶层 `ChRiscvMiniSocTop` = 闭合单芯片 + 恰一个对外扩展窗口。

- **覆盖**：① 共享 core 唯一性（结构护栏断言 ADR-099 V1 六条）② 闭合单芯片拓扑（三窗口 base/size 跨产品逐字相同）③ cache 接缝 = 每腿一个组件实例（非策略对象）④ 对外协议面只由 `examples/ch-riscv-soc-common/` 的协议薄 wrapper（AXI4-Lite 产品面 / APB 组件级变体）承载 ⑤ 固件装载走根端口 `prog_we/prog_addr/prog_data`（绝对字节地址 · 4B 对齐 · 仅全字写 · 仅 `rst_n==0` 有效）⑥ 根自有观测口（`obs_retire_count` 拍间差分累计 · 粘滞错误口 · tohost 单拍脉冲）⑦ 端到端走片上 RAM 路径且期望值手推 ⑧ 系统级复位契约含 s2 外部从端共接 `rst_n` ⑨ 组装路径无额外缓冲（`core → bridge → 接缝 → fabric → 从口`）。
- **为什么存在**：mini/full 产品线共享同一组装层是防止「核/bridge/cache 接缝契约随示例复制而漂移」的唯一手段；复制 core、加直通 shim、或承诺 CPU-only 复位都会让缺陷族（两后端一致地错、恒未驱动、复位后旧响应误配）绕开现有 parity 护栏。
- **边界**：核内 ISA / 流水线时序归 `rv32i-*` 与 ch-cpu 相关 capability；片上从端设备事务语义归 `ch-memmapped-device`；本 capability 只管**组装层结构与产品形态**，不管核内微架构。

## Requirements

### Requirement: 共享 SoC core MUST 是全仓唯一一份 SoC 组装定义

`examples/ch-riscv-soc-common/` MUST 承载**唯一一份**共享 SoC core 定义（`ch_riscv_soc_core.h`）
与内部 helper 头（`ch_riscv_soc_ip_block.h`）。共享 core MUST 同时实例化 `ChCpuCoreT`、每腿一个
`ChCpuMemBridge`、每腿一个 cache 接缝组件、`MemMappedCore<M=2, S=3>` 与 `WindowTable`，
并 MUST 持有 s0 片上 RAM 从端实例与 s1 片上 MMIO 寄存器块实例，且只对外暴露 s2 的 canonical
主端侧接口与根自有观测聚合。协议薄 wrapper MUST NOT 直接实例化核 / fabric / cache。

#### Scenario: fabric 实例化点 MUST 恰好为一处且实参为两主三从

- **WHEN** 扫描 ch-riscv 目录集内的 fabric 实例化文本
- **THEN** 命中总数 MUST 恰好为 1
- **AND** 该唯一处的模板实参 MUST 为两主端三从口
- **AND** 命中总数大于 1 或实参主从数不符 MUST 被结构护栏判红

#### Scenario: 协议薄 wrapper MUST NOT 直接实例化核 / fabric / cache

- **WHEN** 协议薄 wrapper 的实现文本被扫描
- **THEN** 其中 MUST NOT 出现核类型、fabric 模板或 cache 类型的**直接实例化**
- **AND** 经共享 core 间接持有 MUST 视为合法

#### Scenario: 共享 core MUST NOT 感知协议层且 mini 档 MUST NOT 依赖 cache 库

- **WHEN** 共享 core 头被扫描
- **THEN** 其中 MUST NOT 出现任何 L2 适配器类型名
- **AND** MUST NOT include cache 库目录下的任何头

#### Scenario: 两个产品顶层头的组装段差异 MUST 只落在白名单三项内

- **WHEN** 两个产品顶层头的共享 core 实例化段被逐项 diff 归类
- **THEN** 差异 MUST 只落在接缝类型实参、窗口几何实参、片上从端类型实参三项之内
- **AND** 三个窗口的基址与大小在两个产品之间 MUST 逐字相同
- **AND** 窗口几何出现差异 MUST 判红，即使差异项落在白名单内

### Requirement: mini SoC 拓扑 MUST 为闭合单芯片加一个对外扩展窗口

`MemMappedCore` 的从口数 MUST 等于窗口数，且 MUST 为三：s0 = 片上 RAM 从端（基址
`0x8000_0000`、大小 `0x0002_0000`）、s1 = 片上 MMIO 寄存器块（基址 `0x1000_0000`、大小
`0x0000_1000`）、s2 = 对外扩展窗口（基址 `0x4000_0000`、大小 `0x1000_0000`）。s0 与 s1 MUST
止于片内设备；s2 MUST 止于协议薄 wrapper 的 L2 适配器与顶层协议引脚。

#### Scenario: 窗口数与从口数 MUST 相等且三窗口两两不重叠

- **WHEN** 组装处对窗口表做静态校验
- **THEN** 窗口数 MUST 等于从口数
- **AND** 三个窗口 MUST 两两不重叠
- **AND** 任一不变量不成立 MUST 编译期失败

#### Scenario: 对外扩展窗口 MUST 由 SoC 作主端驱动

- **WHEN** 核发出落在对外窗口内的访问
- **THEN** 该访问 MUST 由 SoC 侧以主端身份驱动到外部设备
- **AND** 外部从端 MUST NOT 被当作片内设备接入

### Requirement: cache 接缝 MUST 是每腿一个组件实例的模板参数

共享 SoC core MUST 取两个接缝类型参数（每腿一个组件实例）。mini 档 MUST 用字段逐字直通的
直通组件（不得命名为直通壳或透传占位名），其上游 MUST 是收请求发响应的 canonical 从端侧接口、
下游 MUST 是发请求收响应的 canonical 主端侧接口，复位 MUST 为根级输入端口。

#### Scenario: 直通接缝 MUST 逐字段透传

- **WHEN** 一笔 canonical 请求穿过直通接缝
- **THEN** 请求面与应答面（含握手位与响应状态）MUST 逐字透传
- **AND** 接缝 MUST NOT 改写任何字段

#### Scenario: 接缝端口面 MUST 与下游 cache 变体同型

- **WHEN** 两个接缝变体的端口面被比对
- **THEN** 上游接口类型、下游接口类型与根级复位端口 MUST 逐字一致
- **AND** 端口面不一致 MUST 判红

### Requirement: 对外协议面 MUST 只由协议薄 wrapper 承载

顶层协议引脚 MUST 由协议薄 wrapper 提供，MUST 为该协议的从端侧端口组，SoC MUST 作主端
驱动请求并接收响应。wrapper MUST 含对应协议的 L2 适配器与从端侧错误拦截门，并 MUST 对
per-protocol 的标识位宽做编译期一致性断言。

#### Scenario: 协议薄 wrapper MUST 有单读写冒烟与字节写读回判据

- **WHEN** 协议薄 wrapper 的组件级判据被执行
- **THEN** MUST 覆盖单次读、单次写、字节写读回与相邻字节保持
- **AND** 判据 MUST 在解释器与 Verilator 两后端下一致

#### Scenario: 无标识位宽协议的标识位 MUST 回绕

- **WHEN** 协议无标识路径（canonical 标识位宽为一）
- **THEN** 事务标识 MUST 按两值循环回绕
- **AND** 回绕 MUST NOT 造成响应错配或挂死

### Requirement: 固件装载 MUST 走根端口装载口且仅在复位释放前有效

装载 MUST 由 SoC 根端口的装载使能、装载地址、装载数据三根组成。装载地址 MUST 是绝对字节
地址（与 fabric 同一地址域），MUST 四字节对齐，只支持全字写（无字节写使能），且 MUST 仅在
复位低有效期间生效。

#### Scenario: 非法装载 MUST 无效果且无副作用

- **WHEN** 装载地址未对齐、不落在片上 RAM 窗口内、或复位已释放
- **THEN** MUST 不写任何存储
- **AND** MUST 不产生错误、不产生副作用、不产生 tohost 事件

#### Scenario: 装载 MUST NOT 误触发 tohost 事件

- **WHEN** 装载期写入的内容恰好落在 tohost 地址
- **THEN** MUST NOT 产生 tohost 事件脉冲
- **AND** 只有总线写提交拍 MAY 产生 tohost 事件

### Requirement: 根自有观测口 MUST 是 SoC 自有量而非核内信号直通

根端口 MUST 提供退休指令计数、三个粘滞错误态与三个 tohost 事件口。退休计数 MUST 是 SoC 层
对核内部退休计数的**拍间差分**累计（SoC 自持前一拍值），MUST 单调不减；三个错误口 MUST 是
SoC 自有粘滞态（置位 = 对应源本拍报错，清除仅由复位）；tohost 事件口 MUST 是单拍脉冲。

#### Scenario: 退休计数 MUST 由差分累计且单调不减

- **WHEN** 核在一拍内退休多条指令
- **THEN** 根退休计数 MUST 增加该差分值
- **AND** 计数 MUST 不减

#### Scenario: 三个错误口 MUST 粘滞且仅由复位清除

- **WHEN** 取指错、数据错或操作码错任一发生
- **THEN** 对应根错误口 MUST 置位并保持
- **AND** 复位 MUST 清零该错误口
- **AND** 核内不得新增对应输出端口

#### Scenario: tohost 事件 MUST 只由合法总线写命中且为单拍脉冲

- **WHEN** 一笔写事务的绝对字节地址等于 tohost 地址
- **THEN** 根 tohost 事件口 MUST 产生单拍脉冲并给出该次写数据
- **AND** 读操作 MUST NOT 触发
- **AND** 未对齐写 MUST NOT 触发
- **AND** 部分字写 MUST 触发

### Requirement: 端到端 MUST 跑片上 RAM 路径且期望值手推

SoC 端到端判据 MUST 跑**片上 RAM 路径**（与协议无关），覆盖一组固定的官方 riscv-tests 子集
（简单链接、算术、分支、跳转、字节与半字读写、字读写、加载-存储顺序两类，共十二个），并 MUST
含手推微程序与一个负向对照。期望值 MUST 手推，MUST NOT 抄仿真输出。

#### Scenario: 固定子集 MUST 跑通并输出机器可读结论

- **WHEN** 端到端判据执行完毕
- **THEN** MUST 输出检查项数与失败项数，且失败项数为零、检查项数大于零
- **AND** 失败 MUST 导致非零退出码

#### Scenario: 负向对照 MUST 被判失败

- **WHEN** 把 tohost 期望值改成错误值
- **THEN** 端到端判据 MUST 转为失败

### Requirement: 系统级复位契约 MUST 覆盖对外扩展窗口的外部从端

SoC 顶层复位 MUST 是系统级同步复位，SoC 内全部组件与对外扩展窗口的外部从端 MUST 共用同一
复位。复位时全部端点 MUST 放弃在途事务；外部从端 MUST NOT 在复位后补送旧响应；CPU-only 复位
MUST NOT 被承诺。

#### Scenario: 复位后首笔事务 MUST 正确

- **WHEN** 一笔在途事务被复位放弃，随后发起新事务
- **THEN** 新事务 MUST 得到正确响应
- **AND** 旧响应 MUST NOT 被错配到新事务

#### Scenario: 外部从端 MUST NOT 在复位后补送旧响应

- **WHEN** 外部从端在复位后送出复位前的陈旧响应
- **THEN** 该响应 MUST NOT 被当作有效响应接受

#### Scenario: 复位期间观测口与有效位 MUST 稳定

- **WHEN** 复位低有效期间观察根端口
- **THEN** 粘滞错误位 MUST 为清零态
- **AND** 有效信号 MUST 保持无效

### Requirement: 组装路径 MUST NOT 含额外缓冲

组装路径 MUST 固定为「核 → 桥 → fabric → 从口」，MUST NOT 引入取指缓冲、存储缓冲或以直通壳
冒充缓冲的组件。

#### Scenario: 组装路径 MUST 只有三段

- **WHEN** 组装层的连接被逐段清点
- **THEN** 路径 MUST 只有核、桥、fabric 三段
- **AND** MUST NOT 出现取指缓冲、存储缓冲或直通壳命名的组件

#### Scenario: 直通壳命名 MUST 被拒绝

- **WHEN** 直通组件被以直通壳或透传占位名命名
- **THEN** 结构护栏 MUST 判红

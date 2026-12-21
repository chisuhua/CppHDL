# Capability: ch-cpu-mem-bridge

## Purpose

规定 ch-cpu 的 CPU-profile PacketChannel（A / DW / R 三通道）与通用互连层的 canonical
MemMapped 规范模型之间的**唯一显式桥接契约**：CPU-profile 的读 / 写事务如何映射为
canonical 的 `rd_req` / `rd_beat` / `wr_addr` / `wr_beat` / `wr_resp`，响应如何合流回单一
R 通道、事务标识如何回填、非法帧与孤儿写数据如何本地消费并显式观测，以及共享系统复位
前提下的行为边界。契约的存在理由是让 stream-native 核线能够接入通用可插拔互连层与真实
协议适配器，同时保持 CPU-profile 的单拍 / 单 outstanding 纪律与「不合成错误应答包」的
拒收语义。

## ADDED Requirements

### Requirement: CPU-profile 与 canonical MemMapped 之间 MUST 由唯一显式桥接组件转接

桥接组件 MUST 把 CPU-profile 的读事务映射为 canonical 读请求（`rd_req`），把写事务映射为
canonical 写请求（`wr_addr` 后 `wr_beat`），并把 canonical 响应映射回 CPU-profile 的单一
R 通道。字段处置 MUST 逐条显式登记（转接 / 生成 / tie / 拒收），MUST NOT 按值透传
opcode。写通道 MUST 先发地址、被接受后再发数据（canonical 侧写数据在地址被接受前不得被
路由）。单拍事务的 `len` MUST 恒为 0、`burst` MUST 恒为 INCR、写数据末拍标志 MUST 恒为 1。

#### Scenario: 读事务 MUST 映射为 canonical 读请求且字段逐条成立

- **WHEN** CPU-profile 侧发起一个读事务（opcode = Get · 单拍 · 字节道掩码全 1）
- **THEN** 桥 MUST 在 fabric 侧发出读请求，其地址与 size MUST 与请求一致
- **AND** 请求拍数 MUST 为 0、burst MUST 为 INCR、请求标识 MUST 为桥锁存的事务标识
- **AND** 读事务 MUST NOT 产生任何写通道信号

#### Scenario: 写事务 MUST 先发地址再发数据

- **WHEN** CPU-profile 侧发起一个写事务（opcode = PutFull 或 PutPartial）且写数据齐备
- **THEN** 桥 MUST 先在 fabric 侧发出写地址请求，地址与 size MUST 与请求一致
- **AND** 写地址被接受后桥 MUST 再发出写数据，其数据 MUST 与写数据通道一致、
  字节选通 MUST 等于写数据通道的字节道掩码、末拍标志 MUST 为 1
- **AND** 写 opcode MUST 由 CPU-profile 编码**显式映射**为 canonical 写编码
  （MUST NOT 按值透传）

### Requirement: 响应 MUST 合流为单一 R 通道且事务标识由桥回填

canonical 侧的读响应与写响应 MUST 合流为 CPU-profile 的单一 R 通道。两者同拍到达时
MUST 有固定优先级（读响应优先），写响应 MUST 进 1 深保持并在读响应交付后的下一拍交付。
无在途事务时到达的游离响应 MUST 被排空且 MUST NOT 上送。R 通道的事务标识 MUST 由桥
**锁存的请求标识**回填，MUST NOT 透传下游标识（无标识协议的从端恒回 0）。

#### Scenario: 同拍到达的读写响应 MUST 读优先且写响应不丢

- **WHEN** 桥在等待响应时同拍收到一个读响应与一个写响应
- **THEN** 读响应 MUST 先被交付给 CPU-profile 侧
- **AND** 写响应 MUST 在读响应交付后的下一拍被交付，MUST NOT 丢失

#### Scenario: 响应标识 MUST 由桥回填而非透传下游标识

- **WHEN** 从端返回的响应携带与请求不同的标识（无标识协议恒为 0）
- **THEN** R 通道的标识 MUST 等于桥锁存的事务标识
- **AND** 下游标识 MUST NOT 影响交付内容

### Requirement: 状态码归一与失败标记 MUST 自洽

桥 MUST 把 canonical 响应状态与损坏标志归一为 CPU-profile 响应状态：状态为 Okay 且损坏
标志为真时 MUST 映射为从端错误，其余状态 MUST 原样传递。响应上的失败标记 MUST 恒等于
「状态不等于 Okay」，MUST NOT 出现「状态为 Okay 但失败标记为真」。

#### Scenario: 损坏标志 MUST 归一为从端错误且失败标记自洽

- **WHEN** 从端返回的状态为 Okay 且损坏标志为真
- **THEN** 响应状态 MUST 为从端错误且失败标记 MUST 为真
- **AND** 当响应状态非 Okay 时失败标记 MUST 为真

#### Scenario: 单拍响应的末拍标志不为真 MUST 显式失败而非静默拼接

- **WHEN** 从端返回的读响应末拍标志不为真
- **THEN** 桥 MUST 以显式失败应答交付（状态为从端错误 · 失败标记为真 · 数据为 0 ·
  标识为锁存标识）
- **AND** MUST NOT 把后续拍静默拼接进本次响应

### Requirement: CPU-profile 从端契约 MUST 被桥实现且违例 MUST 本地消费

CPU-profile 的写数据通道与请求通道可同拍或先后到达；桥 MUST 支持写数据先于请求到达
（1 深暂存槽）。请求与写数据 MUST 以事务标识配对：标识不匹配、无对应请求或暂存槽已占
的写数据 MUST 被丢弃并 MUST 产生可观测的单拍错误脉冲。读事务的字节道掩码 MUST 全 1；
写事务的请求掩码 MUST 与写数据掩码一致；标为全字写的写事务其写数据掩码 MUST 全 1。
表外操作码、非单拍帧与掩码违例 MUST 本地消费：MUST NOT 发起事务、MUST NOT 等待响应、
MUST NOT 合成错误应答包，并 MUST 产生可观测的单拍错误脉冲。

#### Scenario: 写数据先于请求到达 MUST 被暂存并在同拍配对发出

- **WHEN** 写数据通道先于请求通道到达且两者标识一致
- **THEN** 桥 MUST 暂存该写数据，并在标识一致的写请求到达时于同拍发出写事务
- **AND** MUST NOT 产生错误脉冲

#### Scenario: 孤儿写数据 MUST 被丢弃并产生单拍错误脉冲

- **WHEN** 写数据到达时不存在标识一致的待配对请求（标识不匹配 · 暂存槽已占 · 读事务在途）
- **THEN** 该写数据 MUST 被丢弃
- **AND** MUST 产生一个单拍错误脉冲，空闲拍 MUST NOT 误报

#### Scenario: 违例帧 MUST 本地消费且不合成错误应答包

- **WHEN** 请求的操作码在合法集合之外 · 帧不是单拍 · 或字节道掩码自洽性违例
- **THEN** 桥 MUST NOT 发起任何事务
- **AND** MUST NOT 交付响应包
- **AND** MUST 产生一个单拍错误脉冲

### Requirement: 桥 MUST 遵守共享系统复位前提且不承诺跨复位区分

桥 MUST 与 SoC 共享**系统级同步复位**：复位期间响应通道 MUST 无效、内部暂存 MUST 清除。
桥 MUST NOT 承诺区分跨复位的在途事务。

#### Scenario: 复位期间响应无效且暂存清除

- **WHEN** 系统复位有效
- **THEN** 响应通道的有效信号 MUST 为假
- **AND** 桥的内部暂存（请求锁存 · 写数据暂存槽 · 响应寄存器）MUST 被清除
- **AND** 复位解除后 MUST NOT 上送复位前的陈旧响应

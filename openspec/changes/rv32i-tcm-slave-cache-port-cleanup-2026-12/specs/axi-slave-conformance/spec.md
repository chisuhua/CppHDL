## ADDED Requirements

### Requirement: 从设备 MUST NOT 在**写数据在途**时接受读地址

从设备 MUST NOT 接受一笔读地址（AR）当它**已接受写地址但尚未收到写数据** ⇒ ⇒ 否则读事务会
占住内部存储端口 ⇒ ⇒ 后续写数据 MUST 被丢弃 ⇒ ⇒ 从设备**永久卡死**（无报错）。

#### Scenario: 写数据在途时来的读地址 MUST 被挡住

- **WHEN** 从设备已握手写地址、但**尚未**收到写数据
- **THEN** 从设备 MUST **不接受**新的读地址
- **AND** 随后到达的写数据 MUST **被写入**（MUST NOT 被丢弃）
- **AND** 从设备 MUST NOT 因此**永久卡死**（后续事务 MUST 能继续）

#### Scenario: 端口面 MUST NOT 存在**无效果**的输入

- **WHEN** 一个从设备组件声明了输入端口
- **THEN** 该端口 MUST **有真实语义**（被读取并影响行为）
- **AND** 若它 MUST 被移除 ⇒ ⇒ MUST 走「移除 / 改名登记」（公开面登记 + CHANGELOG + 机械探针）

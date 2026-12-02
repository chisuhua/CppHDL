## MODIFIED Requirements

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

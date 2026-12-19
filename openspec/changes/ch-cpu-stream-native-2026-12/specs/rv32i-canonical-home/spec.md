# Capability: rv32i-canonical-home

## MODIFIED Requirements

### Requirement: RV32I 微架构 MUST 有唯一权威归属地

- **MODIFIED**: 本条收窄为**旧产品线权威**（`examples/riscv-mini` / `examples/riscv-full` 继续以
  `include/cpu/` 为唯一权威）；同时新增**第二条独立权威** `include/ch-cpu/` —— stream-native RV32I
  微架构（ADR-096），零 `include/cpu/**` 依赖、与旧线**并行**（旧线冻结不动）。
- **WHEN** 一个组件属于**旧产品线**的 RV32I 微架构（ALU / 寄存器堆 / PC / decoder / 流水线寄存器 /
  stage 组件 / hazard / forwarding / branch 预测 / 数据前推 mux / TCM / cache 包装）
- **THEN** 它的头文件 MUST 位于 `include/cpu/` 之下
- **AND** MUST NOT 在 `examples/` 下存在**同 basename** 的副本
- **AND** 消歧 MUST NOT 依赖 `-I` 顺序
- **AND** 若组件属于 **stream-native 产品线**（`include/ch-cpu/**` + `examples/ch-riscv-mini/**`），
  其头文件 MUST 位于 `include/ch-cpu/` 之下且 MUST NOT `#include` / 链接依赖 `include/cpu/**`
  （零依赖硬口径；见下方独立 Requirement）

#### Scenario: 同 basename 双副本 MUST 被消除

- **WHEN** `include/cpu/**` 与 `examples/riscv-mini/src/**` 存在**同 basename** 的头文件
- **THEN** 护栏 MUST 报违规
- **AND** 该约束 MUST 有**可执行的验证**（构造一个同名副本 ⇒ 护栏 MUST 报违规）

#### Scenario: 消歧 MUST NOT 依赖 -I 顺序

- **WHEN** 某个头文件在两个目录下同名
- **THEN** 编译结果 MUST NOT 取决于 `-I` 顺序
- **AND** 该约束 MUST 由「**同名双副本 MUST NOT 存在**」保证
  （同名副本一旦消失，顺序就不再决定实现）
- **AND** 该约束 MUST 有**可执行的验证**（护栏的「同名双副本」检查：
  构造一个同名副本 ⇒ 护栏 MUST 报违规）

#### Scenario: 第二条权威 MUST 零 include/cpu 依赖

- **WHEN** 检查 `include/ch-cpu/**`、`examples/ch-riscv-mini/**` 与 ch-cpu 测试的 include 闭包
- **THEN** MUST NOT 命中 `include/cpu/**`（剥注释 + `.d` 闭包双判据；带 `--self-test` 常驻护栏）
- **AND** `include/ch-cpu/**` 的同类组件 MUST NOT 复用 `include/cpu/**` 的任何类型 / 常量 / 函数
  （ISA 与 mem-map 常量允许在 `include/ch-cpu/` 自有头独立定义）

## ADDED Requirements

### Requirement: ch-cpu stream-native 微架构 MUST 为独立第二条 RV32I 权威

- **WHEN** 定义或修改 RV32I stream-native 微架构（`include/ch-cpu/**`，ADR-096）
- **THEN** 它 MUST 与旧 `include/cpu/**` 产品线**并行**（旧线冻结零改动）
- **AND** 对外总线面 MUST 为 canonical PacketChannel（A / DW / R 三通道，各独立 `ch_stream`；
  强制 `dst`/`opcode`/`last`）且 CPU profile 自有 opcode 0/1/2（Get / PutFull / PutPartial）
- **AND** 流水线 MUST 全链路 stream（级间 `ch_stream`；控制面为显式带外单拍端口；
  模块间无隐式共享信号），首期能力边界按 ADR-096 D5 显式登记

#### Scenario: 零 include/cpu 且旧线零改动

- **WHEN** 对签批基线计算保护路径 diff（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `src/**`、`include/{chlib,core,bundle,utils}/**`）
- **THEN** diff MUST 为空
- **AND** `include/ch-cpu/**` 的零依赖护栏 MUST 绿（含合法 `#include "ch-cpu/…"` 不误报的正例与真
  `#include "cpu/…"` 投毒负例）

#### Scenario: 首期能力上限 MUST 显式登记

- **WHEN** 描述 ch-cpu 首期能力
- **THEN** 单拍 / 单 outstanding（每腿）/ 无预取 / 无 forwarding / 无分支预测 / 无 cache / 无中断 /
  `MRET` 延后 / bus error 仅观测口不进 ISA / 单后端 interpreter 等边界 MUST 有登记行或负例测试

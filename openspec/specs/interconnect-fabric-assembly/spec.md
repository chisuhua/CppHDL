# interconnect-fabric-assembly Specification

## Purpose
TBD - created by archiving change fabric-assembly-layer. Update Purpose after archive.

## Requirements

### Requirement: fabric 装配层落点与 per-profile 抽象

装配层 MUST 落 `include/interconnect/fabric/`（ns `ch::interconnect::fabric`）；per-profile 装配骨架 MUST 覆盖 MemMapped + PacketChannel 两族（架构全家族），首批实施 MUST 仅 MemMapped；MUST NOT 造空 Trait/空模板参数/占位文件

#### Scenario: 目录与命名族

- **WHEN** WHEN 新增装配层头文件
- **THEN** THEN 位于 include/interconnect/fabric/ 且 ns 为 ch::interconnect::fabric

### Requirement: 装配 Component 形态

fabric Component MUST 为 `ch::Component` 子类，端口 MUST 为具名 `__io` 端口结构体（全 `ch_in`/`ch_out`），`rst_n` 在根级，产物无 `unnamed_*` 端口

#### Scenario: 组件端口面

- **WHEN** WHEN 实例化 MemMapped fabric 组件并 emit RTL
- **THEN** THEN 顶层端口名集==手推期望集且无 unnamed_*

### Requirement: 依赖单向无环

fabric MUST 依赖 `interconnect/{core,proto,canonical}` + `chlib`，MUST NOT include `ch-stream/**`/`axi4/**`/`cpu/**`/`ch-cpu/**`/`ch-cache/**`/`ch-dev/**`/`noc/**`；既有库 MUST NOT 反向 include `fabric/**`

#### Scenario: 依赖边界

- **WHEN** WHEN 扫描 include 闭包
- **THEN** THEN 命中任一禁止路径即判红

### Requirement: core helper-only 纪律

`include/interconnect/core/**` MUST NOT 出现 `__io(` 或 `public ch::Component`；Component 只允许在 `fabric/**`

#### Scenario: helper-only 守卫

- **WHEN** WHEN core/ 内出现组件形态
- **THEN** THEN 护栏判红

### Requirement: 功能等价性分层判据

公共可等价子集 MUST 逐拍+载荷精确 vs legacy golden（手推期望）；多 master 争用 MUST 用契约判据（不比较 grant 序列）；非等价行 MUST 用事务级 scoreboard/迁移验证（不得逐拍差分、不得仅凭登记放行）；每格 MUST 配判别变异

#### Scenario: 等价验证

- **WHEN** WHEN 运行 fabric 对 legacy 等价判据
- **THEN** THEN 三层判据各自绿且变异均转红

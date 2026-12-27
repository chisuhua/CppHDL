# noc-routing-contract Specification

## Purpose

定义 **NoC 多跳路由层**（`include/noc/` · namespace `ch::noc`）的契约 —— 协议中立的单跳接口（`ch_stream<PacketChannelPayload>` 平铺具名端口，`payload` = 打包 `ch_uint<W_total>`）与通用 router（`Route` 双模型：标量 `route_port` + 硬件 `select_port`；`Route::Ports` 绑定接口；`NocRouter` / `NocMesh2D` 薄 Component），首期实现确定性 XY · 单 VC · wormhole 锁 · hop-local RR · 输入 FIFO(2) · ready/valid 反压 · 2D mesh。

- **覆盖**：① **单跳接口契约**（端口方向、平铺具名端口、`dst`/`last` 解码、`opcode`/`fields`/`extra` 逐位透传、`dst` 越界逐 beat drain）⇒ ⇒ ② **通用 router 与 `Route` 双模型**（`route_port` == `select_port` 穷举等价；pilot `Mesh2DXY` 的 XY 维序 / 边界不 wrap / loopback / 退化几何；非 mesh toy `Route` 可插拔）⇒ ⇒ ③ **wormhole 锁 / 全驱动 / 复位 / hop-local 公平 / 方向级 CDG 无环** ⇒ ⇒ ④ **首期范围边界**（`W_total ≤ 64`；多 VC / 自适应 / credit / QoS / 多播不在首期）⇒ ⇒ ⑤ **依赖边界与产物面**（`include/noc/**` 只依赖 core/chlib/canonical 类型；`NocRouter` / `NocMesh2D` 端口名模板 `p{i}_*` / `l{n}_*`）。
- **为什么存在**：ADR-102 已把多跳路由层定位为独立库层（`include/noc/` · ns `ch::noc`）并给出可机判 V1–V14；L1 只做单跳静态译码交换（ADR-092 D1:40），多跳路由能力无库级落点。
- **边界**：本 capability 只管路由层的单跳接口、`Route` 策略接口与 router/mesh 行为；**不**管辖 L1 core / L2 适配器 / fabric 装配层（各自能力）与具体产品线的 SoC 组合。

## Requirements

### Requirement: NoC 单跳接口契约

`include/noc/` 的每端口 MUST 为平铺具名 `ch_stream<PacketChannelPayload>`（`payload` = 打包 `ch_uint<W_total>`，`W_total <= 64`）；router MUST 只读 `dst`/`last`，`opcode`/`fields`/`extra` MUST 逐位透传；`dst` 越界 MUST 队首逐 beat drain 且不占仲裁/锁/不发错误应答

#### Scenario: 端口面与越界行为

- **WHEN** WHEN 驱动 `dst ∉ [0,W*H)` 的多拍包
- **THEN** THEN 该输入逐 beat drain 且不向任何输出口发请求

### Requirement: 通用 router 与 Route 双模型

router MUST 由 `Route` 策略参数化（标量参考 `route_port` + 硬件 `select_port` 穷举等价 + `Route::Ports` 四方法绑定接口 + `LocalPortsView`）；pilot `Mesh2DXY` MUST 实现 XY 维序/边界不 wrap/loopback；非 mesh toy Route MUST 可插拔

#### Scenario: 拓扑可插拔性

- **WHEN** WHEN 以 toy Route（DEG=3/kLocalPort=2/端口置换）编译并运行
- **THEN** THEN 行为正确且变异硬编码 mesh ⇒ 判红

### Requirement: wormhole 包级锁与全驱动

每输出口 MUST 实现 framing 锁（`next_locked = !last_fire & (locked OR out_valid)`）与 `pop_en` 败者不弹门控；`out_valid` MUST NOT 组合依赖 `out_ready`；无效拍 `out_valid=0` 且 `out_payload=0`；复位期 `out_valid=0`/`in_ready=0`

#### Scenario: 多拍包与反压

- **WHEN** WHEN 无 stall 直通后插入竞争者 / 包内空泡竞争 / 两输入争一输出
- **THEN** THEN 原包连续发完、锁保持、败者 FIFO 不弹

### Requirement: hop-local RR 公平

每输出口独立 RR，`last_fire` 后推进 `ptr=(cur_owner+1)%kDEG`；对持续请求输入 MUST 满足 `ΔC_o ≤ kDEG`（外部可观测）

#### Scenario: 公平性

- **WHEN** WHEN 多输入持续争同一输出口
- **THEN** THEN 每输入在有限包数内获授权

### Requirement: 死锁自由

方向级 CDG（LinkIn/LocalIn/Eject/Drop）MUST 无环；单 VC

#### Scenario: 死锁判据

- **WHEN** WHEN 对 Mesh2DXY 穷举 dst 建方向级 CDG
- **THEN** THEN 图无环且边界口无非法出边

### Requirement: 首期范围与扩展诚实性

首期 MUST 仅含单 VC/wormhole/FIFO(2)/RR/2D mesh；MUST NOT 预留空模板参数/空 Trait/未使用字段；M×S 单跳交换 MUST NOT 出现在 noc（owner=L1/fabric）

#### Scenario: 范围边界

- **WHEN** WHEN 扫描 noc/ 公开 Component 与字段
- **THEN** THEN 无单跳交换 Component 且无空扩展钩子

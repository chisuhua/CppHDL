# interconnect/fabric/ — 通用互连装配层（ADR-101）

`namespace ch::interconnect::fabric` —— L1 core + L2 适配器 -> 有具名端口的 `ch::Component`（per-profile 装配骨架）。

## 边界

- 装配层**不带 `ch-` 前缀**（ADR-101 D5 · `ch-*` 前缀留给可复用组件库/领域 IP）；
- per-profile 抽象先行：骨架头 `fabric_assembly.h` 按 profile 槽位参数化（`Ports` / `Adapter` / `Map` /
  `MSig` / `SSig` / `MasterGate` / `SlaveGate` / `build_core`），对 MemMapped 专属端口字段名 0 直接引用；
- 首批实施**仅 MemMapped**（`MemMappedFabric<M,S,AW,IDW,DW,SW,Map,Adapter>` + `FabricMemMappedPorts`）；
  `PacketChannel` 接入点只在 design.md 记载，不建占位文件 / 空 Trait / 空模板参数（ADR-093 D4）。

## 依赖边界（`scripts/verify_interconnect_fabric_boundary.sh` 守）

- **允许**：`interconnect/core/**` · `interconnect/proto/**` · `interconnect/canonical/**` · `interconnect/window_desc.h` ·
  `interconnect/l2_err_gate.h` · `interconnect.h`（既有聚合，不新增）· `chlib/**` · `core/**` · `bundle/**` · `utils/**`。
- **禁止**：`ch-stream/**` · `axi4/**` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `noc/**`；
- 反向：既有库 MUST NOT include `fabric/**`（`include/interconnect.h` 不新增聚合）；
- `include/interconnect/core/**` helper-only：`__io(` / `public ch::Component` 命中 0（Component 只允许 `fabric/**`）。

## 组件形态

- `MemMappedFabric`：`__io(ch_in<ch_bool> rst_n{"rst_n"}; FabricMemMappedPorts<...> ports;)`；
  master 侧 `m{i}_*`、slave 侧 `s{j}_*` 平铺具名（`i∈[0,M)` / `j∈[0,S)`）；无 `unnamed_*` 端口。
- 两几何实参：
  - Lite 2×2 = `<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`
  - Full 4×4 = `<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`
- `rst_n` 低有效；复位语义与边界清单见 change 的 `design.md`。

## 分工

| 层 | 落点 |
|---|---|
| 协议无关局部 stream 组合子 / 视图层 | `include/ch-stream/**`（ADR-100） |
| 多跳路由层 | `include/noc/**`（ADR-102） |
| 协议语义 / 适配 | `include/interconnect/proto/**`（L2） |
| 装配层（本目录） | `include/interconnect/fabric/**` |
| legacy 互连 | `include/axi4/**`（验证期存活 · 移除另立 change） |

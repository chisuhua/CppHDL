# noc/ — NoC 多跳路由层

Child of `include/AGENTS.md`（ADR-102）。命名空间 `ch::noc`；**不带 `ch-` 前缀**（独立层，ADR-101 D5）。

## 结构

| 文件 | 职责 |
|---|---|
| `route.h` | `Route` 双模型接口（标量 `route_port` + 硬件 `select_port`）+ `Route::Ports` 绑定接口 + `LocalPortsView` concept |
| `mesh_2d_xy.h` | pilot `Mesh2DXY<W,H>`（XY 维序 · 边界不 wrap · loopback · `kDEG=5` · `kLocalPort=0` · `kDropPort=5`） |
| `noc_router_core.h` | `NocRouterCore<Payload,Route>` helper（非 Component · 输入 FIFO(2) 打包位向量 · wormhole 锁 · hop-local RR · 越界排水） |
| `noc_router.h` | `NocRouter<Payload,Route>` Component 薄包装（`__io(rst_n; Route::Ports ports;)`） |
| `noc_mesh_2d.h` | `NocMesh2D<W,H,Payload>` Component（`W*H` 个 router + 邻接 + tie-off）+ `NocMesh2DBuilder` helper |
| `../noc.h` | 聚合入口 |

## 依赖边界

- **允许**：`ch.hpp`、`core/**`、`chlib/**`、`lnode/literal_ext.h`、`interconnect/canonical/packet_channel.h`、`interconnect/canonical/fields.h`。
- **禁止**（include 闭包）：`interconnect/{proto,fabric,core}/**`、`canonical/{mem_mapped,stream_link}.h`、`bundle/axi*`、`cpu/**`、`ch-cpu/**`、`ch-cache/**`、`ch-dev/**`、`ch-stream/**`、`axi4/**`。
- **反向禁止**：既有库 MUST NOT include `noc/**`。
- 护栏：`scripts/verify_noc_boundary.sh`（正反 + `.d` 闭包）。

## 端口命名模板

- router（`NocRouter<Payload,Route>`，`DEG=Route::kDEG`）：根 `rst_n` + 每口 `i ∈ [0,DEG)`：
  `p{i}_in_valid` / `p{i}_in_payload` / `p{i}_in_ready` / `p{i}_out_valid` / `p{i}_out_payload` / `p{i}_out_ready`
  （共 `1 + 6*DEG` 根；`payload` 为打包 `ch_uint<W_total>`）。
- mesh（`NocMesh2D<W,H,Payload>`）：根 `rst_n` + 每节点 `n=y*W+x`：
  `l{n}_in_valid` / `l{n}_in_payload` / `l{n}_in_ready` / `l{n}_out_valid` / `l{n}_out_payload` / `l{n}_out_ready`
  （共 `1 + 6*W*H` 根；方向口 `E↔W` / `N↔S` 内部互连，边界口 tie-off 用真实位宽）。
- 节点地址 `node_id(x,y)=y*W+x`，地址空间 `[0, W*H)`；`Mesh2DXY` 端口序 `0=Local,1=E,2=W,3=N,4=S`。

## 已知限制

- **单 VC + 确定性 XY + 无 watchdog**：首期无死包检测；若上游包永不以 `last=1` 结束，该输入口永久 HOL，调用方义务每包以 `last=1` 收尾。
- `W_total ≤ 64`（`W_TOTAL_GT_64` 编译期拒绝）；首期不支持多 VC / 自适应 / credit / QoS / 多播 / 多本地口。
- 首期不提供内部观测/debug 计数端口。

## 判据

`tests/test_noc_router.cpp`（target `test_noc_router` · `add_dual_backend_test` · `TIMEOUT 600`）；compile_fail TUs 在 `tests/compile_fail/noc_*.cpp`。

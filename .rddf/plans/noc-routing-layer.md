# noc-routing-layer Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：架构/行为权威 = `docs/adr/ADR-102-noc-routing-layer.md`（D1–D11 · V1–V14）；
> 范围/AC = `.rddf/improvements/noc-routing-layer.md`（A1–A14）+ `openspec/changes/noc-routing-layer/proposal.md`
> （`## Acceptance` A1–A14 · spec delta `noc-routing-contract`）。
> **显式零 diff 面**：`include/interconnect/**` · `include/chlib/**` · `include/core/**` · `include/bundle/**` ·
> `include/utils/**` · `include/ch-stream/**` · `include/{axi4,cpu,ch-cpu,ch-cache,ch-dev}/**` · `src/**` ·
> `docs/architecture/generic-interconnect-architecture.md`（stale DAG 句归 fabric change）。

**Goal:** 在 `include/noc/**`（ns `ch::noc`）+ `include/noc.h` 落 NoC 多跳路由层：协议中立单跳接口（`ch_stream<PacketChannelPayload>`
平铺具名端口 · `W_total ≤ 64`）· `Route` 双模型（标量 `route_port` + 硬件 `select_port` + `Route::Ports` + `LocalPortsView`）·
pilot `Mesh2DXY` · `NocRouterCore`/`NocRouter`/`NocMesh2D`/`NocMesh2DBuilder`（单 VC · wormhole · 输入 FIFO(2) · hop-local RR），
配 V1–V14 判据（双后端 parity + 3 个 compile_fail 负例 + CDG 测试级判据）与 4 个护栏脚本。

**Architecture:** 逻辑全在 `NocRouterCore<Payload, Route>`（helper）里（输入 FIFO 用打包位向量避开 `serialize` >64 截断，
恰调一次 `stream_fifo_connect_ready`，`out_valid` 不组合依赖 `out_ready`，framing 锁
`next_locked = !last_fire & (locked OR out_valid)`，`pop_en` 带 `sel_owner==i` 门控）；`NocRouter` 是 Component 薄包装；
`NocMesh2D` 组合 `W*H` 个 `NocRouter` + 邻接 + tie-off，根端口数 `6*W*H+1`。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, Verilator 后端（`DUAL_BACKEND_TEST_PAIR` + `verilator_e2e`）,
compile_fail CTest（`expect_compile_failure.cmake`）, bash 护栏（`--self-test`）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/noc/route.h` | `Route` 双模型接口（标量 `route_port` + 硬件 `select_port`）+ `Route::Ports` 绑定接口 + `LocalPortsView` concept |
| `include/noc/mesh_2d_xy.h` | pilot `Mesh2DXY<W,H>`（XY 维序 · 边界不 wrap · loopback · `kDEG=5` · `kDstWidth = compute_idx_width(W*H)`） |
| `include/noc/noc_router_core.h` | `NocRouterCore<Payload, Route>` helper：输入 FIFO(2) 打包位向量 + framing 锁 + hop-local RR + 越界排水 + 全驱动 |
| `include/noc/noc_router.h` | `NocRouter<Payload, Route>` Component（`__io(ch_in<ch_bool> rst_n{"rst_n"}; Route::Ports ports;)` 薄包装） |
| `include/noc/noc_mesh_2d.h` | `NocMesh2D<W,H,Payload>` Component（`W*H` 个 `NocRouter` + 邻接 + tie-off · `6*W*H+1` 根端口）+ `NocMesh2DBuilder` helper |
| `include/noc.h` | 聚合入口 |
| `include/noc/AGENTS.md` | noc 档边界 / 依赖 / 命名模板 `l{n}_in_*`·`l{n}_out_*` / 已知限制 |
| `scripts/verify_noc_boundary.sh` | V2 依赖边界（正反 + `.d` 闭包 + 白名单）护栏 |
| `scripts/verify_noc_protocol_neutral.sh` | V3① 独立 noc 协议中立扫描 profile 护栏 |
| `scripts/verify_noc_single_hop_guard.sh` | V4 公开 Component 白名单（禁单跳交换）护栏 |
| `scripts/verify_noc_ready_ownership.sh` | ready 接线所有权护栏（`stream_fifo_connect_ready` 恰一次 / 无二次写 ready） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_noc_router.cpp` | 双后端判据源（target `test_noc_router` · `verilator_e2e`）：穷举等价 / XY / 越界 drain / wormhole / RR / toy Route / 端口表 / 协议不透明 / CDG / 退化几何 / 负例对照 |
| `tests/compile_fail/noc_w_total_gt_64.cpp` | 负例 TU（token `W_TOTAL_GT_64`） |
| `tests/compile_fail/noc_dst_width_mismatch.cpp` | 负例 TU（token `DST_WIDTH_MISMATCH`） |
| `tests/compile_fail/noc_node_count_exceeds_dst_w.cpp` | 负例 TU（token `NODE_COUNT_EXCEEDS_DST_W`） |
| `tests/compile_fail/noc_positive_control.cpp` | 正例对照 TU |
| `openspec/changes/noc-routing-layer/design.md` | 端口名探针结论 · 几何↔`DST_W` 选型表 · 任务依赖与中间可编译点 · 观测/证据表 · 变异清单 |
| `.rddf/reviews/noc-routing-layer-verify.md` | 验收报告（逐条 AC 判定 + 工具证据 + 遗留清扫 + 轮次） |

---

### Task 1: 端口名探针先行 + `design.md` 钉死项（V6 / A6 前置）

**Files:**
- Create: `openspec/changes/noc-routing-layer/design.md`
- Create: `tests/test_noc_router.cpp`

- [ ] **Step 1 (Red)**：写最小探针 DUT：`struct ProbePorts { ch_in<ch_bool> p0_in_valid{"p0_in_valid"}; ... };` 与 `struct Probe : ch::Component { __io(ch_in<ch_bool> rst_n{"rst_n"}; ProbePorts ports;); }`，用 `toVerilog` / 端口表断言实测 `Route::Ports ports;` 成员在 `__io` 下的产物端口名是 `p{i}_*` 还是 `ports_p{i}_*`；断言「精确等于 `p{i}_*` 形态」→ 红（若实际被前缀化则结论即为设计需调整）
- [ ] **Step 2**：写 `design.md`：记录探针实测结论（端口前缀规则 ⇒ `Route::Ports` 成员形态定稿）；写 ① 几何 ↔ `DST_W` 选型表（`kDstWidth = compute_idx_width(W*H)`：`1×1 ⇒ 1` · `1×2/2×1 ⇒ 1` · `2×2 ⇒ 2` · `3×2 ⇒ 3` · `4×4 ⇒ 4`）；② 任务依赖与中间可编译点（port 探针 → Route/Ports → router core → mesh → 判据/护栏）；③ 端口名对照表（router `p{i}_*` · mesh `l{n}_in_*`/`l{n}_out_*` · 根端口数 `6*W*H+1`）；④ 本地口命名 `n=y*W+x`
- [ ] **Step 3 (Green)**：探针用例按实测结论断言通过（精确端口名集合 == 手推期望集）；`grep -n "端口名探针\|几何 ↔" openspec/changes/noc-routing-layer/design.md` 命中
- [ ] **Step 4**：`design.md` 写入探针结论后，确认 `Route::Ports` 成员形态与 Task 2/4/6 一致（后续 task 引用同一命名）
- [ ] **Step 5**：不 commit（按仓约定留待 archive 统一提交）

### Task 2: `Route` 双模型 + `Mesh2DXY` + 穷举等价（A7 穷举部分）

**Files:**
- Create: `include/noc/route.h`
- Create: `include/noc/mesh_2d_xy.h`
- Create: `include/noc/AGENTS.md`
- Create: `tests/compile_fail/noc_w_total_gt_64.cpp`
- Create: `tests/compile_fail/noc_dst_width_mismatch.cpp`
- Create: `tests/compile_fail/noc_node_count_exceeds_dst_w.cpp`
- Modify: `tests/test_noc_router.cpp`

- [ ] **Step 1 (Red)**：在 `tests/test_noc_router.cpp` 写穷举等价用例：对 `Mesh2DXY<W,H>` 全部 `dst ∈ [0,2^DST_W)`，硬件 `select_port(node_id, in_port, dst)` 全 `in_port` 等于标量参考 `route_port(node_id, in_port, dst)`（手算期望）；并断言 `kDstWidth != DST_W` 触发 `static_assert` token `DST_WIDTH_MISMATCH`、`kNodeCount > 2^DST_W` 触发 token `NODE_COUNT_EXCEEDS_DST_W`（先写负例 TU 文件，稍后 Task 7 注册）→ 红
- [ ] **Step 2**：写 `route.h`：`Route` concept/策略接口（`kDEG` / `kLocalPort` / `kDropPort` / `kNodeCount` / `kDstWidth` · 标量 `route_port(node_id, in_port, dst)` · 硬件 `select_port(...)` · `Route::Ports` 四方法绑定接口 · `LocalPortsView` concept）；写 `mesh_2d_xy.h`：`Mesh2DXY<W,H>`（XY 维序 · 边界不 wrap · `node_id=y*W+x` · `kDEG=5` · `kLocalPort` 按 ADR-102 表 · `kDstWidth = compute_idx_width(W*H)` · loopback `dst==node_id`）
- [ ] **Step 3 (Green)**：穷举等价用例绿（可用 host 编译运行的最小用例，无需全 DUT）；`include/noc/AGENTS.md` 写边界/依赖/命名模板/已知限制（死包无 watchdog）
- [ ] **Step 4**：`static_assert` 负例 TU 写好（`tests/compile_fail/noc_dst_width_mismatch.cpp` token `DST_WIDTH_MISMATCH` · `tests/compile_fail/noc_node_count_exceeds_dst_w.cpp` token `NODE_COUNT_EXCEEDS_DST_W` · `tests/compile_fail/noc_w_total_gt_64.cpp` token `W_TOTAL_GT_64`）
- [ ] **Step 5**：`nice -n 10 cmake --build build --target test_noc_router -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` 绿

### Task 3: 4 个护栏脚本 + 登记（A2 / A3① / A4 / A11 相关）

**Files:**
- Create: `scripts/verify_noc_boundary.sh`
- Create: `scripts/verify_noc_protocol_neutral.sh`
- Create: `scripts/verify_noc_single_hop_guard.sh`
- Create: `scripts/verify_noc_ready_ownership.sh`
- Modify: `.github/workflows/ci.yml`
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: `AGENTS.md`

- [ ] **Step 1 (Red)**：写 4 个脚本头（判据 / 反向判据 / 判别力自证）与初版主逻辑，先跑 → 红：`verify_noc_boundary.sh`（`include/noc/**` + `include/noc.h` 直接 include + `.d` 闭包不得命中 `interconnect/{proto,fabric,core}/**` · `canonical/{mem_mapped,stream_link}.h` · `bundle/axi*` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `ch-stream/**` · `axi4/**`；反向既有库不得 include `noc/**`）；`verify_noc_protocol_neutral.sh`（独立 noc profile，**不复用** `interconnect_protocol_isolation.py` 的全三族豁免词 + `L1_FORBIDDEN` 逻辑）；`verify_noc_single_hop_guard.sh`（公开 Component 白名单首期 = `NocRouter` · `NocMesh2D`，禁公开静态 `dst→端口` M×S 交换 Component，反向证明 `NocRouter` 多跳路由在位）；`verify_noc_ready_ownership.sh`（`stream_fifo_connect_ready` 恰一次 · 无二次写 ready · 覆盖 `include/noc/**`）
- [ ] **Step 2**：逐脚本实现 `--self-test` 投毒必红 + 还原复绿（`verify_noc_boundary.sh`：include `interconnect/proto` ⇒ 必红；`verify_noc_protocol_neutral.sh`：投毒协议专属词 ⇒ 必红；`verify_noc_single_hop_guard.sh`：新增一个公开单跳交换类 ⇒ 必红；`verify_noc_ready_ownership.sh`：漏 `stream_fifo_connect_ready` / 二次写 ready ⇒ 必红）；可执行位设置
- [ ] **Step 3 (Green)**：4 脚本主检 + `--self-test` 全绿
- [ ] **Step 4**：登记三处（`ci.yml` 调用点 + `.rddf/checks/guard-reachability.md` + 根 `AGENTS.md §护栏索引`，各 4 条）；`bash scripts/verify_guard_reachability.sh` 绿
- [ ] **Step 5**：`bash scripts/verify_interconnect_protocol_isolation.sh` 绿（不受影响）；不 commit

### Task 4: `NocRouterCore` + `NocRouter`（wormhole 锁 / 全驱动 / 复位 / RR）

**Files:**
- Create: `include/noc/noc_router_core.h`
- Create: `include/noc/noc_router.h`
- Modify: `tests/test_noc_router.cpp`

- [ ] **Step 1 (Red)**：加 `DUAL_BACKEND_TEST_PAIR` 用例（`test_noc_router` 带 `verilator_e2e`）：状态方程判据——单拍包 / 背靠背包 / 全双工独立 / 无效拍 `out_valid=0` 且 `out_payload=0` / 复位清空 + 中途复位丢包 + 复位期 `out_valid=0`·`in_ready=0` / `out_valid` 不组合依赖 `out_ready`；判别场景：① 无 stall 头拍直通后插入竞争者；② 包内空泡期竞争者持续请求；③ 败者不弹 FIFO；先写手推期望 → 红
- [ ] **Step 2**：写 `noc_router_core.h`：`NocRouterCore<Payload, Route>`（输入 FIFO(`DEPTH=2`) 用打包位向量 `ch_uint<W_total>` 避开 `serialize` 截断 · 恰调一次 `stream_fifo_connect_ready` · framing 锁 `next_locked = !last_fire & (locked OR out_valid)` · `pop_en` 带 `sel_owner==i` 门控 · hop-local RR `ptr` 在 `last_fire` 推进 `(cur_owner+1)%kDEG` · `dst` 越界队首逐 beat drain 不占仲裁/锁/不发错误应答 · 禁 chlib 仲裁黑盒）；写 `noc_router.h`（`NocRouter<Payload, Route>` 薄包装 Component · `__io(ch_in<ch_bool> rst_n{"rst_n"}; Route::Ports ports;)` · `static_assert(W_total <= 64, "W_TOTAL_GT_64")`）
- [ ] **Step 3 (Green)**：`ctest --test-dir build -R test_noc_router --output-on-failure` 绿（interpreter + verilator）
- [ ] **Step 4**：加公开 `get_port_value` 观测辅助（若需要）与测试包装 DUT（每个 `TEST_CASE` 驱动 `rst_n` 含 wrapper `rst_n <<` 形态）；测试注释**不点名带 `rst_n` 的组件类名**
- [ ] **Step 5**：`nice -n 10 cmake --build build --target test_noc_router -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` + 运行绿

### Task 5: 通用 router 可插拔 toy Route + `node_id` 边界（A5）

**Files:**
- Modify: `tests/test_noc_router.cpp`

- [ ] **Step 1 (Red)**：写 toy `Route`（`DEG=3` · `kLocalPort=2` · 方向口索引置换 · `node_id ≠ 0` · 覆盖 `kDropPort`）可插拔用例：行为正确且端口置换生效；`node_id == Route::kNodeCount` ⇒ `describe()` 抛 `CHFATAL_EXCEPTION`（`REQUIRE_THROWS`），`node_id == Route::kNodeCount - 1` 合法；先写期望 → 红
- [ ] **Step 2**：实现 toy Route + node_id 边界断言（注意 `static_assert` 内写全 `Route::kNodeCount`；`drive_out` 内部空闲清零一次）
- [ ] **Step 3 (Green)**：toy 用例 + node_id 边界用例绿；双后端 parity
- [ ] **Step 4**：确认 router 主体无 mesh 几何/坐标硬编码（`grep -rn "W\*H\|node_id / W\|node_id % W" include/noc/noc_router_core.h` 空）
- [ ] **Step 5**：重建 + 运行绿

### Task 6: `NocMesh2D` + `NocMesh2DBuilder` + XY / 边界 / 越界 drain / 退化几何（A7）

**Files:**
- Create: `include/noc/noc_mesh_2d.h`
- Modify: `include/noc.h`
- Modify: `tests/test_noc_router.cpp`

- [ ] **Step 1 (Red)**：写 mesh 判据用例：`NocMesh2D<W,H,Payload>` 非平凡几何 + `W=1` / `H=1` / `1×1` 退化（`1×1 ⇒ DST_W=1`）；XY 维序；**边界不 wrap**（tie-off 全量表 · 真实位宽）；**越界只在非 2 幂节点数测**（如 `3×2`：`dst=W*H=6`、`2^DST_W-1=7`）⇒ 队首逐 beat drain · 不向任何输出口发请求 · 不占仲裁/锁 · 不发错误应答 · 并发合法包路由/锁不受扰动；2 幂节点数测全编码合法且 `route_port` 不返回边界口；`dst==本节点` loopback；先写期望 → 红
- [ ] **Step 2**：写 `noc_mesh_2d.h`：`NocMesh2D<W,H,Payload>`（根 `rst_n` + `LocalPortsView` 结构体成员 · `W*H` 个 `NocRouter` + 邻接 + tie-off · 本地口命名 `l{n}_in_*`/`l{n}_out_*` · 根端口数 `6*W*H+1` · **只以 `ch_in` 为 `<<=` 左侧目标**：子 `ch_in` 由父 `ch_in` 驱动，父 `ch_out` 由子 `ch_out` 驱动，`io().l{n}_out_ready` 驱动 `child.p0_out_ready`，**切勿对父根 `io().l*_in_valid` 做 `<<=`**）· `NocMesh2DBuilder<W,H,Payload>` helper（宿主声明本地口面 · 同 `LocalPortsView` concept）；写 `include/noc.h` 聚合
- [ ] **Step 3 (Green)**：mesh 判据全绿；`--emit-rtl --hierarchical` + Verilator `--lint-only` 对 tie-off 全量表（真实位宽）绿
- [ ] **Step 4**：端口表断言：`NocRouter`（≥2 种 `kDEG` 含 toy）与 `NocMesh2D`（≥1 非平凡 `W×H`）扁平 + 层次化，顶层端口名集 + 逐根位宽 == 手推期望集（含 `rst_n` · 精确 `p{i}_...` / `l{n}_...` · 无 `unnamed_*`）
- [ ] **Step 5**：重建 + 运行绿

### Task 7: 协议不透明 / 公平 / CDG 无环 / compile_fail 注册（A3② / A9 / A10 / A12）

**Files:**
- Modify: `tests/test_noc_router.cpp`
- Modify: `tests/CMakeLists.txt`
- Create: `tests/compile_fail/noc_positive_control.cpp`

- [ ] **Step 1 (Red)**：加用例：① 协议不透明：全部 16 个 `opcode` × 非零 `fields`/`extra` 哨兵 · 多拍 + 反压逐拍逐位与源 beat 一致（`dst` 不改写）；② hop-local 公平：`ΔC_o = C_o(t_fire) − C_o(t) ≤ kDEG`（外部可观测 · 含间歇第三者 + 在途锁包）；③ CDG 无环：测试内用 host 标量 `route_port` 枚举全 `dst` 建方向级图（`LinkIn`/`LocalIn`/`Eject`/`Drop`）断无环/边界口无非法出边 + 同一判据函数配含环转向 toy `Route` 投毒必红（非 2D mesh 不在范围）；先写期望 → 红
- [ ] **Step 2**：实现用例与 CDG 判据函数；`tests/CMakeLists.txt` 注册 `add_dual_backend_test(test_noc_router SOURCES test_noc_router.cpp TIMEOUT 600)` + 3 个 compile_fail 独立 CTest（`expect_compile_failure.cmake` · 各 1 SRC + 1 TOKEN：`W_TOTAL_GT_64` / `DST_WIDTH_MISMATCH` / `NODE_COUNT_EXCEEDS_DST_W`）+ 正例对照 1（`noc_positive_control.cpp`）
- [ ] **Step 3 (Green)**：`ctest --test-dir build -R test_noc_router --output-on-failure` + `ctest --test-dir build -R "noc.*compile" --output-on-failure` 绿；`W_total == 64` 边界正例绿
- [ ] **Step 4**：验证 `include/noc` 剥注释后 `vc_id|credit|qos|adaptive` 命中 0（命令落 design.md）
- [ ] **Step 5**：`ctest -N -L verilator_e2e` 计数复核；不 commit

### Task 8: 判别变异自证 + `design.md` 证据表（A5/A8/A9）

**Files:**
- Modify: `openspec/changes/noc-routing-layer/design.md`

- [ ] **Step 1 (Red)**：在 `design.md` 列变异清单并逐条执行（每条记录：改哪一行 / 编译确认 / 转红项 / 还原重建 / 复绿）：仅 `present_na` 置锁 · 以 `out_valid==0` 清锁 · `pop_en` 去掉 `sel_owner==i` 门控 · 指针不推进 / 每拍空转 · 硬编码 mesh 端口序 / `kLocalPort=0` ⇒ 对应判据转红
- [ ] **Step 2**：逐条还原 + 重建 + 复绿；把每条结果写入 `design.md §变异`
- [ ] **Step 3 (Green)**：全部变异记录完整 + 还原后 `ctest --test-dir build -R test_noc_router --output-on-failure` 绿
- [ ] **Step 4**：`design.md` 写证据表（V6 端口表 / V8 wormhole / V9 公平 / V10 CDG / 变异结果 / 复现命令）
- [ ] **Step 5**：`grep -n "证据表" openspec/changes/noc-routing-layer/design.md` 命中；不 commit

### Task 9: 登记 / 文档 / 锚点 / ADR AC 映射回填（A1 / A12 / A13 / A14）

**Files:**
- Modify: `include/AGENTS.md`
- Modify: `.rddf/checks/public-api-surface.md`
- Modify: `.rddf/checks/example-only-headers.tsv`
- Modify: `scripts/verify_example_only_headers.sh`
- Modify: `.rddf/checks/input-port-required-registry.md`
- Modify: `.rddf/checks/runtime-budget-registry.tsv`
- Modify: `docs/CHANGELOG.md`
- Modify: `AGENTS.md`
- Modify: `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`
- Modify: `docs/adr/ADR-102-noc-routing-layer.md`

- [ ] **Step 1 (Red)**：先跑登记面护栏确认基线，补登记缺口后再复跑：`bash scripts/verify_test_counts.sh` · `bash scripts/verify_example_only_headers.sh` · `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh`
- [ ] **Step 2**：逐项改：① `include/AGENTS.md` 目录树增 `noc/`；② `public-api-surface.md` 登记清单增 `include/noc.h` + 新增公开符号；③ `example-only-headers.tsv`：若 `include/noc.h` 库侧零消费者则登记 + `scripts/verify_example_only_headers.sh` 的 `EXPECTED` **70 → 71**（被 `include/noc.h` 聚合的 leaf 头按 R5 不登记）；④ `.rddf/checks/input-port-required-registry.md` 增 `NocRouter` + `NocMesh2D` 两行（真实实例化用例指针 = `tests/test_noc_router.cpp` · per-TEST-CASE 驱动 · wrapper `rst_n <<` · 注释不点名类名）；⑤ `.rddf/checks/runtime-budget-registry.tsv`：实测 >300s 则登记行且 `budget_s` 与 CMake `TIMEOUT 600` 一致；⑥ `docs/CHANGELOG.md` 一条；⑦ `AGENTS.md` 根 `§NOTES` 5 锚点按实测 before→after 复算同步（新 lib 级 dual 计入 `riscv-mini` 历史桶）+ 非锚点快照；⑧ `docs/adr/ADR-101-*.md` / `ADR-102-*.md` **仅回填 AC 映射行与关联 change 指针**（决策正文/选项/后果/Verification 零 diff）
- [ ] **Step 3 (Green)**：`bash scripts/verify_test_counts.sh` · `bash scripts/verify_example_only_headers.sh` · `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh` · `bash scripts/verify_docs_links.sh` · `bash scripts/verify_guard_reachability.sh` 全绿
- [ ] **Step 4**：`bash scripts/verify_header_self_contained.sh` · `bash scripts/verify_header_odr.sh` 绿 + **两独立 TU 同 include `noc.h` 链接成功** + 安装树仓外编译/发射；`verify_port_naming` / `verify_component_naming` / `verify_hierarchical_port_naming` 绿；`git diff --stat <base>..HEAD -- docs/adr/ADR-10{1,2}-*.md` 仅 AC 映射行
- [ ] **Step 5**：`bash scripts/verify_openspec_delta.sh` 绿（capability `noc-routing-contract` 经 change spec delta ADDED）；不 commit

### Task 10: 全量验证 + 验收报告 + P2.5/P3

**Files:**
- Create: `.rddf/reviews/noc-routing-layer-verify.md`
- Modify: `openspec/changes/noc-routing-layer/tasks.md`

- [ ] **Step 1**：全量构建（预算 token + `nice -n 10`）+ `ctest --test-dir build -LE perf --output-on-failure` + `ctest --test-dir build -L verilator_e2e --output-on-failure` 全绿；全部护栏绿（含 4 个新脚本主检 + `--self-test`）
- [ ] **Step 2**：复核零 diff 面（`git diff --stat <base>..HEAD -- include/core include/chlib include/bundle include/utils include/interconnect include/ch-stream include/axi4 include/cpu include/ch-cpu include/ch-cache include/ch-dev src docs/architecture/generic-interconnect-architecture.md` 空）；依赖栈无环（`verify_interconnect_fabric_boundary.sh` 若 fabric 已落盘则复判）
- [ ] **Step 3**：落 `.rddf/reviews/noc-routing-layer-verify.md`（判据来源 / 逐条 A1–A14 判定 + 工具证据 / 失败项与路由 / 遗留清扫（本次范围内待办标记 / 半截实现 / 临时日志 / 被 skip 测试 / 未替换 mock）/ 已用轮次）
- [ ] **Step 4**：按 `tasks.md` 勾选完成项；暂停交付 P2.5 审查 4 选项给用户裁决（HARD pause —— 不替用户拍板）
- [ ] **Step 5**：按用户选择执行 P2.5 → P3 归档门（AC 验证 / 债务登记 / 按路径显式 add 的 commit 单独成段）

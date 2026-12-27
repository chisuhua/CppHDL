# noc-routing-layer 验收报告

- **判据来源**：`openspec/changes/noc-routing-layer/proposal.md` `## Acceptance`（A1–A14）·
  ADR-102 §5 V1–V14（AC 映射已回填 ADR-102 元数据）· `.rddf/improvements/noc-routing-layer.md`。
- **执行环境**：worktree `.rddf/wt/noc-routing-layer`（分支 `openspec/noc-routing-layer` ·
  基线 `991662d4`）· `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_VERILATOR=ON` ·
  Verilator 5.052（`本机 Verilator 安装前缀`）。
- **已用轮次**：1（首轮全绿）。

## 逐条 AC 判定 + 工具证据

| AC | 判定 | 证据（命令 + 输出摘要） |
|---|---|---|
| A1=V1 目录 / 命名 / 文档 / 公共面 | ✅ | `ls include/noc include/noc.h include/noc/AGENTS.md` 命中（`route.h`/`mesh_2d_xy.h`/`noc_router_core.h`/`noc_router.h`/`noc_mesh_2d.h`/`AGENTS.md` + 聚合头）；`grep -n "namespace ch::noc" include/noc/*.h` 逐文件命中；`grep -n "noc" .rddf/checks/public-api-surface.md` 2 行（`include/noc.h` 登记清单 + 新增公开符号）；`.rddf/checks/example-only-headers.tsv:84` + `verify_example_only_headers.sh` PASS（登记 70）；`verify_header_self_contained.sh` / `verify_header_odr.sh` PASS；**两独立 TU 同 include `noc.h` 链接成功**（`g++-14` 编译 `noc_tu1.o` + `noc_tu2.o` → 与 `libcpphdl.a` 链接 → 运行 `EMIT=OK ROUTE=1 RESULT: PASS`）；**安装树仓外编译 + 发射**（`cmake --install build --prefix /tmp/opencode/noc_install` → `include/cpp-hdl/noc.h` + `noc/*.h` + `lib/libcpphdl.a`；仅前缀 include 编译 consumer TU → 运行 → `toVerilogHierarchical` 发射 `consumer.v` 326825 B ⇒ `EMIT=OK`）；`docs/CHANGELOG.md:1` `## 2026-12-27`；`verify_port_naming.sh` / `verify_component_naming.sh` / `verify_hierarchical_port_naming.sh` PASS |
| A2=V2 依赖边界（正反 + `.d` 闭包） | ✅ | `bash scripts/verify_noc_boundary.sh` → `verify_noc_boundary: OK`；`bash scripts/verify_noc_boundary.sh --self-test` → `PASS`（投毒 proto/fabric/core/canonical/bundle/axi/cpu/ch-*/axi4 + 反向 + `.d` 闭包 各转红）；`verify_guard_reachability.sh` PASS（4 脚本登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` §护栏索引 67→71） |
| A3=V3 协议中立（两条） | ✅ | ① `bash scripts/verify_noc_protocol_neutral.sh` → `OK`；`--self-test` → `PASS`（独立 noc profile，投毒协议专属词必红）；② 行为不透明性 = `test_noc_router` contract suite `[noc][router][suite]`（16 opcode × 非零 `fields`/`extra` 哨兵 · 多拍 + 反压逐拍逐位一致）+ 变异自证见 design.md §7 |
| A4=V4 不重复单跳交换 | ✅ | `bash scripts/verify_noc_single_hop_guard.sh` → `OK`；`--self-test` → `PASS`（公开 Component 白名单 `{NocRouter, NocMesh2D}` + 反向多跳路由在位；投毒新增单跳交换类必红） |
| A5=V5 通用 router 可插拔 + `node_id` 边界 | ✅ | `ctest --test-dir build -R test_noc_router --output-on-failure` 全绿（含 `noc router: toy Route permutation + drop drain` `DEG=3` · `kLocalPort=2` · 端口置换 · `node_id≠0` · `kDropPort` 覆盖；`noc router: node_id boundary (kNodeCount-1 legal, kNodeCount throws)`）；变异 M6（硬编码 `kLocalPort=0`）· M7（硬编码 mesh 端口序 1↔2）均 RED（design.md §7） |
| A6=V6 单跳接口契约 + 产物端口表 | ✅ | `test_noc_router` `[noc][ports]`（router kDEG=5/3 + toy + mesh 2×2 · 扁平 + 层次化顶层端口名集与逐根位宽 == 手推集 · 无 `unnamed_*` · Verilator `--lint-only --top-module top` exit 0）；`ctest --test-dir build -R "noc.*compile" --output-on-failure` → `4/4 passed`（3 负例 TU token `W_TOTAL_GT_64` / `DST_WIDTH_MISMATCH` / `NODE_COUNT_EXCEEDS_DST_W` + 正例对照含 `W_total==64`） |
| A7=V7 2D mesh XY + 边界 + 穷举等价 | ✅ | `test_noc_router`：`[equiv][noc][route]`（`select_port` == `route_port` 全 `dst ∈ [0,2^DST_W)` 穷举 · 几何 1×1/1×2/2×1/2×2/3×2/4×4）；`[drop][mesh][noc]`（3×2 越界 `dst=6/7` drain + 并发合法包）；`[degen]`（1×2 / 2×1 / 1×1）；`[mesh][noc][xy]`（2×2 XY + loopback + 边界不 wrap）；`[mesh][noc][scalar]`（scalar 合法性 + 边界不 wrap + 几何 ↔ `DST_W` 表） |
| A8=V8 wormhole 锁 / 全驱动 / 复位 | ✅ | `test_noc_router` contract suite（单拍 / 背靠背包 / 全双工 / 复位中途丢包 / 无效拍清零 / 三判别场景）；变异 M1（仅 `present_na` 置锁）· M2（`out_valid==0` 清锁）· M3（去 `sel_owner==i` 门控）均 RED（design.md §7） |
| A9=V9 hop-local 公平性 | ✅ | `test_noc_router` contract suite 公平用例（`ΔC_o ≤ kDEG=5` · 指针空闲不空转）；变异 M4（指针不推进）· M5（指针每拍空转）均 RED（design.md §7） |
| A10=V10 死锁自由（测试级） | ✅ | `test_noc_router` `[cdg][mesh][noc]`：host 标量 `route_port` 全 `dst` 建方向级 CDG 无环（Mesh2DXY 2×2/3×2/1×2/2×1/1×1）+ 边界口无非法出边 + 毒化 `CyclicRoute`/`BoundaryBadRoute` 必红 |
| A11=V11 首期范围边界 | ✅ | 剥注释后扫描 `include/noc/**/*.h` + `include/noc.h`：`files=6 hits=0 []`（`vc_id|credit|qos|adaptive` 零命中）；无空模板参数 / 空 Trait / 未使用字段（ADR-093 D4） |
| A12=V12 capability + 判据 + 锚点 | ✅ | `openspec/changes/archive/2026-12-27-noc-routing-layer/specs/noc-routing-contract/spec.md`（归档后 = `openspec/specs/noc-routing-contract/spec.md` · capability `noc-routing-contract`）；`tests/test_noc_router.cpp` 7 个 `DUAL_BACKEND_TEST_PAIR`（`add_dual_backend_test` · `verilator_e2e` · `TIMEOUT 600`）；`verify_test_counts.sh` PASS（`CTEST_TOTAL` lib=391 · `VERILATOR_E2E_TOTAL` lib=98 · `DUAL_BACKEND_PARITY_TOTAL` 85 · `PAIRS` 444 · non-perf 396 · `tests/test_*.cpp` 202）；`verify_rst_n_wiring.sh` / `verify_input_port_required_registry.sh` PASS（`NocRouter` + `NocMesh2D` 两行）；`.rddf/checks/runtime-budget-registry.tsv:62`（budget 600 == TIMEOUT，实测 228s） |
| A13=V13 既有面零影响（白名单） | ✅ | `git status --short` 逐路径核对：改动仅限白名单（`include/noc/**` · `include/noc.h` · `tests/**` · 4 个新护栏脚本 · 登记表 / `ci.yml` / 根与 `include/AGENTS.md` / `CHANGELOG.md` / ADR-102 AC 映射行）；显式零 diff 各路径（`include/core|chlib|bundle|utils|interconnect|ch-stream|axi4|cpu|ch-cpu|ch-cache|ch-dev/**` · `src/**` · `docs/architecture/generic-interconnect-architecture.md`）无变更；`git diff -- docs/adr/ADR-102-noc-routing-layer.md` 仅 2 行（关联 change / AC 映射） |
| A14=V14 门控与夹具 | ✅ | ADR-102 已 Accepted（2026-12-26）⇒ 开工门控满足；夹具 = TB 直驱 `p{kLocalPort}_in` / 观测 `p{kLocalPort}_out`（其余口全量 tie-off：未驱动 `in_valid=0` · payload 0 · `out_ready` 显式值）；本地口 ⇄ fabric 端到端判据 = 集成验收门（Out of Scope 已登记） |

## 全量回归

- `cmake --build build --target tests/all examples/all samples/all tools/all` → `build_rc=0`（1142/1142）。
- `ctest --test-dir build -LE perf --output-on-failure` → **`100% tests passed, 0 tests failed out of 396`**
  （Label Time Summary：`base` 371 · `verilator_e2e` 100 · …；Total Test time (real) = 6215.09 sec）。
- `ctest --test-dir build -L verilator_e2e --output-on-failure` → **`100% tests passed, 0 tests failed out of 100`**
  （Total Test time (real) = 1605.01 sec；含 `test_noc_router`）。
- `ctest --test-dir build -R '^test_noc_router$' --output-on-failure` → PASS（real 228s）。
- 变异自证：M1–M7 逐条 RED → 还原（`diff -q` 逐字节一致）→ 重建 → 复绿（design.md §7）。

## 已知边界（非本 change 引入）

- `scripts/verify_interconnect_protocol_isolation.sh` 在基线 main 已因
  `include/interconnect/core/mem_mapped_core.h:58` 注释里的 `valid` 报红，与本次零 diff 面无关。
- `scripts/verify_runtime_budget_registry.sh` 因历史 17 条 `review_by=2026-12-24` 过期 fail-closed（基线同红）。
- `scripts/verify_public_api_visibility.sh` 在基线 main 已因既有归档 change（`ch-riscv-mini-soc` / `fabric-assembly-layer`）
  缺「## 用户可见变更」段报红（main 复跑同红），非本 change 引入。
- 本仓首期已知限制（`include/noc/AGENTS.md`）：单 VC · 无 watchdog（死包永不到 `last=1` ⇒ 永久 HOL）· `W_total ≤ 64` ·
  多 VC / 自适应 / credit / QoS / 多播不在首期。

## 遗留清扫

- 本次范围内无未完成标记 / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换 mock / 临时 fallback；
  变异投毒全部还原（`diff -q` 逐字节一致）；`tests/test_noc_router.cpp` 无 `SKIP`；`grep -rn "DBG\|MUT\|TBD\|TODO" include/noc tests/test_noc_router.cpp` 为空。
- 零 diff 面复核：白名单外的库/源码路径零变更（见 A13）。
- 派生登记面已同步：`.rddf/checks/product-lines.md` 经 `scripts/gen_product_lines.py` 重生（仅 4 行锚点随 AGENTS.md 更新）。

## 路由建议

无失败项；P2.5 审查 4 选项由用户裁决（HARD pause）。

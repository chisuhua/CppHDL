# noc-routing-layer

**ac_sharing**: full
**source_improvement**: noc-routing-layer
**siblings**: []

## Why

- **现状**：`include/noc/` 不存在，无多跳路由能力（ADR-092 D1:40「L1 不是多跳 NoC fabric」；`PacketChannelCore` 只有单通道
  1 深 FIFO）；ADR-101 D2 已把详细设计挂到 ADR-102，ADR-102 已 Accepted（2026-12-26 用户签批）⇒ `noc/` 开工门控解除。
- **漏了怎样**：`feat-generic-interconnect` 的「自定义 NoC 接口协议」能力无库级落点；`fabric` 单跳层的多跳使用侧无法验证；
  PacketChannel M×S 交换 owner 虽已定（L1/fabric）但无多跳消费方。
- **为什么 P1**：ADR-102 已签批且给出可机判 V1–V14；router 单元实现前置已满足（不需要 fabric V6 绿）⇒ 可独立交付。
…

> 完整 Why 见 `.rddf/improvements/noc-routing-layer.md`

## What Changes

**In Scope**:

- 新建 `include/noc/**`（ns `ch::noc`）+ `include/noc.h`（聚合入口）+ `include/noc/AGENTS.md`：
  - `Route` 策略接口（双模型 + `Route::Ports`）+ pilot `Mesh2DXY<W,H>`；
  - `NocRouterCore<Payload, Route>`（helper · 非 Component · 全逻辑）+ `NocRouter<Payload, Route>`（Component 薄包装 ·
    `__io(ch_in<ch_bool> rst_n{"rst_n"}; Route::Ports ports;)`）；
  - `NocMesh2D<W,H,Payload>`（Component · 根 `rst_n` + `LocalPortsView` 结构体成员 · `W*H` 个 `NocRouter` + 邻接 +
    tie-off）· `NocMesh2DBuilder<W,H,Payload>`（helper · 宿主声明本地口面 · 同 `LocalPortsView` concept）；
  - 本地口命名模板 `l{n}_in_*` / `l{n}_out_*`（`n=y*W+x`）· 根端口数 `6*W*H+1`；
  - 首期能力集 = 单 VC + 确定性 XY + hop-local RR + wormhole + 输入 FIFO(2) + ready/valid 反压 + 2D mesh；
  - **端口名探针先行（change 第 1 task）**：`__io(ch_in<ch_bool> rst_n{"rst_n"}; Route::Ports ports;)` 实测产物端口名
    （确认 `p{i}_*` 而非 `ports_p{i}_*`；若前缀化 ⇒ 按 design 调整 `Route::Ports`）· 结论回写 design；
  - **几何 ↔ `DST_W` 选型表**（`kDstWidth = compute_idx_width(W*H)`；测试用同 `DST_W` 的 `PacketChannelPayload`）：
    `1×1 ⇒ DST_W=1`（`compute_idx_width(1)=1`）· `1×2/2×1 ⇒ 1` · `2×2 ⇒ 2` · `3×2 ⇒ 3` · `4×4 ⇒ 4`；
  - `node_id` 边界：`node_id == Route::kNodeCount` ⇒ `describe()` 抛 `CHFATAL_EXCEPTION`；`kNodeCount-1` 合法。
- **判据**（ADR-102 V1–V14 · 双后端 parity `DUAL_BACKEND_TEST_PAIR` + `verilator_e2e` · 手推期望 · 判别变异）：
  - 路由等价穷举（`select_port` == `route_port` 全 `dst ∈ [0,2^DST_W)`）· mesh XY/边界/退化几何/loopback/越界 drain（V7）；
  - wormhole 锁 / 全驱动 / 复位 / 三判别场景 + 变异（V8）· hop-local 公平（V9）· 方向级 CDG 无环（V10）· 协议不透明性（V3）；
  - 通用 router 可插拔 toy `Route`（DEG=3 · kLocalPort=2 · 端口置换 · node_id≠0 · kDropPort 覆盖）（V5）；
  - 产物端口表 == 手推期望集（扁平 + 层次化 · ≥2 种 kDEG + NocMesh2D 非平凡几何 · Verilator lint）（V6）；
  - 负例 TU 3 个独立 CTest（`W_total > 64` token `W_TOTAL_GT_64` · `kDstWidth ≠ DST_W` token `DST_WIDTH_MISMATCH` ·
    `kNodeCount > 2^DST_W` token `NODE_COUNT_EXCEEDS_DST_W`）+ 正例对照 · `W_total == 64` 边界正例（V6/V7）；
  - 判据源固定 `tests/test_noc_router.cpp`（target `test_noc_router` · `add_dual_backend_test` · `verilator_e2e` ·
    `TIMEOUT 600`）。
- **护栏**（可机判 · 逐条 `--self-test` · 脚本名固定）：
  - `scripts/verify_noc_boundary.sh`（V2 · 依赖正反 + `.d` 闭包 + 白名单 · 投毒：include `interconnect/proto` ⇒ 必红）；
  - `scripts/verify_noc_protocol_neutral.sh`（V3① · 独立 noc 扫描 profile · **不**复用 `interconnect_protocol_isolation.py`
    含全三族豁免词 + `L1_FORBIDDEN` 的逻辑 · 投毒协议专属词 ⇒ 必红）；
  - `scripts/verify_noc_single_hop_guard.sh`（V4 · 公开 Component 白名单 · 投毒新增单跳交换类 ⇒ 必红）；
  - `scripts/verify_noc_ready_ownership.sh`（ready 接线 · 既有 `stream_ready_ownership` 不覆盖 `include/noc/**` ⇒
    新建专属 · 投毒漏 `stream_fifo_connect_ready`/二次写 ready ⇒ 必红）；
  - CDG 无环 = **测试级判据**（测试内用 host 标量 `route_port` 枚举全 `dst` 建方向级图并断无环/边界口无非法出边 ·
    同一判据函数配含环转向 toy `Route` 投毒必红）—— **不**在脚本里重写 XY 逻辑（避免第二真相）。
- **登记 / 文档 / 锚点**（路径/数值固定）：`public-api-surface.md` 登记清单增 `include/noc.h` + 新增公开符号（顶层扫描面）·
  `example-only-headers.tsv`：若 `include/noc.h` 被 `verify_example_only_headers.sh` 判零消费者则登记 + 脚本文本 `EXPECTED`
  **70 → 71**（被 `include/noc.h` 聚合的 leaf 头按 R5 不登记）· `CHANGELOG.md` · `include/AGENTS.md` 目录树增 `noc/` ·
  `include/noc/AGENTS.md` · `.rddf/checks/input-port-required-registry.md`（`NocRouter` + `NocMesh2D` 两行 · 真实实例化用例
  指针 · per-TEST-CASE 驱动 · wrapper `rst_n <<` · 测试注释不点名带 `rst_n` 类名）· `.rddf/checks/guard-reachability.md` /
  `ci.yml` / 根 `AGENTS.md §护栏索引` · `.rddf/checks/runtime-budget-registry.tsv`（`budget_s` 与 CMake TIMEOUT 一致）·
  CI 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` /
  `EXAMPLES_TEST_SOURCES` 按实测复算 · **新增 lib 级 dual 测试计入 `DUAL_BACKEND_PARITY_TOTAL` 的 `riscv-mini` 历史桶**）·
  新 capability 固定名 **`noc-routing-contract`** 经 spec delta ADDED ·
  **ADR AC 映射回填白名单**：允许改 `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` 与
  `docs/adr/ADR-102-noc-routing-layer.md` 的 **AC 映射行**（决策正文/选项/后果/Verification 零 diff · 判据：
  `git diff <base>..HEAD -- docs/adr/ADR-10{1,2}-*.md` 仅 AC 映射行变更）。
- **不改**：`include/interconnect/**` · `include/chlib/**` · `include/core/**` · `include/bundle/**` · `include/utils/**` ·
  `include/ch-stream/**` · `include/{axi4,cpu,ch-cpu,ch-cache,ch-dev}/**` · `src/**`（V13 显式零 diff 清单）；
  `docs/architecture/generic-interconnect-architecture.md`（stale DAG 句归 **fabric-assembly-layer** 修）。
- **共享登记面串行规则**：与 `fabric-assembly-layer` 共享 `AGENTS.md` 锚点 / `ci.yml` / `guard-reachability.md` /
  `include/AGENTS.md` / `CHANGELOG.md` / `input-port-required-registry.md` / `tests/CMakeLists.txt` ⇒ 实现可并行讨论，
  **共享文件落盘串行**（建议 fabric 先落盘 → noc 后落盘；后落盘者 rebase 后重算 5 锚点 + `§护栏索引` 计数）。

**Out of Scope**:

- ❌ **PacketChannel M×S 单跳交换 helper**（ADR-102 D8：owner = L1 `include/interconnect/core/**` · 实施归 fabric 的
  PacketChannel 批次 · ADR-101 V10）· 修改 `include/interconnect/**`。
- ❌ `fabric` 装配层本体（`fabric-assembly-layer` change）· legacy 移除 · 产品线迁移 / examples 集成。
- ❌ 多 VC · 自适应路由 · credit · QoS/优先级 · 无序交付 · CDC · 非 mesh 拓扑 · 多播/广播 · end-to-end 应答/重传 ·
  多本地口 · `W_total > 64` · 内部观测/debug 计数端口（ADR-102 D9）。
- ❌ 空模板参数 / 空 Trait / 未使用字段（ADR-093 D4 / ADR-102 D10）· 首期不做死包 watchdog（已知限制：`last` 永不到 ⇒ 永久 HOL，
  调用方义务每包以 `last=1` 结束）。
- ❌ **本地口 ⇄ fabric 单跳交换的端到端集成验收**（ADR-101 V9 dated 修订：`fabric V6 绿` + `legacy 移除` 为集成验收前置 ·
  由 fabric PacketChannel 批次回填）。
- ❌ 修改 ADR-102 / ADR-101 / ADR-092 / ADR-093 / ADR-100 **决策内容**（ADR-101 的 dated 修订已由 ADR-102 带入并签批）；
  仅允许回填 ADR-101/102 的 **AC 映射行**（见 In Scope 白名单）。

<!-- touched-components: -->

## Capabilities

- **新增**：`noc-routing-contract` —— `include/noc/` 多跳路由层契约（协议中立单跳接口 + 通用 `Route` 双模型/绑定接口 +

## Impact

- **正面**：① 多跳路由层有库级落点 + 单跳接口契约钉死；② 首期最小可行（XY + 单 VC + wormhole + RR）且判据可机判；
  ③ 两种形态（Component + helper）共用一份逻辑；④ 扩展接缝诚实（非 mesh toy 自证）。
- **负面**：wormhole + 单 VC ⇒ HOL 阻塞；XY 不感知拥塞；`Route` 双模型 + `Route::Ports` 实现复杂度高；`W_total ≤ 64` 限制；
  多 VC/自适应/优先级未来须新 ADR/change。
- **风险与缓解**：空钩子 ⇒ 不造空模板参/空 Trait + 诚实接缝 + toy 策略自证；死锁 ⇒ 方向级 CDG 可机判；`dst` 越界静默丢弃 ⇒
  契约明写 + 判据；`Route` 双模型漂移 ⇒ 穷举等价 AC；fabric 未建 ⇒ 夹具 + 集成验收门登记；回滚 = 删 `include/noc/**` +
  登记面回退（`include/interconnect/**` / legacy 零变化）。

## 用户可见变更

- **新增公开库目录 `include/noc/`（namespace `ch::noc`）** + 顶层聚合入口 `include/noc.h`：`Route` 双模型接口
  （标量 `route_port` + 硬件 `select_port`）+ `Route::Ports`（`RoutePorts<Payload,DEG>` / `NocLinkPort<I,WTotal>` ·
  平铺 `p{i}_*`）+ `LocalPortsView` concept；pilot `Mesh2DXY<W,H>`；`NocRouterCore<Payload,Route>` helper +
  `NocRouter<Payload,Route>` Component 薄包装；`NocMesh2D<W,H,Payload>` Component + `NocMesh2DBuilder<W,H,Payload>` helper。
- **新增 capability（主 spec）**：`openspec/specs/noc-routing-contract/spec.md`（change delta ADDED · 6 Requirement + 6 Scenario）。
- **无既有行为变化**：`include/core/**`、`include/chlib/**`、`include/bundle/**`、`include/utils/**`、
  `include/interconnect/**`、`include/ch-stream/**`、`include/{axi4,cpu,ch-cpu,ch-cache,ch-dev}/**`、`src/**` **零 diff**。
- **测试 / 登记 / 文档面**：新增 `tests/test_noc_router.cpp`（7 个双后端 pair + 端口表/穷举等价/CDG 用例）+ 3 个编译负例 TU +
  1 个正例对照（含 `W_total==64` 边界）；新增护栏 `scripts/verify_noc_boundary.sh` · `verify_noc_protocol_neutral.sh` ·
  `verify_noc_single_hop_guard.sh` · `verify_noc_ready_ownership.sh` 并登记 `ci.yml` / `.rddf/checks/guard-reachability.md` /
  根 `AGENTS.md §护栏索引`；公开 API 活账登记 `include/noc.h` + 新增公开符号；`docs/CHANGELOG.md` 更新；计数锚点同步；
  ADR-102 AC 映射 / 关联 change 回填（决策正文零改动）。

## Acceptance

> 单一权威 = ADR-102 §5 V1–V14 + 本节（AC 映射立项后回填 ADR-102）。每条 MUST 有工具证据（命令 + 输出摘要）；
> 禁止凭 AC 文本推断实现存在。`base` = 本 change 的基线 commit（占位）。

- [ ] **A1=V1 目录 / 命名 / 文档 / 公共面**：`include/noc/**` + `include/noc.h` + `include/noc/AGENTS.md` 存在；ns `ch::noc`；
  不带 `ch-` 前缀；公开 API 活账（「登记清单」+ 新增公开符号）；`noc.h` 库侧零消费者则登记 `example-only-headers.tsv` +
  脚本 `EXPECTED`；`verify_header_self_contained` / `verify_header_odr` + **两独立 TU 同 include `noc.h` 链接成功**；
  安装树仓外编译 + 发射；`CHANGELOG.md`；`verify_port_naming` / `verify_component_naming` / `verify_hierarchical_port_naming` 词表核对。
  **Evidence:** `bash scripts/verify_header_self_contained.sh` · `bash scripts/verify_header_odr.sh` · 两 TU 链接命令
- [ ] **A2=V2 依赖边界（正反 + `.d` 闭包）**：`include/noc/**` 与 `include/noc.h` 直接 include + `.d` 闭包 MUST NOT 含
  `interconnect/{proto,fabric,core}/**` · `canonical/{mem_mapped,stream_link}.h` · `bundle/axi*` · `cpu/**` · `ch-cpu/**` ·
  `ch-cache/**` · `ch-dev/**` · `ch-stream/**` · `axi4/**`；反向：既有库 MUST NOT include `noc/**`；护栏 + `--self-test`；
  登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
  **Evidence:** `bash scripts/verify_noc_boundary.sh` · `bash scripts/verify_noc_boundary.sh --self-test`
- [ ] **A3=V3 协议中立（两条）**：① 头文件 / 依赖白名单扫描（**独立 noc profile，不复用** `interconnect_protocol_isolation.py`
  含全三族豁免词 + `L1_FORBIDDEN` 的逻辑）；② 行为不透明性：全部 16 个 `opcode` × 非零 `fields`/`extra` 哨兵 · 多拍 + 反压下
  逐拍逐位与源 beat 一致；变异（`opcode`/`fields` 某 bit 参与选路或改值 ⇒ 判红）。
  **Evidence:** `bash scripts/verify_noc_protocol_neutral.sh` · `ctest --test-dir build -L verilator_e2e -R test_noc_router --output-on-failure`
- [ ] **A4=V4 不重复单跳交换（可机判）**：公开 `Component` 白名单（首期 `NocRouter` · `NocMesh2D`）· 禁公开静态 `dst→端口` M×S
  交换 `Component`；反向判据证明 `NocRouter` 多跳路由在位；`--self-test` 投毒新增一个公开单跳交换类必红。
  **Evidence:** `bash scripts/verify_noc_single_hop_guard.sh` · `bash scripts/verify_noc_single_hop_guard.sh --self-test`
- [ ] **A5=V5 通用 router 可插拔（含自证 + 变异 + `node_id` 边界）**：router 主体不硬编码 mesh 几何/坐标；非对称 toy `Route`
  （`DEG=3` · `kLocalPort=2` · 方向口索引置换 · `node_id ≠ 0` · 覆盖 `kDropPort`）可插拔且行为正确；变异：硬编码 `kLocalPort=0` /
  `E=1,W=2` 端口序 / mesh 坐标除法 ⇒ 判红；**`node_id` 边界**：`node_id == Route::kNodeCount` ⇒ `describe()` 抛
  `CHFATAL_EXCEPTION`，`node_id == Route::kNodeCount - 1` 合法。
  **Evidence:** `ctest --test-dir build -R test_noc_router --output-on-failure` · 变异清单
- [ ] **A6=V6 单跳接口契约 + 产物端口表**：端口方向按 D2 表 · 平铺具名 · 无 `unnamed_*` · `payload` = 打包 `ch_uint<W_total>`；
  `static_assert(W_total <= 64)` 有负例 TU（token `W_TOTAL_GT_64`）+ 边界正例 `W_total == 64`；`dst` 不改写；
  `opcode`/`fields`/`extra` 透传；**产物端口表断言**：`NocRouter`（≥2 种 `kDEG` · 含 toy）与 `NocMesh2D`（≥1 非平凡 `W×H`）·
  扁平 + 层次化 · 顶层端口名集 + 逐根位宽 == 手推期望集（含 `rst_n` · 精确 `p{i}_...` / 本地口名 · 无 `unnamed_*`）+
  Verilator `--lint-only`（`Route::Ports` 带 `::` 不匹配 `port_naming.py` 结构体正则 ⇒ 产物端口表是唯一可靠护栏）。
  **Evidence:** `ctest --test-dir build -R test_noc_router --output-on-failure` · Verilator lint 命令
- [ ] **A7=V7 2D mesh XY + 边界 + `Route` 穷举等价**：`node_id(x,y)=y*W+x`；XY 维序；**边界不 wrap**（tie-off 全量表 · 真实位宽 ·
  `--emit-rtl --hierarchical` + Verilator `--lint-only`）；**越界只在非 2 幂节点数测**（如 `3×2`：`dst=W*H=6`、`2^DST_W-1=7`）；
  2 幂节点数测全编码合法且 `route_port` 不返回边界口；`dst==本节点` loopback；`W=1`/`H=1`/`1×1` 退化（`1×1 ⇒ DST_W=1` ·
  `compute_idx_width(1)=1`）；几何 ↔ `DST_W` 表（design.md + 测试 payload 一致：`1×1→1` · `1×2/2×1→1` · `2×2→2` · `3×2→3` ·
  `4×4→4`）；**`dst` 越界 drain**（3×2 下 `dst=W*H` 与 `2^DST_W-1`：队首逐 beat drain · 不向任何输出口发请求 · 不占仲裁/锁 ·
  不发错误应答 · 期间并发的合法包路由/锁行为不受扰动 · 变异：越界 beat 参与仲裁 ⇒ 必红）；**穷举等价**：全部
  `dst ∈ [0,2^DST_W)` 硬件 `select_port` == `route_port`（手算）；`static_assert` 负例 TU：`kDstWidth ≠ DST_W`
  （token `DST_WIDTH_MISMATCH`）+ 自定义 `Route` `kNodeCount > 2^DST_W`（token `NODE_COUNT_EXCEEDS_DST_W`）。
  **Evidence:** `ctest --test-dir build -R test_noc_router --output-on-failure` · `ctest --test-dir build -R "noc.*compile" --output-on-failure`
- [ ] **A8=V8 wormhole 锁 / 全驱动 / 复位（状态方程 + 判别变异）**：状态方程按 D4（`cur_owner`/`sel_owner`/`out_valid`/
  `last_fire`/`next_locked`/`next_owner`/`next_ptr`/`pop_en`）；`out_valid` 不组合依赖 `out_ready`；单拍包 / 背靠背包；
  全双工独立；无效拍 `out_valid=0` 且 `out_payload=0`；复位清空 + 中途复位丢包 + 复位期 `out_valid=0`/`in_ready=0`；
  mesh 建图期无组合环；**判别场景（缺一不可）**：① 无 stall 头拍直通后插入竞争者（变异：仅 `present_na` 置锁 ⇒ 必红）；
  ② 包内空泡期竞争者持续请求（变异：以 `out_valid==0` 清锁 ⇒ 必红）；③ 败者不弹 FIFO（变异：`pop_en` 去掉 `sel_owner==i`
  门控 ⇒ 必红）；另配 released-too-early / re-arbitrate-mid-packet / last 后不释放 / 反转方向阻塞 / 无效 payload 非 0 各自转红。
  **Evidence:** `ctest --test-dir build -L verilator_e2e -R test_noc_router --output-on-failure` · 变异清单
- [ ] **A9=V9 hop-local 公平性**：`ptr` 在 `last_fire` 推进（用 `cur_owner`）· 无请求时组合扫描让位不写 `ptr`；
  `ΔC_o = C_o(t_fire) − C_o(t) ≤ kDEG`（端点按 D5 定义 · 含间歇第三者 + 在途锁包）；判别变异（不推进指针 ⇒ 饿死 · 指针每拍空转 ⇒ 各自判红）。
  **Evidence:** `ctest --test-dir build -R test_noc_router --output-on-failure`
- [ ] **A10=V10 死锁自由（测试级可机判）**：方向级 CDG（`LinkIn`/`LocalIn`/`Eject`/`Drop` · 含对端映射）无环；活性前提记录；
  **判据载体 = C++ 测试内建图**（用 host 标量 `route_port` 枚举全 `dst` 建图并断无环/边界口无非法出边；**不在脚本重写 XY 逻辑**）；
  同一判据函数配含环转向 toy `Route` 投毒必红（非 2D mesh 拓扑不在范围 · D6）。
  **Evidence:** `ctest --test-dir build -R test_noc_router --output-on-failure`（CDG 用例 + 毒化子用例）
- [ ] **A11=V11 首期范围边界**：多 VC / 自适应 / credit / QoS / 无序 / CDC / 非 mesh 拓扑 / 多播 / 重传 / 多本地口 /
  `W_total>64` 不属首期（可机判：剥注释后无对应设施/字段）；扩展点不造空模板参数/空 Trait/未使用字段（ADR-093 D4）。
  **Evidence:** `python3 -c` 剥 `//`/`/* */` 注释后 `grep -rnE "vc_id|credit|qos|adaptive" include/noc` 为空（命令落 design.md）
- [ ] **A12=V12 capability + 判据 + 锚点**：新 capability 固定名 **`noc-routing-contract`** 覆盖 **D2/D3/D4–D7/D9/D10/D11**；
  双后端 parity（`DUAL_BACKEND_TEST_PAIR` · 带 `verilator_e2e` 标签）+ 手推期望 + 判别变异；3 个负例独立 CTest
  （各 1 SRC + 1 TOKEN：`W_TOTAL_GT_64` / `DST_WIDTH_MISMATCH` / `NODE_COUNT_EXCEEDS_DST_W`）+ 正例对照 1；
  VerilatorBackend 用例顶层口宽 ≤ 64；同步根 `AGENTS.md §NOTES` 的 CI 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
  `DUAL_BACKEND_PARITY_*` · 新 lib 级 dual 测试计入 `riscv-mini` 历史桶）+ 非锚点快照；多 mesh 几何集中 1–2 个 target
  （`test_noc_router` · `TIMEOUT 600` · 实测 >300s 登记 runtime-budget-registry 行且 `budget_s` 一致 · 计入 Verilator 冷编译）；
  `rst_n` 登记义务两行（`NocRouter` + `NocMesh2D` · 真实实例化用例指针 · per-TEST-CASE 驱动 · wrapper `rst_n <<` ·
  注释不点名带 `rst_n` 的组件类名）。
  **Evidence:** `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh` ·
  `bash scripts/verify_test_counts.sh`
- [ ] **A13=V13 既有面零影响（白名单）**：允许新增 `include/noc/**` · `include/noc.h` · `tests/**`（含 `tests/CMakeLists.txt` ·
  compile_fail）· 指定护栏脚本 · 登记表 / `ci.yml` / 根与 `include/AGENTS.md` / `CHANGELOG.md`；
  **允许回填 ADR-101 / ADR-102 的 AC 映射行**（决策正文/选项/后果/Verification 零 diff）；**显式零 diff**：
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**` · `include/interconnect/**` ·
  `include/ch-stream/**` · `include/{axi4,cpu,ch-cpu,ch-cache,ch-dev}/**` · `src/**` · `docs/architecture/generic-interconnect-architecture.md`
  （stale DAG 句归 fabric change）；依赖栈无环（ADR-101 V5 复判）。
  **Evidence:** `git diff --stat <base>..HEAD -- include/core include/chlib include/bundle include/utils include/interconnect include/ch-stream include/axi4 include/cpu include/ch-cpu include/ch-cache include/ch-dev src docs/architecture/generic-interconnect-architecture.md`（空）·
  `git diff <base>..HEAD -- docs/adr/ADR-10{1,2}-*.md`（仅 AC 映射行）
- [ ] **A14=V14 门控与夹具**：`noc/` 开工前置 = ADR-102 签批（已满足）；`fabric` 未建时夹具 = TB 直驱 `p{kLocalPort}_in` / 观测
  `p{kLocalPort}_out`（其余口全量 tie-off：非被测 `p{i}_in_valid=0` · payload 0 · `out_ready` 显式值）；本地口 ⇄ fabric 单跳交换的
  端到端判据 = **集成验收**门（fabric PacketChannel 批次回填 · 本 change 的 Out of Scope 显式登记）。
  **Evidence:** change 依赖声明 / 夹具源码 · `git diff` 零 diff 面

**ADR-102 Vn 归属对照**：V1–V14 全部由本 change 承接（A1–A14 一一对应）；ADR-102 D8（PacketChannel M×S helper）不属本 change
（fabric PacketChannel 批次）。


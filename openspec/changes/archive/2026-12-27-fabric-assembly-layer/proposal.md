# fabric-assembly-layer

**ac_sharing**: full
**source_improvement**: fabric-assembly-layer
**siblings**: []

## Why

- **现状**：L1 是 helper（`MemMappedCore` / `PacketChannelCore` 为类模板、非 Component）⇒ 「L1 core + L2 适配器」
  装成有具名端口的 Component 在仓内**只能在 example 层手写**（`examples/stream-full-core/src/stream_full_core_ic.h`；
  `include/interconnect/**` 的 `__io(` 命中 0）⇒ 库级零落点。
- **漏了怎样**：① 同一装配形态在 3 条产品线各写一份（semantic duplication）；② ADR-094 §7 G5「继任者 + 功能等价性已证
  + 等价测试 target 在位」的继任者落空 ⇒ legacy 退役路径无法闭合；③ `noc` 的 `fabric V6 绿` 集成验收前置无法满足。
- **为什么 P1**：ADR-101 已 Accepted（用户签批）且前序 `stream-component-library` / `axi4-legacy-retirement` 已归档
  ⇒ 直接解锁 legacy 退役链与 noc 集成验收。
…

> 完整 Why 见 `.rddf/improvements/fabric-assembly-layer.md`

## What Changes

**In Scope**:

- 新建 `include/interconnect/fabric/`（ns `ch::interconnect::fabric`）+ `include/interconnect/fabric/AGENTS.md`：
  - **per-profile 装配骨架**（抽象先行 · 可被 MemMapped 与 PacketChannel 两族共用；**不得**造空 Trait / 未使用模板参数，
    ADR-093 D4）：可判形态 = 装配入口模板按 profile 槽位参数化（MemMapped profile 提供端口结构体 / 适配器 trait 点 /
    `Map`）；骨架头对 MemMapped 专属端口字段名 0 直接引用 + 两几何真实实例化 + 编译 `-Wall -Wextra` 无未使用模板参数告警；
  - **首批实现 = MemMapped profile**：公共组件名/签名固定 `template <unsigned M, unsigned S, unsigned AW, unsigned IDW,
    unsigned DW, unsigned SW, typename Map, typename Adapter> class MemMappedFabric : public ch::Component` +
    端口结构体 `FabricMemMappedPorts<...>`；`__io(ch_in<ch_bool> rst_n{"rst_n"}; ...)` 按几何扁平具名 `m0_*`/`s0_*`…；
    `WindowTable<Map,S,AW>` 守卫 + `MemMappedCore<...>` + L2 适配器（`Axi4LiteAdapter` / `Axi4FullAdapter`）+
    `static_assert(M >= 1 && S >= 1)`；**两几何实参钉死**：Lite 2×2 =
    `<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`；Full 4×4 =
    `<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`（`Map` 窗口表在 `design.md` 定稿）；
  - **`design.md` MUST 枚举并钉死**：① **公共可等价子集**（单请求者 · 无 `prot`/`wid` · `len ≤ 15`（4-bit↔8-bit 映射）·
    `burst ∈ {INCR, FIXED}` · 无 W-before-AW · 观测信号集 · 采样拍点 · 比对窗口起止事件）；② **legacy golden 形态** =
    同一 `TEST_CASE` 内 legacy 与 fabric 双跑逐拍比对（`tests/**` 允许同时 include `axi4/**` 与 `fabric/**` ⇒
    `verify_interconnect_fabric_boundary.sh` 扫描面**只含 `include/**`**）；③ **观测矩阵**（ADR-088 D5 格式）与差异表落点；
    ④ 复位语义（中途复位在途事务丢弃 · 复位期 `out_valid`/ready 值）与边界（M/S 最小 · 窗口重叠/未映射 ⇒ 对表 scoreboard ·
    `len` 截断映射 · 未对齐地址（若双方不同须补差异行）· 同 master 并发读写 · 跨 slave 乱序响应/ID 复用 · `last` 丢拍）。
- **判据与等价验证**（ADR-101 V6 · 本 change 核心 AC）：
  - 公共可等价子集逐拍 + 载荷精确 vs legacy golden（`AxiLiteMatrix2x2` / `AxiInterconnect4x4` · 同 `TEST_CASE` 双跑）；
  - 多 master 争用契约判据（同 slave 不并发 · 异 slave 可并发 · 请求最终被服务 · stall 期稳定 · 无 beat 丢失/串线；
    **不比较 grant 序列**）；
  - 非等价行的事务级 scoreboard / 迁移验证（`prot` 丢弃 · `wid` 无 · `len` 8-bit · `W-before-AW` · 非法 size/burst ⇒ `SlaveErr`）；
  - 手推期望（禁抄仿真输出）+ 判别变异清单（落 `design.md` / `.rddf/reviews/fabric-assembly-layer-verify.md`）；
    观测矩阵按 ADR-088 D5 格式落 `design.md §V6 证据表`。
- **护栏**（可机判 · 逐条 `--self-test` · 脚本名固定）：
  - 新增 `scripts/verify_interconnect_fabric_boundary.sh`：`core/` helper-only 纪律（`include/interconnect/core/**` 内
    `__io(` / `public ch::Component` 命中 0 · Component 只允许 `fabric/**`）+ `fabric` 依赖边界（denylist：`ch-stream/**` ·
    `axi4/**` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `noc/**`；反向同守：既有库不得 include `fabric/**`；
    `.d` 闭包）；`--self-test` 投毒：core 内塞 `__io(` ⇒ 必红 / fabric 内 include `ch-stream` ⇒ 必红 / 还原复绿；
    登记 `ci.yml` + `guard-reachability.md` + 根 `AGENTS.md §护栏索引`。
  - 既有护栏影响面（须保持绿，不改其判据）：`scripts/lib/stream_ready_ownership.py` 的 R8b 扫描面 = `include/interconnect/**`
    （新 `fabric/**` 自动进入扫描 ⇒ 接线必须满足 ready 所有权，**不得**豁免）；`verify_interconnect_protocol_isolation.sh`
    （`core/**` / `canonical/**` 零 diff ⇒ 白名单不变）；`verify_port_naming.sh` / `verify_component_naming.sh` /
    `verify_hierarchical_port_naming.sh` / `verify_input_port_additions.sh`。
- **登记 / 文档 / 锚点**（脚本/文件名固定）：
  - `include/AGENTS.md`：目录树 + 库族分类表增 `fabric/` 行/表（**当前缺失**）；
  - `docs/architecture/generic-interconnect-architecture.md`：修 stale 依赖 DAG 句（`:145` 现写 `noc → fabric 的协议中立单跳接口 + ch-stream`
    ⇒ 按 ADR-101 D2 dated 修订改）；`include/interconnect/AGENTS.md` 增 `fabric/**` 档 + core helper-only / fabric Component 纪律；
  - `.rddf/checks/input-port-required-registry.md`：新增 fabric Component 的 `rst_n` 行（**真实实例化该类的判别用例指针** ·
    per-TEST-CASE 驱动 `rst_n` · wrapper `rst_n <<` · 测试注释勿点名带 `rst_n` 的组件类名 · `verify_rst_n_wiring.sh` R1–R3）；
  - `.rddf/checks/example-only-headers.tsv`：`include/interconnect/fabric/**` 库侧零消费者（仅 `tests/` include）⇒ 新头逐条登记 +
    `scripts/verify_example_only_headers.sh` 的 `EXPECTED` 按新增头数递增（现 = 70；若被 `include/interconnect.h` 聚合则按 aggregator
    消费规则不登记 —— **本决策 = `include/interconnect.h` 不新增聚合**（零 diff 保持），fabric 头按 example-only 登记）；
    公开 API 活账（`public-api-surface.md` 只扫顶层 `include/*.h`）**不新增条目**（fabric 无顶层头）；
  - `docs/CHANGELOG.md` 一条；判据源固定 `tests/test_interconnect_fabric.cpp`（target `test_interconnect_fabric`）；
  - 新 capability 固定名 `interconnect-fabric-assembly`；
  - 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` /
    `tests/test_*.cpp` 快照）按实测 before→after 复算并同步根 `AGENTS.md §NOTES`（**注意：新增 lib 级 dual 测试计入
    `DUAL_BACKEND_PARITY_TOTAL` 的 `riscv-mini` 历史桶**，不另造分组；`scripts/verify_test_counts.sh` 是护栏不是可编辑文件）；
    `verify_test_counts.sh` / `verify_example_only_headers.sh` / `verify_rst_n_wiring.sh` /
    `verify_input_port_required_registry.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh` 全绿。
- **不改**：`include/axi4/**`（legacy 资产在验证期必须存活 · ADR-101 §4 负面⑤）·
  `include/interconnect/core/**` · `include/interconnect/canonical/**` · `include/interconnect/proto/**`（**无条件零 diff**；
  若实现确需改动 ⇒ 停下回 planner/architect，不得静默扩白名单）· `include/chlib/**` · `include/ch-stream/**` · `include/noc/**` ·
  `include/ch-{cpu,cache,dev}/**` · `examples/*` 产品线迁移（另立 change）· `include/interconnect.h`（不新增聚合）。
- **共享登记面串行规则**：与 `noc-routing-layer` 共享 `AGENTS.md` 锚点 / `ci.yml` / `guard-reachability.md` /
  `include/AGENTS.md` / `CHANGELOG.md` / `input-port-required-registry.md` / `tests/CMakeLists.txt` ⇒ 实现可并行讨论，
  **共享文件落盘串行**（建议顺序 = fabric 先落盘 → noc 后落盘；后落盘者 rebase 后重算 5 个锚点 + `§护栏索引` 计数）。

**Out of Scope**:

- ❌ **PacketChannel 家族首批实现**（架构抽象须覆盖；实现批次前置 = 本批 MemMapped V6 绿 · ADR-101 V10）·
  `PacketChannel` M×S 单跳交换 helper（owner = L1 `include/interconnect/core/**`，归 fabric PacketChannel 批次 · ADR-102 D8）。
- ❌ 多跳 NoC 路由层 `include/noc/**`（ADR-102 / `noc-routing-layer` · 独立目录 · 不在本 change）。
- ❌ 协议语义实现（归 L2 适配器）· 协议无关局部 stream 组合子（归 `ch-stream` ADR-100）。
- ❌ **legacy 资产的物理移除**（`AxiLiteMatrix2x2` / `AxiInterconnect4x4` / `EngineMS` + adapters 的移除 change 另立 ·
  本 change 只提供 V6 绿证据与继任者）。
- ❌ 迁移产品线（`examples/stream-*` / `examples/riscv-*`）改用 fabric（另立 change）· 修改 ADR-092/093/094/100 的决策内容。
- ❌ 新增空 Trait / 空模板参数 / 占位文件（ADR-093 D4）。

<!-- touched-components: -->

## Capabilities

- **新增**：`interconnect-fabric-assembly` —— `include/interconnect/fabric/` 装配层契约（per-profile 抽象 +

## Impact

- **正面**：① L1+L2 有库级组件装配落点（消除 3 条产品线各写一份 wrapper）；② 解锁 ADR-094 §7 G5 继任者验证；
  ③ 为 `noc` 的集成验收前置提供 `fabric V6 绿`；④ 库族分类表可 grep。
- **负面**：装配层是新增实现（非重构）⇒ 工作量/风险高；MemMapped 与 PacketChannel 两套（首期只做前者，抽象先行）。
- **风险与缓解**：等价判据不足 ⇒ 分层判据 + 差异表 + 手推期望 + 判别变异（A5–A7）；装配层长成第二语义层 ⇒ 依赖边界 + 不实现协议语义；
  legacy 在验证期存活 ⇒ 不改 `include/axi4/**`；风险 = PacketChannel 接入点流于纸面 ⇒ 抽象先行 + design 评审 + V10 前置登记。
- **回滚路径**：删 `include/interconnect/fabric/**` + 撤回登记面（AGENTS 分类表 / CHANGELOG / 公开 API 活账 / 新 capability /
  护栏脚本与 CI 挂载 / 计数锚点）+ 判据用例；`include/axi4/**` 与既有 ADR 零变化。

## 用户可见变更

- **新增库内装配层 `include/interconnect/fabric/**`（namespace `ch::interconnect::fabric`）**：per-profile
  装配骨架 `FabricAssembly` + `FabricMemMappedPorts` + `MemMappedFabric<M,S,AW,IDW,DW,SW,Map,Adapter>`
  （首批 MemMapped profile · 两几何钉死实参：Lite 2×2 与 Full 4×4）+ `include/interconnect/fabric/AGENTS.md`；
  **不**聚合进 `include/interconnect.h`（零 diff）· 不带 `ch-` 前缀。
- **新增 capability（主 spec）**：`openspec/specs/interconnect-fabric-assembly/spec.md`（change delta ADDED）。
- **无既有行为变化**：`include/interconnect/{core,canonical,proto}/**`、`include/axi4/**`、`include/chlib/**`、
  `include/ch-stream/**`、`include/core/**`、`include/{cpu,ch-cpu,ch-cache,ch-dev}/**`、`src/**` 与既有 examples 零 diff；
  `include/interconnect.h` 不新增聚合。
- **测试 / 登记 / 文档面**：新增 `tests/test_interconnect_fabric.cpp`（target `test_interconnect_fabric` ·
  `add_dual_backend_test` · `verilator_e2e`）· 新增护栏 `scripts/verify_interconnect_fabric_boundary.sh`
  （登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`）·
  `include/AGENTS.md` 库族分类表 · `include/interconnect/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md`
  stale DAG 修正 · `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/example-only-headers.tsv` ·
  `docs/CHANGELOG.md` · 计数锚点同步；ADR-101 AC 映射 / 关联 change 回填（决策正文零改动）。

## Acceptance

> 单一权威 = ADR-101 §5 V1–V10 + 本节（AC 映射立项后回填 ADR-101）。每条 MUST 有工具证据（命令 + 输出摘要）；
> 禁止凭 AC 文本推断实现存在。`base` = 本 change 的基线 commit（占位）。

- [ ] **A1=V1 目录 / 命名 / 库族分类表（含 V1 剩余实体工作）**：`include/interconnect/fabric/` 存在（ns `ch::interconnect::fabric`）+
  `include/interconnect/fabric/AGENTS.md`；**`include/AGENTS.md` 增 fabric 行/库族表**；**`docs/architecture/generic-interconnect-architecture.md`
  的 stale 依赖 DAG 句（原 `:145` `noc → fabric … + ch-stream`）已按 ADR-101 D2 dated 修订改写**；
  **`include/interconnect/AGENTS.md` 增 `fabric/**` 档 + core helper-only / fabric Component 纪律** ⇒ 「`ch-*` 指什么 / 装配层不带 `ch-` 前缀」可 grep；
  `docs/CHANGELOG.md` 一条。
  **Evidence:** `test -d include/interconnect/fabric` · `grep -n "ch::interconnect::fabric" include/interconnect/fabric/AGENTS.md` ·
  `grep -n "fabric" include/AGENTS.md include/interconnect/AGENTS.md` ·
  `grep -n "noc → fabric.*ch-stream" docs/architecture/generic-interconnect-architecture.md`（须空）
- [ ] **A2=V2 ADR-092 dated addendum 基线断言**：ADR-092 D1 dated 块（装配层 = Component 档 · `fabric/` 目录档 · 「静态」措辞精度化）
  **在基线已存在**（`docs/adr/ADR-092-…:42-45`）⇒ 本 change 对 `docs/adr/ADR-092-*.md` **零 diff**（基线断言，不是「或最小同步」）。
  **Evidence:** `grep -n "2026-12-25 dated 修订" docs/adr/ADR-092-*.md` · `git diff <base>..HEAD -- docs/adr/ADR-092-*.md`（空）
- [ ] **A3=V3 `core/` helper-only 纪律可机判**：`include/interconnect/core/**` 内 `__io(` / `public ch::Component` 命中 **0**；
  Component 只允许出现在 `fabric/**`；`scripts/verify_interconnect_fabric_boundary.sh` 主检 + `--self-test` 投毒
  （core 内塞 `__io(` ⇒ 必红）还原复绿；登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
  **Evidence:** `bash scripts/verify_interconnect_fabric_boundary.sh --self-test` ·
  `grep -rnE "__io\\(|public[[:space:]]+ch::Component" include/interconnect/core`（空）
- [ ] **A4=V5 依赖栈单向无环（三条边）**：① `fabric` 闭包**不含** `ch-stream/**` · `axi4/**` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` ·
  `ch-dev/**` · `noc/**`；② 反向：既有库（`chlib` / `core` / `interconnect/{core,proto,canonical}` / `ch-stream` / `ch-*` / `axi4`）
  MUST NOT include `fabric/**`（`include/interconnect.h` **不新增聚合** ⇒ 无白名单例外）；③ **`ch-stream` ⇒ 禁依赖 `interconnect/**`**
  （ADR-100 D5 · 顺判，不改 `ch-stream`）；`.d` 闭包判据 + `--self-test`；**扫描面只含 `include/**`（`tests/**` 双跑 include 豁免）**。
  **Evidence:** `bash scripts/verify_interconnect_fabric_boundary.sh` · `bash scripts/verify_interconnect_fabric_boundary.sh --self-test`
- [ ] **A5=V6① 公共可等价子集（逐拍 + 载荷精确 · 手推期望）**：`design.md` 已枚举公共可等价子集（单请求者 · 无 `prot`/`wid` ·
  `len ≤ 15` · `burst ∈ {INCR, FIXED}` · 无 W-before-AW · 观测信号集 · 采样拍点 · 比对窗口起止事件）；
  fabric MemMapped 组件在两几何（Lite 2×2 = `<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`；
  Full 4×4 = `<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`）下，对子集激励与 legacy golden
  （`AxiLiteMatrix2x2` / `AxiInterconnect4x4` · **同 `TEST_CASE` 双跑**）逐拍 + 载荷精确一致；期望值 MUST 手推（禁抄仿真输出）；
  双后端均绿；`DUAL_BACKEND_TEST_PAIR` 带 `verilator_e2e` 标签；**观测矩阵**按 ADR-088 D5 格式落 `design.md §V6 证据表`。
  **Evidence:** `ctest --test-dir build -L verilator_e2e -R test_interconnect_fabric --output-on-failure`
- [ ] **A6=V6②③ 多 master 契约判据 + 非等价行 scoreboard**：
  ① 多 master 争用：同 slave 不并发 · 异 slave 可并发 · 请求最终被服务 · stall 期稳定 · 无 beat 丢失/串线 ·
  **不比较 grant 序列**（合法并发激励下不得判逐拍）；
  ② 非等价行（`prot` 丢弃 · `wid` 无 · `len` 8-bit · `W-before-AW` · 非法 size/burst ⇒ `SlaveErr`）按 ADR-101 §2.4.2
  各自的事务级 scoreboard / 迁移验证判（**不得**用逐拍差分、**不得**仅凭登记放行）；每格有判据；
  ③ 边界（`design.md` 已枚举并逐项判）：`M/S >= 1` 断言 · 窗口重叠/未映射响应对表 · `len` 截断映射 · 未对齐地址（差异即补差异行）·
  同 master 并发读写 · 跨 slave 乱序响应/ID 复用 · `last` 丢拍 · 中途复位（在途事务丢弃 · 复位期 `out_valid`/ready 值）·
  全通道反压。
  **Evidence:** `ctest --test-dir build -R test_interconnect_fabric --output-on-failure` · `design.md §V6 证据表` / 差异表
- [ ] **A7=V6④ 判别变异自证**：至少覆盖：全局 `any_act` 串行化被「异 slave 并发」抓红 · **提前释放锁（破坏 live-until-locked）**
  被 stall 抓红 · 提前清 active / 提前轮转 / 漏末 W 后 B / 错误 idle payload 各自转红；每条变异记录（改哪一行 / 编译确认仍可编译 /
  转红判据项 / 还原 + 全量重建 / 复绿）。
  **Evidence:** 变异清单落 `openspec/changes/fabric-assembly-layer/design.md §变异` 或 `.rddf/reviews/fabric-assembly-layer-verify.md` + 复现命令
- [ ] **A8=V7/V9 继任者与门控（固定证据载体）**：V6 证据表落**固定落点** = `openspec/changes/fabric-assembly-layer/design.md`
  的 `## V6 证据表` 小节（观测矩阵 + 逐项命令 + 输出摘要）+ `.rddf/reviews/fabric-assembly-layer-verify.md`；
  legacy 移除 change 的 AC MUST 引用该落点（ADR-094 §7 就绪矩阵逐行填充 · G5 只有 #4 对应本 ADR 继任者 ·
  **不得**写成「G5 四行全部就绪」）；门控落 change 依赖声明：`fabric V6 绿` ⇒ legacy 移除与 noc 集成验收；
  本 change 不改 ADR-094/ADR-100/ADR-101/ADR-102 决策内容。
  **Evidence:** `test -f .rddf/reviews/fabric-assembly-layer-verify.md` · `grep -n "V6 证据表" openspec/changes/fabric-assembly-layer/design.md`（P0/P1 后）
- [ ] **A9=V10 架构全家族 / 实施分批（可机判）**：per-profile 抽象槽位真实存在（装配骨架模板按 profile 参数化）；
  **首批实施仅 MemMapped**（两几何真实实例化 = A5）；**不**新增空 Trait / 空模板参数 / 占位文件（`PacketChannel` 接入点只在
  `design.md` + capability 记载）；结构判据：骨架头对 MemMapped 专属端口字段名 0 直接引用 + 编译 `-Wall -Wextra` 无未使用模板参数；
  PacketChannel 批次前置 = 本批 V6 绿（登记）。
  **Evidence:** `grep -rn "PacketChannel" include/interconnect/fabric/`（仅注释/约束，无占位实现）· `design.md` per-profile 段 ·
  `ctest --test-dir build -R test_interconnect_fabric --output-on-failure`
- [ ] **A10 全量护栏与 capability/锚点**：新 capability 固定名 `interconnect-fabric-assembly` 经 change spec delta 入库；
  `include/interconnect.h` 不新增聚合（零 diff）· `public-api-surface.md` 不新增条目；
  计数锚点 before→after 实测复算并同步根 `AGENTS.md §NOTES`（含 `DUAL_BACKEND_PARITY_TOTAL` 的 `riscv-mini` 历史桶）；
  全量：`ctest -LE perf` · `ctest -L verilator_e2e` · `verify_test_counts.sh` · `verify_example_only_headers.sh`（含 `EXPECTED` 更新）·
  `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_docs_links.sh` · `verify_guard_reachability.sh` ·
  `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_port_naming.sh` · `verify_component_naming.sh` ·
  `verify_hierarchical_port_naming.sh` · `verify_input_port_additions.sh` · `verify_interconnect_protocol_isolation.sh` ·
  `verify_stream_ready_ownership.sh` 绿。
  **Evidence:** `bash scripts/verify_test_counts.sh` · `bash scripts/verify_example_only_headers.sh` · `bash scripts/verify_rst_n_wiring.sh` ·
  `bash scripts/verify_input_port_required_registry.sh` · `bash scripts/verify_guard_reachability.sh` · `ctest --test-dir build -LE perf`
- [ ] **A11 新组件 `rst_n` 登记义务**：fabric Component 带 `rst_n` ⇒ `.rddf/checks/input-port-required-registry.md` 新增行
  （真实实例化该类的判别用例指针 · per-TEST-CASE 驱动 `rst_n` · wrapper `rst_n <<` · 测试注释勿点名带 `rst_n` 的组件类名）；
  `verify_rst_n_wiring.sh` 与 `verify_input_port_required_registry.sh` 绿；`example-only-headers.tsv` 登记新头 +
  `EXPECTED` 更新（脚本绿）。
  **Evidence:** `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh` ·
  `bash scripts/verify_example_only_headers.sh`

**ADR-101 Vn 归属对照**：V1→A1 · V2→A2 · V3→A3 · V5→A4 · V6→A5–A7 · V7→A8（本 change 交 V6 固定证据载体；移除 change 承接）·
V9→A8 · V10→A9 · V4/V8→**`noc-routing-layer` change（ADR-102 V3/V4 落地）**；V7 的 legacy 移除动作不在本 change。

